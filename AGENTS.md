# msgpassing Project Overview

## Project Description
msgpassing is a cross-platform application designed to demonstrate message passing between frontend and backend components. The project is partially implemented with the intent that:
- Frontend will be implemented in TypeScript using Tauri's TypeScript APIs
- Backend will be implemented in C++
- Messages will be passed over WebSockets containing binary-serialized Protocol Buffers

The current protobuf work serves as prototyping for this message passing architecture.

## Project Structure

### Core Components
- **Frontend**: Built with React and TypeScript using Vite for development, leveraging Tauri's TypeScript APIs
- **Backend**: C++ components that will handle the core logic
- **Protocol Buffers**: Defined in `proto/` directory for message serialization
- **WebSocket Communication**: For passing binary-serialized protobuf messages between frontend and backend

### Key Directories
- `src-tauri/`: Minimal Rust-based Tauri application (bare minimum to run Tauri)
- `src-tsx/`: React/TypeScript frontend code that will interact with the C++ backend
- `proto/`: Protocol buffer definitions for message types
- `src-cpp/`: C++ components where the actual backend logic will be implemented
- `node_modules/`: Node.js dependencies

The Tauri Rust layer is intentionally minimal and serves as a bridge to connect the TypeScript frontend with the C++ backend, likely through WebSocket connections or similar IPC mechanisms.

## Technology Stack

### Frontend
- React 19 with TypeScript
- Vite for development and build tooling
- Tailwind CSS for styling
- Tauri API bindings

### Backend
- Rust (Tauri framework)
- Protocol Buffers (protobuf)

### Build Tools
- pnpm for package management
- Cargo for Rust dependencies (used only for Tauri build)
- CMake and Ninja for C++ builds
- Vite for frontend bundling
- buf for protobuf code generation

## Key Features

1. **Message Passing**: Uses protobuf definitions to define message types that will be passed over WebSockets between frontend and backend
2. **Cross-platform**: Built with Tauri to run on Windows, macOS, and Linux
3. **Type Safety**: Protocol buffers provide compile-time type checking for messages
4. **Modular Architecture**: Separation of concerns between TypeScript frontend, Tauri bridge, and C++ backend components

## Build Setup

### Prerequisites
- pnpm
- Rust toolchain (rustc) - used only for Tauri build
- CMake
- protoc (Protocol Buffers compiler)

### Development Commands
- `./dev_setup`: Install dependencies and set up the build environment
- `./devt`: Run the Tauri application in development mode (frontend + minimal Tauri backend)
- `./devc`: Build and run the C++ component

### Build Process
1. Run `pnpm install` to install Node.js dependencies
2. Run `pnpm typegen` to generate TypeScript code from protobuf definitions
3. Configure C++ build environment with `src-cpp/config.sh`
4. Build C++ components using Ninja
5. Run `pnpm tauri dev` to start the Tauri application (frontend with minimal Rust bridge)

Note: The C++ backend is intended to be connected via WebSocket or similar IPC mechanism to the TypeScript frontend.

## Protobuf Definitions

The project uses Protocol Buffers for defining message types that will be serialized and passed over WebSocket connections:
- `proto/base/v1/msg.proto`: Defines BaseMessage with Type1 and Type2 variants
- `proto/base/v1/user.proto`: Defines User message with nested Note and Role enum

These protobuf definitions are used to generate code in TypeScript (for frontend) and C++ (for backend). The current implementation is prototyping the message passing architecture.

## Development Workflow

The project follows a multi-language approach:
1. Define message structures in `.proto` files
2. Generate code from protobuf definitions for each target language (TypeScript for frontend, C++ for backend)
3. Implement backend logic in C++ components
4. Create frontend UI with React/TypeScript using Tauri APIs
5. Connect frontend and backend through WebSocket communication

The `dev*` scripts provide convenient ways to set up the development environment and run different parts of the application, with the Tauri Rust layer serving as a minimal bridge between the TypeScript frontend and C++ backend.