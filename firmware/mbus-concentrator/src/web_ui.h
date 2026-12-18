// Single-page web UI, served at "/".
#pragma once
#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8"><link rel="icon" href="data:,"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>M-Bus Concentrator</title>
<style>
:root{--bg:#f5f6f8;--card:#fff;--fg:#191919;--mut:#666;--acc:#257de0;--series:#257de0;--series2:#f47230;--ok:#008a17;--err:#d03b3b;--bd:#e3e6ea;--grid:#eceef1}
@media(prefers-color-scheme:dark){:root{--bg:#121417;--card:#191919;--fg:#efefef;--mut:#9c9c9c;--acc:#338ced;--series:#338ced;--series2:#e76624;--ok:#0aac23;--err:#eb6263;--bd:#2c3036;--grid:#25292e}}
*{box-sizing:border-box}body{margin:0;font:15px/1.45 system-ui,sans-serif;background:var(--bg);color:var(--fg)}
header{background:var(--card);border-bottom:1px solid var(--bd)}
.top{display:flex;flex-wrap:wrap;gap:.4rem 1.2rem;align-items:center;padding:.7rem 1.2rem .4rem}
.top h1{font-size:1.15rem;margin:0 1rem 0 0}.pill{font-size:.85rem;color:var(--mut)}.pill b{color:var(--fg);font-weight:600}
nav{display:flex;gap:.25rem;padding:0 1rem;overflow-x:auto}
nav button{background:none;border:0;border-bottom:3px solid transparent;color:var(--mut);padding:.55rem .9rem;font:inherit;font-weight:600;cursor:pointer;border-radius:0}
nav button.act{color:var(--fg);border-bottom-color:var(--acc)}
main{max-width:1150px;margin:0 auto;padding:1rem;display:grid;gap:1rem}
.tab{display:none;gap:1rem}.tab.act{display:grid}
section{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:1rem 1.2rem}
h2{font-size:1.05rem;margin:0 0 .8rem}table{width:100%;border-collapse:collapse;font-size:.92rem}
th,td{text-align:left;padding:.35rem .5rem;border-bottom:1px solid var(--bd);vertical-align:top}th{color:var(--mut);font-weight:600}
td.num{text-align:right;font-variant-numeric:tabular-nums}
.kv td:first-child{color:var(--mut);width:40%}
.cards{display:grid;gap:1rem;grid-template-columns:repeat(auto-fit,minmax(320px,1fr))}
button{font:inherit;padding:.35rem .8rem;border-radius:6px;border:1px solid var(--acc);background:var(--acc);color:#fff;cursor:pointer}
button.sec{background:transparent;color:var(--acc)}button:disabled{opacity:.5;cursor:default}
input,select{font:inherit;padding:.3rem .45rem;border:1px solid var(--bd);border-radius:6px;background:var(--bg);color:var(--fg)}
input[type=number]{width:6em}.row{display:flex;flex-wrap:wrap;gap:.6rem;align-items:center;margin-bottom:.6rem}
.ok{color:var(--ok)}.err{color:var(--err)}.mut{color:var(--mut)}
input.pa{width:4.5rem}.bar{height:8px;background:var(--bd);border-radius:4px;overflow:hidden;flex:1;min-width:120px}.bar div{height:100%;background:var(--acc);width:0}
details{margin-top:.6rem}summary{cursor:pointer;color:var(--mut)}code{font-size:.8rem;word-break:break-all}
.panel{border:1px solid var(--bd);border-radius:8px;margin-bottom:.6rem;background:var(--card)}
.ph{display:flex;flex-wrap:wrap;align-items:center;gap:.4rem 1rem;padding:.55rem .8rem;cursor:pointer;user-select:none}
.ph:hover{background:var(--bg)}.chev{display:inline-block;width:1em;color:var(--mut);transition:transform .15s}.open .chev{transform:rotate(90deg)}
.pn{font-weight:600}.ps{font-size:.82rem;color:var(--mut)}
.chips{display:flex;flex-wrap:wrap;gap:.3rem 1.1rem;margin-left:auto;font-variant-numeric:tabular-nums}
.chip{font-size:.88rem}.chip span{color:var(--mut);font-size:.78rem;margin-right:.3rem}
.dot{width:.6rem;height:.6rem;border-radius:50%;display:inline-block;background:var(--mut)}.dot.ok{background:var(--ok)}.dot.err{background:var(--err)}
.pb{display:none;padding:.2rem .8rem .8rem;border-top:1px solid var(--bd)}.open .pb{display:block}
.tiles{display:flex;flex-wrap:wrap;gap:.6rem 2rem;margin-top:.7rem;font-variant-numeric:tabular-nums}.tile span{display:block;font-size:.78rem;color:var(--mut)}.tile b{font-size:1.15rem;font-weight:600}
.charts{display:grid;gap:1rem 1.4rem;grid-template-columns:repeat(2,minmax(0,1fr));margin-top:.6rem}@media(max-width:700px){.charts{grid-template-columns:1fr}}
.ch canvas{height:170px!important}.lg{display:inline-flex;align-items:center;gap:.3rem;margin-left:.7rem;font-weight:400;color:var(--mut)}.lg i{width:12px;height:2px;display:inline-block}
.ch{position:relative}.ch h4{margin:0 0 .2rem;font-size:.85rem;font-weight:600;display:flex;justify-content:space-between;align-items:center;gap:.5rem;height:1.3rem;line-height:1.3rem;white-space:nowrap;overflow:hidden}
.ch h4 span{font-weight:400;color:var(--mut)}.ch canvas{width:100%;height:140px;display:block}
.tip{position:absolute;pointer-events:none;background:var(--card);border:1px solid var(--bd);border-radius:6px;padding:.25rem .5rem;font-size:.8rem;box-shadow:0 2px 8px #0002;white-space:nowrap;display:none}
</style></head><body>
<header><div class="top"><h1>M-Bus Concentrator</h1>
<span class="pill">Bus: <b id="sBus">–</b></span>
<span class="pill">Nächste Abfrage: <b id="sNext">–</b></span>
<span class="pill">WLAN: <b id="sWifi">–</b></span></div>
<nav><button data-tab="overview">Übersicht</button><button data-tab="bus">Bus-Teilnehmer</button><button data-tab="settings">Einstellungen</button></nav></header>
<main>
<div class="tab" id="t-overview"><div class="cards">
<section><h2>Hardware</h2><table class="kv"><tbody>
<tr><td>Controller-Board</td><td>Olimex ESP32-S2-DevKit-Lipo Rev. B</td></tr>
<tr><td>Chip</td><td id="iChip">–</td></tr>
<tr><td>Flash / Firmware</td><td id="iFlash">–</td></tr>
<tr><td>RAM (frei)</td><td id="iRam">–</td></tr>
<tr><td>NVS</td><td id="iNvs">–</td></tr>
<tr><td>M-Bus-Master</td><td>TTL-zu-M-Bus-Modul, ca. 27 V Ruhepegel, VIN aus 5 V (USB)</td></tr>
<tr><td>UART</td><td>GPIO12 TX → TXD, GPIO13 RX ← RXD, 8E1</td></tr>
<tr><td>OVERLOAD (GPIO14)</td><td id="iOvl">–</td></tr>
<tr><td>Status-LED (GPIO18)</td><td>grün = ok, gelb = kein WLAN, rot = Überlast, blau flackernd = Verkehr auf dem M-Bus</td></tr>
</tbody></table></section>
<section><h2>Netzwerk</h2><table class="kv"><tbody>
<tr><td>SSID</td><td id="iSsid">–</td></tr><tr><td>Signal</td><td id="iRssi">–</td></tr><tr><td>Access Point</td><td id="iAp">–</td></tr>
<tr><td>IP-Adresse</td><td id="iIp">–</td></tr><tr><td>Hostname</td><td id="iHost">–</td></tr>
<tr><td>MAC</td><td id="iMac">–</td></tr></tbody></table>
<h3>Access Points dieser SSID</h3><table><thead><tr><th>BSSID</th><th class="num">Kanal</th><th class="num">Signal</th></tr></thead><tbody id="aps"><tr><td colspan="3" class="mut">–</td></tr></tbody></table>
<p><button id="bApScan" class="sec">Neu suchen</button> <button id="bApRe" class="sec">Stärksten AP wählen</button></p><p id="apMsg" class="mut"></p></section>
<section><h2>System</h2><table class="kv"><tbody>
<tr><td>Firmware</td><td id="iVer">–</td></tr><tr><td>ESP-IDF</td><td id="iSdk">–</td></tr>
<tr><td>Laufzeit</td><td id="iUp">–</td></tr><tr><td>Uhrzeit</td><td id="iTime">–</td></tr>
<tr><td>Zeitserver</td><td id="iNtp">–</td></tr>
<tr><td>Zähler konfiguriert</td><td id="iMeters">–</td></tr><tr><td>Abfrageintervall</td><td id="iInt">–</td></tr>
<tr><td>Bus-Belegung</td><td id="iDuty">–</td></tr>
</tbody></table></section></div></div>

<div class="tab" id="t-bus">
<section><h2>Zähler</h2>
<div class="row"><button id="bPoll">Jetzt abfragen</button><span id="pollMsg" class="mut"></span></div>
<div id="meters" class="mut">Noch keine Zähler ausgewählt. Unter <a href="#settings">Einstellungen</a> den Bus scannen und Zähler übernehmen.</div></section>
</div>

<div class="tab" id="t-settings"><section><h2>Abfrage</h2>
<div class="row">Abfrageintervall <input type="number" id="interval" min="10" step="10"> Sekunden</div>
<table><thead><tr><th>Name</th><th>Adresse</th><th>Baud</th><th>Info</th><th></th></tr></thead><tbody id="cfgMeters"></tbody></table>
<div class="row" style="margin-top:.8rem"><button id="bAdd" class="sec">Zähler manuell hinzufügen</button>
<button id="bSave">Speichern</button><span id="cfgMsg" class="mut"></span></div></section>
<section><h2>Bus-Scan</h2>
<div class="row"><label><input type="radio" name="smode" value="primary" checked> Primäradressen</label>
<label><input type="radio" name="smode" value="secondary"> Sekundäradressen</label></div>
<div class="row"><span id="range">Adressen <input type="number" id="from" min="0" max="250" value="0"> bis
<input type="number" id="to" min="0" max="250" value="250"></span>
Baudrate <label><input type="checkbox" class="bd" value="300"> 300</label>
<label><input type="checkbox" class="bd" value="2400" checked> 2400</label>
<label><input type="checkbox" class="bd" value="9600"> 9600</label>
<button id="bScan">Scan starten</button><button id="bStop" class="sec" disabled>Stopp</button></div>
<div class="row"><div class="bar"><div id="prog"></div></div><span id="scanMsg" class="mut"></span></div>
<table><thead id="foundHead"></thead><tbody id="found"></tbody></table>
<p class="mut" style="font-size:.85rem" id="scanHint"></p></section>
<section><h2>Uhrzeit</h2>
<div class="row"><label><input type="checkbox" id="ntpGw"> Zuerst Default-Gateway fragen</label></div>
<div class="row">NTP-Server <input id="ntp" placeholder="pool.ntp.org" style="width:14rem"> <button id="bNtp" class="sec">Jetzt synchronisieren</button><span id="ntpMsg" class="mut"></span></div>
<div class="mut" style="font-size:.85rem">Mit Haken fragt das Gerät zuerst das Default-Gateway und nimmt den NTP-Server nur, wenn das Gateway nicht antwortet. Ohne Haken fragt es nur den NTP-Server. Gespeichert wird mit „Speichern“ oben.</div></section>
<section><h2>Zugangsschutz</h2><p>Status: <b id="authState">–</b></p>
<div class="row"><input type="password" id="pw1" placeholder="Neues Passwort" autocomplete="new-password"><input type="password" id="pw2" placeholder="Wiederholen" autocomplete="new-password">
<button id="bPw">Passwort setzen</button><button id="bPwOff" class="sec">Schutz entfernen</button></div>
<label style="display:block;margin-top:.6rem"><input type="checkbox" id="pubRead"> Status und Messwerte ohne Passwort lesbar (für Home Assistant o. Ä.)</label>
<p id="pwMsg" class="mut"></p>
<div class="mut" style="font-size:.85rem">Benutzername „admin“. Das Gerät speichert nur einen gesalzenen Hash. Passwort vergessen: BOOT-Taste am Board 5 s gedrückt halten, dann ist der Schutz entfernt. Die Verbindung ist unverschlüsseltes HTTP, das Passwort ist im WLAN also mitlesbar.</div></section>
<section><h2>Firmware-Update</h2><p>Laufende Firmware: <b id="otaVer">–</b></p>
<div class="row"><input type="file" id="otaFile" accept=".bin"><button id="bOta">Hochladen und neu starten</button></div>
<div class="row" style="margin-top:.6rem"><div class="bar"><div id="otaProg"></div></div><span id="otaMsg" class="mut"></span></div>
<div class="mut" style="font-size:.85rem">Die Datei <code>firmware.bin</code> (aus <code>.pio/build/&lt;env&gt;/</code> bzw. dem Release) wird in den zweiten Firmware-Slot geschrieben. Erst wenn sie vollständig und gültig ist, startet das Gerät damit neu; sonst läuft die bisherige Firmware weiter. Die Konfiguration bleibt erhalten.</div></section>
<section><h2>Gerät</h2><div class="row"><button id="bReboot" class="sec">Neu starten</button><span class="mut" style="font-size:.85rem">Der Verlauf der Diagramme liegt im Browser und bleibt beim Neustart erhalten.</span></div></section></div>
</main>
<script>
const $=id=>document.getElementById(id);let cfg={interval:900,meters:[]},status={},lastSeq=-1,readingsList=[];
const hist={},open=new Set(JSON.parse(localStorage.getItem('open')||'[]'));
const api=async(p,o)=>{const r=await fetch('/api/'+p,o);const j=await r.json();if(!r.ok)throw new Error(j.error||r.status);return j};
const post=(p,b)=>api(p,{method:'POST',headers:{'Content-Type':'application/json'},body:b?JSON.stringify(b):''});
const esc=s=>String(s??'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const dur=s=>s<90?Math.round(s)+' s':s<5400?Math.round(s/60)+' min':s<172800?(s/3600).toFixed(1)+' h':Math.round(s/86400)+' d';
const fmt=v=>v==null?'–':v.toLocaleString('de-DE',{maximumFractionDigits:Math.abs(v)>=1000?1:3});
const bytes=b=>b>=1048576?(b/1048576).toFixed(1)+' MB':Math.round(b/1024)+' kB';
const MED={0:'Sonstige',2:'Strom',3:'Gas',4:'Wärme (Rücklauf)',6:'Warmwasser',7:'Wasser',10:'Kälte (Rücklauf)',11:'Kälte (Vorlauf)',12:'Wärme (Vorlauf)',13:'Wärme/Kälte',22:'Kaltwasser'};
const NAMES={'Energy':'Energie','Volume':'Volumen','Power':'Leistung','Volume flow':'Durchfluss','Flow temperature':'Vorlauf','Return temperature':'Rücklauf','Temperature difference':'Temperaturdifferenz','Date':'Datum','Date/time':'Datum/Uhrzeit','Fabrication number':'Fabriknummer','Operating time':'Betriebsdauer','On time':'Einschaltdauer','Error flags':'Fehlerflags','Firmware version':'Firmware-Version','Software version':'Software-Version','Mass':'Masse','External temperature':'Außentemperatur','Pressure':'Druck','Averaging duration':'Mittelungsdauer','Actuality duration':'Aktualitätsdauer','Manufacturer specific':'Herstellerspezifisch','Mass flow':'Massenstrom'};
const nm=n=>NAMES[n]||n;const FN=['','Max ','Min ','Fehler '];
const KEY=['Energy','Power','Volume flow','Flow temperature','Return temperature','Volume'];
const COUNTERS=['Energy','Volume','Mass','Operating time','On time','HCA units'];
const id8=v=>String(v).padStart(8,'0');

const NSRC={gateway:'Default-Gateway',server:'NTP-Server aus den Einstellungen'};
function ntpText(n){if(!n)return '–';if(!n.synced)return n.error?'keine Antwort ('+n.error+')':'wartet auf erste Antwort';
 let s=n.server+' ('+NSRC[n.source]+'), Stratum '+n.stratum+(n.stepped?', Uhr gestellt':', Abweichung '+n.offsetMs+' ms');if(status.time)s+=', vor '+dur(Math.max(0,status.time-n.lastSync));
 if(n.error)s+=' – Gateway antwortete nicht: '+n.error;return s}
// ---- tabs
function showTab(t){if(!$('t-'+t))t='overview';document.querySelectorAll('.tab').forEach(e=>e.classList.toggle('act',e.id=='t-'+t));
 document.querySelectorAll('nav button').forEach(b=>b.classList.toggle('act',b.dataset.tab==t));if(location.hash!='#'+t)history.replaceState(null,'','#'+t);if(t=='bus')drawAll()}
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>showTab(b.dataset.tab));
addEventListener('hashchange',()=>showTab(location.hash.slice(1)));

// ---- status / overview
async function loadStatus(){try{status=await api('status');
 $('sBus').textContent=status.overload?'ÜBERLAST':(status.scanning?'Scan läuft':status.polling?'Abfrage läuft':'ok');$('sBus').className=status.overload?'err':'';
 $('sNext').textContent=status.polling?'läuft':dur(status.nextPoll);$('iVer').textContent=status.version;$('iUp').textContent=dur(status.uptime);
 $('iTime').textContent=status.time?new Date(status.time*1000).toLocaleString('de-DE'):'nicht synchronisiert';
 $('iNtp').textContent=ntpText(status.ntp);
 $('iMeters').textContent=status.meters;$('iInt').textContent=dur(status.interval);
 const bus=status.bus;$('iDuty').textContent=bus?bus.dutyPct.toLocaleString('de-DE',{maximumFractionDigits:1})+' % (Abfragelauf Ø '+(bus.avgRunMs/1000).toLocaleString('de-DE',{maximumFractionDigits:1})+' s, zuletzt '+(bus.lastRunMs/1000).toLocaleString('de-DE',{maximumFractionDigits:1})+' s, '+bus.runs+(bus.runs==1?' Lauf':' Läufe')+')':'noch kein Abfragelauf';
 $('iOvl').textContent=status.overload?'aktiv – Bus überlastet oder Kurzschluss':'inaktiv (ok)';$('iOvl').className=status.overload?'err':'ok';
 if(status.seq!==lastSeq){lastSeq=status.seq;await loadReadings()}}catch(e){$('sBus').textContent='keine Verbindung';$('sBus').className='err'}}
async function loadInfo(){try{const i=await api('info');$('sWifi').textContent=i.ssid+' ('+i.rssi+' dBm)';
 $('iChip').textContent=i.chip+' Rev. '+i.chipRev+', '+i.cpuMHz+' MHz';$('iFlash').textContent=bytes(i.flash)+', Firmware '+bytes(i.sketch)+' (frei '+bytes(i.sketchFree)+')';
 $('iRam').textContent='Heap '+bytes(status.heap||0)+' von '+bytes(i.heapSize)+(i.psram?', PSRAM '+bytes(i.psramFree)+' von '+bytes(i.psram):'');
 $('iSsid').textContent=i.ssid;$('iRssi').textContent=i.rssi+' dBm';$('iAp').textContent=(i.bssid||'–')+(i.channel?', Kanal '+i.channel:'');$('iIp').textContent=i.ip;$('iHost').textContent=i.hostname+'.local';$('iMac').textContent=i.mac;if(i.nvs)$('iNvs').textContent=Object.entries(i.nvs).map(([k,v])=>k+' '+v.used+'/'+v.total+' ('+Math.round(v.used*100/v.total)+' %)').join(', ')+' Einträge à 32 Byte';$('otaVer').textContent=(status.version||'?')+(i.partition?' (Slot '+i.partition+')':'');$('authState').textContent=i.authEnabled?'Passwort gesetzt'+(i.publicRead?', Status und Messwerte frei lesbar':''):'kein Passwort, Oberfläche offen';$('authState').className=i.authEnabled?'ok':'';$('pubRead').checked=!!i.publicRead;$('iSdk').textContent=i.sdk}catch(e){}}

async function loadAps(){try{const a=await api('wifi/aps');
 $('aps').innerHTML=a.aps.length?a.aps.map(x=>'<tr'+(x.connected?' style="font-weight:600"':'')+'><td style="white-space:nowrap">'+(x.connected?'<span class="ok" title="verbunden">●</span> ':'<span style="visibility:hidden">●</span> ')+esc(x.bssid)+'</td><td class="num">'+x.channel+'</td><td class="num" style="white-space:nowrap">'+x.rssi+' dBm</td></tr>').join(''):'<tr><td colspan="3" class="mut">'+(a.scanning?'Suche läuft …':'keine gefunden')+'</td></tr>';
 $('apMsg').innerHTML=a.scanning?'Suche läuft …':(a.age!=null?'<span class="ok">●</span> = verbunden, Stand: vor '+dur(a.age):'');if(a.scanning)setTimeout(loadAps,1500)}catch(e){}}
$('bApScan').onclick=async()=>{try{await post('wifi/aps');$('apMsg').textContent='Suche läuft …';setTimeout(loadAps,2500)}catch(e){$('apMsg').textContent='Fehler: '+e.message}};
$('bApRe').onclick=async()=>{try{await post('wifi/reconnect')}catch(e){}$('apMsg').textContent='Verbindet neu, die Seite ist einige Sekunden nicht erreichbar …';setTimeout(()=>{loadInfo();loadAps()},12000)};

// ---- meters
async function loadReadings(){try{readingsList=await api('readings')}catch(e){return}
 readingsList.forEach(collect);saveStore();buildHist();renderMeters()}
// ---- history: collected in the browser (the ESP only keeps the latest reading), last hour, kept in localStorage
const HIST_MS=3600e3,mkey=m=>m.secondary||(m.address+'@'+m.baud);
let store={};try{store=JSON.parse(localStorage.getItem('hist')||'{}')}catch(e){}
const live=r=>typeof r.value=='number'&&!r.storage&&!r.function&&!r.tariff&&!r.subunit&&!COUNTERS.includes(r.name);
function collect(m){if(m.ok!==true||!m.records)return;const ts=m.time?m.time*1000:Date.now()-(m.age||0)*1000;
 const h=store[mkey(m)]||(store[mkey(m)]={series:[],s:[]});if(h.s.length&&Math.abs(h.s[h.s.length-1].ts-ts)<2000)return;
 const v=h.series.map(()=>null);
 m.records.filter(live).forEach(r=>{let k=h.series.findIndex(s=>s.name==r.name&&s.unit==(r.unit||''));
  if(k<0){k=h.series.push({name:r.name,unit:r.unit||''})-1;v.push(null)}if(v[k]==null)v[k]=r.value});
 h.s.push({ts,v})}
function saveStore(){const lim=Date.now()-HIST_MS;for(const k in store){store[k].s=store[k].s.filter(x=>x.ts>=lim);if(!store[k].s.length)delete store[k]}
 try{localStorage.setItem('hist',JSON.stringify(store))}catch(e){}}
function buildHist(){const now=Date.now();for(const k in hist)delete hist[k];
 readingsList.forEach(m=>{const h=store[mkey(m)];if(!h||!h.s.length)return;
  hist[m.index]={series:h.series.map((s,q)=>({name:s.name,unit:s.unit,v:h.s.map(x=>x.v[q]??null)})),t:h.s.map(x=>Math.max(0,(now-x.ts)/1000))}})}
function cur(m,name){return (m.records||[]).find(r=>r.name==name&&!r.storage&&!r.function&&!r.tariff&&!r.subunit&&r.value!==undefined)}
function renderMeters(){const el=$('meters');
 if(!readingsList.length){el.className='mut';el.innerHTML='Noch keine Zähler ausgewählt. Unter <a href="#settings">Einstellungen</a> den Bus scannen und Zähler übernehmen.';return}
 el.className='';el.innerHTML=readingsList.map(m=>{const isOpen=open.has(m.index);
  const adr=m.secondary?'Sek. '+m.secondary:'Adr. '+m.address;
  let st='<span class="dot"></span>',sub=adr+' · '+m.baud+' Bd',chips='';
  if(m.ok===true){st='<span class="dot ok" title="ok"></span>';sub=esc(m.manufacturer)+' · '+id8(m.id)+' · '+esc(MED[m.medium]||m.mediumName)+' · '+adr;
   chips=KEY.map(k=>cur(m,k)).filter(Boolean).slice(0,4).map(r=>'<div class="chip"><span>'+esc(nm(r.name))+'</span>'+fmt(r.value)+' '+esc(r.unit||'')+'</div>').join('')}
  else if(m.ok===false){st='<span class="dot err" title="Fehler"></span>';chips='<div class="chip err">'+esc(m.error)+'</div>'}
  if(m.polling)chips='<div class="chip mut">Abfrage läuft …</div>'+chips;
  const when=m.ok===undefined?'noch nicht abgefragt':(m.time?new Date(m.time*1000).toLocaleTimeString('de-DE'):'vor '+dur(m.age));
  let h='<div class="panel'+(isOpen?' open':'')+'" data-i="'+m.index+'"><div class="ph">'+st+'<span class="chev">▶</span><div><div class="pn">'+esc(m.name)+'</div><div class="ps">'+sub+' · '+when+'</div></div><div class="chips">'+chips+'</div></div><div class="pb">';
  if(isOpen){const hs=hist[m.index];
   const cnt=(m.records||[]).filter(r=>COUNTERS.includes(r.name)&&!r.storage&&!r.function&&!r.tariff&&!r.subunit&&r.value!==undefined);
   if(cnt.length)h+='<div class="tiles">'+cnt.map(r=>'<div class="tile"><span>'+esc(nm(r.name))+'</span><b>'+fmt(r.value)+'</b> '+esc(r.unit||'')+'</div>').join('')+'</div>';
   if(hs&&hs.series.length){h+='<div class="charts">'+chartGroups(hs).map((g,gi)=>'<div class="ch"><h4><div>'+esc(g.title)+(g.ks.length>1?g.ks.map((k,j)=>'<span class="lg"><i style="background:var('+COL[j]+')"></i>'+esc(nm(hs.series[k].name))+'</span>').join(''):'')+'</div><span>'+esc(hs.series[g.ks[0]].unit)+'</span></h4><canvas data-i="'+m.index+'" data-g="'+gi+'" role="img" aria-label="Verlauf '+esc(g.title)+'"></canvas><div class="tip"></div></div>').join('')+'</div>'}
   else h+='<div class="mut" style="margin-top:.6rem">Noch kein Verlauf. Der Browser sammelt die veränderlichen Werte der letzten Stunde, solange diese Seite geöffnet ist.</div>';
   if(m.records){h+='<details><summary>Alle Werte ('+m.records.length+')</summary><table><thead><tr><th>Wert</th><th class="num">Messwert</th><th>Einheit</th><th>Speicher</th></tr></thead><tbody>'+
    m.records.map(r=>'<tr><td>'+FN[r.function||0]+esc(nm(r.name))+(r.tariff?' T'+r.tariff:'')+'</td><td class="num">'+(r.value!==undefined?fmt(r.value):esc(r.text))+'</td><td>'+esc(r.unit||'')+'</td><td class="mut">'+(r.storage||'aktuell')+'</td></tr>').join('')+
    '</tbody></table></details><details><summary>Rohdaten ('+m.frames+' Telegramm'+(m.frames>1?'e':'')+')</summary><pre style="white-space:pre-wrap"><code>'+esc(m.raw)+'</code></pre></details>'}}
  return h+'</div></div>'}).join('');drawAll()}
$('meters').addEventListener('click',async e=>{const ph=e.target.closest('.ph');if(!ph)return;const i=Number(ph.parentNode.dataset.i);
 if(open.has(i))open.delete(i);else open.add(i);localStorage.setItem('open',JSON.stringify([...open]));renderMeters()});

// ---- charts: fixed 60 min window; flow + return temperature share one chart (same unit)
const COL=['--series','--series2'];
function chartGroups(hs){const idx=n=>hs.series.findIndex(s=>s.name==n),f=idx('Flow temperature'),r=idx('Return temperature'),g=[];
 if(f>=0&&r>=0&&hs.series[f].unit==hs.series[r].unit)g.push({title:'Vor-/Rücklauf',ks:[f,r]});
 hs.series.forEach((s,k)=>{if(g.length&&g[0].ks.length>1&&g[0].ks.includes(k))return;g.push({title:nm(s.name),ks:[k]})});return g}
function css(v){return getComputedStyle(document.documentElement).getPropertyValue(v).trim()}
function niceTicks(lo,hi,n){if(lo==hi){const d=Math.abs(lo)*0.001||1;lo-=d;hi+=d}const raw=(hi-lo)/n,mag=Math.pow(10,Math.floor(Math.log10(raw))),
 step=[1,2,2.5,5,10].map(f=>f*mag).find(s=>s>=raw);const a=Math.floor(lo/step)*step,b=Math.ceil(hi/step)*step,t=[];for(let x=a;x<=b+step/2;x+=step)t.push(+x.toPrecision(12));return t}
function drawChart(cv,hj){const i=cv.dataset.i,hs=hist[i];if(!hs||!cv.isConnected)return;const g=chartGroups(hs)[cv.dataset.g];if(!g)return;
 const dpr=window.devicePixelRatio||1,W=cv.clientWidth,H=cv.clientHeight;if(!W)return;cv.width=W*dpr;cv.height=H*dpr;
 const c=cv.getContext('2d');c.scale(dpr,dpr);c.clearRect(0,0,W,H);const L=46,R=8,T=6,B=20,pw=W-L-R,ph=H-T-B;
 c.font='11px system-ui,sans-serif';c.fillStyle=css('--mut');
 const vals=[];g.ks.forEach(k=>hs.series[k].v.forEach(v=>{if(v!=null)vals.push(v)}));
 if(!vals.length){c.fillText('keine Daten',L,T+ph/2);cv._g=null;return}
 const ticks=niceTicks(Math.min(...vals),Math.max(...vals),3),y0=ticks[0],y1=ticks[ticks.length-1];
 const X=t=>L+(t+3600)/3600*pw,Y=v=>T+ph-(v-y0)/(y1-y0)*ph;
 c.strokeStyle=css('--grid');c.lineWidth=1;c.textAlign='right';c.textBaseline='middle';
 for(const t of ticks){const y=Math.round(Y(t))+.5;c.beginPath();c.moveTo(L,y);c.lineTo(L+pw,y);c.stroke();c.fillText(fmt(t),L-6,y)}
 c.textAlign='center';c.textBaseline='top';[-60,-45,-30,-15,0].forEach(m=>c.fillText(m?m+' min':'jetzt',Math.min(Math.max(X(m*60),L+14),L+pw-14),T+ph+5));
 g.ks.forEach((k,j)=>{const s=hs.series[k],col=css(COL[j]);c.strokeStyle=col;c.lineWidth=2;c.lineJoin='round';c.beginPath();let st=false,n=0;
  hs.t.forEach((t,q)=>{const v=s.v[q];if(v==null){st=false;return}n++;const x=X(-t),y=Y(v);if(!st){c.moveTo(x,y);st=true}else c.lineTo(x,y)});c.stroke();
  if(n<10){c.fillStyle=col;hs.t.forEach((t,q)=>{const v=s.v[q];if(v==null)return;c.beginPath();c.arc(X(-t),Y(v),4,0,7);c.fill()})}});
 if(hj!=null){const x=Math.round(X(-hs.t[hj]))+.5;c.strokeStyle=css('--mut');c.lineWidth=1;c.beginPath();c.moveTo(x,T);c.lineTo(x,T+ph);c.stroke();
  g.ks.forEach((k,j)=>{const v=hs.series[k].v[hj];if(v==null)return;c.fillStyle=css(COL[j]);c.strokeStyle=css('--card');c.lineWidth=2;c.beginPath();c.arc(X(-hs.t[hj]),Y(v),4.5,0,7);c.fill();c.stroke()})}
 cv._g=g;cv._X=X}
function drawAll(){document.querySelectorAll('.ch canvas').forEach(cv=>drawChart(cv))}
$('meters').addEventListener('pointermove',e=>{const cv=e.target.closest('canvas');if(!cv||!cv._g)return;const hs=hist[cv.dataset.i],r=cv.getBoundingClientRect(),x=e.clientX-r.left;
 let best=-1,bd=1e9;hs.t.forEach((t,q)=>{if(!cv._g.ks.some(k=>hs.series[k].v[q]!=null))return;const d=Math.abs(cv._X(-t)-x);if(d<bd){bd=d;best=q}});if(best<0)return;drawChart(cv,best);
 const tip=cv.nextElementSibling,ago=hs.t[best];
 tip.textContent=(ago<30?'jetzt':'vor '+dur(ago))+': '+cv._g.ks.map(k=>{const s=hs.series[k];return (cv._g.ks.length>1?nm(s.name)+' ':'')+fmt(s.v[best])+' '+s.unit}).join(' · ');
 tip.style.display='block';const bx=cv._X(-ago);tip.style.left=Math.min(Math.max(bx-tip.offsetWidth/2,0),cv.clientWidth-tip.offsetWidth)+'px';tip.style.top='22px'});
$('meters').addEventListener('pointerout',e=>{const cv=e.target.closest('canvas');if(!cv)return;drawChart(cv);cv.nextElementSibling.style.display='none'});
addEventListener('resize',drawAll);
$('bPoll').onclick=async()=>{await post('poll');$('pollMsg').textContent='Abfrage angestoßen …';setTimeout(()=>$('pollMsg').textContent='',4000)};

// ---- settings
function renderCfg(){if(document.activeElement!==$('interval'))$('interval').value=cfg.interval;if(document.activeElement!==$('ntp'))$('ntp').value=cfg.ntp??'pool.ntp.org';$('ntpGw').checked=cfg.ntpGateway!==false;
$('cfgMeters').innerHTML=cfg.meters.map((m,i)=>'<tr><td><input data-i="'+i+'" data-k="name" value="'+esc(m.name)+'"></td>'+
 '<td>'+(m.secondary?'<span class="mut" title="per Sekundäradresse">S '+esc(m.secondary)+'</span>':'<input type="number" min="0" max="254" data-i="'+i+'" data-k="address" value="'+m.address+'">')+'</td>'+
 '<td><select data-i="'+i+'" data-k="baud">'+[300,2400,9600].map(b=>'<option'+(b==m.baud?' selected':'')+'>'+b+'</option>').join('')+'</select></td>'+
 '<td class="mut">'+(m.manufacturer?esc(m.manufacturer)+' '+id8(m.id):'–')+'</td>'+
 '<td><button class="sec" data-del="'+i+'">Entfernen</button></td></tr>').join('')||'<tr><td colspan="5" class="mut">Keine Zähler konfiguriert.</td></tr>'}
async function loadCfg(){cfg=await api('config');renderCfg()}
function markDirty(m){$('cfgMsg').textContent=m||'Ungespeicherte Änderungen'}
$('cfgMeters').addEventListener('input',e=>{const t=e.target,i=t.dataset.i;if(i===undefined)return;const k=t.dataset.k;cfg.meters[i][k]=k=='name'?t.value:Number(t.value);markDirty()});
$('cfgMeters').addEventListener('click',e=>{const d=e.target.dataset.del;if(d===undefined)return;cfg.meters.splice(d,1);renderCfg();markDirty()});
$('interval').addEventListener('input',e=>{cfg.interval=Number(e.target.value);markDirty()});
$('ntp').addEventListener('input',e=>{cfg.ntp=e.target.value.trim();markDirty()});
$('ntpGw').addEventListener('change',e=>{cfg.ntpGateway=e.target.checked;markDirty()});
$('bNtp').onclick=async()=>{try{await post('ntp/sync');$('ntpMsg').textContent='Anfrage gesendet.';setTimeout(async()=>{await loadStatus();$('ntpMsg').textContent=ntpText(status.ntp)},3500)}catch(e){$('ntpMsg').textContent='Fehler: '+e.message}};
$('bAdd').onclick=()=>{cfg.meters.push({name:'Zähler '+(cfg.meters.length+1),address:0,baud:2400});renderCfg();markDirty()};
$('bSave').onclick=async()=>{try{cfg=await post('config',cfg);renderCfg();markDirty('Gespeichert, Abfrage gestartet.');open.clear();localStorage.setItem('open','[]');setTimeout(loadReadings,1500)}catch(e){markDirty('Fehler: '+e.message)}};
async function setAuth(b){try{await post('auth',b);$('pwMsg').textContent='Gespeichert.';$('pw1').value=$('pw2').value='';loadInfo()}catch(e){$('pwMsg').textContent='Fehler: '+e.message}}
$('bPw').onclick=()=>{const a=$('pw1').value,b=$('pw2').value;if(a.length<6){$('pwMsg').textContent='Mindestens 6 Zeichen.';return}if(a!=b){$('pwMsg').textContent='Die Eingaben stimmen nicht überein.';return}setAuth({password:a})};
$('bPwOff').onclick=()=>{if(confirm('Passwortschutz entfernen?'))setAuth({password:''})};
$('pubRead').onchange=e=>setAuth({publicRead:e.target.checked});
$('bOta').onclick=()=>{const f=$('otaFile').files[0];if(!f){$('otaMsg').textContent='Bitte zuerst eine .bin-Datei auswählen.';return}
 const fd=new FormData();fd.append('firmware',f,f.name);const x=new XMLHttpRequest();x.open('POST','/api/ota');$('bOta').disabled=true;
 x.upload.onprogress=e=>{if(e.lengthComputable){const p=Math.round(e.loaded*100/e.total);$('otaProg').style.width=p+'%';$('otaMsg').textContent='Übertrage … '+p+' %'}};
 x.onload=()=>{if(x.status==200){$('otaMsg').textContent='Fertig, das Gerät startet neu …';setTimeout(()=>location.reload(),15000)}else{let m=x.status;try{m=JSON.parse(x.responseText).error}catch(e){}$('otaMsg').textContent='Fehler: '+m;$('bOta').disabled=false}};
 x.onerror=()=>{$('otaMsg').textContent='Verbindung abgebrochen.';$('bOta').disabled=false};x.send(fd)};
$('bReboot').onclick=async()=>{if(!confirm('Gerät neu starten?'))return;await post('reboot');setTimeout(()=>location.reload(),6000)};

// ---- scan
let scanTimer=null,lastFound=[],lastScan={};
const smode=()=>document.querySelector('input[name=smode]:checked').value;
const HINT={primary:'Ein einzelner Zähler antwortet immer auf Adresse 254 (Broadcast). Bei mehreren Zählern am Bus braucht jeder eine eigene Primäradresse oder wird per Sekundäradresse abgefragt.',
 secondary:'Die Sekundärsuche grenzt die Ident-Nummern Ziffer für Ziffer ein (Wildcards). Mit „Setzen“ bekommt ein Zähler eine neue Primäradresse; das Gerät prüft sie danach mit einer Abfrage. Es wird die erste markierte Baudrate verwendet.'};
function scanHead(m){$('foundHead').innerHTML=m=='secondary'?'<tr><th>Sekundäradresse</th><th>Hersteller</th><th>Medium</th><th>Primäradresse</th><th>Neue Adresse</th><th>Übernehmen</th></tr>'
 :'<tr><th>Adresse</th><th>Baud</th><th>Hersteller</th><th>ID</th><th>Medium</th><th></th></tr>';$('scanHint').textContent=HINT[m];$('range').style.display=m=='secondary'?'none':''}
document.querySelectorAll('input[name=smode]').forEach(r=>r.onchange=()=>{scanHead(smode());$('found').innerHTML='';lastFound=[]});
function renderScan(s){lastScan=s;const sec=s.mode=='secondary';if(s.running||s.found.length){document.querySelector('input[name=smode][value='+(sec?'secondary':'primary')+']').checked=true;scanHead(s.mode)}
 $('prog').style.width=(sec?(s.running?Math.min(95,s.probes||0):(s.found.length?100:0)):s.progress)+'%';
 $('scanMsg').textContent=s.running?(sec?'Suche '+(s.mask||'')+' ('+(s.probes||0)+' Abfragen)':'Adresse '+s.current+' @ '+s.baud+' Bd ('+s.progress+' %)'):(s.found.length?s.found.length+' Zähler gefunden':'');
 $('bScan').disabled=s.running;$('bStop').disabled=!s.running;
 const keep={};document.querySelectorAll('#found input.pa').forEach(e=>keep[e.dataset.sec]=e.value);
 lastFound=s.found;
 $('found').innerHTML=s.found.map((f,i)=>sec?
  '<tr><td><code>'+esc(f.secondary)+'</code></td><td>'+esc(f.manufacturer||'?')+'</td><td>'+esc(MED[f.medium]||f.mediumName)+'</td><td>'+f.address+'</td>'+
  '<td><input type="number" class="pa" min="0" max="250" step="1" data-sec="'+esc(f.secondary)+'" value="'+(keep[f.secondary]??f.address)+'"> <button class="sec" data-set="'+i+'"'+(s.running?' disabled':'')+'>Setzen</button> <span class="mut" id="sa'+i+'"></span></td>'+
  '<td style="white-space:nowrap"><button class="sec" data-add="'+i+'" data-how="sec" title="Abfrage per Sekundäradresse, unabhängig von der Primäradresse">Sekundär</button> <button class="sec" data-add="'+i+'" data-how="pri" title="Abfrage per Primäradresse '+f.address+'">Primär</button></td></tr>'
  :'<tr><td>'+f.address+'</td><td>'+f.baud+'</td><td>'+esc(f.manufacturer||'?')+'</td><td>'+(f.detailed?id8(f.id):'–')+'</td><td>'+(f.detailed?esc(MED[f.medium]||f.mediumName):'–')+'</td>'+
  '<td><button class="sec" data-add="'+i+'">Übernehmen</button></td></tr>').join('')||(s.running?'':'<tr><td colspan="6" class="mut">Keine Ergebnisse.</td></tr>');
 if(s.running&&!scanTimer)scanTimer=setInterval(pollScan,1000);if(!s.running&&scanTimer){clearInterval(scanTimer);scanTimer=null}}
async function pollScan(){try{renderScan(await api('scan'))}catch(e){}}
$('bScan').onclick=async()=>{const bauds=[...document.querySelectorAll('.bd:checked')].map(c=>Number(c.value));
 const body=smode()=='secondary'?{mode:'secondary',baud:bauds[0]||2400}:{from:Number($('from').value),to:Number($('to').value),bauds};
 try{renderScan(await post('scan',body))}catch(e){$('scanMsg').textContent='Fehler: '+e.message}};
$('bStop').onclick=async()=>renderScan(await post('scan/stop'));
async function setAddress(i){const f=lastFound[i],inp=document.querySelector('#found input.pa[data-sec="'+f.secondary+'"]'),msg=$('sa'+i),a=Number(inp.value);
 if(!Number.isInteger(a)||a<0||a>250){msg.textContent='0 bis 250';return}
 const other=lastFound.find(o=>o.secondary!=f.secondary&&o.address==a);if(other){msg.textContent='schon vergeben an '+other.secondary;return}
 msg.textContent='wird gesetzt …';document.querySelectorAll('#found button').forEach(b=>b.disabled=true);
 try{let r=await post('setaddress',{secondary:f.secondary,address:a,baud:f.baud});
  while(r.running){await new Promise(z=>setTimeout(z,700));r=await api('setaddress')}
  await pollScan();loadCfg();const m=$('sa'+i);if(m)m.textContent=r.ok?'✓ Adresse '+a+' gesetzt':'Fehler: '+r.error+(a==0?' (manche Zähler lehnen Adresse 0, den Werkszustand, ab)':'')}
 catch(e){msg.textContent='Fehler: '+e.message;pollScan()}}
$('found').addEventListener('click',async e=>{if(e.target.dataset.set!==undefined)return setAddress(e.target.dataset.set);
 const i=e.target.dataset.add;if(i===undefined)return;const f=lastFound[i],bySec=f.secondary&&e.target.dataset.how!='pri';
 if(f.secondary&&!bySec&&lastFound.some(o=>o!==f&&o.address==f.address)){$('scanMsg').textContent='Primäradresse '+f.address+' ist mehrfach vergeben, erst mit „Setzen“ eindeutig machen.';return}
 if(bySec){if(cfg.meters.some(m=>m.secondary==f.secondary)){$('scanMsg').textContent=f.secondary+' ist schon konfiguriert.';return}}
 else if(cfg.meters.some(m=>!m.secondary&&m.address==f.address&&m.baud==f.baud)){$('scanMsg').textContent='Adresse '+f.address+' ist schon konfiguriert.';return}
 const m={name:(f.manufacturer||'Zähler')+' '+(f.detailed?id8(f.id):f.address),address:f.address,baud:f.baud,id:f.id,manufacturer:f.manufacturer,medium:f.medium};
 if(bySec)m.secondary=f.secondary;cfg.meters.push(m);
 try{cfg=await post('config',cfg);renderCfg();$('scanMsg').textContent='Zähler '+(bySec?'per Sekundäradresse':'per Primäradresse '+f.address)+' übernommen und gespeichert.';setTimeout(loadReadings,1500)}catch(err){$('scanMsg').textContent='Fehler: '+err.message}});
scanHead('primary');

showTab(location.hash.slice(1)||'overview');
loadStatus().then(loadInfo).then(loadAps);loadCfg();pollScan();
setInterval(()=>{if(!document.hidden)loadStatus()},3000);setInterval(loadInfo,30000);
setInterval(()=>{if(!document.hidden&&readingsList.length)renderMeters()},30000);
</script></body></html>)HTML";
