#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <dirent.h>
#include <fstream>
#include <string>
#include <vector>

namespace openstation::hw {

// Hardware LED abstraction for Yandex Station Midi (YNDX-00054 / cucumber):
//   - Outer ring: 24 RGB LEDs
//   - Central logo: 6 RGB LEDs
//   - Front display: white clock segments
// Automatically probes Linux /sys/class/leds/* so it stays safe even if kernel
// node names differ slightly across firmware builds or in headless/emulator tests.
struct MidiLedLayout {
    std::vector<std::string> ring_nodes;   // /sys/class/leds/<node>/brightness
    std::vector<std::string> logo_nodes;
    std::vector<std::string> clock_nodes;
    std::string base_dir;

    bool has_any() const {
        return !ring_nodes.empty() || !logo_nodes.empty() || !clock_nodes.empty();
    }
};

struct RgbColor {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
};

inline std::string to_lower_led(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
    });
    return s;
}

inline MidiLedLayout discover_midi_leds(const std::string& base_dir = "/sys/class/leds") {
    MidiLedLayout layout;
    layout.base_dir = base_dir;

    DIR* d = ::opendir(base_dir.c_str());
    if (!d) return layout;

    while (struct dirent* ent = ::readdir(d)) {
        const std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        const std::string low = to_lower_led(name);
        const std::string full = base_dir + "/" + name;

        if (low.find("ring") != std::string::npos || low.find("led_ring") != std::string::npos) {
            layout.ring_nodes.push_back(full);
        } else if (low.find("logo") != std::string::npos || low.find("alice") != std::string::npos) {
            layout.logo_nodes.push_back(full);
        } else if (low.find("clock") != std::string::npos || low.find("seg") != std::string::npos ||
                   low.find("digit") != std::string::npos || low.find("display") != std::string::npos) {
            layout.clock_nodes.push_back(full);
        }
    }
    ::closedir(d);

    std::sort(layout.ring_nodes.begin(), layout.ring_nodes.end());
    std::sort(layout.logo_nodes.begin(), layout.logo_nodes.end());
    std::sort(layout.clock_nodes.begin(), layout.clock_nodes.end());
    return layout;
}

inline bool write_led_file(const std::string& path, const std::string& value) {
    std::ofstream ofs(path, std::ios::out | std::ios::trunc);
    if (!ofs) return false;
    ofs << value;
    return ofs.good();
}

inline bool write_led_brightness(const std::string& node_dir, uint8_t brightness) {
    return write_led_file(node_dir + "/brightness", std::to_string(static_cast<unsigned>(brightness)));
}

inline bool write_led_rgb(const std::string& node_dir, const RgbColor& c) {
    // Support both Linux multi_intensity ("R G B") and single-channel brightness nodes.
    if (write_led_file(node_dir + "/multi_intensity",
                       std::to_string(c.r) + " " + std::to_string(c.g) + " " + std::to_string(c.b))) {
        const uint8_t peak = std::max({c.r, c.g, c.b});
        return write_led_brightness(node_dir, peak);
    }
    const uint8_t luma = static_cast<uint8_t>((c.r * 54u + c.g * 183u + c.b * 19u) >> 8);
    return write_led_brightness(node_dir, luma);
}

inline int apply_midi_ring_color(const MidiLedLayout& layout, const RgbColor& color) {
    int written = 0;
    for (const auto& node : layout.ring_nodes) {
        if (write_led_rgb(node, color)) ++written;
    }
    return written;
}

inline int apply_midi_logo_color(const MidiLedLayout& layout, const RgbColor& color) {
    int written = 0;
    for (const auto& node : layout.logo_nodes) {
        if (write_led_rgb(node, color)) ++written;
    }
    return written;
}

inline int apply_midi_clock_brightness(const MidiLedLayout& layout, uint8_t brightness) {
    int written = 0;
    for (const auto& node : layout.clock_nodes) {
        if (write_led_brightness(node, brightness)) ++written;
    }
    return written;
}

} // namespace openstation::hw
