# Mock of the device REST API with invented data, used to render the README screenshots.
# Usage: python3 docs/screenshots/server.py  (then: node docs/screenshots/shot.js)
import json, http.server, time, re, pathlib
ROOT=pathlib.Path(__file__).resolve().parents[2]
UI=re.search(r'R"HTML\((.*)\)HTML"',(ROOT/"firmware/mbus-concentrator/src/web_ui.h").read_text(),re.S).group(1).encode()
now=int(time.time())  # refreshed per request in fresh()
def meter(i,name,ident,sec,ft,rt,p,fl,e,vol):
    return {"index":i,"name":name,"address":i+1,"secondary":sec,"baud":2400,"polling":False,"ok":True,"error":"","age":20+i*3,"time":now-20-i*3,
     "id":ident,"manufacturer":"LUG","version":7,"medium":4,"mediumName":"Heat (outlet)","access":42+i,"status":0,"frames":1,"raw":"68 F8 F8 68 08 01 72 ...",
     "records":[{"name":"Energy","unit":"kWh","value":e,"storage":0},{"name":"Volume","unit":"m³","value":vol,"storage":0},
      {"name":"Power","unit":"kW","value":p,"storage":0},{"name":"Volume flow","unit":"m³/h","value":fl,"storage":0},
      {"name":"Flow temperature","unit":"°C","value":ft,"storage":0},{"name":"Return temperature","unit":"°C","value":rt,"storage":0},
      {"name":"Temperature difference","unit":"K","value":round(ft-rt,1),"storage":0},{"name":"Fabrication number","text":str(ident),"storage":0},
      {"name":"Date","text":"2026-12-31","storage":1},{"name":"Energy","unit":"kWh","value":e-2800,"storage":1}]}
readings=[meter(0,"Heat pump",12345601,"12345601A7320704",34.6,29.1,4.8,0.75,23517,1874.31),
          meter(1,"Heating circuit ground floor",12345602,"12345602A7320704",33.9,30.2,1.9,0.44,9811,1121.07),
          meter(2,"Heating circuit upper floor",12345603,"12345603A7320704",33.7,30.8,1.2,0.36,7344,903.55)]
status={"version":"v0.4.0","uptime":273600,"overload":False,"polling":False,"scanning":False,"interval":60,"nextPoll":37,"heap":68320,"seq":42,
 "bus":{"lastRunMs":1630,"avgRunMs":1612,"runs":4560,"dutyPct":2.7},"meters":3,"time":now,
 "ntp":{"useGateway":True,"configured":"pool.ntp.org","synced":True,"server":"192.168.1.1","source":"gateway","stratum":2,"offsetMs":-3,"delayMs":5,"lastSync":now-600}}
info={"authEnabled":True,"publicRead":True,"ssid":"HomeNet","bssid":"02:00:00:00:00:01","channel":11,"txPower":8.5,"ip":"192.168.1.50","rssi":-56,"mac":"02:00:00:00:00:50",
 "hostname":"mbus-concentrator","chip":"ESP32-S2","chipRev":0,"cpuMHz":240,"flash":4194304,"psram":0,"psramFree":0,"heapSize":245000,"sketch":1104512,"sketchFree":1835008,
 "sdk":"v5.5.2","nvs":{"nvs":{"used":36,"total":504},"config":{"used":12,"total":126}},"partition":"app1"}
cfg={"interval":60,"ntpGateway":True,"ntp":"pool.ntp.org","meters":[{k:m[k] for k in ("name","address","secondary","baud","id","manufacturer","medium")} for m in readings]}
scan={"running":False,"mode":"secondary","mask":"","probes":41,"from":0,"to":250,"current":250,"baud":2400,"progress":100,
 "found":[{"address":m["address"],"secondary":m["secondary"],"baud":2400,"detailed":True,"id":m["id"],"manufacturer":"LUG","medium":4,"mediumName":"Heat (outlet)","version":7} for m in readings]
 +[{"address":4,"secondary":"98765432C5140704","baud":2400,"detailed":True,"id":98765432,"manufacturer":"ZRI","medium":4,"mediumName":"Heat (outlet)","version":136}]}
aps={"scanning":False,"age":42,"aps":[{"bssid":"02:00:00:00:00:01","channel":11,"rssi":-56,"connected":True},{"bssid":"02:00:00:00:00:02","channel":6,"rssi":-87,"connected":False}]}
mqtt={"enabled":True,"host":"mqtt.home.lan","port":1883,"user":"mbus","hasPassword":True,"clientId":"","defaultClientId":"mbus-concentrator",
 "baseTopic":"mbusmeters","retain":False,"discovery":True,"discoveryPrefix":"homeassistant","error":"","connected":True,"state":"connected","published":1342,"lastPublish":now-20}
R={"/api/mqtt":mqtt,"/api/wifi/aps":aps,"/api/readings":readings,"/api/status":status,"/api/info":info,"/api/config":cfg,"/api/scan":scan}
def fresh():
    # keep the mock readings on the browser's clock, however long the server has been running
    global now; now=int(time.time())
    for m in readings: m["time"]=now-m["age"]
    status["time"]=now
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def do_GET(self):
        fresh()
        if self.path.split('#')[0]=="/": b=UI; ct="text/html; charset=utf-8"
        else: b=json.dumps(R.get(self.path.split('?')[0],{})).encode(); ct="application/json"
        self.send_response(200); self.send_header("Content-Type",ct); self.end_headers(); self.wfile.write(b)
    do_POST=do_GET
http.server.ThreadingHTTPServer(("127.0.0.1",8766),H).serve_forever()
