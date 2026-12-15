# OpenStereo

Open-source real-time FM broadcast audio processor.

## Project goals

OpenStereo is a native desktop audio processor focused on broadcast-grade FM processing. The DSP core is independent of the user interface and is designed to support Windows and Linux.

## Current milestone

**M0.7 — WASAPI endpoint selection**

- Enumerate active Windows capture and render endpoints
- Expose endpoint IDs, friendly names and default-device flags
- Select a specific capture and render endpoint by its Windows endpoint ID
- Empty endpoint IDs preserve the default-device behavior
- Capture → DSP processor → render pipeline
- Separate capture and render device clocks with an SPSC planar stereo FIFO between callbacks
- Lock-free single-producer/single-consumer transfer; no allocation or blocking locks in either audio callback
- Render underruns are zero-filled and counted; FIFO overflows drop newest frames and are counted
- Render starts before capture and outputs silence until audio arrives
- Requires matching capture/render sample rates; asynchronous sample-rate conversion and clock-drift correction are future work

Windows backends use WASAPI Shared Mode. Pass an endpoint ID returned by `WasapiDeviceEnumerator` to `WasapiCaptureDevice` or `WasapiRenderDevice`; an empty ID selects the corresponding Windows default endpoint. Hardware duplex playback and non-default endpoint selection still need a smoke test on a Windows machine.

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
