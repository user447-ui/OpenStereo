#pragma once

#include "core/AudioProcessor.hpp"

namespace openstereo::dsp {

class GainProcessor final : public core::AudioProcessor {
public:
    explicit GainProcessor(float gain = 1.0F) noexcept;

    void setGain(float gain) noexcept;
    [[nodiscard]] float gain() const noexcept;

    void prepare(double sampleRate, std::size_t maximumBlockSize) override;
    void process(core::StereoBlock block) noexcept override;
    void reset() noexcept override;

private:
    float gain_;
};

} // namespace openstereo::dsp
