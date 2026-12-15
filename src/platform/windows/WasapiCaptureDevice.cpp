#ifdef _WIN32

#include "platform/windows/WasapiCaptureDevice.hpp"

#include <Windows.h>
#include <Audioclient.h>
#include <Mmdeviceapi.h>
#include <Functiondiscoverykeys_devpkey.h>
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

    GUID subFormat{};
    bool extensible = wave->wFormatTag == WAVE_FORMAT_EXTENSIBLE
        && wave->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);

    if (extensible) {
        const auto* extended = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(wave);
        subFormat = extended->SubFormat;
        bitsPerSample = wave->wBitsPerSample;
        floatingPoint = subFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
        if (!floatingPoint && subFormat != KSDATAFORMAT_SUBTYPE_PCM) {
            return false;
        }
    } else {
        bitsPerSample = wave->wBitsPerSample;
        floatingPoint = wave->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
        if (!floatingPoint && wave->wFormatTag != WAVE_FORMAT_PCM) {
            return false;
        }
    }

    if (floatingPoint) {
        return wave->wBitsPerSample == 32 && bitsPerSample == 32;
    }
    return bitsPerSample == 16 || bitsPerSample == 24 || bitsPerSample == 32;
}

float readSample(const BYTE* source, std::uint16_t bits, bool floatingPoint) noexcept {
    if (floatingPoint) {
        float value = 0.0F;
        std::memcpy(&value, source, sizeof(value));
        return std::isfinite(value) ? value : 0.0F;
    }

    if (bits == 16) {
        std::int16_t value = 0;
        std::memcpy(&value, source, sizeof(value));
        return static_cast<float>(value) / 32768.0F;
    }

    if (bits == 24) {
        std::int32_t value = static_cast<std::int32_t>(source[0])
            | (static_cast<std::int32_t>(source[1]) << 8)
            | (static_cast<std::int32_t>(source[2]) << 16);
        if ((value & 0x00800000) != 0) {
            value |= static_cast<std::int32_t>(0xFF000000);
        }
        return static_cast<float>(value) / 8388608.0F;
    }

    std::int32_t value = 0;
    std::memcpy(&value, source, sizeof(value));
    return static_cast<float>(static_cast<double>(value) / 2147483648.0);
}

} // namespace

WasapiCaptureDevice::WasapiCaptureDevice(std::wstring endpointId)
    : endpointId_(std::move(endpointId)) {}

WasapiCaptureDevice::~WasapiCaptureDevice() {
    close();
}

