#pragma once

#include "core/AudioDevice.hpp"
#include "core/StereoRingBuffer.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace openstereo::core {

// Duplex engine: capture callback processes audio and writes it to an SPSC
// FIFO; render callback consumes the FIFO and emits silence on underrun.
class DuplexAudioEngine final {
public:
    DuplexAudioEngine(AudioDevice& capture, AudioDevice& render, AudioProcessor& processor) noexcept;
    ~DuplexAudioEngine();

    DuplexAudioEngine(const DuplexAudioEngine&) = delete;
    DuplexAudioEngine& operator=(const DuplexAudioEngine&) = delete;

    [[nodiscard]] bool start(const AudioDeviceConfig& config, std::size_t ringCapacityFrames = 16384);
    void stop() noexcept;

    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] AudioFormat captureFormat() const noexcept;
    [[nodiscard]] AudioFormat renderFormat() const noexcept;
    [[nodiscard]] std::uint64_t droppedFrames() const noexcept;
    [[nodiscard]] std::uint64_t underrunFrames() const noexcept;

private:
    static void captureCallback(void* userData, StereoBlock block) noexcept;
    static void renderCallback(void* userData, StereoBlock block) noexcept;
    void processCapture(StereoBlock block) noexcept;
    void processRender(StereoBlock block) noexcept;

    AudioDevice& capture_;
    AudioDevice& render_;
    AudioProcessor& processor_;
    StereoRingBuffer fifo_;
    AudioFormat captureFormat_{};
    AudioFormat renderFormat_{};
    std::atomic<bool> running_{false};
    std::atomic<std::uint64_t> droppedFrames_{0};
    std::atomic<std::uint64_t> underrunFrames_{0};
    bool captureOpen_ = false;
    bool renderOpen_ = false;
};

} // namespace openstereo::core
