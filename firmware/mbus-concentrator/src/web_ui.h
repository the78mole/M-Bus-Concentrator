// Single-page web UI, served at "/".
#pragma once
#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><link rel="icon" href="data:,"><meta name="viewport" content="width=device-width,initial-scale=1">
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
a{color:var(--acc)}details{margin-top:.6rem}summary{cursor:pointer;color:var(--mut)}code{font-size:.8rem;word-break:break-all}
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
.term{background:#0d1117;color:#c9d1d9;font:12.5px/1.45 ui-monospace,Menlo,Consolas,monospace;height:62vh;overflow:auto;margin:0;padding:.6rem .8rem;border-radius:8px;white-space:pre-wrap;word-break:break-word}.term .e{color:#ff7b72}.term .m{color:#8b949e;font-style:italic}
.tip{position:absolute;pointer-events:none;background:var(--card);border:1px solid var(--bd);border-radius:6px;padding:.25rem .5rem;font-size:.8rem;box-shadow:0 2px 8px #0002;white-space:nowrap;display:none}
</style></head><body>
<header><div class="top"><h1>M-Bus Concentrator</h1>
<span class="pill"><span data-t="hBus"></span> <b id="sBus">–</b></span>
<span class="pill"><span data-t="hNext"></span> <b id="sNext">–</b></span>
<span class="pill"><span data-t="hWifi"></span> <b id="sWifi">–</b></span></div>
<nav><button data-tab="overview" data-t="tabOverview"></button><button data-tab="bus" data-t="tabBus"></button><button data-tab="settings" data-t="tabSettings"></button><button data-tab="log" data-t="tabLog"></button></nav></header>
<main>
<div class="tab" id="t-overview"><div class="cards">
<section><h2 data-t="hw"></h2><table class="kv"><tbody>
<tr><td data-t="hwBoard"></td><td>Olimex ESP32-S2-DevKit-Lipo Rev. B</td></tr>
<tr><td>Chip</td><td id="iChip">–</td></tr>
<tr><td data-t="hwFlash"></td><td id="iFlash">–</td></tr>
<tr><td data-t="hwRam"></td><td id="iRam">–</td></tr>
<tr><td>NVS</td><td id="iNvs">–</td></tr>
<tr><td data-t="hwMaster"></td><td data-t="hwMasterV"></td></tr>
<tr><td>UART</td><td>GPIO12 TX → TXD, GPIO13 RX ← RXD, 8E1</td></tr>
<tr><td>OVERLOAD (GPIO14)</td><td id="iOvl">–</td></tr>
<tr><td data-t="hwLed"></td><td data-t="hwLedV"></td></tr>
</tbody></table></section>
<section><h2 data-t="net"></h2><table class="kv"><tbody>
<tr><td>SSID</td><td id="iSsid">–</td></tr><tr><td data-t="signal"></td><td id="iRssi">–</td></tr><tr><td>Access Point</td><td id="iAp">–</td></tr>
<tr><td data-t="ipAddr"></td><td id="iIp">–</td></tr><tr><td>Hostname</td><td id="iHost">–</td></tr>
<tr><td>MAC</td><td id="iMac">–</td></tr></tbody></table>
<h3 data-t="apsHead"></h3><table><thead><tr><th>BSSID</th><th class="num" data-t="channel"></th><th class="num" data-t="signal"></th></tr></thead><tbody id="aps"><tr><td colspan="3" class="mut">–</td></tr></tbody></table>
<p><button id="bApScan" class="sec" data-t="apScan"></button> <button id="bApRe" class="sec" data-t="apBest"></button></p><p id="apMsg" class="mut"></p></section>
<section><h2>System</h2><table class="kv"><tbody>
<tr><td>Firmware</td><td id="iVer">–</td></tr><tr><td>ESP-IDF</td><td id="iSdk">–</td></tr>
<tr><td data-t="uptime"></td><td id="iUp">–</td></tr><tr><td data-t="clock"></td><td id="iTime">–</td></tr>
<tr><td data-t="timeServer"></td><td id="iNtp">–</td></tr>
<tr><td data-t="metersCfg"></td><td id="iMeters">–</td></tr><tr><td data-t="interval"></td><td id="iInt">–</td></tr>
<tr><td data-t="busLoad"></td><td id="iDuty">–</td></tr>
</tbody></table></section></div></div>

<div class="tab" id="t-bus">
<section><h2 data-t="meters"></h2>
<div class="row"><button id="bPoll" data-t="pollNow"></button><span id="pollMsg" class="mut"></span></div>
<div id="meters" class="mut"></div></section>
</div>

<div class="tab" id="t-settings"><section><h2 data-t="polling"></h2>
<div class="row"><span data-t="interval"></span> <input type="number" id="interval" min="10" step="10"> <span data-t="seconds"></span></div>
<table><thead><tr><th>Name</th><th data-t="address"></th><th>Baud</th><th>Info</th><th></th></tr></thead><tbody id="cfgMeters"></tbody></table>
<div class="row" style="margin-top:.8rem"><button id="bAdd" class="sec" data-t="addManual"></button>
<button id="bSave" data-t="save"></button><span id="cfgMsg" class="mut"></span></div></section>
<section><h2 data-t="busScan"></h2>
<div class="row"><label><input type="radio" name="smode" value="primary" checked> <span data-t="primaryAddrs"></span></label>
<label><input type="radio" name="smode" value="secondary"> <span data-t="secondaryAddrs"></span></label></div>
<div class="row"><span id="range"><span data-t="addresses"></span> <input type="number" id="from" min="0" max="250" value="0"> <span data-t="to"></span>
<input type="number" id="to" min="0" max="250" value="250"></span>
<span data-t="baudrate"></span> <label><input type="checkbox" class="bd" value="300"> 300</label>
<label><input type="checkbox" class="bd" value="2400" checked> 2400</label>
<label><input type="checkbox" class="bd" value="9600"> 9600</label>
<button id="bScan" data-t="scanStart"></button><button id="bStop" class="sec" disabled data-t="stop"></button></div>
<div class="row"><div class="bar"><div id="prog"></div></div><span id="scanMsg" class="mut"></span></div>
<table><thead id="foundHead"></thead><tbody id="found"></tbody></table>
<p class="mut" style="font-size:.85rem" id="scanHint"></p></section>
<section><h2 data-t="time"></h2>
<div class="row"><label><input type="checkbox" id="ntpGw"> <span data-t="ntpGw"></span></label></div>
<div class="row"><span data-t="ntpServer"></span> <input id="ntp" placeholder="pool.ntp.org" style="width:14rem"> <button id="bNtp" class="sec" data-t="ntpSync"></button><span id="ntpMsg" class="mut"></span></div>
<div class="mut" style="font-size:.85rem" data-t="ntpHint"></div></section>
<section><h2>MQTT</h2>
<div class="row"><label><input type="checkbox" id="mqOn"> <span data-t="mqOn"></span></label> <b id="mqState"></b></div>
<div class="row"><span data-t="mqHost"></span> <input id="mqHost" placeholder="mqtt.local" style="width:14rem"> <span>Port</span> <input id="mqPort" type="number" min="1" max="65535" style="width:6rem"></div>
<div class="row"><span data-t="mqUser"></span> <input id="mqUser" autocomplete="off" style="width:10rem"> <span data-t="mqPass"></span> <input id="mqPass" type="password" autocomplete="new-password" style="width:10rem"></div>
<div class="row"><span data-t="mqBase"></span> <input id="mqBase" placeholder="mbusmeters" style="width:12rem"> <span data-t="mqCid"></span> <input id="mqCid" style="width:12rem"> <label><input type="checkbox" id="mqRetain"> Retain</label></div>
<div class="row"><label><input type="checkbox" id="mqDisc"> <span data-t="mqDisc"></span></label> <span data-t="mqDpre"></span> <input id="mqDpre" placeholder="homeassistant" style="width:12rem"></div>
<div class="row"><button id="bMq" data-t="save"></button><span id="mqMsg" class="mut"></span></div>
<div class="mut" style="font-size:.85rem" id="mqHint"></div></section>
<section><h2 data-t="access"></h2><p><span data-t="state"></span> <b id="authState">–</b></p>
<div class="row"><input type="password" id="pw1" data-tp="pwNew" autocomplete="new-password"><input type="password" id="pw2" data-tp="pwRepeat" autocomplete="new-password">
<button id="bPw" data-t="pwSet"></button><button id="bPwOff" class="sec" data-t="pwOff"></button></div>
<label style="display:block;margin-top:.6rem"><input type="checkbox" id="pubRead"> <span data-t="pubRead"></span></label>
<p id="pwMsg" class="mut"></p>
<div class="mut" style="font-size:.85rem" data-t="pwHint"></div></section>
<section><h2 data-t="otaHead"></h2><p><span data-t="otaRunning"></span> <b id="otaVer">–</b></p>
<div class="row"><span data-t="ghRelease"></span> <select id="ghRel" style="min-width:16rem"></select> <button id="bGh" data-t="ghInstall" disabled></button> <a id="ghNotes" target="_blank" rel="noopener" data-t="ghNotes"></a></div>
<div class="row"><label><input type="checkbox" id="ghPre"> <span data-t="ghShowPre"></span></label></div>
<div class="row"><span data-t="ghUrl"></span> <input id="ghUrlIn" type="url" style="flex:1;min-width:16rem" placeholder="https://… / http://…/firmware.bin"> <input id="ghShaIn" style="width:12rem" data-tp="ghShaPh"> <button id="bGhUrl" class="sec" data-t="ghInstall"></button></div>
<div class="row"><div class="bar"><div id="ghProg"></div></div><span id="ghMsg" class="mut"></span></div>
<p class="mut" style="font-size:.85rem" data-t="otaManual"></p>
<div class="row"><input type="file" id="otaFile" accept=".bin"><button id="bOta" data-t="otaGo"></button></div>
<div class="row" style="margin-top:.6rem"><div class="bar"><div id="otaProg"></div></div><span id="otaMsg" class="mut"></span></div>
<div class="mut" style="font-size:.85rem" data-th="otaHint"></div></section>
<section><h2 data-t="device"></h2><div class="row"><span data-t="language"></span> <select id="lang"></select></div>
<div class="row"><button id="bReboot" class="sec" data-t="reboot"></button><span class="mut" style="font-size:.85rem" data-t="rebootHint"></span></div></section></div>
<div class="tab" id="t-log"><section><h2 data-t="logHead"></h2>
<div class="row"><input id="logFilter" data-tp="logFilterPh" style="flex:1;min-width:12rem"><label><input type="checkbox" id="logAuto" checked> <span data-t="logAuto"></span></label>
<button id="bLogPause" class="sec"></button><button id="bLogClear" class="sec" data-t="logClear"></button><button id="bLogSave" class="sec" data-t="logSave"></button><span id="logMsg" class="mut"></span></div>
<pre id="logOut" class="term"></pre><p class="mut" style="font-size:.85rem;margin-bottom:0" data-t="logHint"></p></section></div>
</main>
<script>
const $=id=>document.getElementById(id);let cfg={interval:900,meters:[]},status={},statusAt=0,lastSeq=-1,readingsList=[];
// ---- i18n: browser language if available, else English; choice kept in localStorage
const L={
de:{hBus:'Bus:',hNext:'Nächste Abfrage:',hWifi:'WLAN:',tabOverview:'Übersicht',tabBus:'Bus-Teilnehmer',tabSettings:'Einstellungen',
 hw:'Hardware',hwBoard:'Controller-Board',hwFlash:'Flash / Firmware',hwRam:'RAM (frei)',hwMaster:'M-Bus-Master',hwMasterV:'TTL-zu-M-Bus-Modul, ca. 27 V Ruhepegel, VIN aus 5 V (USB)',
 hwLed:'Status-LED (GPIO18)',hwLedV:'grün = ok, gelb = kein WLAN, rot = Überlast, blau flackernd = Verkehr auf dem M-Bus, rot/blau/grün rollend = Firmware-Update',
 net:'Netzwerk',signal:'Signal',ipAddr:'IP-Adresse',apsHead:'Access Points dieser SSID',channel:'Kanal',apScan:'Neu suchen',apBest:'Stärksten AP wählen',
 uptime:'Laufzeit',clock:'Uhrzeit',timeServer:'Zeitserver',metersCfg:'Zähler konfiguriert',interval:'Abfrageintervall',busLoad:'Bus-Belegung',
 meters:'Zähler',pollNow:'Jetzt abfragen',polling:'Abfrage',seconds:'Sekunden',address:'Adresse',addManual:'Zähler manuell hinzufügen',save:'Speichern',
 busScan:'Bus-Scan',primaryAddrs:'Primäradressen',secondaryAddrs:'Sekundäradressen',addresses:'Adressen',to:'bis',baudrate:'Baudrate',scanStart:'Scan starten',stop:'Stopp',
 time:'Uhrzeit',ntpGw:'Zuerst Default-Gateway fragen',ntpServer:'NTP-Server',ntpSync:'Jetzt synchronisieren',
 mqOn:'MQTT aktiv',mqHost:'Broker',mqUser:'Benutzer',mqPass:'Passwort',mqBase:'Basis-Topic',mqCid:'Client-ID',mqPassKept:'(gespeichert)',mqDisc:'Home-Assistant-Discovery',mqDpre:'Präfix',
 mqConn:'verbunden, {0} Nachrichten gesendet',mqLast:', zuletzt {0}',mqOff:'aus',mqDown:'nicht verbunden: {0}',
 mqHint:'Nach jeder Abfrage geht der Zähler im libmbus-JSON-Format (unskalierte Werte, Skala im Unit-Text) an <code>{0}/&lt;Sekundäradresse&gt;</code>, z. B. <code>{1}</code>. <code>{2}/status</code> meldet online/offline (Last Will), eine Nachricht an <code>{2}/cmd/poll</code> fragt sofort ab. Mit Discovery legt Home Assistant pro Zähler ein Gerät mit Energie, Volumen, Leistung, Durchfluss und Temperaturen an (skaliert per Template, Nutzdaten bleiben libmbus-kompatibel). Ohne TLS: nur Port 1883 mit Benutzer und Passwort.',
 ntpHint:'Mit Haken fragt das Gerät zuerst das Default-Gateway und nimmt den NTP-Server nur, wenn das Gateway nicht antwortet. Ohne Haken fragt es nur den NTP-Server. Gespeichert wird mit „Speichern“ oben.',
 access:'Zugangsschutz',state:'Status:',pwNew:'Neues Passwort',pwRepeat:'Wiederholen',pwSet:'Passwort setzen',pwOff:'Schutz entfernen',pubRead:'Status und Messwerte ohne Passwort lesbar (für Home Assistant o. Ä.)',
 pwHint:'Benutzername „admin“. Das Gerät speichert nur einen gesalzenen Hash. Passwort vergessen: BOOT-Taste am Board 5 s gedrückt halten, dann ist der Schutz entfernt. Die Verbindung ist unverschlüsseltes HTTP, das Passwort ist im WLAN also mitlesbar.',
 otaHead:'Firmware-Update',otaRunning:'Laufende Firmware:',otaGo:'Hochladen und neu starten',
 otaHint:'Die Firmware (Release-Asset bzw. <code>firmware.bin</code> aus <code>.pio/build/&lt;env&gt;/</code>) wird in den zweiten Firmware-Slot geschrieben. Erst wenn sie vollständig und gültig ist, startet das Gerät damit neu; sonst läuft die bisherige Firmware weiter. Die Konfiguration bleibt erhalten.',
 device:'Gerät',language:'Sprache',langAuto:'Automatisch (Browser)',reboot:'Neu starten',rebootHint:'Der Verlauf der Diagramme liegt im Browser und bleibt beim Neustart erhalten.',
 tabLog:'Log',logHead:'Log-Meldungen',logFilterPh:'Filter, z. B. poll: oder wifi:',logAuto:'Automatisch scrollen',logPause:'Anhalten',logResume:'Fortsetzen',logClear:'Leeren',logSave:'Als .txt speichern',
 logLost:'… ältere Meldungen verloren (Puffer übergelaufen)',liveOn:'live',liveOff:'Abfrage alle 2 s (keine Live-Verbindung)',logRestart:'— Gerät neu gestartet —',logLines:'{0} Zeilen',logPaused:'angehalten',
 logHint:'Das Gerät hält nur die letzten ~6 kB Meldungen und schickt neue sofort über die Live-Verbindung (ein WebSocket pro Browser, alle Tabs teilen ihn). Der Browser sammelt sie, solange die Seite offen ist; „Leeren“ betrifft nur die Anzeige.',
 overload:'ÜBERLAST',scanRunning:'Scan läuft',pollRunning:'Abfrage läuft',running:'läuft',notSynced:'nicht synchronisiert',noConn:'keine Verbindung',
 duty:'{0} % (Abfragelauf Ø {1} s, zuletzt {2} s, {3})',run1:'1 Lauf',runN:'{0} Läufe',noRun:'noch kein Abfragelauf',
 ovlOn:'aktiv – Bus überlastet oder Kurzschluss',ovlOff:'inaktiv (ok)',free:'frei',of:'von',chanN:', Kanal {0}',
 nvsEntries:' Einträge à 32 Byte',slot:' (Slot {0})',authOn:'Passwort gesetzt',authPub:', Status und Messwerte frei lesbar',authOff:'kein Passwort, Oberfläche offen',
 connected:'verbunden',apSearching:'Suche läuft …',apNone:'keine gefunden',apLegend:' = verbunden, Stand: vor {0}',error:'Fehler: {0}',apReconnect:'Verbindet neu, die Seite ist einige Sekunden nicht erreichbar …',
 ntpSrcGateway:'Default-Gateway',ntpSrcServer:'NTP-Server aus den Einstellungen',ntpNoAnswer:'keine Antwort ({0})',ntpWait:'wartet auf erste Antwort',
 ntpStepped:', Uhr gestellt',ntpOffset:', Abweichung {0} ms',ago:'vor {0}',ntpGwFail:' – Gateway antwortete nicht: {0}',
 noMeters:'Noch keine Zähler ausgewählt. Unter <a href="#settings">Einstellungen</a> den Bus scannen und Zähler übernehmen.',
 sec:'Sek. {0}',adr:'Adr. {0}',errTitle:'Fehler',polling2:'Abfrage läuft …',notPolled:'noch nicht abgefragt',history:'Verlauf {0}',
 noHist:'Noch kein Verlauf. Der Browser sammelt die veränderlichen Werte der letzten Stunde, solange diese Seite geöffnet ist.',
 allValues:'Alle Werte ({0})',value:'Wert',reading:'Messwert',unit:'Einheit',storage:'Speicher',current:'aktuell',raw1:'Rohdaten (1 Telegramm)',rawN:'Rohdaten ({0} Telegramme)',
 flowReturn:'Vor-/Rücklauf',noData:'keine Daten',now:'jetzt',pollTriggered:'Abfrage angestoßen …',bySecondary:'per Sekundäradresse',remove:'Entfernen',noCfgMeters:'Keine Zähler konfiguriert.',
 unsaved:'Ungespeicherte Änderungen',sent:'Anfrage gesendet.',meterN:'Zähler {0}',savedPolling:'Gespeichert, Abfrage gestartet.',saved:'Gespeichert.',
 pwShort:'Mindestens 6 Zeichen.',pwMismatch:'Die Eingaben stimmen nicht überein.',pwOffQ:'Passwortschutz entfernen?',otaPick:'Bitte zuerst eine .bin-Datei auswählen.',
 otaProgress:'Übertrage … {0} %',otaDone:'Fertig, das Gerät startet neu …',waitBack:'Gerät startet neu, warte auf Antwort … {0} s',connLost:'Verbindung abgebrochen.',rebootQ:'Gerät neu starten?',
 hintPrimary:'Ein einzelner Zähler antwortet immer auf Adresse 254 (Broadcast). Bei mehreren Zählern am Bus braucht jeder eine eigene Primäradresse oder wird per Sekundäradresse abgefragt.',
 hintSecondary:'Die Sekundärsuche grenzt die Ident-Nummern Ziffer für Ziffer ein (Wildcards). Mit „Setzen“ bekommt ein Zähler eine neue Primäradresse; das Gerät prüft sie danach mit einer Abfrage. Es wird die erste markierte Baudrate verwendet.',
 secAddr:'Sekundäradresse',manufacturer:'Hersteller',medium:'Medium',primAddr:'Primäradresse',newAddr:'Neue Adresse',adopt:'Übernehmen',
 searchMask:'Suche {0} ({1} Abfragen)',scanAt:'Adresse {0} @ {1} Bd ({2} %)',foundN:'{0} Zähler gefunden',set:'Setzen',
 adoptSecT:'Abfrage per Sekundäradresse, unabhängig von der Primäradresse',adoptSec:'Sekundär',adoptPriT:'Abfrage per Primäradresse {0}',adoptPri:'Primär',noResults:'Keine Ergebnisse.',
 range250:'0 bis 250',takenBy:'schon vergeben an {0}',setting:'wird gesetzt …',addrSet:'✓ Adresse {0} gesetzt',addr0:' (manche Zähler lehnen Adresse 0, den Werkszustand, ab)',
 dupPrimary:'Primäradresse {0} ist mehrfach vergeben, erst mit „Setzen“ eindeutig machen.',already:'{0} ist schon konfiguriert.',alreadyAddr:'Adresse {0} ist schon konfiguriert.',
 meter:'Zähler',adoptedSec:'Zähler per Sekundäradresse übernommen und gespeichert.',adoptedPri:'Zähler per Primäradresse {0} übernommen und gespeichert.',
 ghRelease:'Release von GitHub:',ghInstall:'Installieren',ghNotes:'Release-Notes',ghLatest:'neueste',ghPre:'Vorabversion',ghInstalled:'installiert',ghLoading:'lade Releases …',ghNone:'Noch keine Releases mit Firmware auf GitHub.',ghOffline:'GitHub nicht erreichbar ({0}). Der Browser braucht Internetzugang für die Liste.',ghConfirm:'Firmware {0} installieren? Der Browser lädt sie von GitHub und überträgt sie ans Gerät, das danach neu startet.',ghStarting:'Gerät lädt herunter …',ghProgress:'Gerät lädt herunter … {0} %',ghDone:'Installiert, das Gerät startet neu …',otaManual:'Oder eine Firmware-Datei von Hand hochladen:',ghShowPre:'Auch Testversionen anzeigen (Vorabversionen, PR-Builds „pr-N“)',ghUrl:'Oder von URL:',ghUrlConfirm:'Firmware von {0} installieren? Das Gerät startet danach neu.',ghShaPh:'SHA-256 (optional)',ghFetch:'Browser lädt herunter … {0} %',ghFetchErr:'Download fehlgeschlagen ({0}). Fremde HTTPS-Server müssen CORS erlauben; neue Builds erscheinen erst nach ein paar Minuten auf GitHub Pages.'},
en:{hBus:'Bus:',hNext:'Next poll:',hWifi:'WiFi:',tabOverview:'Overview',tabBus:'Meters',tabSettings:'Settings',
 hw:'Hardware',hwBoard:'Controller board',hwFlash:'Flash / firmware',hwRam:'RAM (free)',hwMaster:'M-Bus master',hwMasterV:'TTL to M-Bus module, approx. 27 V idle level, VIN from 5 V (USB)',
 hwLed:'Status LED (GPIO18)',hwLedV:'green = ok, yellow = no WiFi, red = overload, flickering blue = M-Bus traffic, rolling red/blue/green = firmware update',
 net:'Network',signal:'Signal',ipAddr:'IP address',apsHead:'Access points of this SSID',channel:'Channel',apScan:'Scan again',apBest:'Join strongest AP',
 uptime:'Uptime',clock:'Time',timeServer:'Time server',metersCfg:'Meters configured',interval:'Polling interval',busLoad:'Bus load',
 meters:'Meters',pollNow:'Poll now',polling:'Polling',seconds:'seconds',address:'Address',addManual:'Add meter manually',save:'Save',
 busScan:'Bus scan',primaryAddrs:'Primary addresses',secondaryAddrs:'Secondary addresses',addresses:'Addresses',to:'to',baudrate:'Baud rate',scanStart:'Start scan',stop:'Stop',
 time:'Time',ntpGw:'Ask the default gateway first',ntpServer:'NTP server',ntpSync:'Sync now',
 mqOn:'MQTT enabled',mqHost:'Broker',mqUser:'User',mqPass:'Password',mqBase:'Base topic',mqCid:'Client ID',mqPassKept:'(stored)',mqDisc:'Home Assistant discovery',mqDpre:'Prefix',
 mqConn:'connected, {0} messages sent',mqLast:', last {0}',mqOff:'off',mqDown:'not connected: {0}',
 mqHint:'After every read the meter is published in libmbus JSON format (unscaled values, scale in the unit text) to <code>{0}/&lt;secondary address&gt;</code>, e.g. <code>{1}</code>. <code>{2}/status</code> reports online/offline (last will); any message to <code>{2}/cmd/poll</code> polls right away. With discovery, Home Assistant creates one device per meter with energy, volume, power, flow and temperatures (scaled by template, the payload stays libmbus compatible). No TLS: plain port 1883 with user and password.',
 ntpHint:'When ticked, the device asks the default gateway first and uses the NTP server only if the gateway does not answer. Otherwise it asks only the NTP server. Stored with “Save” above.',
 access:'Access protection',state:'State:',pwNew:'New password',pwRepeat:'Repeat',pwSet:'Set password',pwOff:'Remove protection',pubRead:'Status and readings readable without password (for Home Assistant etc.)',
 pwHint:'User name “admin”. The device stores only a salted hash. Forgot the password: hold the BOOT button on the board for 5 s to remove the protection. The connection is unencrypted HTTP, so the password can be sniffed on the WiFi.',
 otaHead:'Firmware update',otaRunning:'Running firmware:',otaGo:'Upload and restart',
 otaHint:'The firmware (release asset or <code>firmware.bin</code> from <code>.pio/build/&lt;env&gt;/</code>) is written to the second firmware slot. The device only restarts with it once it is complete and valid; otherwise the current firmware keeps running. The configuration is kept.',
 device:'Device',language:'Language',langAuto:'Automatic (browser)',reboot:'Restart',rebootHint:'The chart history lives in the browser and survives a restart.',
 tabLog:'Log',logHead:'Log messages',logFilterPh:'Filter, e.g. poll: or wifi:',logAuto:'Auto-scroll',logPause:'Pause',logResume:'Resume',logClear:'Clear',logSave:'Save as .txt',
 logLost:'… older messages lost (buffer overflow)',liveOn:'live',liveOff:'polling every 2 s (no live connection)',logRestart:'— device restarted —',logLines:'{0} lines',logPaused:'paused',
 logHint:'The device keeps only the last ~6 kB of messages and pushes new ones right away over the live connection (one WebSocket per browser, shared by all tabs). The browser collects them while the page is open; “Clear” only affects the view.',
 overload:'OVERLOAD',scanRunning:'scanning',pollRunning:'polling',running:'running',notSynced:'not synchronised',noConn:'no connection',
 duty:'{0} % (poll run avg {1} s, last {2} s, {3})',run1:'1 run',runN:'{0} runs',noRun:'no poll run yet',
 ovlOn:'active – bus overloaded or short circuit',ovlOff:'inactive (ok)',free:'free',of:'of',chanN:', channel {0}',
 nvsEntries:' entries of 32 bytes',slot:' (slot {0})',authOn:'password set',authPub:', status and readings public',authOff:'no password, UI open',
 connected:'connected',apSearching:'Scanning …',apNone:'none found',apLegend:' = connected, as of {0}',error:'Error: {0}',apReconnect:'Reconnecting, the page is unreachable for a few seconds …',
 ntpSrcGateway:'default gateway',ntpSrcServer:'NTP server from the settings',ntpNoAnswer:'no answer ({0})',ntpWait:'waiting for the first answer',
 ntpStepped:', clock set',ntpOffset:', offset {0} ms',ago:'{0} ago',ntpGwFail:' – gateway did not answer: {0}',
 noMeters:'No meters selected yet. Scan the bus under <a href="#settings">Settings</a> and add meters.',
 sec:'Sec. {0}',adr:'Addr. {0}',errTitle:'Error',polling2:'Polling …',notPolled:'not polled yet',history:'History {0}',
 noHist:'No history yet. The browser collects the changing values of the last hour while this page is open.',
 allValues:'All values ({0})',value:'Value',reading:'Reading',unit:'Unit',storage:'Storage',current:'current',raw1:'Raw data (1 telegram)',rawN:'Raw data ({0} telegrams)',
 flowReturn:'Flow/return',noData:'no data',now:'now',pollTriggered:'Poll triggered …',bySecondary:'via secondary address',remove:'Remove',noCfgMeters:'No meters configured.',
 unsaved:'Unsaved changes',sent:'Request sent.',meterN:'Meter {0}',savedPolling:'Saved, polling started.',saved:'Saved.',
 pwShort:'At least 6 characters.',pwMismatch:'The entries do not match.',pwOffQ:'Remove password protection?',otaPick:'Please select a .bin file first.',
 otaProgress:'Uploading … {0} %',otaDone:'Done, the device is restarting …',waitBack:'Device is restarting, waiting for it … {0} s',connLost:'Connection lost.',rebootQ:'Restart the device?',
 hintPrimary:'A single meter always answers on address 254 (broadcast). With several meters on the bus each needs its own primary address or is read via its secondary address.',
 hintSecondary:'The secondary search narrows down the identification numbers digit by digit (wildcards). “Set” gives a meter a new primary address; the device then verifies it with a read. The first ticked baud rate is used.',
 secAddr:'Secondary address',manufacturer:'Manufacturer',medium:'Medium',primAddr:'Primary address',newAddr:'New address',adopt:'Add',
 searchMask:'Searching {0} ({1} probes)',scanAt:'Address {0} @ {1} Bd ({2} %)',foundN:'{0} meter(s) found',set:'Set',
 adoptSecT:'Read via secondary address, independent of the primary address',adoptSec:'Secondary',adoptPriT:'Read via primary address {0}',adoptPri:'Primary',noResults:'No results.',
 range250:'0 to 250',takenBy:'already used by {0}',setting:'setting …',addrSet:'✓ address {0} set',addr0:' (some meters refuse address 0, the factory default)',
 dupPrimary:'Primary address {0} is used more than once, make it unique with “Set” first.',already:'{0} is already configured.',alreadyAddr:'Address {0} is already configured.',
 meter:'Meter',adoptedSec:'Meter added via secondary address and saved.',adoptedPri:'Meter added via primary address {0} and saved.',
 ghRelease:'Release from GitHub:',ghInstall:'Install',ghNotes:'Release notes',ghLatest:'latest',ghPre:'pre-release',ghInstalled:'installed',ghLoading:'loading releases …',ghNone:'No releases with firmware on GitHub yet.',ghOffline:'GitHub not reachable ({0}). The browser needs internet access for the list.',ghConfirm:'Install firmware {0}? The browser downloads it from GitHub and sends it to the device, which restarts afterwards.',ghStarting:'Device is downloading …',ghProgress:'Device is downloading … {0} %',ghDone:'Installed, the device is restarting …',otaManual:'Or upload a firmware file by hand:',ghShowPre:'Also show test versions (pre-releases, PR builds “pr-N”)',ghUrl:'Or from URL:',ghUrlConfirm:'Install firmware from {0}? The device restarts afterwards.',ghShaPh:'SHA-256 (optional)',ghFetch:'Browser downloading … {0} %',ghFetchErr:'Download failed ({0}). Other HTTPS servers must allow CORS; new builds take a few minutes to appear on GitHub Pages.'}};
const LANG_NAMES={de:'Deutsch',en:'English'};
function pickLang(){const s=localStorage.getItem('lang');if(L[s])return s;for(const l of navigator.languages||[navigator.language||'']){const b=l.slice(0,2).toLowerCase();if(L[b])return b}return 'en'}
let lang=pickLang();
const t=(k,...a)=>(L[lang][k]??L.en[k]??k).replace(/\{(\d)\}/g,(_,i)=>a[i]);
const loc=()=>lang=='de'?'de-DE':'en-GB',n1=v=>v.toLocaleString(loc(),{maximumFractionDigits:1});
// German names for the decoder's (English) record names and the medium codes
const NAMES_L={de:{'Energy':'Energie','Volume':'Volumen','Power':'Leistung','Volume flow':'Durchfluss','Flow temperature':'Vorlauf','Return temperature':'Rücklauf','Temperature difference':'Temperaturdifferenz','Date':'Datum','Date/time':'Datum/Uhrzeit','Fabrication number':'Fabriknummer','Operating time':'Betriebsdauer','On time':'Einschaltdauer','Error flags':'Fehlerflags','Firmware version':'Firmware-Version','Software version':'Software-Version','Mass':'Masse','External temperature':'Außentemperatur','Pressure':'Druck','Averaging duration':'Mittelungsdauer','Actuality duration':'Aktualitätsdauer','Manufacturer specific':'Herstellerspezifisch','Mass flow':'Massenstrom'},
 en:{'Flow temperature':'Flow','Return temperature':'Return'}};
const MED_L={de:{0:'Sonstige',2:'Strom',3:'Gas',4:'Wärme (Rücklauf)',6:'Warmwasser',7:'Wasser',10:'Kälte (Rücklauf)',11:'Kälte (Vorlauf)',12:'Wärme (Vorlauf)',13:'Wärme/Kälte',22:'Kaltwasser'},
 en:{0:'Other',2:'Electricity',3:'Gas',4:'Heat (outlet)',6:'Hot water',7:'Water',10:'Cooling (outlet)',11:'Cooling (inlet)',12:'Heat (inlet)',13:'Heat/cooling',22:'Cold water'}};
const FN_L={de:['','Max ','Min ','Fehler '],en:['','Max ','Min ','Error ']};
const nm=n=>NAMES_L[lang][n]||n,med=(c,fallback)=>MED_L[lang][c]||fallback;
function applyI18n(){document.documentElement.lang=lang;
 document.querySelectorAll('[data-t]').forEach(e=>e.textContent=t(e.dataset.t));
 document.querySelectorAll('[data-th]').forEach(e=>e.innerHTML=t(e.dataset.th));
 document.querySelectorAll('[data-tp]').forEach(e=>e.placeholder=t(e.dataset.tp));
 const sel=localStorage.getItem('lang')||'';$('lang').innerHTML='<option value="">'+t('langAuto')+'</option>'+Object.keys(L).map(k=>'<option value="'+k+'"'+(k==sel?' selected':'')+'>'+LANG_NAMES[k]+'</option>').join('')}
const hist={},open=new Set(JSON.parse(localStorage.getItem('open')||'[]'));
const api=async(p,o)=>{const r=await fetch('/api/'+p,o);const j=await r.json();if(!r.ok)throw new Error(j.error||r.status);return j};
const post=(p,b)=>api(p,{method:'POST',headers:{'Content-Type':'application/json'},body:b?JSON.stringify(b):''});
const esc=s=>String(s??'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const dur=s=>s<90?Math.round(s)+' s':s<5400?Math.round(s/60)+' min':s<172800?(s/3600).toFixed(1)+' h':Math.round(s/86400)+' d';
const fmt=v=>v==null?'–':v.toLocaleString(loc(),{maximumFractionDigits:Math.abs(v)>=1000?1:3});
const bytes=b=>b>=1048576?(b/1048576).toFixed(1)+' MB':Math.round(b/1024)+' kB';
const KEY=['Energy','Power','Volume flow','Flow temperature','Return temperature','Volume'];
const COUNTERS=['Energy','Volume','Mass','Operating time','On time','HCA units'];
const id8=v=>String(v).padStart(8,'0');

function ntpText(n){if(!n)return '–';if(!n.synced)return n.error?t('ntpNoAnswer',n.error):t('ntpWait');
 let s=n.server+' ('+t(n.source=='gateway'?'ntpSrcGateway':'ntpSrcServer')+'), Stratum '+n.stratum+(n.stepped?t('ntpStepped'):t('ntpOffset',n.offsetMs));if(status.time)s+=', '+t('ago',dur(Math.max(0,status.time-n.lastSync)));
 if(n.error)s+=t('ntpGwFail',n.error);return s}
// ---- tabs
function showTab(t){if(!$('t-'+t))t='overview';document.querySelectorAll('.tab').forEach(e=>e.classList.toggle('act',e.id=='t-'+t));
 document.querySelectorAll('nav button').forEach(b=>b.classList.toggle('act',b.dataset.tab==t));if(location.hash!='#'+t)history.replaceState(null,'','#'+t);if(t=='bus')drawAll();if(t=='log')setTimeout(()=>{renderLog();pollLog()})}
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>showTab(b.dataset.tab));
addEventListener('hashchange',()=>showTab(location.hash.slice(1)));

// ---- status / overview
async function loadStatus(){try{await applyStatus(await api('status'))}catch(e){$('sBus').textContent=t('noConn');$('sBus').className='err'}}
async function applyStatus(st){status=st;statusAt=Date.now();
 $('sBus').textContent=status.overload?t('overload'):(status.scanning?t('scanRunning'):status.polling?t('pollRunning'):'ok');$('sBus').className=status.overload?'err':'';
 $('sNext').textContent=status.polling?t('running'):dur(status.nextPoll);$('iVer').textContent=status.version;$('iUp').textContent=dur(status.uptime);
 $('iTime').textContent=status.time?new Date(status.time*1000).toLocaleString(loc()):t('notSynced');
 $('iNtp').textContent=ntpText(status.ntp);
 $('iMeters').textContent=status.meters;$('iInt').textContent=dur(status.interval);
 const bus=status.bus;$('iDuty').textContent=bus?t('duty',n1(bus.dutyPct),n1(bus.avgRunMs/1000),n1(bus.lastRunMs/1000),bus.runs==1?t('run1'):t('runN',bus.runs)):t('noRun');
 $('iOvl').textContent=status.overload?t('ovlOn'):t('ovlOff');$('iOvl').className=status.overload?'err':'ok';
 if(status.seq!==lastSeq){lastSeq=status.seq;await loadReadings()}}
let mq=null;
function mqFill(force){if(!mq)return;const f=(id,v)=>{if(force||document.activeElement!==$(id))$(id).value=v};
 if(force){$('mqOn').checked=mq.enabled;$('mqRetain').checked=mq.retain;$('mqDisc').checked=mq.discovery;f('mqDpre',mq.discoveryPrefix);f('mqHost',mq.host);f('mqPort',mq.port);f('mqUser',mq.user);f('mqBase',mq.baseTopic);f('mqCid',mq.clientId);$('mqPass').value=''}
 $('mqPass').placeholder=mq.hasPassword?t('mqPassKept'):'';$('mqCid').placeholder=mq.defaultClientId;
 const st=!mq.enabled?t('mqOff'):mq.connected?t('mqConn',mq.published)+(mq.lastPublish?t('mqLast',new Date(mq.lastPublish*1000).toLocaleTimeString(loc())):''):t('mqDown',mq.error||mq.state);
 $('mqState').textContent=st;$('mqState').className=mq.enabled?(mq.connected?'ok':'err'):'';
 const base=esc(mq.baseTopic||'mbusmeters'),cid=esc(mq.clientId||mq.defaultClientId),m=cfg.meters.find(x=>x.secondary);
 $('mqHint').innerHTML=t('mqHint',base,base+'/'+(m?esc(m.secondary):'71748504A7320704'),cid)}
async function loadMqtt(force){try{mq=await api('mqtt');mqFill(force)}catch(e){}}
$('bMq').onclick=async()=>{const b={enabled:$('mqOn').checked,host:$('mqHost').value.trim(),port:+$('mqPort').value||1883,user:$('mqUser').value.trim(),
 baseTopic:$('mqBase').value.trim()||'mbusmeters',clientId:$('mqCid').value.trim(),retain:$('mqRetain').checked,discovery:$('mqDisc').checked,discoveryPrefix:$('mqDpre').value.trim()||'homeassistant'};if($('mqPass').value)b.password=$('mqPass').value;
 try{mq=await post('mqtt',b);mqFill(true);$('mqMsg').textContent=t('saved');setTimeout(()=>loadMqtt(),3000)}catch(e){$('mqMsg').textContent=t('error',e.message)}};
async function loadInfo(){loadMqtt(!mq);try{const i=await api('info');$('sWifi').textContent=i.ssid+' ('+i.rssi+' dBm)';
 $('iChip').textContent=i.chip+' Rev. '+i.chipRev+', '+i.cpuMHz+' MHz';$('iFlash').textContent=bytes(i.flash)+', Firmware '+bytes(i.sketch)+' ('+t('free')+' '+bytes(i.sketchFree)+')';
 $('iRam').textContent='Heap '+bytes(status.heap||0)+' '+t('of')+' '+bytes(i.heapSize)+(i.psram?', PSRAM '+bytes(i.psramFree)+' '+t('of')+' '+bytes(i.psram):'');
 $('iSsid').textContent=i.ssid;$('iRssi').textContent=i.rssi+' dBm';$('iAp').textContent=(i.bssid||'–')+(i.channel?t('chanN',i.channel):'');$('iIp').textContent=i.ip;$('iHost').textContent=i.hostname+'.local';$('iMac').textContent=i.mac;if(i.nvs)$('iNvs').textContent=Object.entries(i.nvs).map(([k,v])=>k+' '+v.used+'/'+v.total+' ('+Math.round(v.used*100/v.total)+' %)').join(', ')+t('nvsEntries');$('otaVer').textContent=(status.version||'?')+(i.partition?t('slot',i.partition):'');$('authState').textContent=i.authEnabled?t('authOn')+(i.publicRead?t('authPub'):''):t('authOff');$('authState').className=i.authEnabled?'ok':'';$('pubRead').checked=!!i.publicRead;$('iSdk').textContent=i.sdk}catch(e){}}

async function loadAps(){try{const a=await api('wifi/aps');
 $('aps').innerHTML=a.aps.length?a.aps.map(x=>'<tr'+(x.connected?' style="font-weight:600"':'')+'><td style="white-space:nowrap">'+(x.connected?'<span class="ok" title="'+t('connected')+'">●</span> ':'<span style="visibility:hidden">●</span> ')+esc(x.bssid)+'</td><td class="num">'+x.channel+'</td><td class="num" style="white-space:nowrap">'+x.rssi+' dBm</td></tr>').join(''):'<tr><td colspan="3" class="mut">'+(a.scanning?t('apSearching'):t('apNone'))+'</td></tr>';
 $('apMsg').innerHTML=a.scanning?t('apSearching'):(a.age!=null?'<span class="ok">●</span>'+t('apLegend',dur(a.age)):'');if(a.scanning)setTimeout(loadAps,1500)}catch(e){}}
$('bApScan').onclick=async()=>{try{await post('wifi/aps');$('apMsg').textContent=t('apSearching');setTimeout(loadAps,2500)}catch(e){$('apMsg').textContent=t('error',e.message)}};
$('bApRe').onclick=async()=>{try{await post('wifi/reconnect')}catch(e){}$('apMsg').textContent=t('apReconnect');setTimeout(()=>{loadInfo();loadAps()},12000)};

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
 if(!readingsList.length){el.className='mut';el.innerHTML=t('noMeters');return}
 el.className='';el.innerHTML=readingsList.map(m=>{const isOpen=open.has(m.index);
  const adr=m.secondary?t('sec',m.secondary):t('adr',m.address);
  let st='<span class="dot"></span>',sub=adr+' · '+m.baud+' Bd',chips='';
  if(m.ok===true){st='<span class="dot ok" title="ok"></span>';sub=esc(m.manufacturer)+' · '+id8(m.id)+' · '+esc(med(m.medium,m.mediumName))+' · '+adr;
   chips=KEY.map(k=>cur(m,k)).filter(Boolean).slice(0,4).map(r=>'<div class="chip"><span>'+esc(nm(r.name))+'</span>'+fmt(r.value)+' '+esc(r.unit||'')+'</div>').join('')}
  else if(m.ok===false){st='<span class="dot err" title="'+t('errTitle')+'"></span>';chips='<div class="chip err">'+esc(m.error)+'</div>'}
  if(m.polling)chips='<div class="chip mut">'+t('polling2')+'</div>'+chips;
  const when=m.ok===undefined?t('notPolled'):(m.time?new Date(m.time*1000).toLocaleTimeString(loc()):t('ago',dur(m.age)));
  let h='<div class="panel'+(isOpen?' open':'')+'" data-i="'+m.index+'"><div class="ph">'+st+'<span class="chev">▶</span><div><div class="pn">'+esc(m.name)+'</div><div class="ps">'+sub+' · '+when+'</div></div><div class="chips">'+chips+'</div></div><div class="pb">';
  if(isOpen){const hs=hist[m.index];
   const cnt=(m.records||[]).filter(r=>COUNTERS.includes(r.name)&&!r.storage&&!r.function&&!r.tariff&&!r.subunit&&r.value!==undefined);
   if(cnt.length)h+='<div class="tiles">'+cnt.map(r=>'<div class="tile"><span>'+esc(nm(r.name))+'</span><b>'+fmt(r.value)+'</b> '+esc(r.unit||'')+'</div>').join('')+'</div>';
   if(hs&&hs.series.length){h+='<div class="charts">'+chartGroups(hs).map((g,gi)=>'<div class="ch"><h4><div>'+esc(g.title)+(g.ks.length>1?g.ks.map((k,j)=>'<span class="lg"><i style="background:var('+COL[j]+')"></i>'+esc(nm(hs.series[k].name))+'</span>').join(''):'')+'</div><span>'+esc(hs.series[g.ks[0]].unit)+'</span></h4><canvas data-i="'+m.index+'" data-g="'+gi+'" role="img" aria-label="'+esc(t('history',g.title))+'"></canvas><div class="tip"></div></div>').join('')+'</div>'}
   else h+='<div class="mut" style="margin-top:.6rem">'+t('noHist')+'</div>';
   if(m.records){h+='<details><summary>'+t('allValues',m.records.length)+'</summary><table><thead><tr><th>'+t('value')+'</th><th class="num">'+t('reading')+'</th><th>'+t('unit')+'</th><th>'+t('storage')+'</th></tr></thead><tbody>'+
    m.records.map(r=>'<tr><td>'+FN_L[lang][r.function||0]+esc(nm(r.name))+(r.tariff?' T'+r.tariff:'')+'</td><td class="num">'+(r.value!==undefined?fmt(r.value):esc(r.text))+'</td><td>'+esc(r.unit||'')+'</td><td class="mut">'+(r.storage||t('current'))+'</td></tr>').join('')+
    '</tbody></table></details><details><summary>'+(m.frames>1?t('rawN',m.frames):t('raw1'))+'</summary><pre style="white-space:pre-wrap"><code>'+esc(m.raw)+'</code></pre></details>'}}
  return h+'</div></div>'}).join('');drawAll()}
$('meters').addEventListener('click',async e=>{const ph=e.target.closest('.ph');if(!ph)return;const i=Number(ph.parentNode.dataset.i);
 if(open.has(i))open.delete(i);else open.add(i);localStorage.setItem('open',JSON.stringify([...open]));renderMeters()});

// ---- charts: fixed 60 min window; flow + return temperature share one chart (same unit)
const COL=['--series','--series2'];
function chartGroups(hs){const idx=n=>hs.series.findIndex(s=>s.name==n),f=idx('Flow temperature'),r=idx('Return temperature'),g=[];
 if(f>=0&&r>=0&&hs.series[f].unit==hs.series[r].unit)g.push({title:t('flowReturn'),ks:[f,r]});
 hs.series.forEach((s,k)=>{if(g.length&&g[0].ks.length>1&&g[0].ks.includes(k))return;g.push({title:nm(s.name),ks:[k]})});return g}
function css(v){return getComputedStyle(document.documentElement).getPropertyValue(v).trim()}
function niceTicks(lo,hi,n){if(lo==hi){const d=Math.abs(lo)*0.001||1;lo-=d;hi+=d}const raw=(hi-lo)/n,mag=Math.pow(10,Math.floor(Math.log10(raw))),
 step=[1,2,2.5,5,10].map(f=>f*mag).find(s=>s>=raw);const a=Math.floor(lo/step)*step,b=Math.ceil(hi/step)*step,t=[];for(let x=a;x<=b+step/2;x+=step)t.push(+x.toPrecision(12));return t}
function drawChart(cv,hj){const i=cv.dataset.i,hs=hist[i];if(!hs||!cv.isConnected)return;const g=chartGroups(hs)[cv.dataset.g];if(!g)return;
 const dpr=window.devicePixelRatio||1,W=cv.clientWidth,H=cv.clientHeight;if(!W)return;cv.width=W*dpr;cv.height=H*dpr;
 const c=cv.getContext('2d');c.scale(dpr,dpr);c.clearRect(0,0,W,H);const L=46,R=8,T=6,B=20,pw=W-L-R,ph=H-T-B;
 c.font='11px system-ui,sans-serif';c.fillStyle=css('--mut');
 const vals=[];g.ks.forEach(k=>hs.series[k].v.forEach(v=>{if(v!=null)vals.push(v)}));
 if(!vals.length){c.fillText(t('noData'),L,T+ph/2);cv._g=null;return}
 const ticks=niceTicks(Math.min(...vals),Math.max(...vals),3),y0=ticks[0],y1=ticks[ticks.length-1];
 const X=t=>L+(t+3600)/3600*pw,Y=v=>T+ph-(v-y0)/(y1-y0)*ph;
 c.strokeStyle=css('--grid');c.lineWidth=1;c.textAlign='right';c.textBaseline='middle';
 for(const t of ticks){const y=Math.round(Y(t))+.5;c.beginPath();c.moveTo(L,y);c.lineTo(L+pw,y);c.stroke();c.fillText(fmt(t),L-6,y)}
 c.textAlign='center';c.textBaseline='top';[-60,-45,-30,-15,0].forEach(m=>c.fillText(m?m+' min':t('now'),Math.min(Math.max(X(m*60),L+14),L+pw-14),T+ph+5));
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
 tip.textContent=(ago<30?t('now'):t('ago',dur(ago)))+': '+cv._g.ks.map(k=>{const s=hs.series[k];return (cv._g.ks.length>1?nm(s.name)+' ':'')+fmt(s.v[best])+' '+s.unit}).join(' · ');
 tip.style.display='block';const bx=cv._X(-ago);tip.style.left=Math.min(Math.max(bx-tip.offsetWidth/2,0),cv.clientWidth-tip.offsetWidth)+'px';tip.style.top='22px'});
