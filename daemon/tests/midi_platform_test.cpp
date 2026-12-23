#include "hw/midi_alsa_backend.hpp"
#include "hw/midi_leds.hpp"
#include "platform/device_profile.hpp"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

int main() {
    using namespace openstation::platform;
    using namespace openstation::hw;

    // 1. Device profile detection — must distinguish real Station Midi (cucumber / Amlogic A5)
    //    from Station 2 (which uses legacy "yandex,station-midi" on AXG) and Station Max (S905X2).
    assert(detect_device_kind_from_strings("yandex,cucumber-dvt2\0amlogic,a5", "a5_a113x2") == DeviceKind::Midi);
    assert(detect_device_kind_from_strings("yandex,cucumber", "") == DeviceKind::Midi);
    assert(detect_device_kind_from_strings("", "", "YNDX-00054") == DeviceKind::Midi);
    assert(detect_device_kind_from_strings("amlogic,a5", "a5_skt") == DeviceKind::Midi);

    assert(detect_device_kind_from_strings("yandex,station-2", "g12a_s905x2_rev376f") == DeviceKind::Max);
    assert(detect_device_kind_from_strings("yandex,station-midi", "axg_s400") == DeviceKind::Max);
    assert(detect_device_kind_from_strings("", "", "") == DeviceKind::Max);

    const auto midi = make_profile(DeviceKind::Midi);
    const auto maxp = make_profile(DeviceKind::Max);
    assert(!midi.has_android && !midi.has_hdmi && midi.prefer_zigbee_zbhci && midi.use_alsa_playback);
    assert(maxp.has_android && maxp.has_hdmi && !maxp.prefer_zigbee_zbhci);
    assert(midi.ring_led_count == 24 && midi.logo_led_count == 6 && midi.has_clock_segments);

    // 2. OTA cross-flash protection
    assert(is_manifest_device_allowed("cucumber", midi));
    assert(!is_manifest_device_allowed("yandexstation_2", midi));
    assert(!is_manifest_device_allowed("", midi));
    assert(is_manifest_device_allowed("yandexstation_2", maxp));
    assert(!is_manifest_device_allowed("cucumber", maxp));

    // 3. ALSA PCM discovery for Station Midi (FS2105 smart-PA + PDM mic array + loopback ref)
    const std::string sample_pcm =
        "00-00: dummy-playback : dummy : playback 1\n"
        "00-01: fs2105-tdm-speaker : fs2105 : playback 1\n"
        "00-02: aml-pdm-dmic-mic : pdm : capture 1\n"
        "00-03: aec-loopback-ref : loop : playback 1 : capture 1\n";
    const auto eps = parse_proc_asound_pcm(sample_pcm);
    assert(eps.size() == 4);
    const auto sel = select_midi_audio_endpoints(eps);
    assert(sel.playback && sel.playback->card == 0 && sel.playback->device == 1);
    assert(sel.playback->dev_path(false) == "/dev/snd/pcmC0D1p");
    assert(sel.capture && sel.capture->card == 0 && sel.capture->device == 2);
    assert(sel.capture->dev_path(true) == "/dev/snd/pcmC0D2c");
    assert(sel.loopback && sel.loopback->card == 0 && sel.loopback->device == 3);

    // 4. LED discovery & writes using a temporary synthetic sysfs directory
    namespace fs = std::filesystem;
    const fs::path tmp = fs::temp_directory_path() / "openstation_midi_leds_test";
    fs::remove_all(tmp);
    fs::create_directories(tmp / "led_ring_0");
    fs::create_directories(tmp / "led_logo_0");
    fs::create_directories(tmp / "clock_seg_0");
    {
        std::ofstream(tmp / "led_ring_0" / "multi_intensity") << "0 0 0";
        std::ofstream(tmp / "led_ring_0" / "brightness") << "0";
        std::ofstream(tmp / "led_logo_0" / "brightness") << "0";
        std::ofstream(tmp / "clock_seg_0" / "brightness") << "0";
    }
    const auto leds = discover_midi_leds(tmp.string());
    assert(leds.has_any());
    assert(leds.ring_nodes.size() == 1);
    assert(leds.logo_nodes.size() == 1);
    assert(leds.clock_nodes.size() == 1);
    assert(apply_midi_ring_color(leds, RgbColor{10, 200, 100}) == 1);
    assert(apply_midi_logo_color(leds, RgbColor{255, 255, 255}) == 1);
    assert(apply_midi_clock_brightness(leds, 128) == 1);
    {
        std::string mi;
        std::getline(std::ifstream(tmp / "led_ring_0" / "multi_intensity"), mi);
        assert(mi == "10 200 100");
        std::string br;
        std::getline(std::ifstream(tmp / "led_ring_0" / "brightness"), br);
        assert(br == "200");
        std::string cb;
        std::getline(std::ifstream(tmp / "clock_seg_0" / "brightness"), cb);
        assert(cb == "128");
    }
    fs::remove_all(tmp);

    std::puts("midi_platform_test: PASS");
    return 0;
}