bool WasapiCaptureDevice::open(
    const core::AudioDeviceConfig& config,
    core::AudioDeviceCallback callback,
    void* userData) {
    if (isOpen() || callback == nullptr || !config.format.isValid()) {
        return false;
    }

    lastError_ = static_cast<std::int32_t>(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    if (FAILED(static_cast<HRESULT>(lastError_))) {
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
            ? enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &endpoint)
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
    IAudioCaptureClient* captureClient = nullptr;
    if (SUCCEEDED(result)) {
        result = audioClient_->GetService(
            __uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&captureClient));
    }
    if (SUCCEEDED(result)) {
        result = CoMarshalInterThreadInterfaceInStream(
            __uuidof(IAudioCaptureClient), captureClient, &captureStream_);
    }
    release(captureClient);

    if (mixFormat != nullptr) {
        CoTaskMemFree(mixFormat);
    }
    release(endpoint);
    release(enumerator);

    if (FAILED(result) || !format_.isValid() || bufferFrames_ == 0 || captureStream_ == nullptr) {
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

bool WasapiCaptureDevice::start() {
    if (!isOpen() || running_.load(std::memory_order_acquire)) {
        return false;
    }

    if (captureThread_.joinable()) {
        captureThread_.join();
    }
    stopRequested_.store(false, std::memory_order_release);
    const HRESULT result = audioClient_->Start();
    if (FAILED(result)) {
        lastError_ = static_cast<std::int32_t>(result);
        return false;
    }

    running_.store(true, std::memory_order_release);
    try {
        captureThread_ = std::thread(&WasapiCaptureDevice::captureLoop, this);
    } catch (...) {
        audioClient_->Stop();
        running_.store(false, std::memory_order_release);
        lastError_ = static_cast<std::int32_t>(E_OUTOFMEMORY);
        return false;
    }

    return true;
}

void WasapiCaptureDevice::stop() noexcept {
    if (audioClient_ == nullptr) {
        return;
    }

    stopRequested_.store(true, std::memory_order_release);
    audioClient_->Stop();
    if (audioEvent_ != nullptr) {
        SetEvent(static_cast<HANDLE>(audioEvent_));
    }
    if (captureThread_.joinable()) {
        captureThread_.join();
    }
    running_.store(false, std::memory_order_release);
}

void WasapiCaptureDevice::close() noexcept {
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

void WasapiCaptureDevice::releaseInterfaces() noexcept {
    release(captureStream_);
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

bool WasapiCaptureDevice::isOpen() const noexcept {
    return opened_ && audioClient_ != nullptr && audioEvent_ != nullptr;
}

core::AudioFormat WasapiCaptureDevice::actualFormat() const noexcept {
    return format_;
}

std::int32_t WasapiCaptureDevice::lastError() const noexcept {
    return lastError_.load(std::memory_order_acquire);
}

void WasapiCaptureDevice::captureLoop() noexcept {
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool uninitializeCom = SUCCEEDED(comResult);
    IAudioCaptureClient* captureClient = nullptr;
    IStream* marshaledStream = captureStream_;
    captureStream_ = nullptr;
    HRESULT marshalResult = CoGetInterfaceAndReleaseStream(
        marshaledStream, __uuidof(IAudioCaptureClient),
        reinterpret_cast<void**>(&captureClient));
    if (FAILED(comResult) || FAILED(marshalResult) || captureClient == nullptr) {
        lastError_ = static_cast<std::int32_t>(FAILED(comResult) ? comResult : marshalResult);
        if (captureClient != nullptr) {
            captureClient->Release();
        }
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

        UINT32 packetFrames = 0;
        HRESULT result = captureClient->GetNextPacketSize(&packetFrames);
        while (SUCCEEDED(result) && packetFrames > 0
            && !stopRequested_.load(std::memory_order_acquire)) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            result = captureClient->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
            if (FAILED(result)) {
                break;
            }

            if (frames <= bufferFrames_) {
                convertPacket(data, frames, flags);
            }
            const HRESULT releaseResult = captureClient->ReleaseBuffer(frames);
            if (FAILED(releaseResult)) {
                result = releaseResult;
                break;
            }
            result = captureClient->GetNextPacketSize(&packetFrames);
        }

        if (FAILED(result)) {
            lastError_ = static_cast<std::int32_t>(result);
            break;
        }
    }

    captureClient->Release();
    if (uninitializeCom) {
        CoUninitialize();
    }
    running_.store(false, std::memory_order_release);
}

bool WasapiCaptureDevice::convertPacket(const std::uint8_t* data, std::uint32_t frames, std::uint32_t flags) noexcept {
    if (frames == 0 || frames > bufferFrames_) {
        return false;
    }

    if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || data == nullptr) {
        std::fill_n(left_.data(), frames, 0.0F);
        std::fill_n(right_.data(), frames, 0.0F);
    } else {
        const std::size_t bytesPerSample = bitsPerSample_ / 8;
        for (UINT32 frame = 0; frame < frames; ++frame) {
            const BYTE* sample = data + static_cast<std::size_t>(frame) * blockAlign_;
            left_[frame] = readSample(sample, bitsPerSample_, floatingPoint_);
            right_[frame] = readSample(sample + bytesPerSample, bitsPerSample_, floatingPoint_);
        }
    }

    if (callback_ != nullptr) {
        callback_(userData_, {
            std::span<float>(left_.data(), frames),
            std::span<float>(right_.data(), frames)
        });
    }
    return true;
}

} // namespace openstereo::platform::windows

#endif // _WIN32
