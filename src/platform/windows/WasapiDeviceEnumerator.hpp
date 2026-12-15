#pragma once

#ifdef _WIN32

#include <cstdint>
#include <string>
#include <vector>

namespace openstereo::platform::windows {

enum class AudioEndpointFlow {
    Capture,
    Render
};

struct AudioEndpointInfo {
    std::wstring id;
    std::wstring name;
    bool isDefault = false;
};

// Enumerates active Windows audio endpoints. COM is initialized and released
// inside the call, so callers do not need to manage COM for this utility.
class WasapiDeviceEnumerator final {
public:
    [[nodiscard]] static bool enumerate(
        AudioEndpointFlow flow,
        std::vector<AudioEndpointInfo>& endpoints,
        std::int32_t& error);
};

} // namespace openstereo::platform::windows

#endif // _WIN32
