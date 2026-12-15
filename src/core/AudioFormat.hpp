#pragma once

#include <cstdint>

namespace openstereo::core {

enum class SampleFormat {
    Float32
};

struct AudioFormat {
    std::uint32_t sampleRate = 48000;
    std::uint16_t channels = 2;
    SampleFormat sampleFormat = SampleFormat::Float32;
    std::uint32_t maximumBlockSize = 512;

    [[nodiscard]] bool isValid() const noexcept {
        return sampleRate >= 8000 && sampleRate <= 384000
            && channels == 2
            && sampleFormat == SampleFormat::Float32
            && maximumBlockSize > 0;
    }
};

} // namespace openstereo::core
