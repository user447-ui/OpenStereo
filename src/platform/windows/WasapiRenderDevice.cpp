#ifdef _WIN32

#include "platform/windows/WasapiRenderDevice.hpp"

#include <Windows.h>
#include <Audioclient.h>
#include <Mmdeviceapi.h>
#include <ksmedia.h>
#include <objbase.h>
#include <objidl.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace openstereo::platform::windows {
namespace {

template <typename T>
void release(T*& value) noexcept {
    if (value != nullptr) {
        value->Release();
        value = nullptr;
    }
}

bool describeFormat(
    const WAVEFORMATEX* wave,
    bool& floatingPoint,
    std::uint16_t& bitsPerSample) noexcept {
    if (wave == nullptr || wave->nChannels != 2 || wave->nBlockAlign == 0) {
        return false;
    }

    if (wave->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        if (wave->cbSize < sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
            return false;
        }
        const auto* extended = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(wave);
        floatingPoint = extended->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
        if (!floatingPoint && extended->SubFormat != KSDATAFORMAT_SUBTYPE_PCM) {
            return false;
        }
    } else {
        floatingPoint = wave->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
        if (!floatingPoint && wave->wFormatTag != WAVE_FORMAT_PCM) {
            return false;
        }
    }

    bitsPerSample = wave->wBitsPerSample;
    if (floatingPoint) {
        return bitsPerSample == 32;
    }
    return bitsPerSample == 16 || bitsPerSample == 24 || bitsPerSample == 32;
}

float sanitize(float value) noexcept {
    return std::isfinite(value) ? std::clamp(value, -1.0F, 1.0F) : 0.0F;
}

void writeSample(BYTE* destination, float input, std::uint16_t bits, bool floatingPoint) noexcept {
    if (floatingPoint) {
        const float value = std::isfinite(input) ? input : 0.0F;
        std::memcpy(destination, &value, sizeof(value));
        return;
    }

    const float value = sanitize(input);
    if (bits == 16) {
        const auto sample = static_cast<std::int16_t>(std::lrint(value * (value < 0.0F ? 32768.0F : 32767.0F)));
        std::memcpy(destination, &sample, sizeof(sample));
    } else if (bits == 24) {
        const auto sample = static_cast<std::int32_t>(std::lrint(value * (value < 0.0F ? 8388608.0F : 8388607.0F)));
        destination[0] = static_cast<BYTE>(sample & 0xFF);
        destination[1] = static_cast<BYTE>((sample >> 8) & 0xFF);
        destination[2] = static_cast<BYTE>((sample >> 16) & 0xFF);
    } else {
        const auto sample = static_cast<std::int32_t>(std::llround(
            static_cast<double>(value) * (value < 0.0F ? 2147483648.0 : 2147483647.0)));
        std::memcpy(destination, &sample, sizeof(sample));
    }
}

} // namespace

WasapiRenderDevice::WasapiRenderDevice(std::wstring endpointId)
    : endpointId_(std::move(endpointId)) {}

WasapiRenderDevice::~WasapiRenderDevice() {
    close();
}

