#pragma once

#include "core/AudioDevice.hpp"

#include <atomic>
#include <cstddef>

namespace openstereo::core {

class AudioEngine final {
public:
    AudioEngine(AudioDevice& device, AudioProcessor& processor) noexcept;
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    [[nodiscard]] bool start(const AudioDeviceConfig& config);
    void stop() noexcept;

    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] AudioFormat activeFormat() const noexcept;

private:
    static void audioCallback(void* userData, StereoBlock block) noexcept;
    void process(StereoBlock block) noexcept;

    AudioDevice& device_;
    AudioProcessor& processor_;
    AudioFormat activeFormat_{};
    std::atomic<bool> running_{false};
    bool deviceOpen_ = false;
};

} // namespace openstereo::core
