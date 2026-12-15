#include "dsp/GainProcessor.hpp"

#include <algorithm>

namespace openstereo::dsp {

GainProcessor::GainProcessor(float gain) noexcept
    : gain_(std::max(0.0F, gain)) {}

void GainProcessor::setGain(float gain) noexcept {
    gain_ = std::max(0.0F, gain);
}

float GainProcessor::gain() const noexcept {
    return gain_;
}

void GainProcessor::prepare(double, std::size_t) {}

void GainProcessor::process(core::StereoBlock block) noexcept {
    if (!block.valid()) {
        return;
    }

    for (std::size_t i = 0; i < block.frames(); ++i) {
        block.left[i] *= gain_;
        block.right[i] *= gain_;
    }
}

void GainProcessor::reset() noexcept {}

} // namespace openstereo::dsp
