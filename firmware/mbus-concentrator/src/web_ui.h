// Single-page web UI, served at "/".
#pragma once
#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>M-Bus Concentrator</title>
<style>
:root{--bg:#f5f6f8;--card:#fff;--fg:#1d2430;--mut:#6b7280;--acc:#0b6bcb;--ok:#15803d;--err:#b91c1c;--bd:#e3e6ea}
@media(prefers-color-scheme:dark){:root{--bg:#14171c;--card:#1d2128;--fg:#e6e8eb;--mut:#9aa3af;--acc:#4ea1f3;--ok:#4ade80;--err:#f87171;--bd:#2c323b}}
*{box-sizing:border-box}body{margin:0;font:15px/1.45 system-ui,sans-serif;background:var(--bg);color:var(--fg)}
header{display:flex;flex-wrap:wrap;gap:.5rem 1.2rem;align-items:center;padding:.8rem 1.2rem;background:var(--card);border-bottom:1px solid var(--bd)}
header h1{font-size:1.15rem;margin:0 1rem 0 0}.pill{font-size:.85rem;color:var(--mut)}.pill b{color:var(--fg)}
main{max-width:1100px;margin:0 auto;padding:1rem;display:grid;gap:1rem}
section{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:1rem 1.2rem}
h2{font-size:1.05rem;margin:0 0 .8rem}table{width:100%;border-collapse:collapse;font-size:.92rem}
th,td{text-align:left;padding:.35rem .5rem;border-bottom:1px solid var(--bd);vertical-align:top}th{color:var(--mut);font-weight:600}
td.num{text-align:right;font-variant-numeric:tabular-nums}
button{font:inherit;padding:.35rem .8rem;border-radius:6px;border:1px solid var(--acc);background:var(--acc);color:#fff;cursor:pointer}
button.sec{background:transparent;color:var(--acc)}button:disabled{opacity:.5;cursor:default}
input,select{font:inherit;padding:.3rem .45rem;border:1px solid var(--bd);border-radius:6px;background:var(--bg);color:var(--fg)}
input[type=number]{width:6em}.row{display:flex;flex-wrap:wrap;gap:.6rem;align-items:center;margin-bottom:.6rem}
.ok{color:var(--ok)}.err{color:var(--err)}.mut{color:var(--mut)}
.bar{height:8px;background:var(--bd);border-radius:4px;overflow:hidden;flex:1;min-width:120px}.bar div{height:100%;background:var(--acc);width:0}
details{margin-top:.5rem}summary{cursor:pointer;color:var(--mut)}code{font-size:.8rem;word-break:break-all}
.meter{border-top:1px solid var(--bd);padding-top:.8rem;margin-top:.8rem}.meter:first-of-type{border:0;margin:0;padding:0}
.meter h3{margin:0 0 .3rem;font-size:1rem}
</style></head><body>
<header><h1>M-Bus Concentrator</h1>
<span class="pill">Bus: <b id="sBus">–</b></span>
<span class="pill">Nächste Abfrage: <b id="sNext">–</b></span>
<span class="pill">WLAN: <b id="sWifi">–</b></span>
<span class="pill">Firmware: <b id="sVer">–</b></span></header>
<main>
<section><h2>Zähler</h2>
<div class="row"><button id="bPoll">Jetzt abfragen</button><span id="pollMsg" class="mut"></span></div>
<div id="meters" class="mut">Noch keine Zähler ausgewählt. Bus scannen und Zähler hinzufügen.</div></section>

<section><h2>Bus-Scan</h2>
<div class="row">Adressen <input type="number" id="from" min="0" max="250" value="0"> bis
<input type="number" id="to" min="0" max="250" value="250">
Baudrate <label><input type="checkbox" class="bd" value="300"> 300</label>
<label><input type="checkbox" class="bd" value="2400" checked> 2400</label>
<label><input type="checkbox" class="bd" value="9600"> 9600</label>
<button id="bScan">Scan starten</button><button id="bStop" class="sec" disabled>Stopp</button></div>
<div class="row"><div class="bar"><div id="prog"></div></div><span id="scanMsg" class="mut"></span></div>
<table><thead><tr><th>Adresse</th><th>Baud</th><th>Hersteller</th><th>ID</th><th>Medium</th><th></th></tr></thead><tbody id="found"></tbody></table>
<p class="mut" style="font-size:.85rem">Tipp: Ein einzelner Zähler antwortet immer auf Adresse 254 (Broadcast). Bei mehreren Zählern am Bus muss jeder eine eigene Primäradresse haben.</p></section>

<section><h2>Konfiguration</h2>
<div class="row">Abfrageintervall <input type="number" id="interval" min="10" step="10"> Sekunden</div>
<table><thead><tr><th>Name</th><th>Adresse</th><th>Baud</th><th>Info</th><th></th></tr></thead><tbody id="cfgMeters"></tbody></table>
<div class="row" style="margin-top:.8rem"><button id="bAdd" class="sec">Zähler manuell hinzufügen</button>
<button id="bSave">Speichern</button><span id="cfgMsg" class="mut"></span></div></section>
</main>
<script>
const $=id=>document.getElementById(id);let cfg={interval:900,meters:[]},dirty=false;
const api=async(p,o)=>{const r=await fetch('/api/'+p,o);const j=await r.json();if(!r.ok)throw new Error(j.error||r.status);return j};
const post=(p,b)=>api(p,{method:'POST',headers:{'Content-Type':'application/json'},body:b?JSON.stringify(b):''});
const esc=s=>String(s??'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const dur=s=>s<90?s+' s':s<5400?Math.round(s/60)+' min':(s/3600).toFixed(1)+' h';
const fmt=v=>Math.abs(v)>=1000||Number.isInteger(v)?v.toLocaleString('de-DE',{maximumFractionDigits:3}):v.toLocaleString('de-DE',{maximumFractionDigits:4});
const MED={0:'Sonstige',2:'Strom',3:'Gas',4:'Wärme (Rücklauf)',6:'Warmwasser',7:'Wasser',10:'Kälte (Rücklauf)',11:'Kälte (Vorlauf)',12:'Wärme (Vorlauf)',13:'Wärme/Kälte',22:'Kaltwasser'};
const NAMES={'Energy':'Energie','Volume':'Volumen','Power':'Leistung','Volume flow':'Durchfluss','Flow temperature':'Vorlauftemperatur','Return temperature':'Rücklauftemperatur','Temperature difference':'Temperaturdifferenz','Date':'Datum','Date/time':'Datum/Uhrzeit','Fabrication number':'Fabriknummer','Operating time':'Betriebsdauer','On time':'Einschaltdauer','Error flags':'Fehlerflags','Firmware version':'Firmware-Version','Software version':'Software-Version','Mass':'Masse','External temperature':'Außentemperatur','Pressure':'Druck','Averaging duration':'Mittelungsdauer','Actuality duration':'Aktualitätsdauer','Manufacturer specific':'Herstellerspezifisch'};
const FN=['','Max ','Min ','Fehler '];

async function status(){try{const s=await api('status');
$('sBus').textContent=s.overload?'ÜBERLAST':(s.scanning?'Scan läuft':s.polling?'Abfrage läuft':'ok');$('sBus').className=s.overload?'err':'';
$('sNext').textContent=s.polling?'läuft':dur(s.nextPoll);$('sVer').textContent=s.version;}catch(e){$('sBus').textContent='keine Verbindung'}}
async function info(){try{const i=await api('info');$('sWifi').textContent=i.ssid+' ('+i.rssi+' dBm)'}catch(e){}}

async function readings(){let list;try{list=await api('readings')}catch(e){return}
if(!list.length){$('meters').innerHTML='Noch keine Zähler ausgewählt. Bus scannen und Zähler hinzufügen.';$('meters').className='mut';return}
$('meters').className='';$('meters').innerHTML=list.map(m=>{
 let h='<div class="meter"><h3>'+esc(m.name)+' <span class="mut" style="font-weight:400;font-size:.85rem">Adr. '+m.address+' · '+m.baud+' Bd</span></h3>';
 if(m.polling)h+='<div class="mut">Abfrage läuft …</div>';
 if(m.ok===undefined)return h+(m.polling?'':'<div class="mut">Noch nicht abgefragt.</div>')+'</div>';
 const when=m.time?new Date(m.time*1000).toLocaleString('de-DE'):'vor '+dur(m.age);
 if(!m.ok)return h+'<div class="err">Fehler: '+esc(m.error)+' ('+when+')</div></div>';
 h+='<div class="mut" style="font-size:.88rem">'+esc(m.manufacturer)+' · ID '+String(m.id).padStart(8,'0')+' · '+(MED[m.medium]||m.mediumName)+' · Status 0x'+m.status.toString(16).padStart(2,'0')+' · '+when+'</div>';
 h+='<table><thead><tr><th>Wert</th><th class="num">Messwert</th><th>Einheit</th><th>Speicher</th></tr></thead><tbody>';
 for(const r of m.records){const v=r.value!==undefined?fmt(r.value):esc(r.text);
  h+='<tr><td>'+FN[r.function||0]+esc(NAMES[r.name]||r.name)+(r.tariff?' T'+r.tariff:'')+'</td><td class="num">'+v+'</td><td>'+esc(r.unit||'')+'</td><td class="mut">'+(r.storage?r.storage:'aktuell')+'</td></tr>'}
 h+='</tbody></table><details><summary>Rohdaten ('+m.frames+' Telegramm'+(m.frames>1?'e':'')+')</summary><pre style="white-space:pre-wrap"><code>'+esc(m.raw)+'</code></pre></details></div>';return h}).join('')}

function renderCfg(){if(document.activeElement!==$('interval'))$('interval').value=cfg.interval;
$('cfgMeters').innerHTML=cfg.meters.map((m,i)=>'<tr><td><input data-i="'+i+'" data-k="name" value="'+esc(m.name)+'"></td>'+
 '<td><input type="number" min="0" max="254" data-i="'+i+'" data-k="address" value="'+m.address+'"></td>'+
 '<td><select data-i="'+i+'" data-k="baud">'+[300,2400,9600].map(b=>'<option'+(b==m.baud?' selected':'')+'>'+b+'</option>').join('')+'</select></td>'+
 '<td class="mut">'+(m.manufacturer?esc(m.manufacturer)+' '+String(m.id).padStart(8,'0'):'–')+'</td>'+
 '<td><button class="sec" data-del="'+i+'">Entfernen</button></td></tr>').join('')||'<tr><td colspan="5" class="mut">Keine Zähler konfiguriert.</td></tr>'}
async function loadCfg(){cfg=await api('config');dirty=false;renderCfg()}
function markDirty(){dirty=true;$('cfgMsg').textContent='Ungespeicherte Änderungen';}
$('cfgMeters').addEventListener('input',e=>{const t=e.target,i=t.dataset.i;if(i===undefined)return;const k=t.dataset.k;cfg.meters[i][k]=k=='name'?t.value:Number(t.value);markDirty()});
$('cfgMeters').addEventListener('click',e=>{const d=e.target.dataset.del;if(d===undefined)return;cfg.meters.splice(d,1);renderCfg();markDirty()});
$('interval').addEventListener('input',e=>{cfg.interval=Number(e.target.value);markDirty()});
$('bAdd').onclick=()=>{cfg.meters.push({name:'Zähler '+(cfg.meters.length+1),address:0,baud:2400});renderCfg();markDirty()};
$('bSave').onclick=async()=>{try{cfg=await post('config',cfg);dirty=false;renderCfg();$('cfgMsg').textContent='Gespeichert, Abfrage gestartet.';setTimeout(readings,1500)}catch(e){$('cfgMsg').textContent='Fehler: '+e.message}};
$('bPoll').onclick=async()=>{await post('poll');$('pollMsg').textContent='Abfrage angestoßen …';setTimeout(()=>{$('pollMsg').textContent='';readings()},2500)};

let scanTimer=null,lastFound=[];
function renderScan(s){$('prog').style.width=s.progress+'%';
 $('scanMsg').textContent=s.running?'Adresse '+s.current+' @ '+s.baud+' Bd ('+s.progress+' %)':(s.found.length?s.found.length+' Zähler gefunden':'');
 $('bScan').disabled=s.running;$('bStop').disabled=!s.running;lastFound=s.found;
 $('found').innerHTML=s.found.map((f,i)=>'<tr><td>'+f.address+'</td><td>'+f.baud+'</td><td>'+esc(f.manufacturer||'?')+'</td><td>'+(f.detailed?String(f.id).padStart(8,'0'):'–')+'</td><td>'+(f.detailed?(MED[f.medium]||f.mediumName):'–')+'</td>'+
  '<td><button class="sec" data-add="'+i+'">Hinzufügen</button></td></tr>').join('')||(s.running?'':'<tr><td colspan="6" class="mut">Keine Ergebnisse.</td></tr>');
 if(s.running&&!scanTimer)scanTimer=setInterval(pollScan,1000);if(!s.running&&scanTimer){clearInterval(scanTimer);scanTimer=null}}
async function pollScan(){try{renderScan(await api('scan'))}catch(e){}}
$('bScan').onclick=async()=>{const bauds=[...document.querySelectorAll('.bd:checked')].map(c=>Number(c.value));
 try{renderScan(await post('scan',{from:Number($('from').value),to:Number($('to').value),bauds}))}catch(e){$('scanMsg').textContent='Fehler: '+e.message}};
$('bStop').onclick=async()=>renderScan(await post('scan/stop'));
$('found').addEventListener('click',e=>{const i=e.target.dataset.add;if(i===undefined)return;const f=lastFound[i];
 if(cfg.meters.some(m=>m.address==f.address&&f.address!=254)){$('cfgMsg').textContent='Adresse '+f.address+' ist schon konfiguriert.';return}
 cfg.meters.push({name:(f.manufacturer||'Zähler')+' '+(f.detailed?String(f.id).padStart(8,'0'):f.address),address:f.address,baud:f.baud,id:f.id,manufacturer:f.manufacturer,medium:f.medium});
 renderCfg();markDirty();$('cfgMsg').textContent='Zähler übernommen, bitte speichern.'});

status();info();loadCfg().then(readings);pollScan();
setInterval(status,3000);setInterval(()=>{if(!document.hidden)readings()},10000);setInterval(info,30000);
</script></body></html>)HTML";
