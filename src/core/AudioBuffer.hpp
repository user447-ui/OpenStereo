#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace openstereo::core {

class AudioBuffer {
public:
    explicit AudioBuffer(std::size_t frames = 0)
        : left_(frames, 0.0F), right_(frames, 0.0F) {}

    [[nodiscard]] std::size_t frames() const noexcept {
        return left_.size();
    }

    void resize(std::size_t frames) {
        left_.resize(frames, 0.0F);
        right_.resize(frames, 0.0F);
    }

    void clear() noexcept {
        std::fill(left_.begin(), left_.end(), 0.0F);
        std::fill(right_.begin(), right_.end(), 0.0F);
    }

    [[nodiscard]] float* left() noexcept { return left_.data(); }
    [[nodiscard]] float* right() noexcept { return right_.data(); }
    [[nodiscard]] const float* left() const noexcept { return left_.data(); }
    [[nodiscard]] const float* right() const noexcept { return right_.data(); }

private:
    std::vector<float> left_;
    std::vector<float> right_;
};

} // namespace openstereo::core
