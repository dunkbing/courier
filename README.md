# Courier

A lightweight, cross-platform API client built with C++ and Dear ImGui.

## Features

- HTTP requests (GET, POST, PUT, PATCH, DELETE, HEAD, OPTIONS)
- Collections and folders for organizing requests
- Environment variables with `{{variable}}` substitution
- Authentication (Bearer, Basic, API Key)
- Request body types (JSON, form-data, URL-encoded, raw, binary)
- Request history
- Cross-platform: macOS (Metal), Windows/Linux (OpenGL)

## Quick Start

```bash
# Clone with submodules
git clone --recursive https://github.com/user/courier.git
cd courier

# Build
./scripts/build

# Run (macOS)
open build/Courier.app
```

## Built With

- [Dear ImGui](https://github.com/ocornut/imgui) - UI framework
- [libcurl](https://github.com/curl/curl) - HTTP client
- [nlohmann/json](https://github.com/nlohmann/json) - JSON library
- [Native File Dialog](https://github.com/btzy/nativefiledialog-extended) - File pickers
