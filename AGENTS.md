# AGENTS.md

Building-block scaffold for a desktop app: a Tauri webview shell with a React/TS frontend (`src-tsx/`) that talks over WebSocket to a C++ backend (`src-cpp/`). Message types are defined once in `proto/` and generated for both sides. Much of the current code is test material (`src-tsx/testmsg.ts`, the hexdump view in `src-tsx/App.tsx`, the echo server in `src-cpp/ws.cpp`).

## Architecture

- The frontend connects straight to the C++ server (`ws://localhost:8081/ws`, see `src-tsx/ws.ts`). `src-tauri/` is only a shell: no commands and no IPC.
- The backend is a separate process (CivetWeb, binary `msgpassing`). Start it yourself; the UI does not launch it.
- The socket currently echoes text frames. Protobuf is not yet sent over it, so don't assume binary framing exists.
- Ports: Vite 1420 (strict), HMR 1421 only when `TAURI_DEV_HOST` is set, WebSocket 8081.

## Protos and codegen

- `proto/` is the source of truth (edition 2024, package `base.v1`). Lint with `pnpm exec buf lint`. `buf.yaml` also enables `breaking: FILE`.
- `pnpm typegen` (`buf generate`) writes TS to `src-tsx/protos/` and C++ to `src-cpp/protos/`. Both are gitignored: don't hand-edit or commit them.
- C++ generation uses `protoc_builtin`, so **`protoc` must be on PATH**. Without it, typegen fails with `plugin cpp: exec: "protoc": executable file not found`.
- Run codegen before CMake configure. `proto_gen` has no sources until `src-cpp/protos/**/*.cc` exists, and configure fails with `No SOURCES given to target: proto_gen`.
- Until typegen has run, `pnpm build` fails on the missing `./protos/...` imports.
- Keep `protoc` on the same version as the `extern/protobuf/protobuf` submodule (both v36.2 at last check).

## Commands

Scripts live in `sh/`. Each one `cd`s to the repo root itself, so run them from anywhere.

- Full setup: `sh/init` (`pnpm install`, `pnpm typegen`, CMake configure, build).
- Individual steps: `sh/typeconfig` (typegen + configure), `sh/cconfig` (`cmake --preset main`), `sh/cbuild` (`cmake --build --preset main`).
- Run the backend: `sh/run` (build, then runs `build/msgpassing`), or `sh/cwatch` to keep it running with restart-on-relink. The UI doesn't launch it.
- C++ project lives at the repo root: `CMakeLists.txt`, `CMakePresets.json`, `.clang-format`, `.clangd`, `extern/` (vendored deps). Presets: `main` (Ninja, clang/clang++, `build/`) is the one wired into scripts. `release` (`build-rel/`) has no build preset and no script.
- Backend watcher: `sh/cwatch` runs `build/msgpassing` and restarts it when a relink touches `build/dev.ready` (a POST_BUILD step in `CMakeLists.txt`; watching the binary itself is racy, since the linker rewrites it in place and only makes it executable afterward). Sources are not watched: run `sh/cbuild` manually, the server picks up the new binary. Uses `nodemon` (npm dev dep).
- Proto watcher: `sh/typewatch` re-runs `pnpm typegen` on any `proto/` change (buf has no `generate --watch`). Comment-only edits change only the TS output (protoc's C++ codegen doesn't embed comments).
- Single dev command: `sh/dev` runs the proto watcher, backend, and Vite together (`concurrently`). Proto edits regenerate TS (Vite HMR picks it up) and stage new C++ sources; run `sh/cbuild` when you want them built, and the backend restarts onto the new binary.
- UI dev: `sh/uidev` (`pnpm tauri dev`). It starts Vite via `beforeDevCommand`. Requires a Rust toolchain. `sh/uidev-web` is the headless alternative: Vite in a plain browser, no Tauri shell; run the backend separately with `sh/run`.
- Frontend typecheck and build: `pnpm build` (`tsc && vite build`). This is the only typecheck. It currently fails only on `Uint8Array.fromHex` in `src-tsx/App.tsx` and `src-tsx/testmsg.ts`, which the TS 5.8 typings don't include. This is pre-existing and unrelated to codegen.
- There are no test or lint scripts, and no tests in the repo. Verify with `pnpm build`, the `ninja` build, and `pnpm exec buf lint`.
- Formatting is not scripted. TS uses Prettier (`.prettierrc`: single quotes, 2 spaces, Tailwind plugin); run `pnpm exec prettier --write <file>`. C++ uses `.clang-format` (Microsoft base, **3-space indent**).

## Setup

- Required tools: pnpm, node, cmake, ninja, clang/clang++, protoc, and a Rust toolchain for Tauri.
- Submodules under `extern/` (protobuf, civetweb) are vendored. Load them with `git submodule update --init --depth 1`, per `extern/README.md`. Don't edit them.
