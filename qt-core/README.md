# Qt/C++ API core

Asynchronous Qt 6 / C++17 API client shared by the native desktop application. It supports OpenAI Chat Completions-compatible requests and custom non-streaming JSON request templates with configurable response-text paths.

```sh
cmake -S desktop -B build
cmake --build build --config Release
```

Requires Qt 6.4+ (Widgets, Core, Network) and CMake 3.21+. The client emits `completed` and `failed` signals. Desktop API keys are kept in application memory only and are not written to the normal preferences file. This sandbox does not currently have Qt or CMake installed, so the native target has not yet been compiled here.