$('meters').addEventListener('pointerout',e=>{const cv=e.target.closest('canvas');if(!cv)return;drawChart(cv);cv.nextElementSibling.style.display='none'});
addEventListener('resize',drawAll);
$('bPoll').onclick=async()=>{await post('poll');$('pollMsg').textContent=t('pollTriggered');setTimeout(()=>$('pollMsg').textContent='',4000)};

// ---- settings
function renderCfg(){if(document.activeElement!==$('interval'))$('interval').value=cfg.interval;if(document.activeElement!==$('ntp'))$('ntp').value=cfg.ntp??'pool.ntp.org';$('ntpGw').checked=cfg.ntpGateway!==false;
$('cfgMeters').innerHTML=cfg.meters.map((m,i)=>'<tr><td><input data-i="'+i+'" data-k="name" value="'+esc(m.name)+'"></td>'+
 '<td>'+(m.secondary?'<span class="mut" title="'+t('bySecondary')+'">S '+esc(m.secondary)+'</span>':'<input type="number" min="0" max="254" data-i="'+i+'" data-k="address" value="'+m.address+'">')+'</td>'+
 '<td><select data-i="'+i+'" data-k="baud">'+[300,2400,9600].map(b=>'<option'+(b==m.baud?' selected':'')+'>'+b+'</option>').join('')+'</select></td>'+
 '<td class="mut">'+(m.manufacturer?esc(m.manufacturer)+' '+id8(m.id):'–')+'</td>'+
 '<td><button class="sec" data-del="'+i+'">'+t('remove')+'</button></td></tr>').join('')||'<tr><td colspan="5" class="mut">'+t('noCfgMeters')+'</td></tr>'}
