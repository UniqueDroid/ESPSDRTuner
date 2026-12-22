# Plan

## Decided (21 December 2026)

- Reception uses the built-in radio. The SI4732 and Si5351 are dropped, and with them FM, shortwave and airband.
- Control by phone over the board's Wi-Fi is a must.
- The project is built with ESP-IDF instead of PlatformIO, on the same commit as esp-sdr.
- The project is licensed under GPLv3 so that receiver code from esp-sdr can be reused.

## Steps

1. **Wi-Fi test:** Does the phone stay connected while the board is capturing?
2. **Reception on the display:** Spectrum and waterfall on both boards, buttons and touch, demo signal.
3. **Control in the browser:** Waterfall and controls over Wi-Fi, captive portal.
4. **Signals:** Waterfall recorder and list of signals (chosen first on 22 December 2026, built for the 2.4 GHz band). Later: signal types, trigger, raw I/Q snapshots.
5. **Extras:** Saved settings, presets, colour palettes.

## The Wi-Fi test

To receive, esp-sdr switches off the transmitter and tunes the radio itself. That does not work with an access point. The test therefore tries two gentler methods:

| Method | What happens | Visible |
| --- | --- | --- |
| Own channel | Capture of about 51 µs on the access point's channel, without retuning | 80 MHz around channel 6 |
| Channel hopping | The Wi-Fi driver visits channel 1 or 13 for 20 ms and returns | the whole 2.4 GHz band |

The analogue filter attenuates the edges of the 80 MHz window.

**Not included yet** is reception outside the Wi-Fi band (about 1.85 to 2.75 GHz). For that, the radio has to be retuned directly while the access point is running. The board must never transmit on the foreign frequency, because mobile phone bands, among others, are located there. This will only be tackled after this test, with safeguards of its own.
