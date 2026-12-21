# Plan

## Entschieden (21.12.2026)

- Empfangen wird mit dem eingebauten Funkteil. SI4732 und Si5351 entfallen, damit auch UKW, Kurzwelle und Flugfunk.
- Die Bedienung per Handy über das WLAN des Boards ist Pflicht.
- Gebaut wird mit ESP-IDF statt PlatformIO, auf demselben Commit wie esp-sdr.
- Das Projekt steht unter GPLv3, damit Empfangscode aus esp-sdr übernommen werden kann.

## Schritte

1. **WLAN-Test:** Bleibt das Handy verbunden, während das Board aufnimmt?
2. **Empfang auf dem Display:** Spektrum und Wasserfall auf beiden Boards, Tasten und Touch, Demo-Signal.
3. **Bedienung im Browser:** Wasserfall und Steuerung über WLAN, Captive Portal.
4. **Ausbau:** gespeicherte Einstellungen, Presets, Farbpaletten.

## Der WLAN-Test

esp-sdr schaltet zum Empfang den Sender ab und stimmt das Funkteil selbst ab. Mit einem Access Point geht das nicht. Der Test probiert deshalb zwei schonendere Wege:

| Weg | Was passiert | Sichtbar |
| --- | --- | --- |
| Eigener Kanal | Aufnahme von etwa 51 µs auf dem Kanal des Access Points, ohne umzustimmen | 80 MHz um Kanal 6 |
| Kanalwechsel | Der WLAN-Treiber besucht für 20 ms Kanal 1 oder 13 und kehrt zurück | das ganze 2,4-GHz-Band |

Der analoge Filter dämpft die Ränder des 80-MHz-Ausschnitts.

**Noch nicht enthalten** ist der Empfang außerhalb des WLAN-Bands (etwa 1,85 bis 2,75 GHz). Dafür muss das Funkteil direkt umgestimmt werden, während der Access Point läuft. Dabei darf das Board auf keinen Fall auf der fremden Frequenz senden, denn dort liegen unter anderem Mobilfunkbänder. Das wird erst nach diesem Test und mit eigener Absicherung angegangen.