async function loadCfg(){cfg=await api('config');renderCfg()}
function markDirty(m){$('cfgMsg').textContent=m||t('unsaved')}
$('cfgMeters').addEventListener('input',e=>{const t=e.target,i=t.dataset.i;if(i===undefined)return;const k=t.dataset.k;cfg.meters[i][k]=k=='name'?t.value:Number(t.value);markDirty()});
$('cfgMeters').addEventListener('click',e=>{const d=e.target.dataset.del;if(d===undefined)return;cfg.meters.splice(d,1);renderCfg();markDirty()});
$('interval').addEventListener('input',e=>{cfg.interval=Number(e.target.value);markDirty()});
$('ntp').addEventListener('input',e=>{cfg.ntp=e.target.value.trim();markDirty()});
$('ntpGw').addEventListener('change',e=>{cfg.ntpGateway=e.target.checked;markDirty()});
$('bNtp').onclick=async()=>{try{await post('ntp/sync');$('ntpMsg').textContent=t('sent');setTimeout(async()=>{await loadStatus();$('ntpMsg').textContent=ntpText(status.ntp)},3500)}catch(e){$('ntpMsg').textContent=t('error',e.message)}};
$('bAdd').onclick=()=>{cfg.meters.push({name:t('meterN',cfg.meters.length+1),address:0,baud:2400});renderCfg();markDirty()};
$('bSave').onclick=async()=>{try{cfg=await post('config',cfg);renderCfg();markDirty(t('savedPolling'));open.clear();localStorage.setItem('open','[]');setTimeout(loadReadings,1500)}catch(e){markDirty(t('error',e.message))}};
async function setAuth(b){try{await post('auth',b);$('pwMsg').textContent=t('saved');$('pw1').value=$('pw2').value='';loadInfo()}catch(e){$('pwMsg').textContent=t('error',e.message)}}
$('bPw').onclick=()=>{const a=$('pw1').value,b=$('pw2').value;if(a.length<6){$('pwMsg').textContent=t('pwShort');return}if(a!=b){$('pwMsg').textContent=t('pwMismatch');return}setAuth({password:a})};
$('bPwOff').onclick=()=>{if(confirm(t('pwOffQ')))setAuth({password:''})};
$('pubRead').onchange=e=>setAuth({publicRead:e.target.checked});
// uploads a firmware image to the device; sha (optional): the device rejects a different image
// after a restart: reload as soon as the device answers again (fresh uptime), not after a fixed delay
// A restart shows as an outage or as an uptime that did not keep counting since the request
// (the old firmware may still answer for a few seconds, e.g. while a URL update finishes).
function waitBack(msg){const t0=Date.now(),up0=statusAt?status.uptime+(t0-statusAt)/1000:Infinity;let down=false;
 const tick=async()=>{const el=(Date.now()-t0)/1000;if(msg)$(msg).textContent=t('waitBack',Math.round(el));
 try{const r=await fetch('/api/status',{cache:'no-store',signal:AbortSignal.timeout(2000)});
  if(r.ok){const up=(await r.json()).uptime;if(down||up<up0+el-1)return location.reload()}else down=true}catch(e){down=true}
 if(el>120)return location.reload();setTimeout(tick,1500)};setTimeout(tick,1500)}
