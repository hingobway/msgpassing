# msgpassing

building-block scaffold for a desktop app: a tauri webview shell with a react/ts
frontend that talks over websocket to a C++ backend. message types are defined
once in `proto/` and generated for both sides.

## dependencies

- pnpm, node
- cmake, ninja, clang/clang++
- [protoc](https://protobuf.dev/installation/#package-manager)
- rustc (only for the tauri shell)

submodules (protobuf, civetweb) are vendored under `extern/`:

```sh
git submodule update --init --depth 1
```

## setup

```sh
sh/init    # pnpm install, typegen, cmake configure, build
```

## dev

the normal loop is one command:

```sh
sh/dev      # dev with web UI only
#  - OR -
sh/dev -t   # dev with full tauri app runner
```

this runs a proto watcher, the backend, and vite together.

- the c++ side is deliberately not watched. build when you're ready:

```sh
sh/cbuild   # the backend restarts onto the new binary when the link lands
```

## build

```sh
pnpm build  # tsc + vite build; the only frontend typecheck
```

proto lint: `pnpm exec buf lint`.
