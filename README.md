<a href="https://uniquedroid.github.io/ESPSDRTuner/"><img alt="ESP-SDR-Tuner: The radio is already in your ESP32." src="branding/readme-banner.svg" width="100%"></a>

# ESP-SDR-Tuner

A standalone SDR receiver for the LilyGO T-Display S3 and the CYD 2.8". It uses the radio already built into the ESP32 and needs no extra hardware. You control it on the display or from your phone, over the board's own Wi-Fi.

**Website:** [uniquedroid.github.io/ESPSDRTuner](https://uniquedroid.github.io/ESPSDRTuner/)

**Status:** Step 1, the Wi-Fi test. The firmware checks whether the board can capture radio signals while a phone stays connected to its access point. It also has a first waterfall recorder with a list of signals and the views for the board's own display. Neither has been tried on real hardware yet. The plan is in [docs/plan.md](docs/plan.md).

## Run the Wi-Fi test

1. Open the [flasher on the website](https://uniquedroid.github.io/ESPSDRTuner/#flash) in Chrome or Edge on a computer and choose "Wi-Fi test".
2. Connect the board over USB and click "Flash the board". This overwrites the previous firmware and its saved settings. The same section has the files for flashing with esptool.
3. Connect your phone to the Wi-Fi network `ESP-SDR-Tuner`, password `espsdr2026`. Stay connected even if the phone reports "no internet".
4. Open `http://192.168.4.1` and tap "Test starten" (start test). In the preview firmware, the button is under "Board". The page on the board is in German for now.

## Watch and record

Open `http://192.168.4.1`. Drag the needle or tap a signal to tune. Under "Bereich" (range) pick the board's own channel, the whole 2.4 GHz band or "Demo", a simulation that needs no radio. "Mitzeichnen" records, and the recordings are under "Aufnahmen".

- **Recordings** are stored on the board and survive a restart. At 20 spectra per second there is room for about 6 minutes on the CYD and 46 minutes on the T-Display S3, for up to 16 recordings. You can play them back, save them as an image or a table, and delete them.
- **The list of signals** shows frequency, width, strength above the noise and how often each signal was there. It does not say what kind of signal it is.
- Only the spectrum is stored: when, where and how strong something was. Transmitted content is not.
- The board listens for about 0.1 % of the time, so it misses rare and short signals.

## On the display

The display starts with the board's own channel and has four views: tuner, spectrum with waterfall, signals and connection. The last one shows a QR code that takes your phone into the board's Wi-Fi. The texts are in German for now.

| | T-Display S3 | CYD |
|---|---|---|
| Next view | left button | "Ansicht" or the Boot button |
| Tune | right button: up, twice: down | drag or tap in the spectrum, − and + |
| Visible width (80, 40, 16 MHz) | hold the left button | "Ausschnitt" |
| Step (1, 5, 10 MHz) | hold the right button | "Schritt" |
| Range (channel 6, band, demo) | right button in the last two views | "Bereich" |
| Start and stop a recording | both buttons together | "Mitzeichnen" |

The display and the browser page share the range and the recordings. Each has its own frequency.

The fonts and the QR code in `main/ui/assets.c` come from [tools/make_ui_assets.py](tools/make_ui_assets.py). `tests/test_ui.c` draws all views on a computer: `./test_ui <directory>` saves them as pictures.

## Build it yourself

You need the exact ESP-IDF commit from [.github/workflows/firmware.yml](.github/workflows/firmware.yml).

```sh
idf.py -B build-s3 -DIDF_TARGET=esp32s3 -DSDKCONFIG=build-s3/sdkconfig build
idf.py -B build-cyd -DIDF_TARGET=esp32 -DSDKCONFIG=build-cyd/sdkconfig build
```

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). The receiver code is based on [ESP-SDR](https://github.com/ESPARGOS/esp-sdr).