function setOtaBusy(b){$('bGh').disabled=$('bGhUrl').disabled=$('bOta').disabled=b}
function uploadFw(blob,name,sha,bar,msg){const fd=new FormData();fd.append('firmware',blob,name);const x=new XMLHttpRequest();
 x.open('POST','/api/ota'+(sha?'?sha256='+encodeURIComponent(sha):''));setOtaBusy(true);
 x.upload.onprogress=e=>{if(e.lengthComputable){const p=Math.round(e.loaded*100/e.total);$(bar).style.width=p+'%';$(msg).textContent=t('otaProgress',p)}};
 x.onload=()=>{if(x.status==200){$(msg).textContent=t('otaDone');waitBack(msg)}else{let m=x.status;try{m=JSON.parse(x.responseText).error}catch(e){}$(msg).textContent=t('error',m);setOtaBusy(false)}};
 x.onerror=()=>{$(msg).textContent=t('connLost');setOtaBusy(false)};x.send(fd)}
$('bOta').onclick=()=>{const f=$('otaFile').files[0];if(!f){$('otaMsg').textContent=t('otaPick');return}uploadFw(f,f.name,'','otaProg','otaMsg')};
// ---- firmware from GitHub releases: the browser lists them and downloads the image from GitHub Pages
// (release assets have no CORS headers; the release/PR workflows copy each image to Pages)
const REPO='the78mole/M-Bus-Concentrator',PAGES='https://the78mole.github.io/M-Bus-Concentrator/fw/';let releases=[],ghLoaded=false;
async function loadReleases(){$('ghMsg').textContent=t('ghLoading');
 try{const r=await fetch('https://api.github.com/repos/'+REPO+'/releases?per_page=50');if(!r.ok)throw new Error(r.status);
  releases=(await r.json()).filter(x=>!x.draft).map(x=>({tag:x.tag_name,label:x.prerelease&&x.name||x.tag_name,date:x.published_at||x.created_at,pre:x.prerelease,notes:x.html_url,
   asset:(x.assets||[]).find(a=>/\.bin$/.test(a.name)&&!/factory/.test(a.name))})).filter(x=>x.asset).sort((a,b)=>b.date.localeCompare(a.date));
  ghLoaded=true;renderReleases()}catch(e){releases=[];$('ghRel').innerHTML='';$('bGh').disabled=true;$('ghMsg').textContent=t('ghOffline',e.message)}}
