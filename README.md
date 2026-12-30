<div align="center">

<img src="docs/banner.png" alt="Audio Radio Player for the LilyGo T-Embed CC1101">

[![Latest release](https://img.shields.io/github/v/release/HDMI1online/flipper-audio-radio-player?style=for-the-badge&label=release&color=ff8c14)](https://github.com/HDMI1online/flipper-audio-radio-player/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/HDMI1online/flipper-audio-radio-player/total?style=for-the-badge&color=ff8c14)](https://github.com/HDMI1online/flipper-audio-radio-player/releases)
[![Firmware](https://img.shields.io/badge/firmware-ESP32--Port_v2.0.0-444?style=for-the-badge)](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port/releases/tag/v2.0.0)
[![License](https://img.shields.io/badge/license-GPL--3.0-444?style=for-the-badge)](LICENSE)

Play music and voice files on your T-Embed, send them to a handheld radio,<br>
find radio signals, or use it as a walkie-talkie.

**[Download](https://github.com/HDMI1online/flipper-audio-radio-player/releases)** ·
[Install](#install) · [First steps](#first-steps) · [Controls](#controls) · [Features](#features) ·
[Settings](#settings) · [Help](#troubleshooting) · [Legal](#legal)

<img src="docs/demo.gif" alt="Going through the menu, transmitting a file and using the walkie-talkie" width="416">

</div>

> [!WARNING]
> This is an experimental tool, not a certified transmitter. "TX allowed" in the app is not a
> licence. You are responsible for every transmission. See [Legal](#legal).

## What it can do

| | Feature | In short |
|:-:|---|---|
| 🎵 | [Play files](#play-on-the-speaker) | WAV and MP3 from the SD card, on the built-in speaker |
| 📡 | [Transmit](#transmit) | Sends the same files as FM audio to a handheld radio |
| 🎙️ | [Walkie-talkie](#walkie-talkie-beta) (beta) | Listen, and talk through the built-in microphone |
| 🔍 | [Listen](#listen-find-signals) | Searches channels for signals and measures their strength |
| ⚡ | [Morse](#choose-a-sound) | Turns your text into Morse code |
| 🎨 | [Looks](#settings) | Six menu styles, different play screens, LED ring colors |

**You need:** a LilyGo T-Embed CC1101 or CC1101 Plus, an SD card, and the
[Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port) firmware **v2.0.0**.
This version does not run on a real Flipper Zero (use the
[original app](https://github.com/CyberSecPwnerrr/flipper-audio-radio-player) there) or on Bruce.

## Install

1. Install [Flipper-Zero-ESP32-Port v2.0.0](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port/releases/tag/v2.0.0)
   on the T-Embed.
2. Download `audio_radio_player.fap`:

   | Version | Walkie-talkie | Download |
   |---|:-:|---|
   | **Stable** | – | [Latest release](https://github.com/HDMI1online/flipper-audio-radio-player/releases/latest) |
   | **Beta** | ✅ | [v2.8-tembed.2-beta](https://github.com/HDMI1online/flipper-audio-radio-player/releases/tag/v2.8-tembed.2-beta) |

3. Copy the file to `apps/Sub-GHz/` on the SD card.
4. On the device, open **Apps > Sub-GHz > Audio Radio Player**.

**Update:** replace the file. Your settings stay.

## First steps

**Hear a file on the speaker**
1. Copy a WAV or MP3 file to the SD card.
2. **Select Sound > WAV / MP3 file**, pick it and click to confirm.
3. **Audio Preview**, then click the wheel.

**Send it to a handheld radio**
1. Set the handheld to a channel you may use, for example LPD channel 35 (433.925 MHz), narrow FM,
   with CTCSS/DCS turned off.
2. **Select Frequency > Preset > EU > LPD ch35**. The screen must say *TX allowed*. Go back to the menu.
3. **Transmit**, then click the wheel.

## Controls

The T-Embed has a wheel you can turn and press, and a side button.

| Do this | What happens |
|---|---|
| **Turn the wheel** | Move up and down, change a value |
| **Click the wheel** | OK: open, start, change a setting |
| **Side button** | Back |
| **Hold the side button** in the main menu | Close the app |
| **Press the wheel and turn it** within half a second | Left / right: used where the screen offers it |

**While playing or transmitting**

| Do this | What happens |
|---|---|
| Turn | Volume, 1 to 8 (2 is normal) |
| Click | Start, pause, continue |
| Hold the wheel, let go | Sound: Flat, Voice or Bass |
| Hold the wheel 0.5 s, then turn | Speed, 50 to 200 % (changes the pitch too) |
| Hold the side button 0.5 s, then turn | Skip 10 seconds |
| Press and turn, when transmitting | Frequency in 1 kHz steps |
| Side button | Stop; press again to leave |

## Features

### Choose a sound

<img src="docs/sound.png" width="270" alt="Select Sound menu"> <img src="docs/fileinfo.png" width="270" alt="File information">

- **WAV / MP3 file:** pick a file from the SD card. The app shows its size and whether it will play well.
- **Text to Morse:** type a text and play it as Morse code. The last five are kept; hold the wheel
  on one to delete it.
- **Recent files:** the last five files you used.
- **Tone:** press and turn right for a 1 kHz test tone on the speaker.

**Best format:** mono, 8 kHz, 16 bit WAV. MP3 works too, but large files may stutter. To convert:

```sh
ffmpeg -i input.mp3 -ac 1 -ar 8000 -c:a pcm_s16le output.wav
```

### Choose a frequency

<img src="docs/freqmenu.png" width="270" alt="Select Frequency menu"> <img src="docs/freq.png" width="270" alt="Frequency editor"> <img src="docs/presets.png" width="270" alt="EU presets">

- **Manual:** click to move to the next digit, turn to change it.
- **Preset:** common frequencies for the EU, North America and the rest of the world.
- **Saved:** eight places for your own. Hold the wheel on one to delete it.

The app tells you if it may transmit there:

| Message | Meaning |
|---|---|
| TX allowed | The app will transmit here. Your local rules still apply. |
| TX blocked by region | Outside the EU bands this version is limited to |
| TX outside default range | The firmware does not transmit here |
| Not supported by CC1101 | The radio chip cannot tune to it |

### Play on the speaker

<img src="docs/preview.png" width="270" alt="Audio Preview while playing">

**Audio Preview** plays the chosen sound without using the radio. Changes to volume and sound can
take up to a second, because the audio is buffered.

### Transmit

<img src="docs/transmit.png" width="270" alt="Transmitting"> <img src="docs/tx_minimal.png" width="270" alt="Minimal look"> <img src="docs/tx_big.png" width="270" alt="Big display">

**Transmit** sends the sound as narrow FM. The top line shows *ON AIR*, below it are the frequency,
the position in the file and the seconds left on the timer. The LED ring changes color.

- **Busy stop** listens before sending and about twice a second while sending. If somebody else is on
  the channel, the app pauses and goes on by itself when it is quiet.
- **TX timer** ends the transmission after 30, 60 or 120 seconds, so you cannot leave it on by accident.

### Listen: find signals

<img src="docs/scanmenu.png" width="270" alt="Listen menu"> <img src="docs/scanning.png" width="270" alt="Scanning"> <img src="docs/found.png" width="270" alt="Signal found">

Press the talk button on your handheld and let the app find its channel.

| Search | Where |
|---|---|
| Walkie channels | LPD433, PMR446, FRS/GMRS |
| 70 cm | 430 to 440 MHz |
| Region bands | EU, North America, rest of the world |
| Custom range | Your own start, end and step size |
| Signal meter | Signal strength on the chosen frequency |

When it finds something: click to use the frequency, press and turn right to save it, press and turn
left to skip it. The search is silent and shows only frequency and strength. A handheld very close by
may show up one channel off.

### Walkie-talkie (beta)

<img src="docs/walkie_listen.png" width="270" alt="Waiting for a signal"> <img src="docs/walkie_receive.png" width="270" alt="Receiving"> <img src="docs/walkie_talk.png" width="270" alt="Talking">

> [!NOTE]
> Only in the [beta](https://github.com/HDMI1online/flipper-audio-radio-player/releases/tag/v2.8-tembed.2-beta),
> and so far tested only in a simulator. Reports from real devices are welcome.

| Do this | What happens |
|---|---|
| Nothing | It listens. The speaker turns on when a signal comes in. |
| **Hold the wheel** | Talk. Let go to listen again. |
| **Turn** | Change the channel: LPD, PMR, FRS/GMRS |
| Side button | Leave |

- The bar shows the signal while listening and your voice while talking.
- For any other frequency, set it in **Select Frequency** first.
- Received speech sounds harsh. The CC1101 is a data chip without an audio output, so the app rebuilds
  the voice from a one-bit signal. A strong signal helps.
- Turn CTCSS/DCS ("privacy codes") off on the other radio, or it will not hear you.
- Transmitting is limited to the EU bands: you can talk on LPD channels, but only listen on PMR and
  FRS/GMRS.

## Settings

Turn the wheel past the last line to reach the next tab. Click to change a value. Settings are saved
when you close the app.

<details open>
<summary><b>Audio</b></summary>

<img src="docs/set_audio.png" width="270" alt="Audio settings">

| Setting | What it does |
|---|---|
| Sound | *Voice* cuts the bass and is clearest on the radio, *Flat* changes nothing, *Bass boost* adds bass |
| Audio gain | Volume, 1 to 8. Too high sounds distorted |
| Auto volume | Evens out quiet and loud parts |
| Repeat | Starts the sound again at the end |
| Start delay | Waits 3 or 5 seconds before starting |
| Play folder | Goes on with the next file in the same folder |

</details>

<details open>
<summary><b>Radio</b></summary>

<img src="docs/set_radio.png" width="270" alt="Radio settings">

| Setting | What it does |
|---|---|
| Radio | Leave it on *Auto*. The T-Embed only has its built-in radio, *External* does not work |
| Find module | Searches for an external radio and always says *none* on the T-Embed |
| Busy stop | How strong a signal must be to pause sending. -90 is the most sensitive, -70 the least, or *Off* |
| Walkie squelch | How strong a signal must be to turn the speaker on. *Off* means always on (beta) |
| TX timer | Ends a transmission after 30, 60 or 120 seconds, or *Off* |

</details>

<details open>
<summary><b>Look</b></summary>

<img src="docs/set_look.png" width="270" alt="Look settings">

| Setting | What it does |
|---|---|
| Look | Picture on the play screen: *Radio*, *Waveform* or *Minimal* |
| Menu style | *List, Compact, Custom, Large, Small* or *Carousel*, see below |
| LED idle | Color of the LED ring when not transmitting |
| LED transmit | Color while transmitting, shown on the ring while this line is selected |
| LED brightness | 5, 15, 40 or 100 % |
| Menu icons, Highlight, Info bar | Details of the *Custom* menu style |

<img src="docs/style_compact.png" width="270" alt="Compact menu"> <img src="docs/style_large.png" width="270" alt="Large menu"> <img src="docs/style_carousel.png" width="270" alt="Carousel menu">

</details>

<details open>
<summary><b>HUD</b> (what the play screen shows)</summary>

<img src="docs/set_hud.png" width="270" alt="HUD settings">

| Setting | What it does |
|---|---|
| HUD | *Standard*, *Clean* (picture only), *Big* (large numbers) or *Custom* |
| File name, Frequency, Time, TX timer | Show or hide each part in *Custom* |

</details>

<details open>
<summary><b>Sys</b></summary>

<img src="docs/set_sys.png" width="270" alt="System settings">

| Setting | What it does |
|---|---|
| Save settings | Saves right away |
| Screen always on | Keeps the display lit while the app is open |
| Vibrate alerts | No effect, the T-Embed has no vibration motor |
| Reset settings | Back to the defaults |
| Free RAM | Free memory, for information |

</details>

## Troubleshooting

| Problem | Try this |
|---|---|
| The app does not start | Check that the firmware is v2.0.0. Other versions may not fit. |
| "TX blocked by region" | Choose a frequency inside 433.05-434.79 or 868.15-868.55 MHz. |
| The handheld stays silent | Same frequency? Narrow FM? CTCSS/DCS off? Move closer. |
| It keeps saying "Busy - waiting" | Something else is sending. Set *Busy stop* to -70 or choose another channel. |
| The sound is distorted | Lower the gain to 2 and use *Voice*. |
| An MP3 stutters | Convert it to WAV, see [Choose a sound](#choose-a-sound). |
| The LED ring ignores the colors | The firmware's own LED effect is running. Set it to *Solid* or *Off* there. |
| The walkie-talkie always hisses or stays silent | Change *Settings > Radio > Walkie squelch*. |

## Legal

The app only transmits on **433.05-434.79 MHz** and **868.15-868.55 MHz**, the bands a Flipper Zero
with EU region uses. That is a technical limit, not a permission:

- Rules on power, transmit time, bandwidth, voice and music, and approved equipment still apply. They
  differ between countries.
- PMR446 and FRS/GMRS may only be used with radios approved for them. The T-Embed is not.
- Listening to other people's radio traffic is restricted in some countries, including Germany.
- Never disturb emergency, aviation or other radio services.

More in [LEGAL.md](LEGAL.md). This is not legal advice.

## For developers

<details>
<summary><b>Build it yourself</b></summary>

```sh
git clone -b v2.0.0 --depth 1 https://github.com/Sor3nt/Flipper-Zero-ESP32-Port.git
cd Flipper-Zero-ESP32-Port          # ESP-IDF 5.4.1 activated
idf.py -B build_t_embed -DFLIPPER_BOARD=lilygo_t_embed_cc1101 -DIDF_TARGET=esp32s3 reconfigure
./buildFap.sh <path to this folder> # -> build_t_embed/fap/audio_radio_player.fap
```

</details>

<details>
<summary><b>How it works, and what differs from the original</b></summary>

- **Transmitting:** the audio becomes a 48 kHz one-bit stream that I2S sends to the CC1101 by DMA. The
  firmware's own method runs an interrupt for every bit, too much for the single 160 MHz core.
- **Receiving speech:** I2S samples the CC1101 data pin at 512 kHz; the bits are averaged and filtered.
- **Microphone:** PDM bits at 1.536 MHz, filtered down to 8 kHz.
- **I2S input:** the firmware does not export `i2s_channel_read()`, so `voice.c` takes the finished
  buffers from the driver's queue and checks the driver's layout first.
- **Display:** a full redraw is slow on the shared SPI bus, so the app draws after input and otherwise
  only a few times per second.
- **Region:** the port has no region lock. The app has its own in `tembed_compat.h`.
- **External CC1101:** not available, the port's "external" radio is the built-in chip.

| File | Purpose |
|---|---|
| `app.c` | Screens, menu, settings |
| `fmtx_rf.*` | Radio |
| `voice.*` | Walkie-talkie audio |
| `scan.*` | Scanner and channel list |
| `audio.*`, `sound.*`, `dsp.*` | WAV/MP3 decoder, Morse, filters |
| `preview.*` | Speaker |
| `tembed_compat.*`, `tembed_input.*` | Adapts the app to the T-Embed |

</details>

## Credits

- Original app: [Audio Radio Player](https://github.com/CyberSecPwnerrr/flipper-audio-radio-player)
  v2.8 by **Cybersecpwnerrr**
- Radio code: [yo3gnd/fmtx](https://github.com/yo3gnd/fmtx)
- MP3 decoder: [minimp3](https://github.com/lieff/minimp3) by lieff
- Firmware: [Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port) by Sor3nt

Modified for the T-Embed in December 2026. License: [GPL-3.0](LICENSE).

<sub>Screens on this page come from the PC simulator used for testing.</sub>
