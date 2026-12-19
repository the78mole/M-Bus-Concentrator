// Worker script for the live channel, served at /ws.js. As a SharedWorker it keeps ONE
// WebSocket per browser for all open tabs of the UI; where SharedWorker is missing the
// page runs it as a dedicated Worker (one socket per tab).
#pragma once
#include <Arduino.h>

static const char WS_WORKER_JS[] PROGMEM = R"JS(
const ports=[];let state='connecting',retry=1000,boot='',next=0,logBuf=[],logLen=0,lastStatus=null;
const LOG_KEEP=300000; // characters of log text replayed to tabs that join later
const post=m=>ports.forEach(p=>p.postMessage(m));
function setState(s){state=s;post({t:'state',state:s})}
function keep(m){logBuf.push(m);logLen+=(m.text||'').length;while(logLen>LOG_KEEP&&logBuf.length>1)logLen-=(logBuf.shift().text||'').length}
function again(){setState('closed');setTimeout(connect,retry);retry=Math.min(retry*2,30000)}
async function connect(){setState('connecting');let j;
 try{const r=await fetch('/api/live',{cache:'no-store'});if(!r.ok)throw new Error(r.status);j=await r.json()}catch(e){return again()}
 const q=[];if(j.ticket)q.push('t='+j.ticket);if(boot)q.push('b='+boot,'s='+next);
 // same scheme as the page: wss behind an HTTPS reverse proxy, plain on the LAN (the ESP has no TLS)
 const ws=new WebSocket(location.protocol.replace('http','ws')+'//'+location.hostname+':'+j.port+'/'+(q.length?'?'+q.join('&'):''));
 ws.onopen=()=>{retry=1000;setState('open')};
 ws.onclose=again;
 ws.onmessage=e=>{let m;try{m=JSON.parse(e.data)}catch(x){return}
  if(m.t=='hello'){if(boot&&m.boot!=boot){const k={t:'mark',k:'logRestart'};keep(k);post(k)}boot=m.boot;return}
  if(m.t=='log'){if(m.lost){const k={t:'mark',k:'logLost'};keep(k);post(k)}next=m.next;keep(m)}
  else if(m.t=='status')lastStatus=m;
  post(m)}}
function add(p){ports.push(p);
 p.onmessage=e=>{if(e.data=='bye'){const i=ports.indexOf(p);if(i>=0)ports.splice(i,1)}};
 p.postMessage({t:'state',state});logBuf.forEach(m=>p.postMessage(m));if(lastStatus)p.postMessage(lastStatus)}
if(typeof SharedWorkerGlobalScope!='undefined'&&self instanceof SharedWorkerGlobalScope)self.onconnect=e=>add(e.ports[0]);
else add(self);
connect();
)JS";
