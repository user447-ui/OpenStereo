#pragma once

#ifdef _WIN32

#include "core/AudioDevice.hpp"

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

struct IAudioClient;
struct IStream;

namespace openstereo::platform::windows {

// Shared-mode WASAPI capture from the Windows default input endpoint.
// Audio is converted to planar Float32 stereo before reaching the DSP callback.
class WasapiCaptureDevice final : public core::AudioDevice {
public:
    explicit WasapiCaptureDevice(std::wstring endpointId = {});
    ~WasapiCaptureDevice() override;

    WasapiCaptureDevice(const WasapiCaptureDevice&) = delete;
    WasapiCaptureDevice& operator=(const WasapiCaptureDevice&) = delete;

    bool open(
        const core::AudioDeviceConfig& config,
        core::AudioDeviceCallback callback,
        void* userData) override;
    bool start() override;
    void stop() noexcept override;
    void close() noexcept override;

    [[nodiscard]] bool isOpen() const noexcept override;
    [[nodiscard]] core::AudioFormat actualFormat() const noexcept override;
    [[nodiscard]] std::int32_t lastError() const noexcept;

private:
    void captureLoop() noexcept;
    bool convertPacket(const std::uint8_t* data, std::uint32_t frames, std::uint32_t flags) noexcept;
    void releaseInterfaces() noexcept;

    std::wstring endpointId_;
    IAudioClient* audioClient_ = nullptr;
    IStream* captureStream_ = nullptr;
    void* audioEvent_ = nullptr;
    std::thread captureThread_;
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> running_{false};
    core::AudioDeviceCallback callback_ = nullptr;
    void* userData_ = nullptr;
    core::AudioFormat format_{};
    std::vector<float> left_;
    std::vector<float> right_;
    std::uint32_t bufferFrames_ = 0;
    std::uint16_t bitsPerSample_ = 0;
    std::uint16_t blockAlign_ = 0;
    bool floatingPoint_ = false;
    bool comInitialized_ = false;
    bool opened_ = false;
    std::atomic<std::int32_t> lastError_{0};
};

} // namespace openstereo::platform::windows

#endif // _WIN32
