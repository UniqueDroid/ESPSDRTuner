<a href="https://uniquedroid.github.io/esp-sdr-tuner/"><img alt="ESP-SDR-Tuner: Das Funkgerät steckt schon im ESP32." src="branding/readme-banner.png" width="100%"></a>

# ESP-SDR-Tuner

Ein eigenständiger SDR-Empfänger für das LilyGO T-Display S3 und das CYD 2.8". Er nutzt das Funkteil, das im ESP32 schon steckt, und braucht keine Zusatzhardware. Bedient wird er am Display und per Handy über das eigene WLAN des Boards.

**Webseite:** [uniquedroid.github.io/esp-sdr-tuner](https://uniquedroid.github.io/esp-sdr-tuner/)

**Stand:** Schritt 1, der WLAN-Test. Die Firmware prüft, ob das Board Funksignale aufnehmen kann, während ein Handy über den Access Point verbunden bleibt. Das Display bleibt dabei noch dunkel. Der Plan steht in [docs/plan.md](docs/plan.md).

## WLAN-Test ausführen

1. Lade unter „Actions“ beim neuesten Lauf von „Firmware“ die Datei für dein Board herunter und entpacke sie: `t-display-s3` oder `cyd-28`.
2. Flashe die `.bin` an Adresse `0x0`, zum Beispiel mit `esptool write-flash 0x0 <Datei>.bin`. Das überschreibt die bisherige Firmware samt gespeicherter Einstellungen.
3. Verbinde das Handy mit dem WLAN `ESP-SDR-Tuner`, Passwort `espsdr2026`. Bleib verbunden, auch wenn das Handy „kein Internet“ meldet.
4. Öffne `http://192.168.4.1` und tippe auf „Test starten“.

## Selbst bauen

Nötig ist genau der ESP-IDF-Commit aus [.github/workflows/firmware.yml](.github/workflows/firmware.yml).

```sh
idf.py -B build-s3 -DIDF_TARGET=esp32s3 -DSDKCONFIG=build-s3/sdkconfig build
idf.py -B build-cyd -DIDF_TARGET=esp32 -DSDKCONFIG=build-cyd/sdkconfig build
```

## Lizenz

GPL-3.0-or-later, siehe [LICENSE](LICENSE). Der Empfangscode beruht auf [ESP-SDR](https://github.com/ESPARGOS/esp-sdr).
