ESP-SDR-Tuner macht das Funkteil im ESP32 sichtbar. Die Marke zeigt genau das: Die gefaltete Leiterbahn der Platinenantenne wird zum Spektrum, und eine Tunernadel steht im stärksten Signal.

## Logo

- Nimm `logo.svg` auf hellem und `logo-dark.svg` auf dunklem Grund. Auf `yellow` steht das Zeichen ohne Kachel, wie im Kopf der Webseite.
- Nimm `icon.svg` als App-Symbol und Profilbild. Unter 32 px gilt `favicon.svg`, eine vereinfachte Fassung mit nur einem Ausschlag.
- Die einfarbigen Fassungen sind für Gravur, Stempel, Platinenaufdruck und einfarbige Displays.
- Halte rundum mindestens eine Nadelbreite mal vier frei. Das entspricht etwa einem Viertel der Zeichenhöhe.
- Schreib den Namen immer „ESP-SDR-Tuner“, mit beiden Bindestrichen. Verzerre das Zeichen nicht, färbe die Bahn nicht um und lass die Nadel im höchsten Ausschlag stehen.

## Farbe

- `yellow` ist die Markenfläche und kommt groß: ein ganzer Abschnitt, eine Kachel, der aktuelle Schritt. Es ist das Gelb der CYD-Platine. Darauf stehen nur `on-yellow` und `needle-on-yellow`.
- `needle` gehört allein der Tunernadel. Setz das Rot nicht für Fehler, Knöpfe oder Betonung ein.
- `ground` und `surface` wechseln sich zwischen Abschnitten ab. Text steht in `ink`, Erklärtext in `muted`.
- `fall-0` bis `fall-4` sind die Farbskala des Wasserfalls, exakt wie in der Firmware. Nutze sie nur für Messdaten, nie als Dekoration.

## Schrift

- Saira Wide (`wide`) trägt Überschriften und Messwerte, Saira (`text`) alles andere. Beide sind freie Schriften unter der SIL Open Font License.
- Zahlen an der Frequenzskala und bei Messwerten laufen mit Tabellenziffern, damit nichts springt.
- Schreib Überschriften in normaler Groß- und Kleinschreibung. Heb keine einzelnen Wörter farbig hervor.

## Form und Aufbau

- Das wichtigste Element ist der Tuner: Spektrum als Linie auf Gelb, darunter Skala und Wasserfall, durchzogen von der Nadel. Er läuft über die volle Breite und kommt pro Seite einmal vor.
- Alles andere bleibt ruhig: linksbündig, ohne Schatten und ohne Verläufe. Listen trennt eine 2 px starke Linie in `line`.
- Knöpfe und Code haben `radius-sm`. Knöpfe sind mindestens 44 px hoch.
- Der Fokusring ist 3 px stark, in `focus` und mit 3 px Abstand. Auf Gelb nimmt er `on-yellow`.
- Nur der Wasserfall bewegt sich von selbst. Bei „Bewegung reduzieren“ steht er still, die Nadel lässt sich weiter ziehen.

## Sprache

- Sprich die Leute mit „du“ an und sag, was sie sehen oder tun: „Zieh die Nadel“, „Datei herunterladen“.
- Sag offen, was nicht geht. „Tuner“ klingt nach Radio, deshalb steht auf der Seite, dass UKW, Kurzwelle und Flugfunk nicht empfangen werden.
- Kennzeichne simulierte Wasserfälle immer als Simulation.
- Ein Knopf behält überall denselben Namen: „Firmware holen“.

## Symbole

Es gibt kein Symbolset. Boards werden als einfache Umrisse in echten Farben gezeichnet, mit dunklem Display, solange die Firmware es nicht nutzt.

## Dateien in diesem Ordner

| Pfad | Inhalt |
| --- | --- |
| `logo/` | Logo, Zeichen, App-Symbol und Favicon als SVG, dazu PNGs in `logo/png/` |
| `website/` | Webseite, Deutsch und Englisch, ohne Build-Schritt und ohne fremde Server. `index.html` direkt öffnen. |
| `tokens.json` | Farben, Schriftgrößen und Abstände als Daten. `website/tokens.css` enthält Farben, Abstände, Radien und Schriften daraus. |
| `strategie.md` | Für wen die Seite ist und was sie leisten soll |
| `readme-banner.svg` | Kopfbild für das README auf GitHub |
| `website/social-preview.png` | Vorschaubild für GitHub und Messenger, 1280 × 640 |

## Webseite

Adresse: [uniquedroid.github.io/esp-sdr-tuner](https://uniquedroid.github.io/esp-sdr-tuner/). Der Workflow `.github/workflows/pages.yml` veröffentlicht `branding/website/` bei jeder Änderung auf `main`.

Einmalig in GitHub nötig:

1. Repo in `esp-sdr-tuner` umbenennen, denn der Repo-Name bestimmt die Adresse.
2. **Settings → Pages → Source: „GitHub Actions“** wählen.
3. Unter **Actions** den Workflow „Website (GitHub Pages)“ mit **Run workflow** starten.

Zieht die Seite um, ändern sich `canonical`, `og:url` und `og:image` in `website/index.html`. Unter einer Open-Domains-Adresse gehört deren Hinweis in die letzte Footer-Zeile.
