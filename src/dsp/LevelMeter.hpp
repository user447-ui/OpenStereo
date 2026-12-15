#pragma once

#include "core/AudioProcessor.hpp"

namespace openstereo::dsp {

struct LevelReading {
    float peakLeft = 0.0F;
    float peakRight = 0.0F;
    float rmsLeft = 0.0F;
    float rmsRight = 0.0F;
};

class LevelMeter {
public:
    [[nodiscard]] LevelReading measure(core::StereoBlock block) const noexcept;
};

} // namespace openstereo::dsp
