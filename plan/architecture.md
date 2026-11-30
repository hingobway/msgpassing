# Architecture

Tauri webview shell (React/TS, `src-tsx/`) over a standalone C++ backend (`src-cpp/`, CivetWeb, binary `msgpassing`). The two talk over one WebSocket; `proto/` is the single source of truth for the wire contract and codegen feeds both sides (`pnpm typegen` → `src-tsx/protos/`, `src-cpp/protos/`).

## Layering

Each side splits into a platform layer (app-agnostic, reusable) and a demo layer (the current app):

| side     | platform                    | demo                          |
| -------- | --------------------------- | ----------------------------- |
| frontend | `src-tsx/ws/` (`MessageBus`) | `App.tsx`                    |
| backend  | `ws.cpp` (`ws_server_t`)   | `demo.cpp` + composition-root `main.cpp` |

The demo is the reference consumer of the platform: it exercises every path (send, receive, server-initiated push, connection status) without growing platform code. Swapping in a real app replaces only the demo layer.

## Wire protocol

- Proto organization: `envelope.proto` at the top of `base/v1/`, message defs in `base/v1/msg/`, split by feature (`ping.proto`, `echo.proto`, ...), not one file per message — a feature's request/response pair travels together; each new feature adds one file plus one oneof entry in `envelope.proto`. All files share package `base.v1`, so message identity (and the wire) is unaffected by file layout (buf's directory lint rules are waived for the subfolder).
- Binary protobuf only: one serialized `base.v1.Envelope` per WebSocket binary frame. No text frames, no extra length framing — WebSocket preserves message boundaries, and the envelope's oneof case is the dispatch key on both ends.
- Initial cases:
  - `Ping` / `Pong` — connection health, client-initiated.
  - `EchoRequest` / `EchoResponse` — request/response, payload echoed back.
  - `TimeTick` — server-initiated push, proves the backend can start a message.

## Frontend

`src-tsx/ws/`:

- `MessageBus` (plain TS, no React): owns the socket and lifecycle.
  - status: `connecting | open | closed`, observable.
  - `send(case, value): boolean` — typed against generated schemas, builds the envelope internally, binary.
  - `on(case, handler)` — per-case listener registry for received messages.
  - auto-reconnect with capped exponential backoff (the backend restarts on every rebuild in dev).
- React glue: `WsProvider` (context over one bus instance), `useWsStatus()`, `useMessage(case, handler)`.

Demo (`App.tsx`): connection badge, two-direction message log (protobuf JSON per frame), composer sending `EchoRequest`.

## Backend

`ws.cpp`:

- `ws_server_t::the()` is the one server — created on first use, `main` being the first user. Handlers are `void(const Envelope&)` and reach the server through `the()`, so no server references thread through call sites, and no code ever sees a connection handle.
- `ws_server_t` talks to CivetWeb through its C API (`mg_start2`, `mg_set_websocket_handler`), not the C++ wrapper — the platform owns its callback names and has no exception path.
- Receive path: decode frame → parse `Envelope` → run `on_any` taps → dispatch on `msg_case()` to the registered handler.
- Send path: `send(envelope)` — serializes once, writes to every connected client. The model is one-to-one: the app never targets a connection; broadcast-to-all degenerates to point-to-point with a single client and costs nothing. Any number of clients may connect.
- `on(case, handler)` — one handler per case; re-registering warns and replaces. `on_any(handler)` — append-only inbound taps, run before dispatch, observe-only.

`main.cpp` is the composition root: port from argv — no argv (or `0`) picks an OS-assigned port, logged on startup; the dev value 8081 lives in `sh/run`/`sh/cwatch` (`WS_PORT` env overrides). Then signal lambdas, `start_demo()` from `demo.cpp`, blocking start. `demo.cpp` registers the handlers (`Ping`→`Pong`, `EchoRequest`→`EchoResponse`), the inbound tap, and owns the periodic `TimeTick` thread.

## Event flow

```
client composer → bus.send ──binary Envelope──▶ ws_server_t dispatch → handler
◀──binary Envelope── send (all clients) ◀──────────────────┘
bus.on handlers → React state → demo log
```

## Deferred (from the design review, revisit when a real app needs it)

- Envelope header fields `id` / `reply_to` outside the oneof, for correlated request/reply; the platform would stamp `id` and `sent_at_ms` on send, removing per-call-site stamping. Wire-compatible to add later.
- A `Error` envelope case (carrying `reply_to`) instead of silent log-and-drop on unhandled/unparseable frames.
- Server connection hooks (pool open/close events, per-connection state, sender identity) — none apply while the model is one-to-one; add a lookup/edge-case API if a multi-client use case ever appears.
- `request<C>(case, value, timeout): Promise<reply>` on the TS bus, with the request→reply map kept in app code, not the platform.
- `useSend()` hook instead of handing components the whole bus via `useMessageBus()`.
- Outbound tap inside `send` if a server-side traffic log is ever wanted — `on_any` is deliberately inbound-only.
- Handler files per feature (`handlers/<feature>.cpp` with `register_<feature>()`) once demo.cpp grows; mirrors the proto file split.
- Backend launch ownership for production: something must start the process and relay the port (Tauri shell / wrapper script) — the backend already accepts an argv port and logs the bound one, and the bus takes a URL, so the pieces exist.

## Decisions

- Binary protobuf frames over JSON text: compact, boundaries come free, both sides already have codegen.
- Auto-reconnect with backoff in the bus: the dev loop restarts the backend constantly; status stays exposed so the UI shows it.
- Envelope over BaseMessage: renamed during the rework since every call site is rewritten anyway.
- Demo = echo playground: status, bidirectional log, composer, server tick.
- Broadcast-only send; no connection handle in the public API: the app is one-to-one, so send-to-all degenerates to point-to-point and the whole connection-identity question disappears. The stale-handle hazard reviewers worried about becomes unreachable — nothing outside the platform ever touches a connection.
- Ambient server access via `ws_server_t::the()`: one server per process is a design invariant of the one-to-one model, handlers are `void(const Envelope&)` and reply through `the()`, so no server references thread through registration or call sites. The rules that keep it safe: register only from main-called functions (never at static-init time), and hold no references past stop.
- One handler per envelope case, warn on re-register: a case is a dispatch key with one owner; two modules wanting the same case should be two cases. `on_any` is the coexistence path — append-only inbound taps run before dispatch and cannot interfere.
- CivetWeb via its C API (`mg_start2` + C callbacks), not the CivetServer C++ wrapper: the platform names its own callbacks and has no exception path; bind failure is a logged NULL return.
- Port from argv — no argv (or `0`) picks an OS-assigned port with the bound port logged: the binary has no default at all, the dev value 8081 lives in `sh/run`/`sh/cwatch` (`WS_PORT` env overrides), and a future launcher owns the port it passes.
- SIGINT/SIGTERM wire to `stop()` via in-place captureless lambdas; `start()` stays blocking.
