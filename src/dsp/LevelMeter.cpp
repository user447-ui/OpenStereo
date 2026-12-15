#include "dsp/LevelMeter.hpp"

#include <algorithm>
#include <cmath>

namespace openstereo::dsp {

LevelReading LevelMeter::measure(core::StereoBlock block) const noexcept {
    LevelReading result{};

    if (!block.valid() || block.frames() == 0) {
        return result;
    }

    double sumLeft = 0.0;
    double sumRight = 0.0;

    for (std::size_t i = 0; i < block.frames(); ++i) {
        const float left = block.left[i];
        const float right = block.right[i];

        result.peakLeft = std::max(result.peakLeft, std::abs(left));
        result.peakRight = std::max(result.peakRight, std::abs(right));

        sumLeft += static_cast<double>(left) * left;
        sumRight += static_cast<double>(right) * right;
    }

    const double count = static_cast<double>(block.frames());
    result.rmsLeft = static_cast<float>(std::sqrt(sumLeft / count));
    result.rmsRight = static_cast<float>(std::sqrt(sumRight / count));
    return result;
}

} // namespace openstereo::dsp
