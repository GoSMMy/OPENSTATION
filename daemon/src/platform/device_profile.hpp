#pragma once

#include <algorithm>
#include <cctype>
#include <fstream>
#include <string>

namespace openstation::platform {

enum class DeviceKind {
    Max,   // Yandex Station Max (yandexstation_2, Amlogic S905X2, Android 9 TV)
    Midi,  // Yandex Station Midi (YNDX-00054, codename cucumber, Amlogic A5, Buildroot Linux 5.4)
};

struct DeviceProfile {
    DeviceKind kind = DeviceKind::Max;
    const char* device_id = "yandexstation_2";
    const char* ota_device = "yandexstation_2";
    const char* display_name = "Yandex Station Max (yandexstation_2 / S905X2)";
    const char* spotify_device_name = "yandexstation_2";
    const char* data_dir = "/data/local/openstation";
    const char* config_path = "/data/local/openstation/config.json";
    const char* zigbee_uart_path = "/dev/zigbee_uart";
    const char* led_sysfs_base = "/sys/class/leds";
    bool has_android = true;
    bool has_hdmi = true;
    bool has_led_matrix = true;
    bool prefer_zigbee_zbhci = false;
    bool use_alsa_playback = false;
    int ring_led_count = 24;
    int logo_led_count = 0;
    bool has_clock_segments = false;
};

inline std::string to_lower_ascii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

inline std::string read_dt_string(const char* path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return {};
    std::string data((std::istreambuf_iterator<char>(ifs)),
                      std::istreambuf_iterator<char>());
    // Device-tree string lists are NUL-separated; normalize NUL to space for substring checks.
    for (char& c : data) {
        if (c == '\0') c = ' ';
    }
    return data;
}

inline DeviceKind detect_device_kind_from_strings(const std::string& compatible,
                                                  const std::string& dt_id,
                                                  const std::string& model = {}) {
    const std::string comp_low = to_lower_ascii(compatible);
    const std::string id_low = to_lower_ascii(dt_id);
    const std::string model_low = to_lower_ascii(model);

    // Note: in older Yandex device-trees "yandex,station-midi" was Station 2 (AXG),
    // while retail Yandex Station Midi (YNDX-00054) is strictly "cucumber" on Amlogic A5.
    if (comp_low.find("cucumber") != std::string::npos ||
        id_low.find("cucumber") != std::string::npos ||
        model_low.find("yndx-00054") != std::string::npos ||
        comp_low.find("amlogic,a5") != std::string::npos ||
        id_low.find("a5_") != std::string::npos) {
        return DeviceKind::Midi;
    }
    return DeviceKind::Max;
}

inline DeviceProfile make_profile(DeviceKind kind) {
    DeviceProfile p;
    if (kind == DeviceKind::Midi) {
        p.kind = DeviceKind::Midi;
        p.device_id = "cucumber";
        p.ota_device = "cucumber";
        p.display_name = "Yandex Station Midi (YNDX-00054 / cucumber / Amlogic A5)";
        p.spotify_device_name = "yandex_station_midi";
        p.data_dir = "/data/openstation";
        p.config_path = "/data/openstation/config.json";
        p.zigbee_uart_path = "/dev/zigbee_uart";
        p.led_sysfs_base = "/sys/class/leds";
        p.has_android = false;
        p.has_hdmi = false;
        p.has_led_matrix = false;
        p.prefer_zigbee_zbhci = true;
        p.use_alsa_playback = true;
        p.ring_led_count = 24;
        p.logo_led_count = 6;
        p.has_clock_segments = true;
    }
    return p;
}

inline DeviceKind detect_device_kind() {
#if defined(OPENSTATION_PLATFORM_MIDI)
    return DeviceKind::Midi;
#else
    const std::string comp = read_dt_string("/proc/device-tree/compatible");
    const std::string dt_id = read_dt_string("/proc/device-tree/amlogic-dt-id");
    const std::string model = read_dt_string("/proc/device-tree/model");
    return detect_device_kind_from_strings(comp, dt_id, model);
#endif
}

inline const DeviceProfile& current_profile() {
    static const DeviceProfile kProfile = make_profile(detect_device_kind());
    return kProfile;
}

inline bool is_manifest_device_allowed(const std::string& manifest_device,
                                      const DeviceProfile& profile = current_profile()) {
    return !manifest_device.empty() && manifest_device == profile.ota_device;
}

} // namespace openstation::platform
