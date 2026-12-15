#include "core/AudioBuffer.hpp"
#include "core/AudioDevice.hpp"
#include "core/AudioEngine.hpp"
#include "core/DuplexAudioEngine.hpp"
#include "core/AudioFormat.hpp"
#include "core/DuplexAudioEngine.hpp"
#include "core/StereoRingBuffer.hpp"
#include "core/AudioProcessor.hpp"
#include "dsp/GainProcessor.hpp"
#include "dsp/LevelMeter.hpp"

#include <array>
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

class ManualAudioDevice final : public openstereo::core::AudioDevice {
public:
    bool open(const openstereo::core::AudioDeviceConfig& config,
              openstereo::core::AudioDeviceCallback callback, void* userData) override {
        if (opened_ || callback == nullptr) return false;
        format_ = config.format; callback_ = callback; userData_ = userData; opened_ = true;
        return true;
    }
    bool start() override { if (!opened_ || running_) return false; running_ = true; return true; }
    void stop() noexcept override { running_ = false; }
    void close() noexcept override { running_ = false; opened_ = false; callback_ = nullptr; userData_ = nullptr; }
    [[nodiscard]] bool isOpen() const noexcept override { return opened_; }
    [[nodiscard]] openstereo::core::AudioFormat actualFormat() const noexcept override { return format_; }
    void emit(const std::array<float, 4>& left, const std::array<float, 4>& right,
              std::size_t frames = 4) {
        if (!running_ || callback_ == nullptr) return;
        std::array<float, 4> l = left, r = right;
        callback_(userData_, {std::span<float>(l.data(), frames), std::span<float>(r.data(), frames)});
        lastLeft_ = l; lastRight_ = r;
    }
    [[nodiscard]] float lastLeft(std::size_t i) const { return lastLeft_[i]; }
    [[nodiscard]] float lastRight(std::size_t i) const { return lastRight_[i]; }
private:
    openstereo::core::AudioFormat format_{};
    openstereo::core::AudioDeviceCallback callback_ = nullptr;
    void* userData_ = nullptr;
    bool opened_ = false, running_ = false;
    std::array<float,4> lastLeft_{}, lastRight_{};
};

class FakeAudioDevice final : public openstereo::core::AudioDevice {
public:
    bool open(
        const openstereo::core::AudioDeviceConfig& config,
        openstereo::core::AudioDeviceCallback callback,
        void* userData) override {
        if (opened_ || callback == nullptr) {
            return false;
        }
        format_ = config.format;
        buffer_ = openstereo::core::AudioBuffer(format_.maximumBlockSize);
        callback_ = callback;
        userData_ = userData;
        opened_ = true;
        return true;
    }

    bool start() override {
        if (!opened_ || running_) {
            return false;
        }
        buffer_.left()[0] = 0.25F;
        buffer_.right()[0] = 0.5F;
        running_ = true;
        callback_(userData_, {
            std::span<float>(buffer_.left(), buffer_.frames()),
            std::span<float>(buffer_.right(), buffer_.frames())
        });
        return true;
    }

    void stop() noexcept override {
        running_ = false;
    }

    void close() noexcept override {
        running_ = false;
        opened_ = false;
        callback_ = nullptr;
        userData_ = nullptr;
    }

    [[nodiscard]] bool isOpen() const noexcept override { return opened_; }
    [[nodiscard]] openstereo::core::AudioFormat actualFormat() const noexcept override {
        return format_;
    }
    [[nodiscard]] float leftSample() const noexcept { return buffer_.left()[0]; }
    [[nodiscard]] float rightSample() const noexcept { return buffer_.right()[0]; }

private:
    openstereo::core::AudioFormat format_{};
    openstereo::core::AudioBuffer buffer_{};
    openstereo::core::AudioDeviceCallback callback_ = nullptr;
    void* userData_ = nullptr;
    bool opened_ = false;
    bool running_ = false;
};

} // namespace

int main() {
    using openstereo::core::AudioBuffer;
    using openstereo::core::AudioDeviceConfig;
    using openstereo::core::AudioEngine;
    using openstereo::core::AudioFormat;
    using openstereo::core::SampleFormat;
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

    FakeAudioDevice device;
    GainProcessor engineGain(2.0F);
    AudioEngine engine(device, engineGain);
    AudioDeviceConfig config{AudioFormat{48000, 2, SampleFormat::Float32, 128}};

    require(engine.start(config), "audio engine starts");
    require(engine.isRunning(), "audio engine running state");
    require(device.isOpen(), "audio device opened");
    require(near(device.leftSample(), 0.5F), "engine processes left channel");
    require(near(device.rightSample(), 1.0F), "engine processes right channel");
    require(engine.activeFormat().sampleRate == 48000, "engine reports active format");

    engine.stop();
    require(!engine.isRunning(), "audio engine stopped state");
    require(!device.isOpen(), "audio device closed");

    AudioDeviceConfig invalidConfig{AudioFormat{0, 2, SampleFormat::Float32, 128}};
    require(!engine.start(invalidConfig), "invalid audio format rejected");

    std::cout << "All OpenStereo tests passed.\n";
    return EXIT_SUCCESS;
}