bool WasapiRenderDevice::open(
    const core::AudioDeviceConfig& config,
    core::AudioDeviceCallback callback,
    void* userData) {
    if (isOpen() || callback == nullptr || !config.format.isValid()) {
        return false;
    }

    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    lastError_ = static_cast<std::int32_t>(comResult);
    if (FAILED(comResult)) {
        return false;
    }
    comInitialized_ = true;

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* endpoint = nullptr;
    WAVEFORMATEX* mixFormat = nullptr;

    HRESULT result = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));
    if (SUCCEEDED(result)) {
        result = endpointId_.empty()
            ? enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &endpoint)
            : enumerator->GetDevice(endpointId_.c_str(), &endpoint);
    }
    if (SUCCEEDED(result)) {
        result = endpoint->Activate(
            __uuidof(IAudioClient), CLSCTX_ALL, nullptr,
            reinterpret_cast<void**>(&audioClient_));
    }
    if (SUCCEEDED(result)) {
        result = audioClient_->GetMixFormat(&mixFormat);
    }

    if (SUCCEEDED(result)
        && (!describeFormat(mixFormat, floatingPoint_, bitsPerSample_)
            || mixFormat->nSamplesPerSec < 8000
            || mixFormat->nSamplesPerSec > 384000
            || mixFormat->nBlockAlign < (mixFormat->wBitsPerSample / 8) * 2)) {
        result = AUDCLNT_E_UNSUPPORTED_FORMAT;
    }

    if (SUCCEEDED(result)) {
        blockAlign_ = mixFormat->nBlockAlign;
        format_ = core::AudioFormat{
            mixFormat->nSamplesPerSec, 2, core::SampleFormat::Float32, config.format.maximumBlockSize
        };
        result = audioClient_->Initialize(
            AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
            0, 0, mixFormat, nullptr);
    }
    if (SUCCEEDED(result)) {
        audioEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (audioEvent_ == nullptr) {
            result = HRESULT_FROM_WIN32(GetLastError());
        }
    }
    if (SUCCEEDED(result)) {
        result = audioClient_->SetEventHandle(static_cast<HANDLE>(audioEvent_));
    }
    if (SUCCEEDED(result)) {
        UINT32 frames = 0;
        result = audioClient_->GetBufferSize(&frames);
        bufferFrames_ = frames;
        format_.maximumBlockSize = frames;
    }

    if (mixFormat != nullptr) {
        CoTaskMemFree(mixFormat);
    }
    release(endpoint);
    release(enumerator);

    if (FAILED(result) || !format_.isValid() || bufferFrames_ == 0) {
        lastError_ = static_cast<std::int32_t>(FAILED(result) ? result : E_INVALIDARG);
        close();
        return false;
    }

    try {
        left_.assign(bufferFrames_, 0.0F);
        right_.assign(bufferFrames_, 0.0F);
    } catch (...) {
        lastError_ = static_cast<std::int32_t>(E_OUTOFMEMORY);
        close();
        return false;
    }

    callback_ = callback;
    userData_ = userData;
    opened_ = true;
    lastError_ = 0;
    return true;
}

bool WasapiRenderDevice::start() {
    if (!isOpen() || running_.load(std::memory_order_acquire)) {
        return false;
    }
    if (renderThread_.joinable()) {
        renderThread_.join();
    }

    // Acquire and marshal a fresh render client for every start so stop/start
    // cycles remain valid after the previous worker consumed its stream.
    IAudioRenderClient* renderClient = nullptr;
    HRESULT result = audioClient_->GetService(
        __uuidof(IAudioRenderClient), reinterpret_cast<void**>(&renderClient));
    if (SUCCEEDED(result)) {
        result = CoMarshalInterThreadInterfaceInStream(
            __uuidof(IAudioRenderClient), renderClient, &renderStream_);
    }
    release(renderClient);
    if (FAILED(result) || renderStream_ == nullptr) {
        lastError_ = static_cast<std::int32_t>(FAILED(result) ? result : E_POINTER);
        return false;
    }

    stopRequested_.store(false, std::memory_order_release);
    result = audioClient_->Start();
    if (FAILED(result)) {
        lastError_ = static_cast<std::int32_t>(result);
        release(renderStream_);
        return false;
    }

    running_.store(true, std::memory_order_release);
    try {
        renderThread_ = std::thread(&WasapiRenderDevice::renderLoop, this);
    } catch (...) {
        audioClient_->Stop();
        running_.store(false, std::memory_order_release);
        release(renderStream_);
        lastError_ = static_cast<std::int32_t>(E_OUTOFMEMORY);
        return false;
    }
    return true;
}

void WasapiRenderDevice::stop() noexcept {
    if (audioClient_ == nullptr) {
        return;
    }

    stopRequested_.store(true, std::memory_order_release);
    audioClient_->Stop();
    if (audioEvent_ != nullptr) {
        SetEvent(static_cast<HANDLE>(audioEvent_));
    }
    if (renderThread_.joinable()) {
        renderThread_.join();
    }
    running_.store(false, std::memory_order_release);
}

void WasapiRenderDevice::close() noexcept {
    stop();
    releaseInterfaces();
    opened_ = false;
    callback_ = nullptr;
    userData_ = nullptr;
    format_ = {};
    left_.clear();
    right_.clear();
    bufferFrames_ = 0;
    bitsPerSample_ = 0;
    blockAlign_ = 0;
    floatingPoint_ = false;
}

