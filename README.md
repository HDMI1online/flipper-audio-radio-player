# Audio Radio Player for the LilyGo T-Embed CC1101 (Plus)

Port of [Audio Radio Player](https://github.com/CyberSecPwnerrr/flipper-audio-radio-player)
v2.8 (by Cybersecpwnerrr, based on yo3gnd/fmtx) to the
[Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port) **v2.0.0**.
It runs on the unmodified v2.0.0 firmware. It is not for a real Flipper Zero, and not a Bruce app.

> [!WARNING]
> This is an experimental tool, not a certified transmitter. "TX allowed" is not a licence:
> limits on power, duty cycle, bandwidth and content still apply. You are responsible for every
> transmission. See [LEGAL.md](LEGAL.md).

**[Download the latest release](https://github.com/HDMI1online/flipper-audio-radio-player/releases/latest)**

## Features
- Play WAV and MP3 files on the speaker, or transmit them as FM audio with the built-in CC1101
- Text to Morse, playlists, repeat, start delay and a transmit timer
- Channel scanner and signal meter
- Walkie-talkie: listen and talk on FM channels (beta, see below)
- Adjustable menu, play screen and LED ring colors

**Status:** experimental. Tested in a PC simulator; not every feature has been checked on the
device.

## Installation
1. Install [Flipper-Zero-ESP32-Port v2.0.0](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port/releases/tag/v2.0.0)
   on the T-Embed CC1101.
2. Download `audio_radio_player.fap` from the
   [latest release](https://github.com/HDMI1online/flipper-audio-radio-player/releases/latest).
3. Copy it to `apps/Sub-GHz/` on the SD card.
4. Open **Apps > Sub-GHz > Audio Radio Player**.

## Controls
| Flipper | T-Embed |
|---|---|
| Up / Down | Turn the wheel |
| OK | Click the wheel |
| Left / Right (digits, settings tabs, tune, skip/save in the scanner) | Press the wheel and turn |
| Next settings tab | Also: keep turning past the last row (or back past the first) |
| Next frequency digit | Also: click the wheel |
| Back | Side button |
| Hold Back (close the app from the menu) | Hold the side button |
| Hold OK (sound mode; delete saved entries) | Hold the wheel (on the play screen: then release) |
| Hold Up / Down (speed) | Play screen: hold the wheel 0.5 s, then turn |
| Hold Left / Right (10 s skip) | Play screen: hold the side button 0.5 s, then turn. In the preview, press + turn also works |

## Walkie-Talkie (new)
Listen and talk on FM walkie-talkie channels, one direction at a time.

| Action | Control |
|---|---|
| Talk | Hold the wheel, speak, let go |
| Channel (LPD, PMR, FRS/GMRS) | Turn the wheel |
| Any other frequency | Set it in *Select Frequency* first |
| Speaker volume | *Settings > Audio > Audio gain* |
| Signal strength that turns the speaker on | *Settings > Radio > Walkie squelch* |

- The CC1101 is a data chip without an audio output. Received speech is rebuilt from a one-bit
  signal, so it sounds harsh and needs a good signal.
- *Busy stop* and *TX timer* apply here too. Talking keeps to the region limits below; listening
  works on every channel.
- The app sends no CTCSS/DCS tone. Turn the privacy code off on the other radio, or it stays silent.
- **Beta:** tested in a simulator only so far. Download it from the
  [releases page](https://github.com/HDMI1online/flipper-audio-radio-player/releases) (pre-release).

## Differences from the original
- **External CC1101:** not available. The port firmware's "external" radio is an alias of the
  built-in chip, so *External* reports `nochip`, *Find module* says `none`, and *Auto* uses the
  built-in radio.
- **Vibrate alerts:** the setting exists, but the T-Embed has no vibration motor.
- **Region:** the port firmware has no region lock, so the app enforces the EU bands itself:
  `433.05-434.79` and `868.15-868.55` MHz. Everything else shows "TX blocked by region",
  including the North America and Rest of world presets. For another region, change
  `tembed_region_allowed()` in `tembed_compat.h` according to your own rules.
- Settings tabs and frequency digits can also be reached without press + turn (see Controls).
- After picking a file, turning the wheel also leaves the info screen (upstream: OK only).
- **Transmit** sends the bit stream by I2S DMA instead of the firmware's async TX. That one runs an
  interrupt routine for every bit, too much next to the screen on the port's single 160 MHz core.
- The screen redraws after input and otherwise only 1 to 7 times per second, because a full redraw
  is slow on the shared SPI bus (upstream: 20 times per second).
- **LED ring** (new): *Settings > Look* sets the color when idle, the color while transmitting, and
  the brightness. *Off* turns the ring off. If the firmware's own LED setting uses an animated
  effect (such as Rainbow), that effect overrides these colors: set it to *Solid* or *Off*.
- The preview plays 16-bit audio over I2S instead of 8-bit PWM.

## Building
```sh
git clone -b v2.0.0 --depth 1 https://github.com/Sor3nt/Flipper-Zero-ESP32-Port.git
cd Flipper-Zero-ESP32-Port          # ESP-IDF 5.4.1 activated
idf.py -B build_t_embed -DFLIPPER_BOARD=lilygo_t_embed_cc1101 -DIDF_TARGET=esp32s3 reconfigure
./buildFap.sh <path to this folder> # -> build_t_embed/fap/audio_radio_player.fap
```

## Changed files (December 2026)
| File | Change |
|---|---|
| `tembed_compat.*` | New: replaces firmware functions that v2.0.0 does not export to apps |
| `tembed_input.*` | New: maps wheel and side button to the Flipper's buttons |
| `voice.*` | New: walkie-talkie audio, microphone and receiver through I2S DMA |
| `preview.c` | Rewritten for the I2S speaker |
| `fmtx_rf.c` | External module removed, built-in radio reached through its device table |
| `app.c`, `scan.c`, `sound.c` | Small adaptations; larger decoder stacks, LED off on exit |

License: GPL-3.0, see `LICENSE`. MP3 decoder: minimp3 by lieff.
