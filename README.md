# OpenStereo

Open-source real-time FM broadcast audio processor.

## Project goals

OpenStereo is a native desktop audio processor focused on broadcast-grade FM processing. The DSP core is independent of the user interface and is designed to support Windows and Linux.

## Current milestone

**M0.4 — Windows WASAPI output backend**

- Shared-mode output to the Windows default render endpoint
- Event-driven WASAPI render loop
- Planar Float32 callback blocks converted to the endpoint's interleaved PCM 16/24/32-bit or IEEE Float32 mix format
- Preallocated render buffers; no allocation in the render callback
- Separate input and output device contracts; capture remains in M0.3

The current capture and render backends are separate building blocks. A duplex Capture → DSP → Output engine, endpoint selection, exclusive mode and ASIO are planned for later milestones. Hardware playback still needs a smoke test on a Windows machine.

## Technology

- C++20
- CMake
- Qt 6 Widgets (planned for the native desktop UI)
- MSVC 2022 / x64 on Windows

The DSP core does not depend on Qt.

## Build

### Windows (Visual Studio 2022)

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release
```

### Ninja

```sh
cmake --preset ninja-release
cmake --build --preset ninja-release
ctest --preset ninja-release
```

## Status

Early development. APIs and project structure may change.

## License

License to be decided.
