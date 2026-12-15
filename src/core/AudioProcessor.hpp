#pragma once

#include <cstddef>
#include <span>

namespace openstereo::core {

struct StereoBlock {
    std::span<float> left;
    std::span<float> right;

    [[nodiscard]] std::size_t frames() const noexcept {
        return left.size();
    }

    [[nodiscard]] bool valid() const noexcept {
        return left.size() == right.size();
    }
};

class AudioProcessor {
public:
    virtual ~AudioProcessor() = default;

    virtual void prepare(double sampleRate, std::size_t maximumBlockSize) = 0;
    virtual void process(StereoBlock block) noexcept = 0;
    virtual void reset() noexcept = 0;
};

} // namespace openstereo::core
