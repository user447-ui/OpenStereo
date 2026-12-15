#pragma once

#include "core/AudioProcessor.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace openstereo::core {

// Single-producer/single-consumer planar stereo FIFO.
// Configure/reset only while both audio devices are stopped.
class StereoRingBuffer final {
public:
    StereoRingBuffer() = default;

    StereoRingBuffer(const StereoRingBuffer&) = delete;
    StereoRingBuffer& operator=(const StereoRingBuffer&) = delete;

    bool configure(std::size_t capacityFrames) {
        if (capacityFrames == 0) {
            return false;
        }
        try {
            left_.assign(capacityFrames, 0.0F);
            right_.assign(capacityFrames, 0.0F);
        } catch (...) {
            left_.clear();
            right_.clear();
            return false;
        }
        capacity_ = capacityFrames;
        readPosition_.store(0, std::memory_order_relaxed);
        writePosition_.store(0, std::memory_order_relaxed);
        return true;
    }

    void reset() noexcept {
        readPosition_.store(0, std::memory_order_relaxed);
        writePosition_.store(0, std::memory_order_relaxed);
        std::fill(left_.begin(), left_.end(), 0.0F);
        std::fill(right_.begin(), right_.end(), 0.0F);
    }

    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

    [[nodiscard]] std::size_t available() const noexcept {
        const auto write = writePosition_.load(std::memory_order_acquire);
        const auto read = readPosition_.load(std::memory_order_acquire);
        return static_cast<std::size_t>(write - read);
    }

    std::size_t write(StereoBlock block) noexcept {
        if (!block.valid() || capacity_ == 0 || block.frames() == 0) {
            return 0;
        }

        const std::uint64_t write = writePosition_.load(std::memory_order_relaxed);
        const std::uint64_t read = readPosition_.load(std::memory_order_acquire);
        const auto used = static_cast<std::size_t>(write - read);
        const auto count = std::min(block.frames(), capacity_ - std::min(used, capacity_));

        for (std::size_t i = 0; i < count; ++i) {
            const auto index = static_cast<std::size_t>((write + i) % capacity_);
            left_[index] = block.left[i];
            right_[index] = block.right[i];
        }
        writePosition_.store(write + count, std::memory_order_release);
        return count;
    }

    // Copies available frames and zero-fills any underflow at the end.
    std::size_t read(StereoBlock block) noexcept {
        if (!block.valid() || capacity_ == 0 || block.frames() == 0) {
            return 0;
        }

        const std::uint64_t read = readPosition_.load(std::memory_order_relaxed);
        const std::uint64_t write = writePosition_.load(std::memory_order_acquire);
        const auto count = std::min(block.frames(), static_cast<std::size_t>(write - read));

        for (std::size_t i = 0; i < count; ++i) {
            const auto index = static_cast<std::size_t>((read + i) % capacity_);
            block.left[i] = left_[index];
            block.right[i] = right_[index];
        }
        std::fill(block.left.begin() + static_cast<std::ptrdiff_t>(count), block.left.end(), 0.0F);
        std::fill(block.right.begin() + static_cast<std::ptrdiff_t>(count), block.right.end(), 0.0F);
        readPosition_.store(read + count, std::memory_order_release);
        return count;
    }

private:
    std::vector<float> left_;
    std::vector<float> right_;
    std::size_t capacity_ = 0;
    alignas(64) std::atomic<std::uint64_t> readPosition_{0};
    alignas(64) std::atomic<std::uint64_t> writePosition_{0};
};

} // namespace openstereo::core
