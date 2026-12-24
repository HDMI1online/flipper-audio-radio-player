# Audio Radio Player v1.5 - LilyGo T-Embed CC1101 port

Plays WAV/MP3 from the SD card on the T-Embed speaker, or transmits it as FM-like audio through the
built-in CC1101. Runs on [Sor3nt/Flipper-Zero-ESP32-Port](https://github.com/Sor3nt/Flipper-Zero-ESP32-Port)
**v2.0.0**. For a real Flipper Zero use the
[original by Cybersecpwnerrr](https://github.com/CyberSecPwnerrr/flipper-audio-radio-player).

> [!WARNING]
> **Radio transmission and legal compliance**
>
> Audio Radio Player enables experimental Sub-GHz audio transmission. Radio regulations differ between countries and depend on frequency, output power, bandwidth, duty cycle, antenna characteristics and equipment conformity.
>
> A frequency appearing in this application does not mean that transmitting on it is legal.
>
> You are responsible for ensuring that your transmissions comply with local regulations. Do not use this software to bypass regional restrictions or transmit without the required authorization.
>
> See [LEGAL.md](LEGAL.md) for further information.

## Credits and license
By **Cybersecpwnerrr**. Inspired by and reusing code from
[yo3gnd/fmtx](https://github.com/yo3gnd/fmtx). MP3 decoding by minimp3 (lieff).
GPL-3.0, see `LICENSE`.

## Install
Copy `dist/audio_radio_player.fap` to `SD:/apps/Sub-GHz/`. Open Apps > Sub-GHz.

## Build
Needs ESP-IDF 5.4.1 and the port at tag `v2.0.0` with a configured `build_t_embed`. Copy this folder
to `applications_user/audio_radio_player` in the port, then:

    ./buildFap.sh applications_user/audio_radio_player

## Use
1. **Select Audio File**: choose a file, then click to confirm.
2. **Select Frequency**: turn to change the digit, click to move to the next one.
3. **Audio Preview**: plays on the speaker.
4. **Transmit**: check the file and frequency, then click.
5. **Settings**: voice filter, gain.
6. **Credits**: authors and license.

| T-Embed control on play screen | Action |
|---|---|
| Click knob | Start / stop |
| Turn knob | Gain 1-8 (2 is normal) |
| Press + turn | Tune -/+ 1 kHz (Transmit only) |
| Long press, release without turning | Voice filter on/off |
| Side key | Stop and return |

**Best audio:** mono, 8 kHz, 16-bit PCM WAV. With ffmpeg:

    ffmpeg -i input.mp3 -ac 1 -ar 8000 -c:a pcm_s16le output.wav

## Transmit bands
The ESP32 port has no region lock (every frequency counts as allowed), so the app enforces the EU
short range device bands itself: **433.05-434.79 and 868.15-868.55 MHz**. Other regions have to
change `freq_state()` in `app.c` according to their own rules.

## Walkie-talkies and frequencies
| Radio type | MHz | Works with this app? |
|---|---|---|
| LPD433 (69 channels) | 433.075-434.775, 25 kHz steps. Channel n = 433.075 + (n-1) x 0.025 | Yes |
| 70 cm amateur / dual-band handheld | about 430-440 (US 420-450) | Only 433.05-434.79; a licence is needed to use amateur privileges |
| PMR446 (Europe) | 446.00625-446.19375, 12.5 kHz steps | No in the EU region: blocked by the app |
| FRS / GMRS (USA) | 462.5625-467.7125 | No: blocked by the app |
| MURS (USA) | 151-154 | No: the CC1101 cannot tune there |
| 2 m amateur | 144-148 | No: the CC1101 cannot tune there |
| CB | about 27 | No: the CC1101 cannot tune there |

Common LPD433 channels: 1 = 433.075, 18 = 433.500, 35 = 433.925, 69 = 434.775.
Use narrow FM with CTCSS/DCS off. The CC1101 tunes in steps of about 397 Hz.

## Legal disclaimer
This is an experimental tool, provided without warranty. **You are responsible for every
transmission.** This is not legal advice.
- A frequency allowed by the app is not a licence. Limits on power, duty cycle, bandwidth,
  voice or music and equipment approval still apply.
- The signal is wider and less clean than a certified radio's and may cause interference.
- Germany: check current Bundesnetzagentur rules for short-range devices, or hold an amateur
  licence and follow amateur rules (including identification and no music broadcasting).
- USA: the 433 MHz unlicensed rules generally do not allow voice transmission.
- Never transmit on emergency, aviation, police or other services' frequencies.
- Respect copyright in the audio you play.

## Limitations
- Audio is 8 kHz; over the air it sounds rough.
- High-rate stereo MP3s may stutter. Convert them as shown above.
- Settings are not saved when the app closes.

## Changes from fmtx (December 2026)
Modified version of https://github.com/yo3gnd/fmtx, released under GPL-3.0.
`fmtx_rf.c/.h`: module power-up retries, error codes, larger audio buffer. `dsp.c/.h` and
`icon.png`: unchanged. New UI, WAV/MP3 decoder and speaker preview.

## Changes for the T-Embed port (December 2026)
- `preview.c`: I2S speaker output instead of STM32 timer/DMA.
- `fmtx_rf.c`: internal CC1101 through `subghz_devices`; external module, 5 V handling and the
  Radio/Find module settings removed.
- `app.c`: knob controls, EU band check in place of the Flipper region check, own progress bar,
  fixed a repeated filter toggle while OK was held.