void WasapiRenderDevice::releaseInterfaces() noexcept {
    release(renderStream_);
    release(audioClient_);
    if (audioEvent_ != nullptr) {
        CloseHandle(static_cast<HANDLE>(audioEvent_));
        audioEvent_ = nullptr;
    }
    if (comInitialized_) {
        CoUninitialize();
        comInitialized_ = false;
    }
}

bool WasapiRenderDevice::isOpen() const noexcept {
    return opened_ && audioClient_ != nullptr && audioEvent_ != nullptr;
}

core::AudioFormat WasapiRenderDevice::actualFormat() const noexcept {
    return format_;
}

std::int32_t WasapiRenderDevice::lastError() const noexcept {
    return lastError_.load(std::memory_order_acquire);
}

void WasapiRenderDevice::renderLoop() noexcept {
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool uninitializeCom = SUCCEEDED(comResult);
    IAudioRenderClient* renderClient = nullptr;
    IStream* marshaledStream = renderStream_;
    renderStream_ = nullptr;
    const HRESULT marshalResult = marshaledStream != nullptr
        ? CoGetInterfaceAndReleaseStream(
            marshaledStream, __uuidof(IAudioRenderClient),
            reinterpret_cast<void**>(&renderClient))
        : E_POINTER;

    if (FAILED(comResult) || FAILED(marshalResult) || renderClient == nullptr) {
        lastError_ = static_cast<std::int32_t>(FAILED(comResult) ? comResult : marshalResult);
        release(renderClient);
        if (uninitializeCom) {
            CoUninitialize();
        }
        running_.store(false, std::memory_order_release);
        return;
    }

    while (!stopRequested_.load(std::memory_order_acquire)) {
        const DWORD waitResult = WaitForSingleObject(static_cast<HANDLE>(audioEvent_), INFINITE);
        if (waitResult != WAIT_OBJECT_0 || stopRequested_.load(std::memory_order_acquire)) {
            break;
        }

        UINT32 padding = 0;
        HRESULT result = audioClient_->GetCurrentPadding(&padding);
        if (FAILED(result)) {
            lastError_ = static_cast<std::int32_t>(result);
            break;
        }
        const UINT32 framesAvailable = padding < bufferFrames_ ? bufferFrames_ - padding : 0;
        if (framesAvailable == 0) {
            continue;
        }

        BYTE* destination = nullptr;
        result = renderClient->GetBuffer(framesAvailable, &destination);
        if (FAILED(result)) {
            lastError_ = static_cast<std::int32_t>(result);
            break;
        }

        convertAndWrite(destination, framesAvailable);
        result = renderClient->ReleaseBuffer(framesAvailable, 0);
        if (FAILED(result)) {
            lastError_ = static_cast<std::int32_t>(result);
            break;
        }
    }

    renderClient->Release();
    if (uninitializeCom) {
        CoUninitialize();
    }
    running_.store(false, std::memory_order_release);
}

bool WasapiRenderDevice::convertAndWrite(void* destination, std::uint32_t frames) noexcept {
    if (destination == nullptr || frames == 0 || frames > bufferFrames_) {
        return false;
    }

    std::fill_n(left_.data(), frames, 0.0F);
    std::fill_n(right_.data(), frames, 0.0F);
    if (callback_ != nullptr) {
        callback_(userData_, {
            std::span<float>(left_.data(), frames),
            std::span<float>(right_.data(), frames)
        });
    }

    auto* output = static_cast<BYTE*>(destination);
    const std::size_t bytesPerSample = bitsPerSample_ / 8;
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        BYTE* sample = output + static_cast<std::size_t>(frame) * blockAlign_;
        writeSample(sample, left_[frame], bitsPerSample_, floatingPoint_);
        writeSample(sample + bytesPerSample, right_[frame], bitsPerSample_, floatingPoint_);
        const std::size_t usedBytes = bytesPerSample * 2;
        if (blockAlign_ > usedBytes) {
            std::memset(sample + usedBytes, 0, blockAlign_ - usedBytes);
        }
    }
    return true;
}

} // namespace openstereo::platform::windows

#endif // _WIN32
