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
 boardP:'Beide haben Display und WLAN an Bord. Im WLAN-Test bleibt das Display noch dunkel, du siehst alles auf dem Handy.',
 chip:'Chip',
 disp:'Display',
 file:'Datei',
 d1:'1,9 Zoll, 170 × 320',
 d2:'2,8 Zoll, 240 × 320, Touch',
 flashH:'In vier Schritten empfangen',
 flashP:'Das Flashen überschreibt die bisherige Firmware samt gespeicherter Einstellungen.',
 f1:'Firmware wählen',
 fws:'Firmware',
 fwTest:'WLAN-Test',
 fwNew:'Vorschau',
 fwTestP:'Fang hiermit an. Er prüft, ob dein Handy verbunden bleibt, während das Board empfängt. Das Display bleibt dunkel.',
 fwNewP:'Die neue Oberfläche im Browser und auf dem Display, mit Rekorder und Signalliste. Auf echten Boards ist sie noch nicht ausprobiert.',
 f2:'Board flashen',
 f2p:'Schließ das Board mit einem USB-Datenkabel an und beende andere Programme, die darauf zugreifen. Wähl dann im Browserfenster den Anschluss. Klick im englischen Dialog auf „Install“. Die Seite erkennt, welches der beiden Boards es ist.',
 flashB:'Board flashen',
 noSerial:'Dieser Browser kann keine Boards flashen. Öffne die Seite in Chrome oder Edge am Computer oder nimm die Dateien unten.',
 noHttps:'Flashen geht nur, wenn die Seite über HTTPS geöffnet ist.',
 helpH:'Das Board wird nicht gefunden',
 helpP:'Halte die BOOT-Taste gedrückt, während du das USB-Kabel einsteckst, und versuch es noch einmal. Beim T-Display S3 ist das die Taste an GPIO&nbsp;0. Für das CYD braucht dein Computer eventuell den CH340-Treiber.',
 fileH:'Lieber mit esptool flashen',
 fileP:'Lade die Datei für dein Board:',
 file2:'&lt;Datei&gt;',
 f3:'Mit dem WLAN des Boards verbinden',
 f3p:'Netz <code>ESP-SDR-Tuner</code>, Passwort <code>espsdr2026</code>. Bleib verbunden, auch wenn das Handy „kein Internet“ meldet.',
 f4:'Seite öffnen',
 f4p:'Ruf im Browser <code>http://192.168.4.1</code> auf. Im WLAN-Test tippst du auf „Test starten“. In der Vorschau beginnt der Empfang von selbst.',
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
const modes = [...document.querySelectorAll('.under .switch button')];
modes.forEach((b, i) => b.onclick = () => { modes.forEach(o => o.setAttribute('aria-pressed', o === b)); tuner.mode(i === 1); });
/* Flasher: the chosen firmware decides the manifest, the description and the download links */
const picks = [...document.querySelectorAll('[data-fw]')];
picks.forEach(b => b.onclick = () => {
  const dir = 'firmware/' + b.dataset.fw + '/';
  picks.forEach(o => o.setAttribute('aria-pressed', o === b));
  document.querySelectorAll('[data-about]').forEach(p => p.hidden = p.dataset.about !== b.dataset.fw);
  document.getElementById('flasher').setAttribute('manifest', dir + 'manifest.json');
  document.querySelectorAll('[data-file]').forEach(a => a.href = dir + 'esp-sdr-tuner-' + a.dataset.file + '.bin');
});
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
