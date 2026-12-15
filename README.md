# OpenStereo

Open-source real-time FM broadcast audio processor.

## Project goals

OpenStereo is a native desktop audio processor focused on broadcast-grade FM processing. The DSP core is independent of the user interface and is designed to support Windows and Linux.

## Current milestone

**M0.2 — Audio Engine foundation**

- Float32 stereo audio buffers and validated audio format
- Block-based audio processor interface
- Backend-neutral audio device interface
- Audio engine lifecycle (start, stop, format negotiation)
- Linear gain processor
- Peak and RMS level meter
- Unit tests with a fake audio device

Platform audio backends (WASAPI/ASIO on Windows, ALSA/PipeWire on Linux) are not included yet.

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
