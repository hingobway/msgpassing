# AGENTS.md

Building-block scaffold for a desktop app: a Tauri webview shell with a React/TS frontend (`src-tsx/`) that talks over WebSocket to a C++ backend (`src-cpp/`). Message types are defined once in `proto/` and generated for both sides. Much of the current code is test material (`src-tsx/testmsg.ts`, the hexdump view in `src-tsx/App.tsx`, the echo server in `src-cpp/src/ws.cpp`).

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
- Keep `protoc` on the same version as the `src-cpp/extern/protobuf/protobuf` submodule (both v36.2 at last check).

## Commands

Scripts live in `sh/`. Each one `cd`s to the repo root itself, so run them from anywhere.

- Full setup: `sh/init` (`pnpm install`, `pnpm typegen`, CMake configure, build).
- Individual steps: `sh/typeconfig` (typegen + configure), `sh/cconfig` (`cmake --preset main`), `sh/cbuild` (`cmake --build --preset main`).
- Run the backend: `sh/run` (build, then runs `src-cpp/build/msgpassing`). It is the only way the binary gets started; the UI doesn't launch it.
- C++ presets: `main` (Ninja, clang/clang++, `src-cpp/build/`) is the one wired into scripts. `release` (`src-cpp/build-rel/`) has no build preset and no script.
- UI dev: `sh/uidev` (`pnpm tauri dev`). It starts Vite via `beforeDevCommand`. Requires a Rust toolchain.
- Frontend typecheck and build: `pnpm build` (`tsc && vite build`). This is the only typecheck. It currently fails only on `Uint8Array.fromHex` in `src-tsx/App.tsx` and `src-tsx/testmsg.ts`, which the TS 5.8 typings don't include. This is pre-existing and unrelated to codegen.
- There are no test or lint scripts, and no tests in the repo. Verify with `pnpm build`, the `ninja` build, and `pnpm exec buf lint`.
- Formatting is not scripted. TS uses Prettier (`.prettierrc`: single quotes, 2 spaces, Tailwind plugin); run `pnpm exec prettier --write <file>`. C++ uses `src-cpp/.clang-format` (Microsoft base, **3-space indent**).

## Setup

- Required tools: pnpm, node, cmake, ninja, clang/clang++, protoc, and a Rust toolchain for Tauri.
- Submodules under `src-cpp/extern/` (protobuf, civetweb) are vendored. Load them with `git submodule update --init --depth 1`, per `src-cpp/extern/README.md`. Don't edit them.
