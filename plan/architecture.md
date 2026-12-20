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
- Correlation is the envelope's job: `id` (requests), `reply_to` (replies), and `sent_ms` are set by the platforms at send time, never by call sites. A notification carries nothing, a request carries `id`, a reply carries `reply_to` matched against the requester's pending ids. Per-side counters suffice — each side only ever matches its own ids.
- Req/rep cases are named `*_req`/`*_rep` (`echo_req` → `echo_rep`; TS `echoReq` → `echoRep`). That one convention gives both sides typed pairing with no hand-maintained registry: the TS bus string-maps case names at the type level, and the C++ side finds the reply's oneof field by message type name through descriptors — both stay in sync with typegen.
- Errors are replies like any other: the `Error` case (`code`, `detail`) with `reply_to` set. `msg_error("CODE")` on the C++ side, a `BusError` in the TS request result.
- Initial cases:
  - `Ping` / `Pong` — the raw manual path: client sends, `on()` handler replies, no correlation help.
  - `EchoReq` / `EchoRep` — req/rep through the platform (`request()` / `rpc()`), payload echoed back.
  - `ReadAudioReq` / `ReadAudioRep` — req/rep exercising the error path (`BAD_INPUT` on an empty path).
  - `TimeTick` — server-initiated push, proves the backend can start a message.
  - `Error` — the reply for a failed request.

## Frontend

`src-tsx/ws/`:

- `MessageBus` (plain TS, no React): owns the socket and lifecycle.
  - status: `connecting | open | closed`, observable.
  - `send(case, value): boolean` — `value` is the protobuf-es init shape (a plain object), so call sites never import schemas or call `buf.create`; the bus builds and stamps the envelope internally.
  - `request(reqCase, value, opts?): Promise<RequestResult<rep>>` — sends with an id and routes the matching `reply_to` to the pending entry before case dispatch; typed via the `*_req` → `*_rep` name mapping. It never rejects: the result is `{ ok: true, data }` or `{ ok: false, error: BusError }` (`NOT_CONNECTED`, `TIMEOUT`, or the server's error code). Pass `{ envelope: true }` to also receive the decoded reply envelope (undefined when no reply ever arrived).
  - `on(case, handler)` — per-case listener registry for received messages.
  - auto-reconnect with capped exponential backoff (the backend restarts on every rebuild in dev).
- React glue: `WsProvider` (context over one bus instance), `useWsStatus()`, `useMessage(case, handler)`.

Demo (`App.tsx`): connection badge, two-direction message log (protobuf JSON per frame, id/reply_to markers), ping button (raw path), echo form through `request()`. A corner-menu router (`Router.tsx`, sessionStorage-persisted) swaps full-screen pages; `mpp/Atest.tsx` is the scratch page with the read-audio form.

## Backend

`ws.cpp`:

- `ws_server_t::the()` is the one server — created on first use, `main` being the first user. Handlers are `void(const Envelope&)` and reach the server through `the()`, so no server references thread through call sites, and no code ever sees a connection handle.
- `ws_server_t` talks to CivetWeb through its C API (`mg_start2`, `mg_set_websocket_handler`), not the C++ wrapper — the platform owns its callback names and has no exception path.
- Receive path: decode frame → parse `Envelope` → run `on_any` taps → dispatch on `msg_case()` to the registered handler.
- Send path: `send(envelope)` — stamps `sent_ms` on a copy (the only place outbound time is set), serializes once, writes to every connected client. The model is one-to-one: the app never targets a connection; broadcast-to-all degenerates to point-to-point with a single client and costs nothing. Any number of clients may connect.
- `on(case, handler)` — one handler per case; re-registering warns and replaces. `on_any(handler)` — append-only inbound taps, run before dispatch, observe-only.
- `rpc(case, handler)` — typed req/rep registration: the handler takes `const Req&` (or `(const Req&, const Envelope&)` to read the request's id/sent_ms) and returns `rpc_result_t<Rep>` — a typed reply or `msg_error("CODE")`. The platform extracts the request via descriptors, builds the reply envelope (`reply_to` from the request id, oneof field found by the reply type's name), and sends it. `rpc` and `on` share the per-case registry, so they warn-and-replace each other too.

`main.cpp` is the composition root: port from argv — no argv (or `0`) picks an OS-assigned port, logged on startup; the dev value 8081 lives in `sh/run`/`sh/cwatch` (`WS_PORT` env overrides). Then signal lambdas, `start_demo()` from `demo.cpp`, blocking start. `demo.cpp` registers the handlers (`Ping`→`Pong` raw and manual, `EchoReq`→`rpc`), the inbound tap, and owns the periodic `TimeTick` thread; `newmod_t` registers the `ReadAudioReq` `rpc` with the `BAD_INPUT` error path.

## Event flow

```
client composer → bus.send ──binary Envelope──▶ ws_server_t dispatch → handler
◀──binary Envelope── send (all clients) ◀──────────────────┘
client request() → id stamped, pending entry ── Envelope(id) ──▶ rpc handler
◀── Envelope(reply_to) ── pending match → { ok, data } / { ok, error }
bus.on handlers → React state → demo log
```

## Deferred (revisit when a real app needs it)

- Backend-initiated requests: `the().request<Rep>(...)` with first-reply-wins semantics — broadcast fans the request out to every client and the first matching `reply_to` wins, which degenerates to point-to-point with one client. It would block on a condvar: fine on a `jthread`, not inside a handler.
- Server connection hooks (pool open/close events, per-connection state, sender identity) — none apply while the model is one-to-one; add a lookup/edge-case API if a multi-client use case ever appears.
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
- Correlation on the envelope, not per-message: ids and timestamps duplicated into every message force every handler to hand-copy them; the envelope owns `id`/`reply_to`/`sent_ms` and both platforms stamp at send. Those fields and the `Error` reply case sit in a reserved high range (9000+) so the oneof's message tags stay small and contiguous.
- `*_req`/`*_rep` naming as the pairing mechanism: zero registries to keep in sync — TS types map the strings, C++ descriptors find the fields, and a request without a `*_rep` partner simply fails to compile on the TS side.
- The bus owns the pending map: `request()` is a platform primitive, not app-side bookkeeping — the receive path routes `reply_to` before case dispatch, and unsolicited replies fall through to case handlers.
- `request()` never throws: it resolves `{ ok: true, data }` / `{ ok: false, error: BusError }` — a destructure-and-guard at the call site beats try/catch around every await, and the `error?: undefined` / `data?: undefined` cross-keys keep plain truthiness guards narrowing. `NOT_CONNECTED` and `TIMEOUT` land in `error` like any server error code.
- The reply envelope is opt-in: `request(case, value, { envelope: true })` attaches the decoded reply envelope to the result; the default result stays lean. C++ mirrors it with `rpc` handlers that may take `(const Req&, const Envelope&)` — each binding form (free, member, lambda, `std::function`) accepts either arity, with one-arg handlers wrapped to drop the envelope.
- C++ handlers return values: `rpc()` handlers produce `rpc_result_t<Rep>` — a typed reply or `msg_error(...)` — so envelope and `reply_to` plumbing never appears in handler bodies. `rpc_result_t` is a small custom variant type while the project stays on C++20; `std::expected` is the swap-in when the standard moves.
