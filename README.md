# OpenStereo

Open-source real-time FM broadcast audio processor.

## Project goals

OpenStereo is a native desktop audio processor focused on broadcast-grade FM processing. The DSP core is independent of the user interface and is designed to support Windows and Linux.

## Current milestone

**M0.3 — Windows WASAPI capture backend**

- Shared-mode capture from the Windows default input endpoint
- Event-driven WASAPI capture loop
- Interleaved PCM 16/24/32-bit and IEEE Float32 conversion to planar Float32 stereo
- Preallocated capture buffers; no allocation in the audio callback
- Backend-neutral AudioDevice interface remains independent of Windows headers

The current WASAPI backend is an input/capture backend. Audio rendering, endpoint enumeration/selection, exclusive mode and ASIO are planned for later milestones.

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
