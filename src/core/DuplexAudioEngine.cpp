#include "core/DuplexAudioEngine.hpp"

namespace openstereo::core {

DuplexAudioEngine::DuplexAudioEngine(
    AudioDevice& capture,
    AudioDevice& render,
    AudioProcessor& processor) noexcept
    : capture_(capture), render_(render), processor_(processor) {}

DuplexAudioEngine::~DuplexAudioEngine() {
    stop();
}

bool DuplexAudioEngine::start(const AudioDeviceConfig& config, std::size_t ringCapacityFrames) {
    if (running_.load(std::memory_order_acquire) || captureOpen_ || renderOpen_
        || !config.format.isValid() || ringCapacityFrames == 0) {
        return false;
    }

    droppedFrames_.store(0, std::memory_order_relaxed);
    underrunFrames_.store(0, std::memory_order_relaxed);

    if (!capture_.open(config, &DuplexAudioEngine::captureCallback, this)) {
        return false;
    }
    captureOpen_ = true;
    captureFormat_ = capture_.actualFormat();

    if (!captureFormat_.isValid()) {
        stop();
        return false;
    }

    if (!render_.open(config, &DuplexAudioEngine::renderCallback, this)) {
        stop();
        return false;
    }
    renderOpen_ = true;
    renderFormat_ = render_.actualFormat();

    // This first duplex milestone deliberately requires matching sample rates.
    // Asynchronous clock drift correction/resampling will be added separately.
    if (!renderFormat_.isValid() || renderFormat_.sampleRate != captureFormat_.sampleRate) {
        stop();
        return false;
    }

    if (!fifo_.configure(ringCapacityFrames)) {
        stop();
        return false;
    }

    try {
        processor_.prepare(
            static_cast<double>(captureFormat_.sampleRate),
            captureFormat_.maximumBlockSize);
    } catch (...) {
        stop();
        return false;
    }

    // Publish the prepared queue before either backend can invoke a callback.
    // Render starts first and emits silence until capture begins filling the FIFO.
    running_.store(true, std::memory_order_release);
    if (!render_.start()) {
        stop();
        return false;
    }
    if (!capture_.start()) {
        stop();
        return false;
    }
    return true;
}

void DuplexAudioEngine::stop() noexcept {
    // Stop the producer before the consumer, then close both endpoints.
    if (captureOpen_) {
        capture_.stop();
    }
    if (renderOpen_) {
        render_.stop();
    }
    running_.store(false, std::memory_order_release);

    if (captureOpen_) {
        capture_.close();
        captureOpen_ = false;
    }
    if (renderOpen_) {
        render_.close();
        renderOpen_ = false;
    }

    fifo_.reset();
    captureFormat_ = {};
    renderFormat_ = {};
}

bool DuplexAudioEngine::isRunning() const noexcept {
    return running_.load(std::memory_order_acquire);
}

AudioFormat DuplexAudioEngine::captureFormat() const noexcept {
    return captureFormat_;
}

AudioFormat DuplexAudioEngine::renderFormat() const noexcept {
    return renderFormat_;
}

std::uint64_t DuplexAudioEngine::droppedFrames() const noexcept {
    return droppedFrames_.load(std::memory_order_relaxed);
}

std::uint64_t DuplexAudioEngine::underrunFrames() const noexcept {
    return underrunFrames_.load(std::memory_order_relaxed);
}

void DuplexAudioEngine::captureCallback(void* userData, StereoBlock block) noexcept {
    if (userData != nullptr) {
        static_cast<DuplexAudioEngine*>(userData)->processCapture(block);
    }
}

void DuplexAudioEngine::renderCallback(void* userData, StereoBlock block) noexcept {
    if (userData != nullptr) {
        static_cast<DuplexAudioEngine*>(userData)->processRender(block);
    }
}

void DuplexAudioEngine::processCapture(StereoBlock block) noexcept {
    if (!block.valid() || block.frames() == 0
        || block.frames() > captureFormat_.maximumBlockSize) {
        return;
    }

    processor_.process(block);
    const auto written = fifo_.write(block);
    if (written < block.frames()) {
        droppedFrames_.fetch_add(block.frames() - written, std::memory_order_relaxed);
    }
}

void DuplexAudioEngine::processRender(StereoBlock block) noexcept {
    if (!block.valid() || block.frames() == 0) {
        return;
    }

    const auto read = fifo_.read(block);
    if (read < block.frames()) {
        underrunFrames_.fetch_add(block.frames() - read, std::memory_order_relaxed);
    }
}

} // namespace openstereo::core
