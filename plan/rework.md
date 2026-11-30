# Rework plan

Goal: strip the test scaffolding and land the architecture in `architecture.md`. This file tracks the rebuild; delete it when the work is done.

## Current state → disposition

| file                   | now                                   | plan                                        |
| ---------------------- | ------------------------------------- | ------------------------------------------- |
| `src-tsx/ws.ts`        | side-effect connect + 1s text ping    | delete; replaced by `src-tsx/ws/`            |
| `src-tsx/testmsg.ts`   | dead oneof-switch test                | delete                                      |
| `src-tsx/App.tsx`      | hexdump decoder playground            | replace with echo playground demo           |
| `src-tsx/main.tsx`     | imports `./ws`, runs `procmsg()`     | render `WsProvider` + `App` only            |
| `src-cpp/ws.cpp`       | text-only echo server                 | rework into `WsServer` (keep pool/locking) |
| `src-cpp/main.cpp`     | protobuf hexdump printing             | handler registration only                   |
| `proto/base/v1/msg.proto`     | `BaseMessage{type1,type2}`    | replace with `envelope.proto`               |
| `proto/base/v1/user.proto`    | test message (enum/repeated)  | delete                                       |

## Tasks

Style baseline for all new C++ (see AGENTS.md): 4-space indent, snake_case, `*_t` type suffix, `*_e` enum suffix. Generated protobuf code is exempt.

1. **Protos** (blocks the rest): rewrite `proto/base/v1`, `pnpm exec buf lint`, `pnpm typegen`. Main agent — the file is small enough that writing a subagent spec would exceed the work, and both later tasks depend on its exact shapes. **Done:** `envelope.proto` (Envelope oneof: ping/pong/echo_request/echo_response/time_tick, all with `sent_at_ms`), `msg.proto`/`user.proto` deleted, stale generated output cleared, lint + typegen + CMake reconfigure green.
2. **C++ server**: rework `ws.cpp`/`main.cpp` against the new protos. DeepSeek V4.1 Flash 1017, high effort. **Done.**
3. **TS frontend**: build `src-tsx/ws/` + demo `App.tsx`, delete `ws.ts`/`testmsg.ts`. DeepSeek V4.1 Flash 1017, high effort. Runs parallel with task 2 (disjoint files). **Done.**
4. **Review pass** (main agent spawns two read-only review subagents):
   - **GLM 5.3 audit**: audit the full diff from tasks 2-3 against `architecture.md` — platform/demo layering (no echo-specific logic leaked into `ws_server_t`/`MessageBus`), the C++ naming/formatting rules (`*_t`/`*_e`, snake_case, 4-space), listener lifecycle on the React side (StrictMode, no leaks), reconnect/backoff behavior, and that handlers genuinely use typed send/broadcast rather than raw sockets.
   - **Haiku 5.5 (high) advisory**: assess the design for clarity and ergonomics — how the calling structure on both sides would hold up as a real application grows, and recommendations on architecture generally.
   - **Done.** Verdict: mergeable once findings are addressed. Concurrency design sound, layering clean on both sides, React glue StrictMode-correct. 13-item consolidated fix list drawn from both reviews (control-frame handling, reassembly cap, one-shot start, bind-failure crash, EchoResponse proto contract, unsubscribe bucket-aliasing, TS send-by-case, SIGINT shutdown, small nits) — applied in a follow-up pass by two Flash agents against disjoint file sets. Connection-id refactor (`ws_conn_id_t`) explicitly deferred until server-initiated targeting exists: reviewers split on it (Haiku: do now, GLM: theoretical), and the single-connection demo never stores handles.
5. **Verification** (main agent): `pnpm build`, `sh/cbuild`, then a live smoke test via `sh/run` + `sh/uidev-web` covering the full loop — ping, echo, tick, and reconnect across a backend rebuild. **Done:** builds clean from the main agent's hands; two wire-level smoke suites (fragmented echo with interleaved WS ping, pong round trip, tick broadcast, text-frame drop with connection survival, bind-failure double start, SIGINT drain with exit 0) all pass. Browser-side reconnect across a backend rebuild was harness-verified by the TS agent; visual pass left to the user.
6. **Proto file split** (after verification — the subagents build against the single-file layout, so don't move under them): split by feature, not per message — `ping.proto` (Ping, Pong), `echo.proto` (EchoRequest, EchoResponse), `time_tick.proto` (TimeTick), with `envelope.proto` keeping `Envelope` + the manually-listed oneof and importing the rest. Same package, so zero wire impact and identical generated type names; the only churn is TS import lines in whatever tasks 2-3 wrote. Clear stale generated output, re-run typegen, re-run `pnpm build` + `sh/cbuild`. **Done:** split as specified; one consequence fixed — generated C++ headers include each other proto-root-relative, so `CMakeLists.txt` now adds `src-cpp/protos` to the target include path. Builds and smoke suites re-verified green.

## Open questions

- ~~Reconnect parameters (initial delay, cap)~~ — landed as 500 ms initial, doubling, 5 s cap, reset on open and on close.
- ~~Does the demo need a way to trigger a server broadcast beyond the periodic tick?~~ — tick-only is sufficient for the demo; a manual trigger adds nothing it doesn't already exercise.