const shownReleases=()=>$('ghPre').checked?releases:releases.filter(x=>!x.pre);
function renderReleases(){if(!ghLoaded)return;const list=shownReleases();
 if(!list.length){$('ghRel').innerHTML='';$('bGh').disabled=true;$('ghMsg').textContent=t('ghNone');ghNotes();return}
 const latest=releases.find(x=>!x.pre)||list[0],cur=String(status.version||'').replace(/^v/,'');
 $('ghRel').innerHTML=list.map((x,i)=>{const tags=[x==latest?t('ghLatest'):'',x.pre?t('ghPre'):'',x.label.replace(/^v/,'')==cur?t('ghInstalled'):''].filter(Boolean);
  return '<option value="'+i+'"'+(x==latest?' selected':'')+'>'+esc(x.label)+' · '+new Date(x.date).toLocaleDateString(loc())+(tags.length?' ('+tags.join(', ')+')':'')+'</option>'}).join('');
 $('bGh').disabled=false;$('ghMsg').textContent='';ghNotes()}
const selRelease=()=>shownReleases()[$('ghRel').value];
function ghNotes(){const x=selRelease();$('ghNotes').href=x?x.notes:'#';$('ghNotes').style.visibility=x?'':'hidden'}
$('ghRel').onchange=ghNotes;$('ghPre').onchange=renderReleases;
async function fetchFw(url){const r=await fetch(url,{cache:'no-store'});if(!r.ok)throw new Error('HTTP '+r.status);
 const total=+r.headers.get('content-length')||0,rd=r.body.getReader(),parts=[];let n=0;
 for(;;){const {done,value}=await rd.read();if(done)break;parts.push(value);n+=value.length;
  if(total){const p=Math.round(n*100/total);$('ghProg').style.width=p+'%';$('ghMsg').textContent=t('ghFetch',p)}}
 return new Blob(parts)}
