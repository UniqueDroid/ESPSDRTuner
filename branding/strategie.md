# Strategie

Grundlage sind README, Plan und Firmware im Repo. Es gab keine Nutzerinterviews. Zielgruppe und Annahmen sind deshalb Vermutungen, die sich erst zeigen müssen.

## Für wen

Leute, die mit ESP32-Boards basteln und oft schon ein T-Display S3 oder CYD besitzen. Sie können flashen, haben aber meist kein Funkmessgerät.

## Die Aufgabe

„Wenn mein WLAN oder Bluetooth spinnt oder ich einfach neugierig bin, will ich sehen, was auf 2,4 GHz los ist, ohne ein Messgerät zu kaufen.“

## Was sie sonst nehmen würden

| Alternative | Was fehlt |
| --- | --- |
| WLAN-Analyse-App | Zeigt Netze, aber kein rohes Spektrum. Bluetooth und Mikrowelle bleiben unsichtbar. |
| Scanner mit nRF24-Modul | Braucht ein zusätzliches Modul und Verkabelung. |
| Üblicher RTL-SDR-Stick | Reicht nicht bis 2,4 GHz und braucht einen Rechner. |
| Spektrumanalysator | Misst genauer, ist aber ein eigenes Gerät. |

Die Einordnung beruht auf allgemeinem Fachwissen, nicht auf einer Marktrecherche.

## Das Versprechen

Das Funkgerät steckt schon im ESP32. Daraus folgt der Aufbau der Seite:

1. **Zeigen statt erklären:** Der Tuner steht im ersten Bildschirm und lässt sich ziehen.
2. **Verstehen:** So sehen WLAN, Bluetooth und Mikrowelle aus.
3. **Passt mein Board?** Zwei Boards, je eine Datei.
4. **Loslegen:** vier Schritte bis zum ersten eigenen Wasserfall.
5. **Ehrlich bleiben:** Stand des Projekts und was nicht empfangen wird.

## Riskante Annahmen

| Annahme | Woran wir es merken |
| --- | --- |
| Das Handy bleibt während der Aufnahme verbunden. | Ergebnis des WLAN-Tests. Scheitert er, muss die Seite neu gedacht werden. |
| „Tuner“ wird nicht als Radio missverstanden. | Fragen nach UKW in den Issues. |
| Leute kommen durch die Anleitung. | Testergebnisse aus Issues. Die GitHub-Anmeldung für den Download ist die größte Hürde. |

## Erfolg

Die wichtigste Zahl ist, wie viele Leute einen eigenen Wasserfall sehen. Messbar ist sie über gemeldete Testergebnisse, denn die Seite sammelt keine Daten.

Nächster sinnvoller Schritt: die Firmware als GitHub-Release anbieten. Dann entfällt die Anmeldung vor dem Download.
