#pragma once

#include "core/AudioFormat.hpp"
#include "core/AudioProcessor.hpp"

namespace openstereo::core {

using AudioDeviceCallback = void (*)(void* userData, StereoBlock block) noexcept;

struct AudioDeviceConfig {
    AudioFormat format{};
};

// Backend contract:
// - open() allocates/prepares all buffers before audio starts.
// - The callback receives planar stereo Float32 blocks.
// - No allocation or blocking lock is permitted in the callback.
// - stop() must prevent new callbacks and wait for an active callback to finish.
class AudioDevice {
public:
    virtual ~AudioDevice() = default;

    virtual bool open(
        const AudioDeviceConfig& config,
        AudioDeviceCallback callback,
        void* userData) = 0;

    virtual bool start() = 0;
    virtual void stop() noexcept = 0;
    virtual void close() noexcept = 0;

    [[nodiscard]] virtual bool isOpen() const noexcept = 0;
    [[nodiscard]] virtual AudioFormat actualFormat() const noexcept = 0;
};

} // namespace openstereo::core