// browser download (HTTPS needs CORS), then upload like a file
async function ghInstall(url,sha,label,q){if(!confirm(t(q,label)))return;setOtaBusy(true);$('ghMsg').textContent=t('ghFetch',0);
 let blob;try{blob=await fetchFw(url)}catch(e){$('ghMsg').textContent=t('ghFetchErr',e.message);setOtaBusy(false);return}
 uploadFw(blob,url.split('?')[0].split('/').pop()||'firmware.bin',sha,'ghProg','ghMsg')}
$('bGh').onclick=()=>{const x=selRelease();if(!x)return;const sha=x.asset.digest||'';
 ghInstall(PAGES+x.asset.name+(sha?'?'+sha.slice(-12):''),sha,x.label,'ghConfirm')};
// plain http:// (LAN server): the device downloads it itself
async function urlInstall(url,sha256){if(!confirm(t('ghUrlConfirm',url)))return;
 try{await post('ota/url',{url,sha256});setOtaBusy(true);$('ghMsg').textContent=t('ghStarting');pollUrl()}catch(e){$('ghMsg').textContent=t('error',e.message)}}
$('bGhUrl').onclick=()=>{const u=$('ghUrlIn').value.trim(),sha=$('ghShaIn').value.trim();
 if(/^http:\/\//.test(u))urlInstall(u,sha);else if(/^https:\/\//.test(u))ghInstall(u,sha,u,'ghUrlConfirm');else $('ghMsg').textContent=t('error','http(s)://…')};
async function pollUrl(){let st;try{st=await api('ota/url')}catch(e){setTimeout(pollUrl,1500);return}
 if(st.state=='download'){const p=st.total?Math.round(st.done*100/st.total):0;$('ghProg').style.width=p+'%';$('ghMsg').textContent=t('ghProgress',p);setTimeout(pollUrl,1000)}
 else if(st.state=='done'){$('ghProg').style.width='100%';$('ghMsg').textContent=t('ghDone');waitBack('ghMsg')}
 else if(st.state=='error'){$('ghMsg').textContent=t('error',st.error||'?');setOtaBusy(false)}}
$('bReboot').onclick=async()=>{if(!confirm(t('rebootQ')))return;await post('reboot');waitBack()};

// ---- scan
let scanTimer=null,lastFound=[],lastScan={};
const smode=()=>document.querySelector('input[name=smode]:checked').value;
function scanHead(m){$('foundHead').innerHTML=m=='secondary'?'<tr><th>'+t('secAddr')+'</th><th>'+t('manufacturer')+'</th><th>'+t('medium')+'</th><th>'+t('primAddr')+'</th><th>'+t('newAddr')+'</th><th>'+t('adopt')+'</th></tr>'
 :'<tr><th>'+t('address')+'</th><th>Baud</th><th>'+t('manufacturer')+'</th><th>ID</th><th>'+t('medium')+'</th><th></th></tr>';$('scanHint').textContent=t(m=='secondary'?'hintSecondary':'hintPrimary');$('range').style.display=m=='secondary'?'none':''}
document.querySelectorAll('input[name=smode]').forEach(r=>r.onchange=()=>{scanHead(smode());$('found').innerHTML='';lastFound=[]});
function renderScan(s){lastScan=s;const sec=s.mode=='secondary';if(s.running||s.found.length){document.querySelector('input[name=smode][value='+(sec?'secondary':'primary')+']').checked=true;scanHead(s.mode)}
 $('prog').style.width=(sec?(s.running?Math.min(95,s.probes||0):(s.found.length?100:0)):s.progress)+'%';
 $('scanMsg').textContent=s.running?(sec?t('searchMask',s.mask||'',s.probes||0):t('scanAt',s.current,s.baud,s.progress)):(s.found.length?t('foundN',s.found.length):'');
 $('bScan').disabled=s.running;$('bStop').disabled=!s.running;
 const keep={};document.querySelectorAll('#found input.pa').forEach(e=>keep[e.dataset.sec]=e.value);
 lastFound=s.found;
 $('found').innerHTML=s.found.map((f,i)=>sec?
  '<tr><td><code>'+esc(f.secondary)+'</code></td><td>'+esc(f.manufacturer||'?')+'</td><td>'+esc(med(f.medium,f.mediumName))+'</td><td>'+f.address+'</td>'+
  '<td><input type="number" class="pa" min="0" max="250" step="1" data-sec="'+esc(f.secondary)+'" value="'+(keep[f.secondary]??f.address)+'"> <button class="sec" data-set="'+i+'"'+(s.running?' disabled':'')+'>'+t('set')+'</button> <span class="mut" id="sa'+i+'"></span></td>'+
  '<td style="white-space:nowrap"><button class="sec" data-add="'+i+'" data-how="sec" title="'+t('adoptSecT')+'">'+t('adoptSec')+'</button> <button class="sec" data-add="'+i+'" data-how="pri" title="'+t('adoptPriT',f.address)+'">'+t('adoptPri')+'</button></td></tr>'
  :'<tr><td>'+f.address+'</td><td>'+f.baud+'</td><td>'+esc(f.manufacturer||'?')+'</td><td>'+(f.detailed?id8(f.id):'–')+'</td><td>'+(f.detailed?esc(med(f.medium,f.mediumName)):'–')+'</td>'+
  '<td><button class="sec" data-add="'+i+'">'+t('adopt')+'</button></td></tr>').join('')||(s.running?'':'<tr><td colspan="6" class="mut">'+t('noResults')+'</td></tr>');
 if(s.running&&!scanTimer)scanTimer=setInterval(pollScan,1000);if(!s.running&&scanTimer){clearInterval(scanTimer);scanTimer=null}}
async function pollScan(){try{renderScan(await api('scan'))}catch(e){}}
$('bScan').onclick=async()=>{const bauds=[...document.querySelectorAll('.bd:checked')].map(c=>Number(c.value));
 const body=smode()=='secondary'?{mode:'secondary',baud:bauds[0]||2400}:{from:Number($('from').value),to:Number($('to').value),bauds};
 try{renderScan(await post('scan',body))}catch(e){$('scanMsg').textContent=t('error',e.message)}};
$('bStop').onclick=async()=>renderScan(await post('scan/stop'));
async function setAddress(i){const f=lastFound[i],inp=document.querySelector('#found input.pa[data-sec="'+f.secondary+'"]'),msg=$('sa'+i),a=Number(inp.value);
 if(!Number.isInteger(a)||a<0||a>250){msg.textContent=t('range250');return}
 const other=lastFound.find(o=>o.secondary!=f.secondary&&o.address==a);if(other){msg.textContent=t('takenBy',other.secondary);return}
 msg.textContent=t('setting');document.querySelectorAll('#found button').forEach(b=>b.disabled=true);
 try{let r=await post('setaddress',{secondary:f.secondary,address:a,baud:f.baud});
  while(r.running){await new Promise(z=>setTimeout(z,700));r=await api('setaddress')}
  await pollScan();loadCfg();const m=$('sa'+i);if(m)m.textContent=r.ok?t('addrSet',a):t('error',r.error)+(a==0?t('addr0'):'')}
 catch(e){msg.textContent=t('error',e.message);pollScan()}}
$('found').addEventListener('click',async e=>{if(e.target.dataset.set!==undefined)return setAddress(e.target.dataset.set);
 const i=e.target.dataset.add;if(i===undefined)return;const f=lastFound[i],bySec=f.secondary&&e.target.dataset.how!='pri';
 if(f.secondary&&!bySec&&lastFound.some(o=>o!==f&&o.address==f.address)){$('scanMsg').textContent=t('dupPrimary',f.address);return}
 if(bySec){if(cfg.meters.some(m=>m.secondary==f.secondary)){$('scanMsg').textContent=t('already',f.secondary);return}}
 else if(cfg.meters.some(m=>!m.secondary&&m.address==f.address&&m.baud==f.baud)){$('scanMsg').textContent=t('alreadyAddr',f.address);return}
 const m={name:(f.manufacturer||t('meter'))+' '+(f.detailed?id8(f.id):f.address),address:f.address,baud:f.baud,id:f.id,manufacturer:f.manufacturer,medium:f.medium};
 if(bySec)m.secondary=f.secondary;cfg.meters.push(m);
 try{cfg=await post('config',cfg);renderCfg();$('scanMsg').textContent=bySec?t('adoptedSec'):t('adoptedPri',f.address);setTimeout(loadReadings,1500)}catch(err){$('scanMsg').textContent=t('error',err.message)}});
scanHead('primary');
$('lang').onchange=e=>{if(e.target.value)localStorage.setItem('lang',e.target.value);else localStorage.removeItem('lang');lang=pickLang();applyI18n();scanHead(smode());renderMeters();renderCfg();if(lastScan.found)renderScan(lastScan);loadStatus();loadInfo();loadAps();renderReleases();logPauseBtn();renderLog()};
applyI18n();

showTab(location.hash.slice(1)||'overview');
loadStatus().then(loadInfo).then(loadAps).then(loadReleases);loadCfg().then(()=>loadMqtt(true));pollScan();
setInterval(()=>{if(!document.hidden&&liveState!='open')loadStatus()},3000);  // fallback while the live channel is down
// The live channel pushes status only on changes and every 10 s: count the clocks down locally in between.
setInterval(()=>{if(!statusAt||document.hidden)return;const e=Math.floor((Date.now()-statusAt)/1000);
 if(!status.polling)$('sNext').textContent=dur(Math.max(0,status.nextPoll-e));$('iUp').textContent=dur(status.uptime+e);
 if(status.time)$('iTime').textContent=new Date((status.time+e)*1000).toLocaleString(loc())},1000);
setInterval(loadInfo,30000);
setInterval(()=>{if(!document.hidden&&readingsList.length)renderMeters()},30000);
// ---- log terminal: the device keeps a small ring buffer, the browser collects the lines
const LOG_MAX=3000;let logLines=[],logSnap=[],logNext=0,logBoot='',logPaused=false,logBusy=false;
const logActive=()=>$('t-log').classList.contains('act')&&!document.hidden;
const logEnc=new TextEncoder(),logDec=new TextDecoder();
// Adds device log text that ends at byte offset next of boot. REST and the live channel may
// deliver overlapping ranges (reconnects, requests in flight): only the unseen part is added.
function logIngest(boot,text,next){if(boot&&logBoot&&boot!=logBoot){logAdd(t('logRestart'),'m');logNext=0}if(boot)logBoot=boot;
 if(next<=logNext)return;const b=logEnc.encode(text),from=next-b.length;
 if(from<logNext)text=logDec.decode(b.slice(logNext-from));else if(from>logNext&&logLines.length)logAdd(t('logLost'),'m');
 logNext=next;logText(text);if(!logPaused&&$('t-log').classList.contains('act'))renderLog()}
function logAdd(text,cls){logLines.push({text,cls});if(logLines.length>LOG_MAX)logLines.splice(0,logLines.length-LOG_MAX)}
async function pollLog(){if(logBusy||!logActive()||liveState=='open')return;logBusy=true;
 try{const r=await api('log?since='+logNext);if(liveState!='open')logIngest(r.boot,r.text,r.next)}
 catch(e){$('logMsg').textContent=t('error',e.message)}finally{logBusy=false}}
function renderLog(){const f=$('logFilter').value.trim().toLowerCase(),o=$('logOut'),src=logPaused?logSnap:logLines;
 const shown=f?src.filter(l=>l.text.toLowerCase().includes(f)):src;
 o.innerHTML=shown.map(l=>l.cls?'<span class="'+l.cls+'">'+esc(l.text)+'</span>':esc(l.text)).join('\n');
 $('logMsg').textContent=t('logLines',shown.length)+' · '+t(liveState=='open'?'liveOn':'liveOff')+(logPaused?' · '+t('logPaused'):'');if($('logAuto').checked)o.scrollTop=o.scrollHeight}
function logPauseBtn(){$('bLogPause').textContent=t(logPaused?'logResume':'logPause')}
$('bLogPause').onclick=()=>{logPaused=!logPaused;logSnap=logLines.slice();logPauseBtn();renderLog()};
$('bLogClear').onclick=()=>{logLines=[];renderLog()};
$('logFilter').oninput=renderLog;  // paused: lines are still collected, only the view stays
$('logAuto').onchange=renderLog;
$('bLogSave').onclick=()=>{const a=document.createElement('a'),d=new Date(),p=n=>String(n).padStart(2,'0');
 a.href=URL.createObjectURL(new Blob([logLines.map(l=>l.text).join('\n')+'\n'],{type:'text/plain'}));
 a.download='mbus-log-'+d.getFullYear()+p(d.getMonth()+1)+p(d.getDate())+'-'+p(d.getHours())+p(d.getMinutes())+'.txt';a.click();URL.revokeObjectURL(a.href)};
logPauseBtn();setInterval(pollLog,2000);  // fallback while the live channel is down
// ---- live channel: log lines and status are pushed over one WebSocket per browser,
// shared by all tabs through a SharedWorker (/ws.js); REST polling above is only the fallback
let liveState='closed',livePort=null;
function logText(text){const ls=text.split('\n');if(ls[ls.length-1]=='')ls.pop();
 ls.forEach(l=>logAdd(l,/error|fail|timeout|lost|refus|mismatch|blocked|unreachable/i.test(l)?'e':''))}
function onLive(m){
 if(m.t=='state'){liveState=m.state;if($('t-log').classList.contains('act'))renderLog();return}
 if(m.t=='status'){applyStatus(m.status).catch(()=>{});return}
 if(m.t=='log')logIngest(m.b,m.text,m.next)}
function startLive(){if(!window.Worker)return;
 try{const w=window.SharedWorker?new SharedWorker('/ws.js'):new Worker('/ws.js');w.onerror=()=>{liveState='closed'};
  livePort=w.port||w;livePort.onmessage=e=>onLive(e.data);if(livePort.start)livePort.start();liveState='connecting'}catch(e){liveState='closed'}}
// a page put into the back-forward cache leaves the worker; it joins again when restored
addEventListener('pagehide',()=>{if(livePort)livePort.postMessage('bye');livePort=null;liveState='closed'});
addEventListener('pageshow',e=>{if(e.persisted)startLive()});
startLive();
</script></body></html>)HTML";
