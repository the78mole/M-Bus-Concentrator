// Renders the README screenshots from the mock server (docs/screenshots/server.py) into docs/images/.
// Needs Playwright with Chromium. Run from the repository root.
const {chromium}=require('playwright');const fs=require('fs'),path=require('path'),os=require('os');
const OUT=fs.mkdtempSync(path.join(os.tmpdir(),'shots-'))+'/';  // published to docs/images/ only when all succeed
const rel=[{tag_name:'v0.4.0',published_at:'2026-12-19T00:30:00Z',prerelease:false,draft:false,html_url:'#',assets:[{name:'mbus-concentrator-v0.4.0.bin',size:1104512,digest:'sha256:'+'ab'.repeat(32)}]},
 {tag_name:'v0.3.2',published_at:'2026-12-18T20:00:00Z',prerelease:false,draft:false,html_url:'#',assets:[{name:'mbus-concentrator-v0.3.2.bin',size:1100000,digest:'sha256:'+'cd'.repeat(32)}]}];
(async()=>{const b=await chromium.launch();
for(const scheme of ['light','dark']){
const ctx=await b.newContext({locale:'en-US',colorScheme:scheme,viewport:{width:1100,height:900},deviceScaleFactor:2});
await ctx.route('https://api.github.com/**',r=>r.fulfill({json:rel}));
await ctx.addInitScript(()=>{if(sessionStorage.getItem('seeded'))return;sessionStorage.setItem('seeded',1);localStorage.setItem('open','[0]');
 const now=Date.now(),s=[];for(let i=59;i>=0;i--){const k=60-i,on=(k%22)<14;
  s.push({ts:now-i*60e3-20e3,v:[on?4.6+0.4*Math.sin(k/2):0.1,on?0.72+0.05*Math.sin(k/3):0.02,on?34+1.2*Math.sin(k/4):27+0.3*Math.sin(k/4),on?29+0.6*Math.sin(k/4):26.5,on?5+0.6*Math.sin(k/4):0.5]})}
 localStorage.setItem('hist',JSON.stringify({'12345601A7320704':{series:[{name:'Power',unit:'kW'},{name:'Volume flow',unit:'m³/h'},{name:'Flow temperature',unit:'°C'},{name:'Return temperature',unit:'°C'},{name:'Temperature difference',unit:'K'}],s}}))});
const p=await ctx.newPage();p.on('pageerror',e=>console.log('pageerror',e.message));
for(const tab of ['overview','bus','settings']){await p.goto('http://127.0.0.1:8766/#'+tab);await p.waitForTimeout(1200);
 if(tab=='settings'){for(const [h,n] of [['Bus scan','scan'],['Firmware update','update']]){
  const sec=p.locator('section',{has:p.locator('h2,h3',{hasText:h})}).first();await sec.screenshot({path:OUT+`${n}-${scheme}.png`});}}
 else await p.screenshot({path:OUT+`${tab}-${scheme}.png`,fullPage:true});}
await ctx.close()}
await b.close();
for(const f of fs.readdirSync(OUT))fs.copyFileSync(OUT+f,'docs/images/'+f);fs.rmSync(OUT,{recursive:true})})();
