#pragma once

#include "core/AudioDevice.hpp"

#ifdef _WIN32

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

struct IAudioClient;
struct IStream;

namespace openstereo::platform::windows {

// Shared-mode WASAPI output to the Windows default render endpoint.
// The callback fills planar Float32 blocks; the backend converts them to the
// endpoint mix format and submits them to WASAPI.
class WasapiRenderDevice final : public core::AudioDevice {
public:
    explicit WasapiRenderDevice(std::wstring endpointId = {});
    ~WasapiRenderDevice() override;

    WasapiRenderDevice(const WasapiRenderDevice&) = delete;
    WasapiRenderDevice& operator=(const WasapiRenderDevice&) = delete;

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
    void renderLoop() noexcept;
    bool convertAndWrite(void* destination, std::uint32_t frames) noexcept;
    void releaseInterfaces() noexcept;

    std::wstring endpointId_;
    IAudioClient* audioClient_ = nullptr;
    IStream* renderStream_ = nullptr;
    void* audioEvent_ = nullptr;
    std::thread renderThread_;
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
