#pragma once
#include <pgmspace.h>

// clang-format off
static const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Alphadisplay</title>
<style>
:root{color-scheme:light dark;--bg:#f3f1ec;--card:#fffdf9;--ink:#25211c;--dim:#6d665c;--line:#dcd6ca;--acc:#b8430f}
@media(prefers-color-scheme:dark){:root{--bg:#171513;--card:#211e1b;--ink:#efe9df;--dim:#a49b8e;--line:#3a352f;--acc:#ff8a4c}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.45 system-ui,sans-serif}
main{max-width:34rem;margin:0 auto;padding:1.25rem 1rem 3rem}
h1{font-size:1.35rem;margin:0}
header{display:flex;justify-content:space-between;align-items:center}header select{width:auto}
h2{font-size:1rem;margin:0 0 .75rem}
#top{display:flex;align-items:center;gap:1rem;margin:.15rem 0 .5rem}
#now{color:var(--dim);margin:0;min-width:0;overflow-wrap:anywhere}
#cover{width:7.5rem;height:7.5rem;object-fit:cover;border-radius:8px;flex:none;margin:.5rem 0}
progress{width:100%;height:8px;accent-color:var(--acc)}
#time{color:var(--dim);font-size:.9rem;font-variant-numeric:tabular-nums}
#player{margin-bottom:1.25rem}
.days{display:flex;margin:.5rem 0 .75rem}
.days label{flex:1;text-align:center;font-size:.9rem;color:var(--dim)}
.days input{display:block;margin:.2rem auto 0}
input[type=file]{font:inherit;max-width:100%;min-height:44px;padding:.5rem 0}
[hidden]{display:none!important}
section{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:1rem;margin-bottom:1rem}
label.row{display:flex;justify-content:space-between;align-items:center;gap:1rem;min-height:44px}
input[type=checkbox]{width:22px;height:22px;accent-color:var(--acc);flex:none}
input[type=range]{width:100%;height:44px;accent-color:var(--acc);margin:0}
input[type=time],input[type=text],input[type=password],select{width:100%;font:inherit;color:inherit;background:var(--bg);border:1px solid var(--line);border-radius:8px;padding:.6rem .7rem;min-height:44px}
label.row input[type=time],label.row select{width:auto;margin:.2rem 0}
label.field{display:block;margin-bottom:.75rem}
label.field span{display:block;color:var(--dim);font-size:.9rem;margin-bottom:.25rem}
button{font:inherit;font-weight:600;min-height:44px;padding:.5rem 1rem;border-radius:8px;border:1px solid var(--line);background:transparent;color:inherit;cursor:pointer}
button.main{background:var(--acc);border-color:var(--acc);color:var(--card)}
.btns{display:flex;flex-wrap:wrap;gap:.6rem;margin-top:.75rem}
.gap{margin:0 0 .75rem}
.err{color:var(--acc);font-weight:600;margin:0 0 .75rem}
.hint{color:var(--dim);font-size:.9rem;margin:.5rem 0 0}
:focus-visible{outline:2px solid var(--acc);outline-offset:2px}
#msg{position:fixed;left:50%;bottom:1rem;transform:translateX(-50%);background:var(--ink);color:var(--bg);padding:.6rem 1rem;border-radius:8px;max-width:92vw}
#msg:empty{display:none}
</style></head><body><main>
<header><h1>Alphadisplay</h1><select id="german" aria-label="Language"><option value="0">English</option><option value="1">Deutsch</option></select></header><div id="top"><img id="cover" alt="Cover" hidden><p id="now">Connecting …</p></div>
<div id="player" hidden><div id="track"><progress id="bar" max="1" value="0" aria-label="Track position"></progress><span id="time"></span></div>
<div class="btns"><button data-do="previoustrack">Previous</button><button id="pp">Play</button><button data-do="nexttrack">Next</button></div></div>

<section id="ring" hidden><h2 id="ringt">Alarm</h2>
<div class="btns"><button class="main" data-do="alarmstop">Stop</button><button id="snooze" data-do="alarmsnooze">Snooze 9 minutes</button></div></section>

<section><h2>Brightness</h2>
<input id="brightness" type="range" min="5" max="255" aria-label="Brightness">
<p class="hint gap">If the display flickers, the power supply is too weak. Turn it down again.</p>
<label class="field"><span>Blue LED on the board</span><input id="led" type="range" min="0" max="100"></label></section>

<section><h2>Visuals during playback</h2>
<label class="row">Bars<input type="checkbox" data-v="0"></label>
<label class="row">Mirrored<input type="checkbox" data-v="1"></label>
<label class="row">Waveform<input type="checkbox" data-v="2"></label>
<label class="row">Dancing peaks<input type="checkbox" data-v="3"></label>
<label class="row">Bass rings<input type="checkbox" data-v="4"></label>
<label class="row">Level meter<input type="checkbox" data-v="5"></label>
<label class="row">Waterfall<input type="checkbox" data-v="6"></label>
<label class="row">Fireworks<input type="checkbox" data-v="7"></label>
<label class="row">Change every<select id="change"><option value="15">15 seconds</option><option value="30">30 seconds</option><option value="60">1 minute</option><option value="180">3 minutes</option><option value="600">10 minutes</option></select></label>
<label class="row">Show title on new track<input type="checkbox" id="title"></label>
<label class="row">Flip titles like a departure board<input type="checkbox" id="flap"></label>
<label class="row">Show volume changes<input type="checkbox" id="volume"></label>
<div class="btns"><button id="next">Next visual</button></div></section>

<section><h2>Without music</h2>
<label class="row">Show clock<input type="checkbox" id="clock"></label>
<form id="tf"><label class="field"><span>Ticker text</span><input type="text" id="ticker" maxlength="100" autocomplete="off"></label>
<div class="btns"><button class="main">Save</button><button type="button" id="show">Show now</button></div></form>
<p class="hint">Shown below the clock. “Show now” runs it across the display once, even during playback.</p></section>

<section><h2>Weather</h2>
<p class="hint gap" id="wnow"></p>
<label class="row">Show weather<input type="checkbox" id="weather"></label>
<form id="pf"><label class="field"><span>Place</span><input type="text" id="place" maxlength="60" required autocomplete="off"></label>
<div class="btns"><button class="main">Search</button><button type="button" id="wshow">Show now</button></div></form>
<div class="btns" id="places"></div>
<p class="hint">Takes turns with the clock and the screensavers when no music plays. Data by open-meteo.com.</p></section>

<section><h2>News</h2>
<p class="hint gap" id="nnow"></p>
<label class="row">Show headlines<input type="checkbox" id="news"></label>
<label class="field"><span>Scroll speed</span><input id="newsRow" type="range" min="400" max="3000" step="100"></label>
<div class="btns"><button id="nshow">Show now</button></div>
<p class="hint">German headlines of ZEIT ONLINE, five at a time. They take turns with the clock, the weather and the screensavers when no music plays.</p></section>

<section><h2>Message</h2>
<form id="mf"><label class="field"><span>Text</span><input type="text" id="mt" maxlength="100" required autocomplete="off"></label>
<button>Send</button></form>
<p class="hint">Runs across the display once and is not saved.</p></section>

<section><h2>Alarm</h2>
<label class="row">Alarm on<input type="checkbox" id="alarm"></label>
<label class="row">Time<input type="time" id="alarmTime" required></label>
<div class="days" id="days"></div>
<label class="field"><span>Volume</span><input id="alarmVolume" type="range" min="1" max="100"></label>
<div class="btns"><button data-do="alarmtest">Try it</button></div>
<p class="hint">Stops after 5 minutes, when you start music or with the button on this page. While music plays, it only shows on the display.</p></section>

<section><h2>Screensavers</h2>
<label class="row">Matrix rain<input type="checkbox" data-s="0"></label>
<label class="row">Starfield<input type="checkbox" data-s="1"></label>
<label class="row">Snake<input type="checkbox" data-s="2"></label>
<label class="row">Fire<input type="checkbox" data-s="3"></label>
<label class="row">Game of Life<input type="checkbox" data-s="4"></label>
<label class="row">Big clock<input type="checkbox" data-s="5"></label>
<label class="row">ASCII art<input type="checkbox" data-s="6"></label>
<div class="btns"><button id="saver">Next screensaver</button></div>
<p class="hint">Without music, the clock, the weather, the news and the screensavers take turns.</p></section>

<section><h2>Night</h2>
<label class="row">At night<select id="night"><option value="0">No change</option><option value="1">Dimmed</option><option value="2">Off without music</option></select></label>
<label class="row">From<input type="time" id="nightFrom" required></label>
<label class="row">To<input type="time" id="nightTo" required></label>
<label class="field"><span>Night brightness</span><input id="nightBrightness" type="range" min="5" max="255"></label></section>

<section><h2>WiFi</h2><p class="hint gap" id="signal"></p><p id="werr" class="err" hidden></p><form id="wf">
<label class="field"><span>Networks in range</span><select id="nets"><option value="">Searching …</option></select></label>
<div class="btns gap"><button type="button" id="scan">Search again</button></div>
<label class="field"><span>Network name</span><input type="text" id="ssid" maxlength="32" required autocapitalize="off" autocorrect="off" spellcheck="false"></label>
<label class="field"><span>Password</span><input type="password" id="pass" maxlength="63" autocomplete="off"></label>
<button class="main">Connect</button></form>
<p class="hint">2.4 GHz only. Stop the music first. The display shows the progress and then the new address. If it fails, the setup network comes back.</p></section>

<section><h2>Firmware</h2>
<p class="hint" id="version"></p><p class="err" id="uerr" hidden></p>
<form id="uf"><input type="file" id="file" accept=".bin" required aria-label="Firmware file">
<progress id="up" max="100" value="0" hidden aria-label="Upload"></progress>
<button id="ub">Update</button></form>
<p class="hint">Use the file firmware.bin. If the new version does not start properly, the previous one comes back by itself.</p></section>
</main><div id="msg" role="status"></div>
<script>
const $=i=>document.getElementById(i),boxes=[...document.querySelectorAll('[data-v]')],savers=[...document.querySelectorAll('[data-s]')],
 two=n=>String(n).padStart(2,'0'),clock=m=>two(m/60|0)+':'+two(m%60),mins=t=>t.split(':').reduce((a,b)=>a*60+ +b,0);
let mt,first=true,playing=false,pos=0,dur=0,busy=false,shown=0,want=null,until=0,name='',L=0,heads=0;
$('days').innerHTML=['Mon','Tue','Wed','Thu','Fri','Sat','Sun'].map(d=>'<label>'+d+'<input type="checkbox"></label>').join('');
const days=[...document.querySelectorAll('#days input')];
// The English texts are the keys
const D={"Previous":"Zurück",
"Play":"Abspielen",
"Pause":"Pause",
"Next":"Weiter",
"Alarm":"Wecker",
"Stop":"Aus",
"Snooze 9 minutes":"9 Minuten schlummern",
"Brightness":"Helligkeit",
"If the display flickers, the power supply is too weak. Turn it down again.":"Wenn die Anzeige flackert, ist das Netzteil zu schwach. Dann wieder dunkler stellen.",
"Blue LED on the board":"Blaue LED auf der Platine",
"Visuals during playback":"Effekte bei Musik",
"Bars":"Balken",
"Mirrored":"Gespiegelt",
"Waveform":"Wellenform",
"Dancing peaks":"Tanzende Spitzen",
"Bass rings":"Bassringe",
"Level meter":"Pegelanzeige",
"Waterfall":"Wasserfall",
"Fireworks":"Feuerwerk",
"Change every":"Wechsel alle",
"15 seconds":"15 Sekunden",
"30 seconds":"30 Sekunden",
"1 minute":"1 Minute",
"3 minutes":"3 Minuten",
"10 minutes":"10 Minuten",
"seconds":"Sekunden",
"Show title on new track":"Titel bei neuem Lied zeigen",
"Flip titles like a departure board":"Titel wie auf einer Abfahrtstafel umblättern",
"Show volume changes":"Lautstärkeänderungen zeigen",
"Next visual":"Nächster Effekt",
"Without music":"Ohne Musik",
"Show clock":"Uhr zeigen",
"Ticker text":"Lauftext",
"Save":"Speichern",
"Show now":"Jetzt zeigen",
"Shown below the clock. “Show now” runs it across the display once, even during playback.":"Steht unter der Uhr. „Jetzt zeigen“ lässt ihn einmal durchlaufen, auch während Musik spielt.",
"Weather":"Wetter",
"Show weather":"Wetter zeigen",
"Place":"Ort",
"Search":"Suchen",
"Takes turns with the clock and the screensavers when no music plays. Data by open-meteo.com.":"Wechselt sich ohne Musik mit den anderen Anzeigen ab. Daten von open-meteo.com.",
"News":"Nachrichten",
"Scroll speed":"Scrollgeschwindigkeit",
"Show headlines":"Schlagzeilen zeigen",
"German headlines of ZEIT ONLINE, five at a time. They take turns with the clock, the weather and the screensavers when no music plays.":"Schlagzeilen von ZEIT ONLINE, immer fünf auf einmal. Sie wechseln sich ohne Musik mit Uhr, Wetter und Bildschirmschonern ab.",
"Message":"Nachricht",
"Text":"Text",
"Send":"Senden",
"Runs across the display once and is not saved.":"Läuft einmal über die Anzeige und wird nicht gespeichert.",
"Alarm on":"Wecker an",
"Time":"Uhrzeit",
"Volume":"Lautstärke",
"Try it":"Ausprobieren",
"Stops after 5 minutes, when you start music or with the button on this page. While music plays, it only shows on the display.":"Geht nach 5 Minuten aus, wenn du Musik startest oder über den Knopf auf dieser Seite. Während Musik spielt, erscheint er nur auf der Anzeige.",
"Screensavers":"Bildschirmschoner",
"Matrix rain":"Matrix-Regen",
"Starfield":"Sternenflug",
"Fire":"Feuer",
"Big clock":"Große Uhr",
"ASCII art":"ASCII-Art",
"Next screensaver":"Nächster Bildschirmschoner",
"Without music, the clock, the weather, the news and the screensavers take turns.":"Ohne Musik wechseln sich Uhr, Wetter, Nachrichten und Bildschirmschoner ab.",
"Night":"Nacht",
"At night":"Nachts",
"No change":"Keine Änderung",
"Dimmed":"Gedimmt",
"Off without music":"Aus ohne Musik",
"From":"Von",
"To":"Bis",
"Night brightness":"Helligkeit nachts",
"WiFi":"WLAN",
"Networks in range":"Netzwerke in der Nähe",
"Searching …":"Suche läuft …",
"Search again":"Nochmal suchen",
"Network name":"Netzwerkname",
"Password":"Passwort",
"Connect":"Verbinden",
"2.4 GHz only. Stop the music first. The display shows the progress and then the new address. If it fails, the setup network comes back.":"Nur 2,4 GHz. Erst die Musik stoppen. Die Anzeige zeigt den Fortschritt und dann die neue Adresse. Klappt es nicht, kommt das Einrichtungsnetz zurück.",
"Update":"Aktualisieren",
"Firmware file":"Firmware-Datei",
"Upload":"Hochladen",
"Use the file firmware.bin. If the new version does not start properly, the previous one comes back by itself.":"Nimm die Datei firmware.bin. Startet die neue Version nicht richtig, kommt die vorherige von selbst zurück.",
"Track position":"Position im Titel",
"Connecting …":"Verbinde …",
"Language":"Sprache",
"Mon":"Mo",
"Tue":"Di",
"Wed":"Mi",
"Thu":"Do",
"Fri":"Fr",
"Sat":"Sa",
"Sun":"So",
"Alarm: snoozing":"Wecker: schlummert",
"Alarm: ringing":"Wecker klingelt",
"strong":"stark",
"medium":"mittel",
"weak":"schwach",
", open":", offen",
"Installed: ":"Installiert: ",
" (being checked)":" (wird geprüft)",
"The last update did not start properly. The previous version is active.":"Das letzte Update ist nicht richtig gestartet. Die vorherige Version ist aktiv.",
" (paused)":" (Pause)",
"Playing":"Musik läuft",
"Connected, not playing":"Verbunden, keine Musik",
"No Bluetooth device connected":"Kein Bluetooth-Gerät verbunden",
": not loaded yet":": noch nicht geladen",
"Search for your place first.":"Suche zuerst deinen Ort.",
" headlines loaded":" Schlagzeilen geladen",
"Not loaded yet":"Noch nicht geladen",
"The saved network was not found. Check the name; 5 GHz networks do not work.":"Das gespeicherte Netzwerk wurde nicht gefunden. Prüfe den Namen; Netze mit 5 GHz gehen nicht.",
"Connecting failed. Please check the password.":"Verbinden fehlgeschlagen. Bitte prüfe das Passwort.",
"Connecting to the router failed.":"Die Verbindung zum Router ist fehlgeschlagen.",
"Cannot reach the device":"Gerät nicht erreichbar",
"Not saved: ":"Nicht gespeichert: ",
"Error: ":"Fehler: ",
"At least one visual has to stay on":"Mindestens ein Effekt muss an bleiben",
"No place found":"Kein Ort gefunden",
"The search needs an internet connection":"Die Suche braucht eine Internetverbindung",
"Stop the music first":"Bitte erst die Musik stoppen",
"The weather is turned off":"Das Wetter ist ausgeschaltet",
"There is no weather yet":"Es gibt noch kein Wetter",
"The news are turned off":"Die Nachrichten sind ausgeschaltet",
"There are no news yet":"Es gibt noch keine Nachrichten",
"Sent":"Gesendet",
"Sent, now installing …":"Gesendet, wird jetzt installiert …",
"The connection was lost, nothing was changed":"Die Verbindung ist abgebrochen, es wurde nichts geändert",
"Installed. The device restarts now.":"Installiert. Das Gerät startet jetzt neu.",
"Ticker text saved":"Lauftext gespeichert",
"Saved. Watch the display, this page will lose its connection.":"Gespeichert. Schau auf die Anzeige, diese Seite verliert gleich die Verbindung.",
"Choose a network":"Netzwerk auswählen",
"No networks found":"Keine Netzwerke gefunden"};
const t=x=>L&&D[x]||x,power=n=>' ('+t(n>-60?'strong':n>-75?'medium':'weak')+')',texts=[],labels=[...document.querySelectorAll('[aria-label]')].map(e=>[e,e.ariaLabel]);
for(const w=document.createTreeWalker(document.querySelector('main'),4);w.nextNode();){const x=w.currentNode.data.trim();if(D[x])texts.push([w.currentNode,x])}
function language(l){if(l==L)return;L=l;$('german').value=l;document.documentElement.lang=l?'de':'en';texts.forEach(([n,x])=>n.data=t(x));labels.forEach(([e,x])=>e.ariaLabel=t(x));try{localStorage.german=l}catch(e){}}
try{language(+localStorage.german||0)}catch(e){}
function say(x){$('msg').textContent=t(x);clearTimeout(mt);mt=setTimeout(()=>$('msg').textContent='',4000)}
async function post(u,d){const r=await fetch(u,{method:'POST',headers:{'X-Alphadisplay':'1'},body:new URLSearchParams(d)});if(!r.ok)throw Error(await r.text());return r}
async function set(d){try{fill(await(await post('/api/set',d)).json())}catch(e){say(t('Not saved: ')+e.message)}}
function put(e,v){if(document.activeElement!==e)e.value=v}
const at=n=>(n>=3600?(n/3600|0)+':'+two(n/60%60|0):(n/60|0))+':'+two(n%60|0);
function track(){$('bar').value=dur?pos/dur:0;$('bar').hidden=!dur;$('time').textContent=dur?at(pos)+' / '+at(dur):at(pos)}
function buttons(){$('pp').textContent=t(playing?'Pause':'Play')}
function fill(s){
 language(+s.german);
 // After a key press, show the expected state until the phone confirms it
 if(want!==null){if(s.playing==want||!s.bt||Date.now()>until)want=null;else s.playing=want}
 playing=s.playing;buttons();$('player').hidden=!s.bt;
 $('track').hidden=s.position===undefined;pos=s.position||0;dur=s.duration||0;track();
 $('ring').hidden=!s.alarmState;$('ringt').textContent=t(s.alarmState==2?'Alarm: snoozing':'Alarm: ringing');$('snooze').hidden=s.alarmState==2;
 $('alarm').checked=s.alarm;put($('alarmVolume'),s.alarmVolume);days.forEach((b,i)=>b.checked=s.alarmDays>>i&1);
 $('signal').textContent=s.signal?'Signal: '+s.signal+' dBm'+power(s.signal):'';
 $('version').textContent=t('Installed: ')+s.version+(s.trial?t(' (being checked)'):'');
 $('uerr').textContent=s.rolledBack?t('The last update did not start properly. The previous version is active.'):'';$('uerr').hidden=!s.rolledBack;
 if(s.cover!=shown){shown=s.cover;if(shown)$('cover').src='/api/cover?v='+shown;else $('cover').hidden=true}
 name=s.bt&&s.track?s.track+(s.artist?' – '+s.artist:''):'';
 $('now').textContent=name?name+(playing?'':t(' (paused)')):t(playing?'Playing':s.bt?'Connected, not playing':'No Bluetooth device connected');
 put($('brightness'),s.brightness);boxes.forEach(b=>b.checked=s.visuals>>b.dataset.v&1);
 if(![...$('change').options].some(o=>o.value==s.change))$('change').add(new Option(s.change+' '+t('seconds'),s.change));
 put($('change'),s.change);$('title').checked=s.title;$('clock').checked=s.clock;$('flap').checked=s.flap;$('volume').checked=s.volume;
 put($('led'),s.led);$('weather').checked=s.weather;$('wnow').textContent=s.place?s.place+(s.sky?': '+s.temperature.toLocaleString(L?'de':'en',{minimumFractionDigits:1})+' °C, '+(L?s.sky[0]+s.sky.slice(1).toLowerCase():s.sky.toLowerCase()):s.weather?t(': not loaded yet'):''):t('Search for your place first.');
 $('news').checked=s.news;put($('newsRow'),3400-s.newsRow);$('nnow').hidden=!s.news;$('nnow').textContent=s.headlines?s.headlines+t(' headlines loaded'):t('Not loaded yet');heads=s.headlines;
 savers.forEach(b=>b.checked=s.savers>>b.dataset.s&1);
 put($('night'),s.night);put($('nightBrightness'),s.nightBrightness);['nightFrom','nightTo','alarmTime'].forEach(i=>put($(i),clock(s[i])));
 const we=['','','The saved network was not found. Check the name; 5 GHz networks do not work.','Connecting failed. Please check the password.','Connecting to the router failed.'][s.wifiError]||'';
 $('werr').textContent=t(we);$('werr').hidden=!we;
 if(first){$('ticker').value=s.ticker;$('ssid').value=s.ssid;first=false}}
async function load(){if(document.hidden||busy)return;try{fill(await(await fetch('/api/state')).json())}catch(e){$('now').textContent=t('Cannot reach the device')}}
$('brightness').onchange=e=>set({brightness:e.target.value});
boxes.forEach(b=>b.onchange=()=>{const m=boxes.reduce((a,x)=>a|(x.checked<<x.dataset.v),0);if(!m){b.checked=true;return say('At least one visual has to stay on')}set({visuals:m})});
$('newsRow').onchange=e=>set({newsRow:3400-e.target.value}); // right is fast
$('german').onchange=async e=>{await set({german:e.target.value});nets(false)};
$('change').onchange=e=>set({change:e.target.value});
['title','clock','flap','volume','alarm','weather','news'].forEach(i=>$(i).onchange=e=>set({[i]:+e.target.checked}));
savers.forEach(b=>b.onchange=()=>set({savers:savers.reduce((a,x)=>a|(x.checked<<x.dataset.s),0)}));
['night','nightBrightness','alarmVolume','led'].forEach(i=>$(i).onchange=e=>set({[i]:e.target.value}));
['nightFrom','nightTo','alarmTime'].forEach(i=>$(i).onchange=e=>{if(e.target.value)set({[i]:mins(e.target.value)})});
days.forEach(b=>b.onchange=()=>set({alarmDays:days.reduce((a,x,i)=>a|(x.checked<<i),0)}));
const wait=ms=>new Promise(f=>setTimeout(f,ms));
async function act(d){try{await post('/api/action',{do:d})}catch(e){want=null;say(t('Error: ')+e.message);return load()}
 for(let i=0;i<8;i++){await wait(400);await load();if(i>3&&want===null)break}}
document.querySelectorAll('[data-do]').forEach(b=>b.onclick=()=>act(b.dataset.do));
$('cover').onload=()=>$('cover').hidden=!shown;$('cover').onerror=()=>{$('cover').hidden=true;shown=-1};
$('pp').onclick=()=>{const d=playing?'pause':'play';want=playing=!playing;until=Date.now()+5000;buttons();if(name)$('now').textContent=name+(playing?'':t(' (paused)'));act(d)};
setInterval(()=>{if(playing&&(!dur||pos<dur)){pos++;track()}},1000);
$('pf').onsubmit=async e=>{e.preventDefault();const box=$('places');
 try{const r=(await(await fetch('https://geocoding-api.open-meteo.com/v1/search?count=6&language='+(L?'de':'en')+'&name='+encodeURIComponent($('place').value.trim()))).json()).results||[];
  box.replaceChildren(...r.map(p=>{const b=document.createElement('button');b.textContent=[p.name,p.admin1,p.country].filter(x=>x).join(', ');
   b.onclick=async()=>{box.replaceChildren();$('place').value='';await set({place:p.name,lat:p.latitude,lon:p.longitude});await wait(3000);load()};return b}));
  if(!r.length)say('No place found')
 }catch(x){say('The search needs an internet connection')}};
$('wshow').onclick=()=>{if(playing)return say('Stop the music first');if(!$('weather').checked)return say('The weather is turned off');if(!$('wnow').textContent.includes('°'))return say('There is no weather yet');post('/api/action',{do:'weather'}).catch(e=>say(t('Error: ')+e.message))};
$('nshow').onclick=()=>{if(playing)return say('Stop the music first');if(!$('news').checked)return say('The news are turned off');if(!heads)return say('There are no news yet');post('/api/action',{do:'news'}).catch(e=>say(t('Error: ')+e.message))};
$('mf').onsubmit=async e=>{e.preventDefault();try{await post('/api/message',{text:$('mt').value});$('mt').value='';say('Sent')}catch(x){say(x.message)}};
$('uf').onsubmit=e=>{e.preventDefault();const f=$('file').files[0],x=new XMLHttpRequest;if(!f)return;
 const done=m=>{busy=false;$('up').hidden=true;$('ub').disabled=false;say(m)};
 busy=true;$('up').value=0;$('up').hidden=false;$('ub').disabled=true;
 x.upload.onprogress=p=>$('up').value=p.loaded*100/p.total;
 x.upload.onload=()=>{$('up').removeAttribute('value');say('Sent, now installing …')};
 x.onerror=()=>done('The connection was lost, nothing was changed');
 x.onload=()=>{if(x.status!=200)return done(x.responseText);say('Installed. The device restarts now.');setTimeout(()=>location.reload(),20000)};
 x.open('POST','/api/update');x.setRequestHeader('X-Alphadisplay','1');x.setRequestHeader('Content-Type','application/octet-stream');x.send(f)};
$('saver').onclick=()=>{if(playing)return say('Stop the music first');post('/api/action',{do:'saver'}).catch(e=>say(t('Error: ')+e.message))};
$('next').onclick=()=>post('/api/action',{do:'next'}).catch(e=>say(t('Error: ')+e.message));
$('tf').onsubmit=async e=>{e.preventDefault();await set({ticker:$('ticker').value});say('Ticker text saved')};
$('show').onclick=async()=>{await set({ticker:$('ticker').value});post('/api/action',{do:'ticker'}).catch(e=>say(t('Error: ')+e.message))};
$('wf').onsubmit=async e=>{e.preventDefault();try{await post('/api/wifi',{ssid:$('ssid').value,pass:$('pass').value});$('pass').value='';say('Saved. Watch the display, this page will lose its connection.')}catch(x){say(x.message)}};
async function nets(start){
 try{let r=await(start?await post('/api/scan',{}):await fetch('/api/networks')).json();
  for(let i=0;r.scanning&&i<15;i++){$('nets').options[0].text=t('Searching …');await new Promise(f=>setTimeout(f,1000));try{r=await(await fetch('/api/networks')).json()}catch(e){}}
  $('nets').replaceChildren(new Option(t(r.networks.length?'Choose a network':'No networks found'),''),...r.networks.map(n=>new Option(n.ssid+power(n.rssi)+(n.open?t(', open'):''),n.ssid)))
 }catch(e){say(e.message)}}
$('nets').onchange=e=>{if(e.target.value){$('ssid').value=e.target.value;$('pass').focus()}};
$('scan').onclick=()=>nets(true);
nets(false);load();setInterval(load,5000);document.addEventListener('visibilitychange',load);
</script></body></html>)HTML";
// clang-format on
