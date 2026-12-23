# OpenStation Midi (`YNDX-00054` / `cucumber`)

## Архитектурные отличия от Станции Макс (`yandexstation_2`)

| Параметр | Станция Макс (`yandexstation_2`) | Станция Миди (`cucumber`, `YNDX-00054`) |
|---|---|---|
| **ОС** | Android 9 TV (Linux `4.9.113`) | **Buildroot 2023.11.1 Linux** (Linux `5.4.180`, без Android) |
| **SoC / ABI** | Amlogic S905X2 (`g12a`, Cortex-A53) | **Amlogic A5** (quad Cortex-A55, `aarch64`) + HiFi4 DSP |
| **Память** | eMMC | eMMC (HS400, 8-bit) |
| **Экран / UI** | HDMI TV + `OpenStationLauncher.apk` + матрица | **Нет HDMI / Android** — 24 RGB кольца + 6 RGB лого + белые часы + веб-панель |
| **Звук** | Android Audio / tinyalsa | **ALSA** (`2× FS2105` smart-PA, 4-mic PDM массив) |
| **Zigbee** | EFR32 Spinel или Telink ZBHCI | **Telink ZBHCI** (включён по умолчанию через `prefer_zigbee_zbhci`) |
| **Данные / конфиг** | `/data/local/openstation` | `/data/openstation` |
| **Автозапуск** | `/odm/etc/init/*.rc` | SysV BusyBox init: `/etc/init.d/S99openstation` |
| **OTA device id** | `"yandexstation_2"` | `"cucumber"` (защита от кросс-прошивки) |

> **Важно:** в старых device-tree Яндекса строка `yandex,station-midi` принадлежит **Станции 2** (Amlogic AXG), а не розничной Станции Миди. Детектор в [`device_profile.hpp`](../daemon/src/platform/device_profile.hpp) проверяет `cucumber`, `amlogic,a5`, `a5_` и `YNDX-00054`.

## Что уже реализовано в этом порте

- [`daemon/src/platform/device_profile.hpp`](../daemon/src/platform/device_profile.hpp) — автоопределение платформы (`Max` / `Midi`) и защита от кросс-прошивки OTA.
- [`daemon/src/hw/midi_leds.hpp`](../daemon/src/hw/midi_leds.hpp) — автообнаружение и управление LED-кольцом (24 RGB), логотипом (6 RGB) и сегментами часов через `/sys/class/leds/*`.
- [`daemon/src/hw/midi_alsa_backend.hpp`](../daemon/src/hw/midi_alsa_backend.hpp) — автообнаружение ALSA PCM (`FS2105` playback, `PDM` capture, loopback ref) из `/proc/asound/pcm` без жёстких индексов карт.
- [`daemon/src/zigbee/zigbee_manager.cpp`](../daemon/src/zigbee/zigbee_manager.cpp) — на `Midi` сразу запускает транспорт **Telink ZBHCI** (`0x0045`/`0x8045`, permit join, управление светом, удаление устройств).
- [`daemon/src/ota/ota_manager.cpp`](../daemon/src/ota/ota_manager.cpp) и [`daemon/src/system/stability.hpp`](../daemon/src/system/stability.hpp) — валидация `"device"` по текущему профилю (`"cucumber"` vs `"yandexstation_2"`).
- [`daemon/CMakeLists.txt`](../daemon/CMakeLists.txt) и [`daemon/cmake/toolchain-midi-aarch64.cmake`](../daemon/cmake/toolchain-midi-aarch64.cmake) — цель сборки `-DOPENSTATION_PLATFORM_MIDI=ON` (статический бинарник Linux `aarch64`).
- [`scripts/build_midi.ps1`](../scripts/build_midi.ps1) — скрипт сборки + стрип + генерация `firmware/midi/manifest.json`.
- [`firmware/midi/install_midi.sh`](../firmware/midi/install_midi.sh) и [`firmware/midi/uninstall_midi.sh`](../firmware/midi/uninstall_midi.sh) — безопасная установка/удаление через SysV `/etc/init.d/S99openstation` (без модификации `misc`/bootloader).
- [`daemon/tests/midi_platform_test.cpp`](../daemon/tests/midi_platform_test.cpp) — юнит-тесты определения платформы, кросс-прошивки OTA, парсера ALSA и LED sysfs.

## Статус эмулятора и тестирования

Публичного QEMU-эмулятора именно для **Станции Миди (`cucumber`, ARM64 / Amlogic A5)** сейчас нет:
- `initialfox/yandex-station-emulator` запускает только **Станцию Мини 2 (ARM32)**.
- На этом хосте также нет установленного `aarch64-linux-musl-gcc` / `aarch64-linux-gnu-gcc` и WSL.

Поэтому:
1. Вся логика платформы, ALSA discovery, LED sysfs и защиты от кросс-прошивки протестирована юнит-тестами (`midi_platform_test.cpp`).
2. Полная сборка Станции Макс (`yandexstation_2`) перепроверяется на отсутствие регрессий.
3. Для сборки **нативного статического `openstationd` под Миди** достаточно запустить `scripts/build_midi.ps1` на Linux/WSL с установленным `aarch64-linux-musl-gcc` (или `gcc-aarch64-linux-gnu`).

## Установка после сброса с APK-инсталлера

`OpenStationInstaller` уже содержит точку доступа, `LocalDnsServer`, `LocalNtpServer`, `QuasarServer`, `BleProvisioner` и поддержку Root/Shizuku — тот же механизм DNS-подмены используется для получения root-доступа на Станции Миди (`cucumber`) после сброса (см. документацию `hackalice.me`), после чего запускается `firmware/midi/install_midi.sh`.

> Перед выпуском **публичного** OTA-релиза под Миди обязательна проверка собранного `aarch64`-бинарника на живом устройстве `YNDX-00054` (проверить реальные имена `/sys/class/leds/*`, `/proc/asound/pcm`, `/dev/zigbee_uart` и работу звука `FS2105` / 4-mic PDM).
