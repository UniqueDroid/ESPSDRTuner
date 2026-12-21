const EN = {
 title:'ESP-SDR-Tuner: 2.4 GHz receiver without extra hardware', navSee:'What you see', navFlash:'Flash it',
 h1:'The radio is already in your ESP32.',
 lead:'ESP-SDR-Tuner shows you what is happening on 2.4&nbsp;GHz: a spectrum and a waterfall in your phone’s browser. All it takes is one board, with no extra hardware.',
 get:'Get the firmware', src:'View source', own:'Own channel', hop:'Channel hopping', modes:'Capture mode', tune:'Tune the frequency',
 sim:'Simulation for illustration. Drag the needle, or use the arrow keys.',
 seeH:'What shows up in the waterfall', seeP:'Every row is a moment in time and every column a frequency. Red is strong, blue is weak.',
 wifiH:'Wi-Fi', wifiP:'Wide blocks of about 20&nbsp;MHz. They flicker with the data packets and sit on channels 1 to 13.',
 btH:'Bluetooth', btP:'Narrow dots that jump from row to row. Bluetooth LE devices announce themselves on 2402, 2426 and 2480&nbsp;MHz.',
 ovenH:'Microwave oven', ovenP:'A wide, drifting band around 2450&nbsp;MHz that only appears while the oven is running.',
 boardH:'Two boards, one firmware', boardP:'Both have a display and Wi-Fi built in. In step 1 the display stays dark and you see everything on your phone.',
 chip:'Chip', disp:'Display', file:'File', d1:'1.9 inch, 170 × 320', d2:'2.8 inch, 240 × 320, touch',
 flashH:'Receiving in four steps', flashP:'Flashing overwrites the previous firmware and its saved settings.',
 f1:'Download the file', f1p:'Open the latest “Firmware” run on GitHub, then download and unzip the file for your board. This requires a GitHub login.',
 f2:'Flash it to address 0x0', f2p:'For example with esptool:', file2:'&lt;file&gt;',
 f3:'Join the board’s Wi-Fi', f3p:'Network <code>ESP-SDR-Tuner</code>, password <code>espsdr2026</code>. Stay connected even if your phone reports “no internet”.',
 f4:'Open the page', f4p:'Go to <code>http://192.168.4.1</code> in your browser and tap “Test starten” (start test).',
 planH:'Where the project stands', planP:'The Wi-Fi test comes first. It shows whether your phone stays connected while the board is receiving.',
 p1:'Wi-Fi test', p1p:'You can try this now.', p2:'Reception on the display', p2p:'Spectrum and waterfall on both boards, with buttons and touch.',
 p3:'Control in the browser', p3p:'Waterfall and controls over Wi-Fi.', p4:'Extras', p4p:'Saved settings, presets and colour palettes.',
 limH:'What it can’t receive', limP:'The built-in radio is made for 2.4&nbsp;GHz.',
 l1:'<b>FM, shortwave and airband.</b> These would need an additional receiver chip.', l2:'<b>Frequencies outside the Wi-Fi band.</b> This is planned, but needs its own safeguards first.', l3:'<b>Message contents.</b> You see where and when something transmits, not what it says.',
 foot:'Free software under GPL-3.0-or-later. The receiver code is based on <a href="https://github.com/ESPARGOS/esp-sdr">ESP-SDR</a>.', ch:'near Wi-Fi channel'
};
const nodes = [...document.querySelectorAll('[data-t]')], DE = {ch: 'nahe WLAN-Kanal'};
nodes.forEach(n => DE[n.dataset.t] = n.innerHTML);
const labels = [...document.querySelectorAll('[data-label]')];
labels.forEach(n => DE[n.dataset.label] = n.getAttribute('aria-label'));
let lang = 'de';
const freq = document.getElementById('freq'), chan = document.getElementById('chan');
const t = EspSdrTuner.tuner(document.getElementById('tuner'), (m, c) => { freq.textContent = m + ' MHz'; chan.textContent = (lang === 'de' ? DE : EN).ch + ' ' + c; });
document.querySelectorAll('[data-signal]').forEach(EspSdrTuner.still);
const modes = [...document.querySelectorAll('.switch button')];
modes.forEach((b, i) => b.onclick = () => { modes.forEach(o => o.setAttribute('aria-pressed', o === b)); t.mode(i === 1); });
const btn = document.getElementById('lang');
function setLang(l) {
  lang = l; const d = l === 'de' ? DE : EN;
  document.documentElement.lang = l;
  nodes.forEach(n => n.innerHTML = d[n.dataset.t]);
  labels.forEach(n => n.setAttribute('aria-label', d[n.dataset.label]));
  btn.textContent = l === 'de' ? 'English' : 'Deutsch'; btn.lang = l === 'de' ? 'en' : 'de';
  t.refresh();
}
btn.onclick = () => { const l = lang === 'de' ? 'en' : 'de'; setLang(l); try { localStorage.setItem('lang', l); } catch {} };
let want; try { want = localStorage.getItem('lang'); } catch {}
if ((want || (navigator.language.startsWith('de') ? 'de' : 'en')) === 'en') setLang('en');
