<a href="https://uniquedroid.github.io/ESPSDRTuner/"><img alt="ESP-SDR-Tuner: The radio is already in your ESP32." src="branding/readme-banner.svg" width="100%"></a>

# ESP-SDR-Tuner

A standalone SDR receiver for the LilyGO T-Display S3 and the CYD 2.8". It uses the radio already built into the ESP32 and needs no extra hardware. You control it on the display or from your phone, over the board's own Wi-Fi.

**Website:** [uniquedroid.github.io/ESPSDRTuner](https://uniquedroid.github.io/ESPSDRTuner/)

**Status:** Step 1, the Wi-Fi test. The firmware checks whether the board can capture radio signals while a phone stays connected to its access point. The display stays dark for now. The plan is in [docs/plan.md](docs/plan.md).

## Run the Wi-Fi test

1. Open the [flasher on the website](https://uniquedroid.github.io/ESPSDRTuner/#flash) in Chrome or Edge on a computer and choose "Wi-Fi test".
2. Connect the board over USB and click "Flash the board". This overwrites the previous firmware and its saved settings. The same section has the files for flashing with esptool.
3. Connect your phone to the Wi-Fi network `ESP-SDR-Tuner`, password `espsdr2026`. Stay connected even if the phone reports "no internet".
4. Open `http://192.168.4.1` and tap "Test starten" (start test). The page on the board is in German for now.

## Build it yourself

You need the exact ESP-IDF commit from [.github/workflows/firmware.yml](.github/workflows/firmware.yml).

```sh
idf.py -B build-s3 -DIDF_TARGET=esp32s3 -DSDKCONFIG=build-s3/sdkconfig build
idf.py -B build-cyd -DIDF_TARGET=esp32 -DSDKCONFIG=build-cyd/sdkconfig build
```

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). The receiver code is based on [ESP-SDR](https://github.com/ESPARGOS/esp-sdr).
