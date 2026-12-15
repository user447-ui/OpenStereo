#include "core/AudioBuffer.hpp"
#include "core/AudioProcessor.hpp"
#include "dsp/GainProcessor.hpp"
#include "dsp/LevelMeter.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <span>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float actual, float expected, float tolerance = 0.0001F) {
    return std::abs(actual - expected) <= tolerance;
}

} // namespace

int main() {
    using openstereo::core::AudioBuffer;
    using openstereo::core::StereoBlock;
    using openstereo::dsp::GainProcessor;
    using openstereo::dsp::LevelMeter;

    AudioBuffer buffer(4);
    buffer.left()[0] = 0.5F;
    buffer.left()[1] = -0.5F;
    buffer.right()[0] = 1.0F;
    buffer.right()[1] = -1.0F;

    StereoBlock block{
        std::span<float>(buffer.left(), buffer.frames()),
        std::span<float>(buffer.right(), buffer.frames())
    };

    GainProcessor gain(0.5F);
    gain.prepare(48000.0, buffer.frames());
    gain.process(block);

    require(near(buffer.left()[0], 0.25F), "left gain");
    require(near(buffer.right()[0], 0.5F), "right gain");

    const LevelMeter meter;
    const auto levels = meter.measure(block);

    require(near(levels.peakLeft, 0.25F), "left peak");
    require(near(levels.peakRight, 0.5F), "right peak");
    require(near(levels.rmsLeft, std::sqrt((0.25F * 0.25F + 0.25F * 0.25F) / 4.0F)),
            "left RMS");

    std::cout << "All OpenStereo tests passed.\n";
    return EXIT_SUCCESS;
}
