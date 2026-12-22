/* English is the text in index.html. German is here, keyed by data-t and data-label. */
const DE = {
 title:'ESP-SDR-Tuner: 2,4-GHz-Empfänger ohne Zusatzhardware',
 navSee:'Was du siehst',
 navFlash:'Flashen',
 h1:'Das Funkgerät steckt schon im ESP32.',
 lead:'ESP-SDR-Tuner zeigt dir, was auf 2,4&nbsp;GHz los ist: als Spektrum und Wasserfall im Browser deines Handys. Ein Board genügt, Zusatzhardware brauchst du nicht.',
 get:'Firmware holen',
 src:'Quellcode ansehen',
 own:'Eigener Kanal',
 hop:'Kanalwechsel',
 modes:'Aufnahmeart',
 tune:'Frequenz einstellen',
 sim:'Simulation zur Veranschaulichung. Zieh die Nadel oder nimm die Pfeiltasten.',
 seeH:'Was im Wasserfall auftaucht',
 seeP:'Jede Zeile ist ein Moment, jede Spalte eine Frequenz. Rot ist stark, Blau ist schwach.',
 wifiH:'WLAN',
 wifiP:'Breite Blöcke von etwa 20&nbsp;MHz. Sie flackern im Takt der Datenpakete und sitzen auf den Kanälen 1 bis 13.',
 btH:'Bluetooth',
 btP:'Schmale Punkte, die von Zeile zu Zeile springen. Geräte mit Bluetooth LE melden sich auf 2402, 2426 und 2480&nbsp;MHz.',
 ovenH:'Mikrowelle',
 ovenP:'Ein breites, wanderndes Band um 2450&nbsp;MHz. Es erscheint nur, solange der Ofen läuft.',
 boardH:'Zwei Boards, eine Firmware',
 boardP:'Beide haben Display und WLAN an Bord. In Schritt 1 bleibt das Display noch dunkel, du siehst alles auf dem Handy.',
 chip:'Chip',
 disp:'Display',
 file:'Datei',
 d1:'1,9 Zoll, 170 × 320',
 d2:'2,8 Zoll, 240 × 320, Touch',
 flashH:'In vier Schritten empfangen',
 flashP:'Das Flashen überschreibt die bisherige Firmware samt gespeicherter Einstellungen.',
 f1:'Datei herunterladen',
 f1p:'Öffne auf GitHub den neuesten Lauf von „Firmware“, lade die Datei für dein Board und entpacke sie. Dafür musst du bei GitHub angemeldet sein.',
 f2:'An Adresse 0x0 flashen',
 f2p:'Zum Beispiel mit esptool:',
 file2:'&lt;Datei&gt;',
 f3:'Mit dem WLAN des Boards verbinden',
 f3p:'Netz <code>ESP-SDR-Tuner</code>, Passwort <code>espsdr2026</code>. Bleib verbunden, auch wenn das Handy „kein Internet“ meldet.',
 f4:'Seite öffnen',
 f4p:'Ruf im Browser <code>http://192.168.4.1</code> auf, wähle „Board“ und tippe auf „Test starten“.',
 planH:'So weit ist das Projekt',
 planP:'Zuerst kommt der WLAN-Test. Er zeigt, ob dein Handy verbunden bleibt, während das Board empfängt.',
 p1:'WLAN-Test',
 p1p:'Kannst du jetzt ausprobieren.',
 p2:'Empfang auf dem Display',
 p2p:'Spektrum und Wasserfall auf beiden Boards, mit Tasten und Touch.',
 p3:'Bedienung im Browser',
 p3p:'Wasserfall und Steuerung über WLAN.',
 p4:'Ausbau',
 p4p:'Gespeicherte Einstellungen, Presets und Farbpaletten.',
 limH:'Was er nicht empfängt',
 limP:'Das eingebaute Funkteil ist für 2,4&nbsp;GHz gemacht.',
 l1:'<b>UKW, Kurzwelle und Flugfunk.</b> Dafür bräuchte es einen zusätzlichen Empfängerchip.',
 l2:'<b>Frequenzen außerhalb des WLAN-Bands.</b> Das ist geplant, braucht aber erst eine eigene Absicherung.',
 l3:'<b>Inhalte von Nachrichten.</b> Du siehst, wo und wann gefunkt wird, nicht was.',
 foot:'Freie Software unter GPL-3.0-or-later. Der Empfangscode beruht auf <a href="https://github.com/ESPARGOS/esp-sdr">ESP-SDR</a>.',
 ch:'nahe WLAN-Kanal'
};
const EN = {ch: 'near Wi-Fi channel'};
const nodes = [...document.querySelectorAll('[data-t]')], labels = [...document.querySelectorAll('[data-label]')];
nodes.forEach(n => EN[n.dataset.t] = n.innerHTML);
labels.forEach(n => EN[n.dataset.label] = n.getAttribute('aria-label'));
let words = EN;
const freq = document.getElementById('freq'), chan = document.getElementById('chan');
const tuner = EspSdrTuner.tuner(document.getElementById('tuner'), (mhz, ch) => { freq.textContent = mhz + ' MHz'; chan.textContent = words.ch + ' ' + ch; });
document.querySelectorAll('[data-signal]').forEach(EspSdrTuner.still);
const modes = [...document.querySelectorAll('.switch button')];
modes.forEach((b, i) => b.onclick = () => { modes.forEach(o => o.setAttribute('aria-pressed', o === b)); tuner.mode(i === 1); });
const langs = [...document.querySelectorAll('[data-lang]')];
function setLang(lang) {
  words = lang === 'de' ? DE : EN;
  document.documentElement.lang = lang;
  nodes.forEach(n => n.innerHTML = words[n.dataset.t]);
  labels.forEach(n => n.setAttribute('aria-label', words[n.dataset.label]));
  langs.forEach(b => b.setAttribute('aria-pressed', b.dataset.lang === lang));
  tuner.refresh();
}
langs.forEach(b => b.onclick = () => { setLang(b.dataset.lang); try { localStorage.setItem('lang', b.dataset.lang); } catch {} });
/* Order: ?lang= in the address, earlier choice, English */
let want = new URLSearchParams(location.search).get('lang');
if (want !== 'de' && want !== 'en') try { want = localStorage.getItem('lang'); } catch {}
if (want === 'de') setLang('de');
