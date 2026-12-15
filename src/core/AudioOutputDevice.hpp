#pragma once

#include "core/AudioDevice.hpp"

namespace openstereo::core {

// Output-side counterpart to AudioDevice. The callback supplies planar
// Float32 blocks which the backend renders to its physical endpoint.
class AudioOutputDevice {
public:
    virtual ~AudioOutputDevice() = default;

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
