#pragma once

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace openstation::hw {

// Pure Linux ALSA PCM discovery for Yandex Station Midi (YNDX-00054 / cucumber):
//   - Playback: dual Fourier Semi FS2105 smart-PA (woofer + tweeters) on Amlogic A5
//   - Capture:  4-microphone PDM array (with optional HiFi4 DSP VAD/loopback)
// Avoids hardcoded card/device indices by parsing /proc/asound/pcm.
struct AlsaPcmEndpoint {
    int card = -1;
    int device = -1;
    std::string name;
    bool has_playback = false;
    bool has_capture = false;

    std::string dev_path(bool capture) const {
        return "/dev/snd/pcmC" + std::to_string(card) + "D" + std::to_string(device) + (capture ? "c" : "p");
    }
};

struct MidiAudioEndpoints {
    std::optional<AlsaPcmEndpoint> playback;
    std::optional<AlsaPcmEndpoint> capture;
    std::optional<AlsaPcmEndpoint> loopback;
};

inline std::string lower_ascii_alsa(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

inline std::vector<AlsaPcmEndpoint> parse_proc_asound_pcm(const std::string& content) {
    std::vector<AlsaPcmEndpoint> out;
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        // Typical format: "00-00: fe.dai-link-0 (*) :  : playback 1 : capture 1"
        int card = -1;
        int dev = -1;
        if (std::sscanf(line.c_str(), "%d-%d:", &card, &dev) != 2 || card < 0 || dev < 0) continue;
        AlsaPcmEndpoint ep;
        ep.card = card;
        ep.device = dev;
        const auto colon = line.find(':');
        if (colon != std::string::npos) {
            const auto second = line.find(':', colon + 1);
            ep.name = line.substr(colon + 1, second == std::string::npos ? std::string::npos : (second - colon - 1));
            while (!ep.name.empty() && ep.name.front() == ' ') ep.name.erase(ep.name.begin());
            while (!ep.name.empty() && ep.name.back() == ' ') ep.name.pop_back();
        }
        const std::string low = lower_ascii_alsa(line);
        ep.has_playback = (low.find("playback") != std::string::npos);
        ep.has_capture = (low.find("capture") != std::string::npos);
        out.push_back(std::move(ep));
    }
    return out;
}

inline MidiAudioEndpoints select_midi_audio_endpoints(const std::vector<AlsaPcmEndpoint>& endpoints) {
    MidiAudioEndpoints res;

    // Score playback candidates: prefer FS2105 / speaker / tdm / a5 over dummy/loopback.
    int best_pb_score = -1;
    int best_cap_score = -1;
    for (const auto& ep : endpoints) {
        const std::string low = lower_ascii_alsa(ep.name);
        const bool is_loop = (low.find("loop") != std::string::npos || low.find("ref") != std::string::npos);
        if (is_loop && ep.has_capture && !res.loopback) {
            res.loopback = ep;
        }
        if (ep.has_playback && !is_loop) {
            int score = 10;
            if (low.find("fs2105") != std::string::npos) score += 100;
            if (low.find("spk") != std::string::npos || low.find("speaker") != std::string::npos) score += 50;
            if (low.find("tdm") != std::string::npos || low.find("i2s") != std::string::npos) score += 30;
            if (low.find("dummy") != std::string::npos) score = 0;
            if (score > best_pb_score) {
                best_pb_score = score;
                res.playback = ep;
            }
        }
        if (ep.has_capture && !is_loop) {
            int score = 10;
            if (low.find("pdm") != std::string::npos) score += 100;
            if (low.find("mic") != std::string::npos || low.find("dmic") != std::string::npos) score += 50;
            if (low.find("vad") != std::string::npos) score += 20;
            if (low.find("dummy") != std::string::npos) score = 0;
            if (score > best_cap_score) {
                best_cap_score = score;
                res.capture = ep;
            }
        }
    }
    return res;
}

inline MidiAudioEndpoints probe_midi_audio_endpoints(const char* proc_pcm_path = "/proc/asound/pcm") {
    std::ifstream ifs(proc_pcm_path);
    if (!ifs) return {};
    std::string content((std::istreambuf_iterator<char>(ifs)),
                         std::istreambuf_iterator<char>());
    return select_midi_audio_endpoints(parse_proc_asound_pcm(content));
}

} // namespace openstation::hw
