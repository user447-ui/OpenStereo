#include "core/AudioEngine.hpp"

namespace openstereo::core {

AudioEngine::AudioEngine(AudioDevice& device, AudioProcessor& processor) noexcept
    : device_(device), processor_(processor) {}

AudioEngine::~AudioEngine() {
    stop();
}

bool AudioEngine::start(const AudioDeviceConfig& config) {
    if (running_.load(std::memory_order_acquire) || deviceOpen_ || !config.format.isValid()) {
        return false;
    }

    if (!device_.open(config, &AudioEngine::audioCallback, this)) {
        return false;
    }

    deviceOpen_ = true;
    activeFormat_ = device_.actualFormat();

    if (!activeFormat_.isValid()) {
        stop();
        return false;
    }

    try {
        processor_.prepare(
            static_cast<double>(activeFormat_.sampleRate),
            activeFormat_.maximumBlockSize);
    } catch (...) {
        stop();
        return false;
    }

    if (!device_.start()) {
        stop();
        return false;
    }

    running_.store(true, std::memory_order_release);
    return true;
}

void AudioEngine::stop() noexcept {
    if (deviceOpen_) {
        // The backend guarantees that stop() joins any in-flight callback.
        device_.stop();
        running_.store(false, std::memory_order_release);
        device_.close();
        deviceOpen_ = false;
    } else {
        running_.store(false, std::memory_order_release);
    }

    activeFormat_ = {};
}

bool AudioEngine::isRunning() const noexcept {
    return running_.load(std::memory_order_acquire);
}

AudioFormat AudioEngine::activeFormat() const noexcept {
    return activeFormat_;
}

void AudioEngine::audioCallback(void* userData, StereoBlock block) noexcept {
    if (userData != nullptr) {
        static_cast<AudioEngine*>(userData)->process(block);
    }
}

void AudioEngine::process(StereoBlock block) noexcept {
    if (!block.valid() || block.frames() == 0
        || block.frames() > activeFormat_.maximumBlockSize) {
        return;
    }

    processor_.process(block);
}

} // namespace openstereo::core
