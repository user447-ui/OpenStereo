#ifdef _WIN32

#include "platform/windows/WasapiDeviceEnumerator.hpp"

#include <Windows.h>
#include <Mmdeviceapi.h>
#include <Functiondiscoverykeys_devpkey.h>
#include <objbase.h>
#include <propidl.h>
#include <propsys.h>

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

std::wstring endpointId(IMMDevice* device) {
    LPWSTR rawId = nullptr;
    if (device == nullptr || FAILED(device->GetId(&rawId)) || rawId == nullptr) {
        return {};
    }
    std::wstring result(rawId);
    CoTaskMemFree(rawId);
    return result;
}

std::wstring endpointName(IMMDevice* device, const std::wstring& fallback) {
    IPropertyStore* properties = nullptr;
    if (device == nullptr || FAILED(device->OpenPropertyStore(STGM_READ, &properties))) {
        return fallback;
    }

    PROPVARIANT value;
    PropVariantInit(&value);
    std::wstring result = fallback;
    if (SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &value))
        && value.vt == VT_LPWSTR && value.pwszVal != nullptr) {
        result = value.pwszVal;
    }
    PropVariantClear(&value);
    release(properties);
    return result;
}

} // namespace

bool WasapiDeviceEnumerator::enumerate(
    AudioEndpointFlow flow,
    std::vector<AudioEndpointInfo>& endpoints,
    std::int32_t& error) {
    endpoints.clear();
    error = 0;

    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(comResult)) {
        error = static_cast<std::int32_t>(comResult);
        return false;
    }

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDeviceCollection* collection = nullptr;
    IMMDevice* defaultDevice = nullptr;
    const EDataFlow dataFlow = flow == AudioEndpointFlow::Capture ? eCapture : eRender;

    HRESULT result = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));

    std::wstring defaultId;
    if (SUCCEEDED(result)
        && SUCCEEDED(enumerator->GetDefaultAudioEndpoint(dataFlow, eConsole, &defaultDevice))) {
        defaultId = endpointId(defaultDevice);
    }
    release(defaultDevice);

    if (SUCCEEDED(result)) {
        result = enumerator->EnumAudioEndpoints(dataFlow, DEVICE_STATE_ACTIVE, &collection);
    }

    UINT count = 0;
    if (SUCCEEDED(result)) {
        result = collection->GetCount(&count);
    }

    if (SUCCEEDED(result)) {
        try {
            endpoints.reserve(count);
            for (UINT index = 0; index < count; ++index) {
                IMMDevice* device = nullptr;
                result = collection->Item(index, &device);
                if (FAILED(result)) {
                    release(device);
                    break;
                }

                AudioEndpointInfo info;
                info.id = endpointId(device);
                if (!info.id.empty()) {
                    info.name = endpointName(device, info.id);
                    info.isDefault = !defaultId.empty() && info.id == defaultId;
                    endpoints.push_back(std::move(info));
                }
                release(device);
            }
        } catch (...) {
            result = E_OUTOFMEMORY;
        }
    }

    release(collection);
    release(enumerator);
    CoUninitialize();

    if (FAILED(result)) {
        endpoints.clear();
        error = static_cast<std::int32_t>(result);
        return false;
    }
    return true;
}

} // namespace openstereo::platform::windows

#endif // _WIN32
