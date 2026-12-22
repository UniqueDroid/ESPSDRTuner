<a href="https://uniquedroid.github.io/ESPSDRTuner/"><img alt="ESP-SDR-Tuner: The radio is already in your ESP32." src="branding/readme-banner.svg" width="100%"></a>

# ESP-SDR-Tuner

A standalone SDR receiver for the LilyGO T-Display S3 and the CYD 2.8". It uses the radio already built into the ESP32 and needs no extra hardware. You control it on the display or from your phone, over the board's own Wi-Fi.

**Website:** [uniquedroid.github.io/ESPSDRTuner](https://uniquedroid.github.io/ESPSDRTuner/)

**Status:** Step 1, the Wi-Fi test. The firmware checks whether the board can capture radio signals while a phone stays connected to its access point. It also has a first waterfall recorder with a list of signals, which has not been tried on real hardware yet. The display stays dark for now. The plan is in [docs/plan.md](docs/plan.md).

## Run the Wi-Fi test

1. Under "Actions", open the latest "Firmware" run, download the file for your board and unzip it: `t-display-s3` or `cyd-28`. This requires a GitHub login.
2. Flash the `.bin` to address `0x0`, for example with `esptool write-flash 0x0 <file>.bin`. This overwrites the previous firmware and its saved settings.
3. Connect your phone to the Wi-Fi network `ESP-SDR-Tuner`, password `espsdr2026`. Stay connected even if the phone reports "no internet".
4. Open `http://192.168.4.1`, go to "Board" and tap "Test starten" (start test). The page on the board is in German for now.

## Watch and record

Open `http://192.168.4.1`. Drag the needle or tap a signal to tune. Under "Bereich" (range) pick the board's own channel, the whole 2.4 GHz band or "Demo", a simulation that needs no radio. "Mitzeichnen" records, and the recordings are under "Aufnahmen".

- **Recordings** are stored on the board and survive a restart. At 20 spectra per second there is room for about 6 minutes on the CYD and 46 minutes on the T-Display S3, for up to 16 recordings. You can play them back, save them as an image or a table, and delete them.
- **The list of signals** shows frequency, width, strength above the noise and how often each signal was there. It does not say what kind of signal it is.
- Only the spectrum is stored: when, where and how strong something was. Transmitted content is not.
- The board listens for about 0.1 % of the time, so it misses rare and short signals.

## Build it yourself

You need the exact ESP-IDF commit from [.github/workflows/firmware.yml](.github/workflows/firmware.yml).

```sh
idf.py -B build-s3 -DIDF_TARGET=esp32s3 -DSDKCONFIG=build-s3/sdkconfig build
idf.py -B build-cyd -DIDF_TARGET=esp32 -DSDKCONFIG=build-cyd/sdkconfig build
```

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). The receiver code is based on [ESP-SDR](https://github.com/ESPARGOS/esp-sdr).
