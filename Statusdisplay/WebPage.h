// WebPage.h - Bedienoberflaeche: Hauptseite, Einstellungsseite und gemeinsames CSS
#pragma once
#include <Arduino.h>

static const char APP_CSS[] PROGMEM = R"CSS(:root{--bg:#14161a;--card:#1d2026;--line:#2c3038;--txt:#e6e6e6;--dim:#8a8f99;--acc:#ff7a1a;--ok:#4caf50;--warn:#ffb300;--err:#e53935}
*{box-sizing:border-box}body{margin:0;font:15px/1.4 system-ui,sans-serif;background:var(--bg);color:var(--txt)}
header{padding:12px 16px 10px;display:flex;gap:14px;align-items:baseline;max-width:1100px;margin:auto}
h1{font-size:18px;margin:0;color:var(--acc);flex:none}
#hdr{color:var(--dim);font-size:13px;flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
main{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px;padding:14px;max-width:1100px;margin:auto;align-items:stretch}
.full{grid-column:1/-1}
@media(max-width:760px){main{grid-template-columns:minmax(0,1fr)}}
section{display:flex;flex-direction:column}section>.grow{flex:1}
.actions{display:flex;flex-wrap:wrap;gap:8px;align-items:center}.actions .sp{flex:1}
.tw{overflow-x:auto;max-width:100%}.tw table{min-width:640px}
section{min-width:0}
.inrow{display:flex;gap:8px}
.pin{background:none;border:1px solid transparent;padding:2px 6px;font-size:15px;line-height:1;filter:grayscale(1);opacity:.35}
.pin:hover{opacity:.8;border-color:var(--line)}.pin.on{filter:none;opacity:1}
.icwrap{display:grid;grid-template-columns:minmax(0,1fr) auto;gap:20px;align-items:start}
@media(max-width:760px){.icwrap{grid-template-columns:minmax(0,1fr)}}
.gal{display:flex;flex-wrap:wrap;gap:6px}
.gal button{display:flex;flex-direction:column;align-items:center;gap:4px;padding:7px 4px;width:76px;font-size:11px;position:relative}
.gal button.sel{border-color:var(--acc);background:#2f2a24}.gal .cu{position:absolute;top:4px;right:5px;width:7px;height:7px;border-radius:50%;background:var(--acc)}
.icgrid{display:grid;grid-template-columns:repeat(8,32px);gap:3px;padding:8px;background:#07080a;border:1px solid var(--line);border-radius:8px;touch-action:none;user-select:none;width:max-content}
.icgrid div{width:32px;height:32px;border-radius:50%;background:#161b12;cursor:pointer}
.icgrid div.on{background:#a8ff3e;box-shadow:0 0 8px rgba(168,255,62,.55)}
.icgrid div.wl{outline:1px dashed #3a4030;outline-offset:1px}
.tools{display:flex;flex-wrap:wrap;gap:4px;margin-top:8px;max-width:293px}
#icinfo{max-width:293px}.tools button{padding:5px 9px}
pre.ex{background:#0f1114;border:1px solid var(--line);border-radius:6px;padding:10px;overflow-x:auto;font-size:12.5px;line-height:1.6;margin:8px 0 0;white-space:pre}
.key{font-family:ui-monospace,monospace;font-size:14px;background:#0f1114;padding:4px 8px;border-radius:6px;border:1px solid var(--line);user-select:all}.inrow input{flex:1;min-width:0}
section{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px}
h2{font-size:14px;text-transform:uppercase;letter-spacing:.05em;color:var(--dim);margin:0 0 10px;display:flex;align-items:center;justify-content:space-between;gap:10px}
.sw{display:inline-flex;align-items:center;gap:7px;font-size:12px;text-transform:none;letter-spacing:0;cursor:pointer;user-select:none}
.sw input{display:none}.sw i{width:34px;height:19px;border-radius:10px;background:#3a3f48;position:relative;transition:.15s}
.sw i:after{content:'';position:absolute;left:2px;top:2px;width:15px;height:15px;border-radius:50%;background:#cfd3da;transition:.15s}
.sw input:checked+i{background:var(--acc)}.sw input:checked+i:after{left:17px;background:#111}
section.off>*:not(h2):not(#prioBox){opacity:.45}
.days{display:flex;gap:2px}.days button{padding:4px 0;width:30px;font-size:12px}.days button.on{background:var(--acc);color:#111;border-color:var(--acc)}
.ed input[type=time]{width:118px;padding:6px 8px;background:#0f1114;color:var(--txt);border:1px solid var(--line);border-radius:6px;font:inherit;color-scheme:dark}.ed .b{width:62px}
.feedtitles{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:4px 20px;margin-top:10px}.feedtitles b{font-size:13px;color:var(--acc)}.feedtitles ul{margin:4px 0 8px}
#prioBox{display:none;margin-top:12px;padding:10px 12px;border:1px solid var(--acc);border-radius:8px;background:#2a1b10}
#prioBox b{color:var(--acc)}#prioBox .t{word-break:break-word;flex:1;min-width:120px}
#prioBox .pr{display:flex;gap:8px;align-items:center;margin-top:6px}#prioBox .pr .muted{min-width:64px}
label{display:block;font-size:13px;color:var(--dim);margin:8px 0 3px}
input[type=text],input[type=number],input[type=url]{width:100%;padding:8px;background:#0f1114;color:var(--txt);border:1px solid var(--line);border-radius:6px;font:inherit}
button{background:#2a2e36;color:var(--txt);border:1px solid var(--line);border-radius:6px;padding:7px 12px;font:inherit;cursor:pointer}
button:hover{border-color:var(--acc)}button.p{background:var(--acc);border-color:var(--acc);color:#111;font-weight:600}
.seg{display:flex;flex-wrap:wrap;gap:6px}.seg button.on{background:var(--acc);color:#111;border-color:var(--acc)}
.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin-top:10px}.row input[type=number]{width:80px}
table{width:100%;border-collapse:collapse;font-size:14px}td,th{padding:5px 4px;border-bottom:1px solid var(--line);text-align:left}th{color:var(--dim);font-weight:500}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;margin-right:6px;background:var(--dim)}
.ok{background:var(--ok)}.warn{background:var(--warn)}.err{background:var(--err)}.stale{opacity:.45}
.muted{color:var(--dim);font-size:13px}ul{margin:8px 0 0;padding-left:18px}li{margin:3px 0}
progress{width:100%;height:10px}
#top{position:sticky;top:0;z-index:5;background:var(--bg);border-bottom:1px solid var(--line)}
#live{padding:12px 16px 2px;max-width:1100px;margin:auto}
#cv{display:block;width:100%;aspect-ratio:12/1;background:#07080a;border-radius:8px;border:1px solid var(--line)}
#lvinfo{height:1.4em;margin-top:5px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#hdr{font-variant-numeric:tabular-nums}
code{background:#0f1114;padding:1px 5px;border-radius:4px}
.ed td{padding:4px 3px;vertical-align:middle}.ed input,.ed select{width:100%;padding:6px;background:#0f1114;color:var(--txt);border:1px solid var(--line);border-radius:6px;font:inherit}
.ed .n{width:80px}.ed button{padding:5px 8px}.ico{display:inline-block;vertical-align:middle;background:#0a0b0d;border-radius:4px;padding:2px}
select{padding:7px;background:#0f1114;color:var(--txt);border:1px solid var(--line);border-radius:6px;font:inherit}#toast{position:fixed;bottom:16px;left:50%;transform:translateX(-50%);background:#000c;padding:8px 14px;border-radius:8px;display:none}

.back{color:var(--dim);text-decoration:none;font-size:22px;line-height:1;margin-right:2px}.back:hover{color:var(--acc)}
.radio{display:flex;gap:16px;margin-top:4px}.radio label{display:flex;gap:6px;align-items:center;margin:0;color:var(--txt);font-size:14px}
.netlist{margin-top:6px;max-height:220px;overflow:auto;border:1px solid var(--line);border-radius:6px;display:none}
.netlist div{padding:7px 10px;cursor:pointer;display:flex;justify-content:space-between;border-bottom:1px solid var(--line)}
.netlist div:hover{background:#2a2e36}.netlist div:last-child{border-bottom:none}
input[type=password]{width:100%;padding:8px;background:#0f1114;color:var(--txt);border:1px solid var(--line);border-radius:6px;font:inherit}
.kv{display:grid;grid-template-columns:auto 1fr;gap:4px 14px;font-size:14px}.kv span:nth-child(odd){color:var(--dim)}
.warnbox{padding:10px 12px;border:1px solid var(--warn);border-radius:8px;background:#2a2410;margin-bottom:12px;font-size:14px}
.zrow{margin-bottom:6px}.zrow .zn{display:block;font-size:12px;color:var(--dim);white-space:nowrap;overflow:hidden;text-overflow:ellipsis;margin:0 0 2px 2px}
.zrow canvas{display:block;background:#07080a;border-radius:8px;border:1px solid var(--line);box-sizing:border-box}
.sc td{padding:4px 3px;vertical-align:middle}.sc select{width:100%;min-width:110px;padding:6px}.sc .dur{display:flex;gap:4px;align-items:center}.sc .dur select{min-width:0;width:auto}.sc .dur input{width:62px;padding:6px}
.sc tr.cur td,#rules tr.cur td{background:#2a2117}.sc tr.cur td:first-child,#rules tr.cur td:first-child{box-shadow:inset 3px 0 var(--acc)}#sbase.curbase>span:first-child{color:var(--acc)}
.chk{display:flex;flex-wrap:wrap;gap:4px 14px;align-items:center}.chk label{display:flex;gap:5px;align-items:center;margin:0;color:var(--txt);font-size:14px}
.lk td{padding:5px 4px;vertical-align:middle}.lk input{padding:6px}.lk button{padding:5px 9px}
.serial{font-family:ui-monospace,monospace;letter-spacing:.05em}
header{align-items:center}
.nav{display:flex;gap:4px;margin-left:auto;flex:none;align-self:center}.nav a{color:var(--dim);text-decoration:none;display:flex;align-items:center;padding:6px;border-radius:8px;border:1px solid transparent}
.nav svg{width:20px;height:20px;display:block}.nav a:hover{color:var(--acc);background:var(--card)}.nav a.on{color:var(--txt);background:var(--card);border-color:var(--line)}
nav.sub{grid-column:1/-1;display:flex;flex-wrap:wrap;gap:6px}nav.sub a{color:var(--dim);text-decoration:none;font-size:13px;padding:4px 10px;border-radius:14px;border:1px solid var(--line);background:var(--card)}
nav.sub a:hover{color:var(--txt)}nav.sub a.on{color:#111;background:var(--acc);border-color:var(--acc);font-weight:600}nav.sub a.tabhide,section.tabhide{display:none!important}
section:has(>.foot){display:flex;flex-direction:column}#secEnv>.noslave{display:contents}.fsp{flex:1;min-height:16px}
.foot{display:flex;flex-wrap:wrap;gap:8px;align-items:center;justify-content:flex-end;padding-top:12px;border-top:1px solid var(--line)}
.foot .hint{flex:1 1 160px;font-size:12px}.foot .state:empty{display:none}
.ledc{display:inline-block;width:9px;height:9px;border-radius:50%;margin-right:6px;box-shadow:0 0 5px currentColor}.state{font-size:12px;color:var(--dim)}.state.s-ok{color:var(--ok)}.state.s-err{color:var(--err)}.state.s-hint{color:var(--warn)}
section[id]{scroll-margin-top:70px}
.faultbar{display:flex;gap:12px;align-items:center;border-color:var(--err)!important;background:#2a1414!important;padding:10px 14px!important}
.faultbar span{flex:1}.faultbar.acked{border-color:var(--line)!important;background:var(--card)!important}
input[type=time]{padding:6px 8px;background:#0f1114;color:var(--txt);border:1px solid var(--line);border-radius:6px;font:inherit;color-scheme:dark}
footer.credit{max-width:1100px;margin:6px auto 22px;padding:0 16px;text-align:center;font-size:12px;color:var(--dim)}
body.hasbg::before{content:"";position:fixed;inset:0;z-index:-1;background:linear-gradient(rgba(12,14,18,var(--bgdim,.66)),rgba(12,14,18,calc(var(--bgdim,.66) + .12))),var(--bgimg) center/cover no-repeat;animation:bgin .8s ease}
@keyframes bgin{from{opacity:0}to{opacity:1}}
body.hasbg section{background:rgba(29,32,38,var(--cardA,.83));backdrop-filter:blur(8px)}
body.hasbg #top{background:rgba(20,22,26,calc(var(--cardA,.83) - .05));backdrop-filter:blur(8px)}
body.hasbg footer.credit{color:#c8ccd4;text-shadow:0 1px 3px #000})CSS";

// Gemeinsames Skript aller Seiten: zufaelliges Hintergrundbild von picsum.photos (Einstellungen -> System -> Oberflaeche).
// Das Bild laedt der Browser direkt aus dem Internet, das Display selbst laedt nichts.
static const char APP_JS[] PROGMEM = R"JS((function(){
let C=null,salt='',cur='';
function bgUrl(c){const d=devicePixelRatio||1,w=Math.min(2560,Math.round(innerWidth*d)),h=Math.min(1600,Math.round(innerHeight*d));
 const seed=c.pin?c.pin:c.change>0&&!salt?'sd'+Math.floor(Date.now()/(c.change*60000)):'r'+(salt||Math.random().toString(36).slice(2));
 cur=seed;
 const q=[];if(c.gray)q.push('grayscale');if(c.blur)q.push('blur='+c.blur);
 return `https://picsum.photos/seed/${seed}/${w}/${h}`+(q.length?'?'+q.join('&'):'')}
function bgApply(c){C=c||C;const b=document.body;if(!b)return;
 if(!C||!C.bg){b.classList.remove('hasbg');return}
 bgTrans(C.trans??30);
 const u=bgUrl(C),im=new Image();
 im.onload=()=>{document.documentElement.style.setProperty('--bgimg',`url("${u}")`);b.classList.remove('hasbg');void b.offsetWidth;b.classList.add('hasbg')};
 im.src=u}
// Transparenz 0..100 %: 0 = Bild kaum zu sehen, 100 = Bild kraeftig, Karten durchscheinend
function bgTrans(t){t=Math.max(0,Math.min(100,+t||0))/100;const r=document.documentElement.style;
 r.setProperty('--bgdim',(.88-.78*t).toFixed(3));r.setProperty('--cardA',(.96-.42*t).toFixed(3))}
window.bgApply=bgApply;window.bgTrans=bgTrans;
window.bgNext=()=>{salt=Math.random().toString(36).slice(2);if(C)C.pin='';bgApply()};
window.bgSeed=()=>cur;                                  // Kennung des gezeigten Bildes (fuer "Bild behalten")
fetch('/api/ui',{cache:'no-store'}).then(r=>r.json()).then(bgApply).catch(()=>{});
})();)JS";

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Statusdisplay</title>
<link rel="stylesheet" href="/app.css"><script src="/app.js" defer></script></head><body>
<div id="top"><header><h1>Statusdisplay</h1><span id="hdr">verbinde …</span><nav class="nav"><a href="/" class="on" id="navA" title="Anzeige" aria-label="Anzeige"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="2" y="4" width="20" height="12" rx="2"/><path d="M8 20h8M12 16v4"/><path d="M6 10h.01M9 10h.01M12 10h.01M15 10h.01M18 10h.01"/></svg></a><a href="/values" title="Werte" aria-label="Werte"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M3 3v18h18"/><path d="M7 15l4-4 3 3 6-7"/></svg></a><a href="/settings" title="Einstellungen" aria-label="Einstellungen"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06A1.65 1.65 0 0 0 4.68 15a1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06A1.65 1.65 0 0 0 9 4.68a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06A1.65 1.65 0 0 0 19.4 9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/></svg></a></nav></header></div>
<div id="live"><canvas id="cv"></canvas><div id="zones"></div><div id="lvinfo" class="muted"></div></div>
<main>
<section class="full faultbar" id="faultbar" style="display:none"><span id="fbText"></span><button id="fbAck" onclick="fbAck()">Quittieren</button></section>
<section><h2>Anzeige</h2>
 <div class="seg" id="modes"></div>
 <label>Helligkeit: <b id="bv">–</b></label>
 <div class="row"><input type="range" id="br" min="0" max="15" style="flex:1">
  <label style="margin:0"><input type="checkbox" id="ba"> automatisch</label></div>
 <p class="muted" id="schedinfo" style="margin:8px 0 0;height:1.4em;white-space:nowrap;overflow:hidden;text-overflow:ellipsis"></p>
</section>
<section id="secText"><h2>Text senden<label class="sw" title="normale Lauftexte anzeigen"><span>aktiv</span><input type="checkbox" id="swText" onchange="cmd({text_on:this.checked})"><i></i></label></h2>
 <div class="inrow"><input type="text" id="tx" placeholder="Nachricht …" maxlength="300"><button class="p" onclick="sendText()">Senden</button></div>
 <div class="row"><label style="margin:0"><input type="checkbox" id="tp" onchange="$('tb').disabled=$('tz').disabled=!this.checked"> Prio (dauerhaft)</label>
  <label style="margin:0"><input type="checkbox" id="tb" disabled> blinken</label>
  <select id="tz" disabled style="display:none;width:auto" title="Prio-Text für alle Displays (laut Szenen) oder nur für eines"></select>
  <span class="sp" style="flex:1"></span><button onclick="cmd({clear:true})" title="wartende und laufende Lauftexte verwerfen">Leeren</button></div>
 <div id="prioBox"><b>Prio-Text aktiv</b><div id="prioList"></div></div>
</section>
<section class="full" id="secSvc"><h2>Dienste<label class="sw" title="Übersicht im Auto-Wechsel zeigen"><span>aktiv</span><input type="checkbox" id="swSvc" onchange="cmd({services_on:this.checked})"><i></i></label></h2>
 <div id="svcview"><table id="svc"></table>
  <div class="row"><button onclick="editStart()">Bearbeiten</button>
  <span class="muted">MQTT: <code>statusdisplay/svc/&lt;Name&gt;</code></span></div></div>
 <div id="svced" style="display:none"></div>
 <div id="svcFoot" style="display:none;margin-top:6px"><span class="state"></span></div>
</section>
<section id="secRss" class="full"><h2>RSS-Feeds<label class="sw" title="Schlagzeilen im Auto-Wechsel zeigen"><span>aktiv</span><input type="checkbox" id="swRss" onchange="post('/api/rss',{enabled:this.checked})"><i></i></label></h2>
 <div class="tw"><table class="ed" id="feeds"></table></div>
 <div class="row"><button onclick="addFeed()" id="addFeedBtn">+ Feed</button>
  <span class="muted" style="margin-left:8px">alle</span><input type="number" id="ri" min="1" max="1440"><span class="muted">min,</span>
  <input type="number" id="rc" min="1" max="30"><span class="muted">Titel je Feed,</span>
  <input type="number" id="rp" min="1" max="30"><span class="muted">pro Durchlauf</span></div>
 <div class="row"><button onclick="post('/api/rss_refresh',{})">Jetzt laden</button>
  <span class="muted" id="rs"></span><span class="state" style="margin-left:auto"></span></div>
 <div id="rt" class="feedtitles"></div>
</section>
<section id="secScn" class="full" style="display:none"><h2>Szenen – was zeigt welches Display wann<a href="/settings#secLink" style="color:var(--dim);font-size:12px;text-transform:none;letter-spacing:0">Verbund einrichten</a></h2>
 <p class="muted" style="margin:0 0 8px">Alle Displays schalten gemeinsam von Schritt zu Schritt. <b>fest</b> = feste Dauer,
  <b>bis Text durch</b> = der Schritt endet, wenn alle Schlagzeilen/Lauftexte des Schritts einmal durchgelaufen sind (wer früher fertig ist, bleibt dunkel).</p>
 <div class="tw"><table class="sc ed" id="scn"></table></div>
 <div class="row"><button onclick="scAdd()" id="scAddBtn">+ Schritt</button><span class="muted" id="scInfo"></span></div>
 <div class="row"><span class="muted" style="width:110px">Prio-Text auf</span><div class="chk" id="scPrio"></div></div>
 <div class="row"><span class="muted" style="width:110px">Lauftexte auf</span><div class="chk" id="scText"></div></div>
 <div class="row"><span class="muted" style="flex:1">Die Modus-Knöpfe oben (Uhr / Übersicht / News / Aus) gelten für alle Displays, „Auto“ spielt die Szenen.</span><span class="state"></span></div>
</section>

</main><footer class="credit">Statusdisplay · entwickelt von Lowtec zusammen mit Claude (Anthropic)</footer><div id="toast"></div>
<script>
const $=id=>document.getElementById(id);
// ---- Automatisch speichern: jede Karte speichert kurz nach einer Aenderung selbst
const AS={};
async function postJ(u,b){const r=await fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});
 try{return await r.json()}catch(e){return{ok:false,msg:'HTTP '+r.status}}}
function asReg(id,fn,ms){AS[id]={fn,ms:ms||700,t:0,busy:0,again:0,pend:0,err:0}}
function asState(id,s,msg){const e=$(id);if(!e)return;e.classList.toggle('dirty',!!s&&s!=='ok');
 const st=e.querySelector('.state');if(!st)return;clearTimeout(st._t);st.className='state'+(s?' s-'+s:'');
 st.textContent=msg||{wait:'geändert …',busy:'speichert …',ok:'✓ gespeichert'}[s]||'';
 if(s==='ok'&&!msg)st._t=setTimeout(()=>{st.textContent='';st.className='state'},2500)}
function asTouch(id,now){const a=AS[id];if(!a)return;a.pend=1;asState(id,'wait');clearTimeout(a.t);a.t=setTimeout(()=>asRun(id),now?0:a.ms)}
async function asRun(id){const a=AS[id];clearTimeout(a.t);if(a.busy){a.again=1;return}a.busy=1;a.pend=0;asState(id,'busy');let j;
 try{j=await a.fn()}catch(e){j={ok:false,msg:String(e)}}
 a.busy=0;if(a.again){a.again=0;return asRun(id)}
 if(j==='skip'){a.err=0;asState(id,'');return}
 a.err=j&&!j.ok?1:0;
 if(a.err)asState(id,j.wait?'hint':'err',j.wait?j.msg:'nicht gespeichert: '+(j.msg||'Fehler'));else asState(id,'ok');
 if(typeof asAfter==='function')asAfter(id,j||{ok:true})}
async function asFlush(id){const a=AS[id];if(a&&a.pend)await asRun(id)}
// Eingabe abgeschlossen (change: Feld verlassen, Enter, Auswahl, Haken) -> kurz danach speichern
function asWire(id,skip){const e=$(id);if(e)e.addEventListener('change',ev=>{if(skip&&ev.target.closest(skip))return;asTouch(id)})}
window.addEventListener('beforeunload',e=>{if(Object.values(AS).some(a=>a.pend||a.busy||a.err)){e.preventDefault();e.returnValue=''}});
document.addEventListener('visibilitychange',()=>{if(document.hidden)Object.keys(AS).forEach(id=>{if(AS[id].pend)asRun(id)})});
const MODES=[['auto','Auto'],['clock','Uhr'],['overview','Übersicht'],['news','News'],['off','Aus']];
let st=null,rssFilled=false,brDrag=false;
function toast(t){const e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(e._t);e._t=setTimeout(()=>e.style.display='none',2500)}
async function post(u,b){try{const r=await fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});
 const j=await r.json();toast(j.ok?'OK':('Fehler: '+(j.msg||r.status)));setTimeout(load,300)}catch(e){toast('Fehler: '+e)}}
const cmd=b=>post('/api/cmd',b);
function sendText(){const t=$('tx').value.trim();if(!t)return;const p=$('tp').checked,z=$('tz').value;
 const b={text:t,prio:true,blink:$('tb').checked};if(z)b.zone=z;
 post('/api/text',p?b:{text:t});$('tx').value='';
 $('tp').checked=false;$('tb').checked=false;$('tz').value='';$('tb').disabled=$('tz').disabled=true}
// Ziel fuer den Prio-Text: alle (laut Szenen) oder ein Display des Verbunds
function prioTargets(zn){const e=$('tz'),multi=zn&&zn.length>1;e.style.display=multi?'':'none';if(!multi){e.value='';return}
 const opts=[['','alle Displays']].concat(zn.map(z=>[z.id,z.name])),key=JSON.stringify(opts);
 if(e._k!==key){const v=e.value;e.innerHTML=opts.map(([v,t])=>`<option value="${esc(v)}">${v?'nur '+esc(t):esc(t)}</option>`).join('');
  e.value=opts.some(o=>o[0]===v)?v:'';e._k=key}}
function prioRows(a){const rows=[],zn=a.zones||[];
 const row=(who,t,blink,clr)=>`<div class="pr"><span class="muted">${esc(who)}</span><span class="t">${esc(t)}${blink?' <span class="muted">· blinkt</span>':''}</span><button onclick='cmd({prio_clear:${clr}})'>beenden</button></div>`;
 if(a.prio)rows.push(row(zn.length>1?'alle':'',a.prio,a.prio_blink,'true'));
 zn.forEach(z=>{if(z.prio)rows.push(row(z.name,z.prio,z.prio_blink,JSON.stringify(z.id)))});
 $('prioBox').style.display=rows.length?'block':'none';$('prioList').innerHTML=rows.join('')}
$('tx').addEventListener('keydown',e=>{if(e.key==='Enter')sendText()});
let rf=[],MAXF=6;
function drawFeeds(){const sw=(i,v)=>`<label class="sw"><input type="checkbox" ${v?'checked':''} onchange="rf[${i}].enabled=this.checked"><i></i></label>`;
 $('feeds').innerHTML='<tr><th style="width:44px">an</th><th style="width:22%">Name (Präfix)</th><th>URL</th><th style="width:22%">Status</th><th></th></tr>'+
 (rf.length?'':'<tr><td colspan="5" class="muted">Noch kein Feed – mit „+ Feed“ anlegen.</td></tr>')+
 rf.map((f,i)=>`<tr><td>${sw(i,f.enabled)}</td>
  <td><input value="${esc(f.name)}" maxlength="24" placeholder="z.B. Tagesschau" oninput="rf[${i}].name=this.value"></td>
  <td><input value="${esc(f.url)}" placeholder="https://…" oninput="rf[${i}].url=this.value"></td>
  <td class="muted" id="fst${i}"></td>
  <td style="white-space:nowrap"><button onclick="mvF(${i},-1)" ${i?'':'disabled'}>↑</button><button onclick="mvF(${i},1)" ${i<rf.length-1?'':'disabled'}>↓</button>
  <button onclick="rf.splice(${i},1);drawFeeds();asTouch('secRss')">✕</button></td></tr>`).join('');
 $('addFeedBtn').disabled=rf.length>=MAXF}
function mvF(i,d){const t=rf[i];rf[i]=rf[i+d];rf[i+d]=t;drawFeeds();asTouch('secRss')}
function addFeed(){rf.push({name:'',url:'',enabled:true});drawFeeds();const r=$('feeds').rows;r[r.length-1].querySelector('input:not([type=checkbox])').focus()}
async function saveRss(){const b={interval:+$('ri').value,items:+$('rc').value,per_cycle:+$('rp').value,
 feeds:rf.map(f=>({name:f.name.trim(),url:f.url.trim(),enabled:f.enabled})).filter(f=>f.name||f.url)};
 if(b.feeds.some(f=>!f.url))return{ok:false,wait:true,msg:'URL eintragen – dann wird gespeichert'};
 const j=await postJ('/api/rss',b);if(j.ok)setTimeout(load,300);return j}
asReg('secRss',saveRss,900);asWire('secRss','#swRss');
$('br').oninput=()=>{brDrag=true;$('bv').textContent=$('br').value};
$('br').onchange=()=>{brDrag=false;$('ba').checked=false;cmd({brightness:+$('br').value})};
$('ba').onchange=()=>cmd({brightness:$('ba').checked?-1:+$('br').value});
const dur=s=>s==null?'–':s<60?s+' s':s<3600?Math.floor(s/60)+' min':Math.floor(s/3600)+' h';
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
function render(){const s=st,a=s.app,r=s.rss;
 $('hdr').innerHTML=`<span class="dot ${s.mqtt?'ok':'err'}"></span>MQTT ${s.mqtt?'ok':'getrennt'} · WLAN ${s.rssi} dBm · ${s.ip}`+
  ` · Laufzeit ${dur(s.uptime)} · Heap ${Math.round(s.heap/1024)} kB · v${s.version}`;
 $('hdr').title=$('hdr').textContent;
 $('modes').innerHTML=MODES.map(([k,t])=>`<button class="${a.mode===k?'on':''}" onclick="cmd({mode:'${k}'})">${t}</button>`).join('');
 if(!brDrag){$('br').value=a.brightness;$('bv').textContent=a.brightness}$('ba').checked=a.bright_auto;
 $('swText').checked=a.text_on;$('swSvc').checked=a.services_on;$('swRss').checked=r.enabled;
 $('secText').classList.toggle('off',!a.text_on);$('secSvc').classList.toggle('off',!a.services_on);$('secRss').classList.toggle('off',!r.enabled);
 prioRows(a);prioTargets(a.zones);
 $('schedinfo').innerHTML=(a.sched_off?(a.on?'Zeitplan: aus – Prio-Text hält das Display an':'<span style="color:var(--warn)">Display aus laut Zeitplan</span>'):
  a.sched_rule>=0?`Zeitplan: Regel ${a.sched_rule+1} aktiv`:'Zeitplan: Grundhelligkeit')+
  (a.bright_auto?'':' · Helligkeit manuell')+' · <a href="/settings" style="color:var(--dim)">ändern</a>';
 const SCR={clock:'Uhr',overview:'Übersicht',news:'News',text:'Lauftext',prio:'Prio-Text',off:'Aus',auto:'Auto'};
 const fa=(s.alerts&&s.alerts.faults)||[];$('faultbar').style.display=fa.length?'':'none';
 if(fa.length){$('fbText').innerHTML=`<b>${fa.length>1?fa.length+' Störungen':'Störung'}:</b> ${fa.map(esc).join(' · ')}`+(s.alerts.pending?'':' <span class="muted">(quittiert)</span>');
  $('fbAck').style.display=s.alerts.pending?'':'none';$('faultbar').classList.toggle('acked',!s.alerts.pending)}
 ZN=a.zones||null;
 if(ZN&&ZN.length>1)$('lvinfo').textContent=`Modus ${SCR[a.mode]||a.mode} · `+(a.on?(a.scene_step>=0?`Szene: Schritt ${a.scene_step+1} von ${a.scene_steps} (${a.scene_el} s)`:'ohne Szenen'):'Displays aus')+(a.queue?` · ${a.queue} Text(e) warten`:'');
 else $('lvinfo').textContent=`Modus ${SCR[a.mode]||a.mode} · `+(a.on?`zeigt ${SCR[a.screen]||a.screen}`+(a.screen==='overview'&&a.page?` – Seite ${a.page}${a.page_name?' ('+a.page_name+')':''}`:''):'Display aus')+(a.queue?` · ${a.queue} Text(e) warten`:'');
 const master=s.link&&s.link.role==='master';$('secScn').style.display=master?'':'none';
 if(master&&(!SC||(ZN&&ZN.length!==SCZ.length)))scLoad();if(SC)scMark(a.scene_step);
 const svRow=v=>
  `<tr class="${v.stale?'stale':''}"><td>${icoSvg(v.icon,16)} ${esc(v.key)}${v.src?` <span class="muted">← ${esc(v.src)}</span>`:''}</td><td>${esc(v.label)}</td>`+
  `<td>${svStat(v)}</td><td>${dur(v.age)}</td></tr>`;
 // Status: eigener Zustand (ok/warn/err) wenn mitgeschickt, sonst ob der Wert noch frisch ankommt
 const svStat=v=>v.stale?`<span class="dot"></span>${v.label==='--'?'kein Wert':'veraltet'}`:
  v.s?`<span class="dot ${v.s}"></span>${{ok:'ok',warn:'Warnung',err:'Fehler'}[v.s]||esc(v.s)}`:'<span class="dot ok"></span>aktuell';
 $('svc').innerHTML='<tr><th>Dienst</th><th>Wert</th><th>Status</th><th>Alter</th></tr>'+[...new Set(a.services.map(v=>v.page||1))].sort((x,y)=>x-y).map(pg=>{const P=PAGES[pg-1]||{};return `<tr><td colspan="4" style="padding-top:10px"><b style="color:var(--acc);font-size:12px">SEITE ${pg}${P.name?' · '+esc(P.name):''}</b>`+`${P.on===false?' <span class="muted">(aus)</span>':''}${a.page===pg&&a.screen==='overview'?' <span class="muted">◀ wird gezeigt</span>':''}</td></tr>`+a.services.filter(v=>(v.page||1)===pg).map(svRow).join('')}).join('');
 if(!rssFilled){rf=r.feeds.map(f=>({name:f.name,url:f.url,enabled:f.enabled}));MAXF=r.max_feeds||6;
  $('ri').value=r.interval;$('rc').value=r.items;$('rp').value=r.per_cycle;drawFeeds();rssFilled=true}
 r.feeds.forEach((f,i)=>{const e=$('fst'+i);if(!e)return;
  e.innerHTML=!f.enabled?'aus':f.error?`<span style="color:var(--err)">${esc(f.error)}</span>`:f.fetched?`${f.titles.length} Titel`:(r.busy?'lädt …':'–')});
 $('rs').textContent=!r.enabled?'Feeds sind aus.':r.busy?'lädt …':r.age!=null?'geladen vor '+dur(r.age):'';
 $('rt').innerHTML=r.feeds.filter(f=>f.enabled&&f.titles.length).map(f=>`<div><b>${esc(f.name||f.url)}</b><ul>${f.titles.map(t=>`<li>${esc(t)}</li>`).join('')}</ul></div>`).join('')}
async function load(){try{const r=await fetch('/api/state');st=await r.json();render()}catch(e){$('hdr').textContent='keine Verbindung'}}

// ---- Dienste bearbeiten
let ICONS={},MAXS=8,ed=null,edP=[],edSec=15,edTit=true,edSep=1,edAl=1,MAXP=6,MAXPP=8,PAGES=[];
const TYPES=[['bar','Balken'],['text','Wert/Text'],['state','Zustand']];
function icoSvg(name,px){const r=ICONS[name]||ICONS.unknown;if(!r)return '';let c='';
 r.forEach((row,y)=>{for(let x=0;x<8;x++)if(row[x]==='#')c+=`<circle cx="${x+.5}" cy="${y+.5}" r=".42" fill="#a8ff3e"/>`});
 return `<svg class="ico" width="${px}" height="${px}" viewBox="0 0 8 8">${c}</svg>`}
async function loadIcons(){try{const j=await (await fetch('/api/services')).json();ICONS=j.icons;MAXS=j.max;MAXP=j.max_pages||6;MAXPP=j.max_per_page||8;
 PAGES=j.pages||[];if(st)render();return j}catch(e){return null}}
let SENS=[],RACK=[],OSMV=[];
const SNAME={SDS_P1:'PM10',SDS_P2:'PM2,5',SPS30_P0:'PM1',SPS30_P1:'PM10',SPS30_P2:'PM2,5',SPS30_P4:'PM4',
 BME280_temperature:'Temperatur',BME280_humidity:'Luftfeuchte',BME280_pressure:'Luftdruck',SHT3X_temperature:'Temperatur',
 SHT3X_humidity:'Luftfeuchte',DHT22_temperature:'Temperatur',DHT22_humidity:'Luftfeuchte',signal:'WLAN-Signal',
 samples:'Messzyklen',min_micro:'min. Zykluszeit',max_micro:'max. Zykluszeit',interval:'Intervall'};
function srcSelect(cur,i){const opt=(v,t)=>`<option value="${esc(v)}" ${v===cur?'selected':''}>${esc(t)}</option>`;
 let h=`<select style="width:190px" onchange="ed[${i}].src=this.value">`+opt('','MQTT / REST');
 if(RACK.length)h+='<optgroup label="Rack-Sensoren">'+RACK.map(v=>opt(v.type,v.label)).join('')+'</optgroup>';
 if(SENS.length)h+='<optgroup label="Feinstaubsensor">'+SENS.map(t=>opt(t,t+(SNAME[t]?' – '+SNAME[t]:''))).join('')+'</optgroup>';
 if(OSMV.length)h+='<optgroup label="openSenseMap">'+OSMV.map(v=>opt(v.type,v.label.replace(/^openSenseMap – /,''))).join('')+'</optgroup>';
 if(cur&&!SENS.includes(cur)&&!RACK.some(v=>v.type===cur)&&!OSMV.some(v=>v.type===cur))h+=`<optgroup label="eingestellt">${opt(cur,cur+' (nicht empfangen)')}</optgroup>`;
 return h+'</select>'}
async function editStart(){const j=await loadIcons();if(!j)return;
 edP=(j.pages||[]).map(p=>({...p}));while(edP.length<MAXP)edP.push({name:'',on:true});edSec=j.page_sec||15;edTit=j.page_titles!==false;edSep=j.separator??1;edAl=j.align??1;
 try{const v=(await (await fetch('/api/sensor')).json()).values;SENS=v.filter(x=>!x.label).map(x=>x.type);RACK=v.filter(x=>x.label&&!x.type.startsWith('osm_'));OSMV=v.filter(x=>x.type.startsWith('osm_'))}catch(e){SENS=[];RACK=[];OSMV=[]}ed=j.services.map(x=>({...x}));$('svcview').style.display='none';$('svced').style.display='block';$('svcFoot').style.display='';drawEd()}
function editEnd(){ed=null;clearTimeout(AS.secSvc.t);AS.secSvc.pend=0;$('svced').style.display='none';$('svcFoot').style.display='none';$('svcview').style.display='block'}
function drawEd(){const names=Object.keys(ICONS);
 let h='<div class="tw"><table class="ed"><tr><th></th><th>Name</th><th>Icon</th><th>Typ</th><th>Seite</th><th>min / Einheit</th><th>max / Stellen</th><th>Timeout s</th><th title="leer = Werte kommen per MQTT/REST">Quelle</th><th></th></tr>';
 ed.forEach((v,i)=>{h+=`<tr><td>${icoSvg(v.icon,28)}</td>
  <td><input value="${esc(v.key)}" oninput="ed[${i}].key=this.value" placeholder="z.B. pv"></td>
  <td><select onchange="ed[${i}].icon=this.value;drawEd()">${names.map(n=>`<option ${n===v.icon?'selected':''}>${n}</option>`).join('')}</select></td>
  <td><select onchange="ed[${i}].type=this.value;drawEd()">${TYPES.map(([k,t])=>`<option value="${k}" ${k===v.type?'selected':''}>${t}</option>`).join('')}</select></td>
  <td><select style="width:62px" onchange="ed[${i}].page=+this.value;drawEd()">${[...Array(MAXP)].map((_,k)=>`<option value="${k+1}" ${(v.page||1)===k+1?'selected':''}>${k+1}</option>`).join('')}</select></td>
  <td>${v.type==='bar'?`<input class="n" type="number" step="any" value="${v.min}" oninput="ed[${i}].min=+this.value">`:
   v.type==='text'?`<input class="n" list="unitlist" maxlength="4" value="${esc(v.unit||'')}" placeholder="z.B. °" oninput="ed[${i}].unit=this.value">`:''}</td>
  <td>${v.type==='bar'?`<input class="n" type="number" step="any" value="${v.max}" oninput="ed[${i}].max=+this.value">`:
   v.type==='text'?`<select onchange="ed[${i}].dec=+this.value">${[[-1,'auto'],[0,'0'],[1,'1'],[2,'2']].map(([k,t])=>`<option value="${k}" ${(v.dec??-1)===k?'selected':''}>${t}</option>`).join('')}</select>`:''}</td>
  <td><input class="n" type="number" min="0" value="${v.timeout}" oninput="ed[${i}].timeout=+this.value"></td>
  <td>${srcSelect(v.src||'',i)}</td>
  <td style="white-space:nowrap"><button onclick="mv(${i},-1)" ${i?'':'disabled'}>↑</button><button onclick="mv(${i},1)" ${i<ed.length-1?'':'disabled'}>↓</button>
  <button onclick="ed.splice(${i},1);drawEd();asTouch('secSvc')">✕</button></td></tr>`});
 h+=`</table></div><datalist id="unitlist"><option value="°"><option value="°C"><option value="%"><option value="W"><option value="kW"><option value="µg"><option value="hPa"></datalist>
 <p class="muted">Eigene Icons zeichnest du unter <a href="/settings" style="color:var(--dim)">Einstellungen → Icons</a>.</p>
 <p class="muted">Quelle: Messwert vom Feinstaub- oder Rack-Sensor (z. B. SDS_P2 = PM2,5), leer = Werte per MQTT/REST.${SENS.length?'':' Noch keine Sensordaten empfangen – siehe Einstellungen → Feinstaubsensor.'}</p>
 <p class="muted">Timeout 0 = nie veraltet.</p>
 <h2 style="margin:14px 0 6px">Seiten der Übersicht</h2>
 <div class="tw"><table class="ed"><tr><th style="width:44px">an</th><th>Seite</th><th>Name (kurz eingeblendet)</th><th>Dienste</th><th>Feldbreite</th></tr>
 ${edP.map((p,k)=>{const n=ed.filter(v=>(v.page||1)===k+1).length;return n?`<tr><td><label class="sw"><input type="checkbox" ${p.on?'checked':''} onchange="edP[${k}].on=this.checked"><i></i></label></td>
  <td>${k+1}</td><td><input maxlength="16" value="${esc(p.name)}" placeholder="z.B. UMWELT" oninput="edP[${k}].name=this.value"></td>
  <td style="${n>MAXPP?'color:var(--err)':''}">${n}${n>MAXPP?' (max. '+MAXPP+')':''}</td><td class="muted">${Math.floor(96/n)} px${Math.floor(96/n)>=32?' – große Schrift + Icon':Math.floor(96/n)>=24?'':' – eng'}</td></tr>`:''}).join('')}
 </table></div>
 <div class="row"><span class="muted">je Seite</span><input type="number" class="n" min="2" max="600" value="${edSec}" oninput="edSec=+this.value"><span class="muted">s</span>
  <label style="margin:0"><input type="checkbox" ${edTit?'checked':''} onchange="edTit=this.checked"> Seitennamen beim Wechsel einblenden</label>
  <span class="muted" style="margin-left:8px">Werte</span><select onchange="edAl=+this.value">${[[0,'rechts'],[1,'mittig'],[2,'am Icon']].map(([k,t])=>`<option value="${k}" ${edAl===k?'selected':''}>${t}</option>`).join('')}</select>
  <span class="muted" style="margin-left:8px">Trenner</span><select onchange="edSep=+this.value">${[[0,'aus'],[1,'Punkte'],[2,'Linie']].map(([k,t])=>`<option value="${k}" ${edSep===k?'selected':''}>${t}</option>`).join('')}</select></div>
 <div class="row"><button onclick="addSvc()" ${ed.length>=MAXS?'disabled':''}>+ Dienst</button>
 <button class="p" onclick="editDone()">Fertig</button>
 <button onclick="resetSvc()" style="margin-left:auto">Werkseinstellung</button></div>`;
 $('svced').innerHTML=h}
function mv(i,d){const t=ed[i];ed[i]=ed[i+d];ed[i+d]=t;drawEd();asTouch('secSvc')}
function addSvc(){const last=ed.length?ed[ed.length-1].page||1:1;ed.push({key:'',icon:'unknown',type:'state',min:0,max:100,timeout:300,dec:-1,unit:'',page:last});drawEd()}
async function saveSvc(){if(!ed)return'skip';
 if(ed.some(v=>!v.key.trim()))return{ok:false,wait:true,msg:'Namen eintragen – dann wird gespeichert'};
 return postJ('/api/services',{services:ed,pages:edP,page_sec:edSec,page_titles:edTit,separator:edSep,align:edAl})}
asReg('secSvc',saveSvc,900);$('svced').addEventListener('change',()=>asTouch('secSvc'));
async function editDone(){await asFlush('secSvc');if(AS.secSvc.err&&!confirm('Die letzte Änderung ist nicht gespeichert. Trotzdem schließen?'))return;
 AS.secSvc.err=0;asState('secSvc','');editEnd();loadIcons();load()}
async function resetSvc(){if(!confirm('Dienste auf Werkseinstellung zurücksetzen?'))return;
 await post('/api/services',{reset:true});editEnd()}
// ---- Live-Vorschau
let lastFrame='';
let ZN=null;
async function fbAck(){await fetch('/api/beep',{method:'POST',headers:{'Content-Type':'application/json'},body:'{"ack":true}'});$('fbAck').style.display='none'}
// LED-Farben der Module (r/g/b/y/w): leuchtend und aus (leicht getoent wie das Kunststofffenster)
const LEDC={r:[255,48,36],g:[70,255,100],b:[70,150,255],y:[255,196,40],w:[236,242,255]};
function drawFrame(txt,cv){cv=cv||$('cv');const [w,br,on,hex,lc]=txt.trim().split(',');const W=+w,n=W/8;
 const C=LEDC[lc]||LEDC.r,rgb=C.join(','),off=`rgb(${C.map(v=>16+v*.05|0).join(',')})`;
 const dpr=window.devicePixelRatio||1,cw=cv.clientWidth*dpr,ch=cv.clientHeight*dpr;
 if(cv.width!==cw||cv.height!==ch){cv.width=cw;cv.height=ch}
 const g=cv.getContext('2d');g.clearRect(0,0,cw,ch);
 const px=Math.min(cw/W,ch/8),ox=(cw-px*W)/2,oy=(ch-px*8)/2,r=px*0.38;
 const lvl=on==='1'?0.45+0.55*(+br)/15:0;            // Helligkeit grob nachbilden
 for(let y=0;y<8;y++)for(let x=0;x<W;x++){
  const b=parseInt(hex.substr((y*n+(x>>3))*2,2),16),lit=lvl>0&&(b&(0x80>>(x&7)));
  g.beginPath();g.arc(ox+px*(x+.5),oy+px*(y+.5),r,0,7);
  if(lit){g.fillStyle=`rgba(${rgb},${lvl})`;g.shadowColor=`rgba(${rgb},.8)`;g.shadowBlur=px*0.6*lvl}
  else{g.fillStyle=off;g.shadowBlur=0}
  g.fill()}
 g.shadowBlur=0}
// Verbund: ein Bild je Display, untereinander wie im Rack
function drawZones(t){const L=t.trim().split('\n'),box=$('zones');
 if(box.children.length!==L.length){box.innerHTML=L.map((_,i)=>`<div class="zrow"><span class="zn" id="zn${i}"></span><canvas id="zc${i}"></canvas></div>`).join('')}
 const avail=box.clientWidth;
 L.forEach((l,i)=>{const W=+l.split(',')[0],cv=$('zc'+i),z=ZN&&ZN[i];
  const cw=avail*Math.min(W,96)/96;cv.style.width=cw+'px';cv.style.height=(cw*8/W)+'px';   // volle Breite, schmalere Slaves anteilig
  $('zn'+i).innerHTML=z?`<span class="dot ${i===0||z.online?'ok':'err'}"></span>${esc(z.name)}${z.prio?' <span class="muted">· eigener Prio</span>':''}`:'';$('zn'+i).title=z?z.name+' · '+(z.show||''):'';
  drawFrame(l,cv)});}
async function frameLoop(){
 const multi=ZN&&ZN.length>1;$('cv').style.display=multi?'none':'';$('zones').style.display=multi?'':'none';
 if(!document.hidden){try{const t=await (await fetch(multi?'/api/frame?zone=all':'/api/frame',{cache:'no-store'})).text();
  if(t!==lastFrame){lastFrame=t;multi?drawZones(t):drawFrame(t)}}catch(e){}}
 setTimeout(frameLoop,document.hidden?1000:250)}
window.addEventListener('resize',()=>{if(lastFrame)(ZN&&ZN.length>1?drawZones(lastFrame):drawFrame(lastFrame))});
// ---- Szenen (nur Master)
let SC=null,SCZ=[],SCP=[],SCMAX=12;
const CNT=[['auto','Auto (wie einzeln)'],['clock','Uhr'],['pages','Seiten nacheinander'],['news','News'],['blank','dunkel']];
async function scLoad(){try{const j=await (await fetch('/api/scenes')).json();SC=j;SCZ=j.zones;SCP=j.pages;SCMAX=j.max_steps||12;scDraw()}catch(e){}}
function scOpts(cur,zi){let o=CNT.filter(([k])=>k!=='auto'||zi===0).map(([k,t])=>[k,t]);
 SCP.forEach(p=>o.splice(o.length-2,0,['p'+p.n,'Seite '+p.n+(p.name?' – '+p.name:'')+(p.count?'':' (leer)')]));
 return o.map(([k,t])=>`<option value="${k}" ${k===cur?'selected':''}>${esc(t)}</option>`).join('')}
function scDraw(){const z=SCZ,st=SC.steps;
 let h='<tr><th style="width:34px">#</th><th style="width:190px">Dauer</th>'+z.map(x=>`<th>${esc(x.name)}${x.id!=='M'?` <span class="muted serial">${x.id}</span>`:''}</th>`).join('')+'<th></th></tr>';
 if(!st.length)h+=`<tr><td colspan="${z.length+3}" class="muted">Noch keine Szenen – ohne Szenen läuft der Master im Auto-Wechsel und die Slaves zeigen die Uhr. Mit „+ Schritt“ eine eigene Abfolge anlegen.</td></tr>`;
 st.forEach((s,i)=>{h+=`<tr id="scr${i}"><td>${i+1}</td><td><div class="dur"><select onchange="SC.steps[${i}].until=this.value;scDraw()"><option value="time" ${s.until!=='text'?'selected':''}>fest</option><option value="text" ${s.until==='text'?'selected':''}>bis Text durch</option></select>
  <input type="number" min="1" max="3600" value="${s.sec}" title="${s.until==='text'?'Dauer, falls im Schritt gar kein Text läuft':'Dauer'}" oninput="SC.steps[${i}].sec=+this.value"><span class="muted">s</span></div></td>`+
  z.map((x,zi)=>`<td><select onchange="SC.steps[${i}].c['${x.id}']=this.value">${scOpts(s.c[x.id]||(zi===0?'auto':'clock'),zi)}</select></td>`).join('')+
  `<td style="white-space:nowrap"><button onclick="scMv(${i},-1)" ${i?'':'disabled'}>↑</button><button onclick="scMv(${i},1)" ${i<st.length-1?'':'disabled'}>↓</button><button onclick="SC.steps.splice(${i},1);scDraw();asTouch('secScn')">✕</button></td></tr>`});
 $('scn').innerHTML=h;$('scAddBtn').disabled=st.length>=SCMAX;
 const chk=(list,key)=>z.map(x=>`<label><input type="checkbox" ${list.includes('*')||list.includes(x.id)?'checked':''} onchange="scChk('${key}','${x.id}',this.checked)"> ${esc(x.name)}</label>`).join('');
 $('scPrio').innerHTML=chk(SC.prio,'prio');$('scText').innerHTML=chk(SC.text,'text');
 $('scInfo').textContent=z.length<2?'Noch keine Slaves gekoppelt – siehe Einstellungen → Verbund.':''}
function scChk(key,id,on){let l=SC[key];if(l.includes('*'))l=SCZ.map(x=>x.id);l=l.filter(x=>x!==id);if(on)l.push(id);
 if(SCZ.every(x=>l.includes(x.id)))l=['*'];SC[key]=l}
function scMv(i,d){const t=SC.steps[i];SC.steps[i]=SC.steps[i+d];SC.steps[i+d]=t;scDraw();asTouch('secScn')}
function scAdd(){const last=SC.steps[SC.steps.length-1];const c={};SCZ.forEach((x,i)=>c[x.id]=last?last.c[x.id]||'clock':(i?'clock':'auto'));
 SC.steps.push({until:'time',sec:10,c});scDraw();asTouch('secScn')}
function scMark(k){SC&&SC.steps.forEach((_,i)=>{const r=$('scr'+i);if(r)r.classList.toggle('cur',i===k)})}
async function scSave(){return postJ('/api/scenes',{steps:SC.steps,prio:SC.prio,text:SC.text})}
asReg('secScn',scSave,900);asWire('secScn');
loadIcons();load();setInterval(load,2000);frameLoop();
</script></body></html>)HTML";

static const char SETTINGS_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Statusdisplay – Einstellungen</title><link rel="stylesheet" href="/app.css"><script src="/app.js" defer></script>
</head><body>
<div id="top"><header><h1>Statusdisplay</h1><span id="hdr"></span><nav class="nav"><a href="/" id="navA" title="Anzeige" aria-label="Anzeige"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="2" y="4" width="20" height="12" rx="2"/><path d="M8 20h8M12 16v4"/><path d="M6 10h.01M9 10h.01M12 10h.01M15 10h.01M18 10h.01"/></svg></a><a href="/values" title="Werte" aria-label="Werte"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M3 3v18h18"/><path d="M7 15l4-4 3 3 6-7"/></svg></a><a href="/settings" class="on" title="Einstellungen" aria-label="Einstellungen"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06A1.65 1.65 0 0 0 4.68 15a1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06A1.65 1.65 0 0 0 9 4.68a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06A1.65 1.65 0 0 0 19.4 9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/></svg></a></nav></header></div>
<main>
<nav class="sub" id="subnav"><a href="#netz" data-tab="netz">Netzwerk</a><a href="#hardware" data-tab="hardware">Hardware</a><a href="#verbund" data-tab="verbund">Verbund</a><a href="#slaves" data-tab="slaves">Slaves</a><a href="#zeitplan" data-tab="zeitplan">Zeitplan</a><a href="#icons" data-tab="icons">Icons</a><a href="#sicherheit" data-tab="sicherheit">Sicherheit</a><a href="#system" data-tab="system">System</a></nav>

<section class="full" style="display:none" id="slavenote"><div class="warnbox" style="margin:0">
 Dieses Gerät ist ein <b>Slave</b> im Verbund: Es zeigt nur, was der Master schickt. Dienste, RSS, Texte, Zeitplan und Szenen
 stellst du am Master ein. Hier gibt es nur Netzwerk (WLAN), Hardware, Verbund, Sicherheit und System.</div></section>
<section class="full" style="display:none" id="apnote"><div class="warnbox" style="margin:0">
 Das Display ist noch nicht mit einem WLAN verbunden und hat einen eigenen Hotspot geöffnet.
 Trage hier dein WLAN ein und tippe dann auf „Jetzt neu starten“ – danach verbindet es sich.</div></section>
<section class="full" style="display:none" id="rsnote"><div class="warnbox" style="margin:0;display:flex;gap:12px;align-items:center;flex-wrap:wrap">
 <span style="flex:1">Gespeichert – <b id="rsWhat"></b> wirkt erst nach einem Neustart.</span><button class="p" onclick="rebootNow()">Jetzt neu starten</button></div></section>
<section id="secWlan" data-form data-tab="netz"><h2>WLAN</h2>
 <label>Netzwerk (SSID)</label>
 <div class="row" style="margin:0"><input type="text" id="ssid" style="flex:1" maxlength="32"><button onclick="scan()" id="scanBtn">Suchen</button></div>
 <div class="netlist" id="nets"></div>
 <label>Passwort</label><input type="password" id="pass" maxlength="63" autocomplete="new-password">
 <label style="margin-top:6px"><input type="checkbox" id="open"> offenes Netz (ohne Passwort)</label>
 <label>Gerätename</label><input type="text" id="host" maxlength="32">
 <p class="muted" style="margin:4px 0 0">Erreichbar als <code id="hostinfo"></code>, auch als Netzwerk-Port in der Arduino IDE.</p>
 <label>Antenne</label>
 <div class="radio"><label><input type="radio" name="ant" id="antI"> intern (Chipantenne)</label>
  <label><input type="radio" name="ant" id="antE"> extern (U.FL)</label></div>

 <div class="fsp"></div><div class="foot"><span class="hint muted">Wirkt nach einem Neustart. Leeres Passwortfeld = unverändert.</span><span class="state"></span><button class="p rsbtn" data-what="WLAN" onclick="rebootNow()" style="display:none">Jetzt neu starten</button></div>
</section>
<section id="secMqtt" class="noslave" data-form data-tab="netz"><h2>MQTT</h2>
 <label>Server</label><input type="text" id="mh" placeholder="192.168.1.10">
 <label>Port</label><input type="number" id="mp" min="1" max="65535">
 <label>Benutzer</label><input type="text" id="mu" autocomplete="off">
 <label>Passwort</label><input type="password" id="mw" autocomplete="new-password">
 <label style="margin-top:6px"><input type="checkbox" id="mwclear"> ohne Passwort</label>
 <label>Topic-Präfix</label><input type="text" id="mb">
 <p class="muted" style="margin:4px 0 0">Werte z. B. an <code id="topicinfo"></code></p>

 <div class="fsp"></div><div class="foot"><span class="hint muted">MQTT verbindet sich gleich neu. Leeres Passwortfeld = unverändert.</span><span class="state"></span></div>
</section>
<section id="secHw" data-form data-tab="hardware"><h2>Hardware</h2>
 <div class="row" style="margin-top:0;gap:14px">
  <label style="margin:0">Module <input type="number" id="hwMod" min="1" max="24" style="width:70px"></label><span class="muted" id="hwPx"></span>
  <label style="margin:0">Drehung <select id="hwRot"><option>0</option><option>90</option><option>180</option><option>270</option></select></label>
  <label style="margin:0" title="nur für die Vorschau in der Web-UI; ein Slave meldet sie an seinen Master">LED-Farbe <select id="hwLed"><option value="r">rot</option><option value="g">grün</option><option value="b">blau</option><option value="y">gelb</option><option value="w">weiß</option></select></label></div>
 <div class="row"><span class="muted">Helligkeitsausgleich</span><input type="range" id="hwTrim" min="-8" max="8" step="1" style="flex:1;max-width:260px"><b id="hwTrimV" style="min-width:34px"></b><span class="muted" id="hwTrimI"></span></div>
 <p class="muted" style="margin:4px 0 0">Wirkt auf jede Helligkeit dieses Geräts (Zeitplan, Automatik, von Hand) und gleicht die Lichtausbeute der LED-Farbe aus. Bei mehreren Displays an jedem Gerät so einstellen, dass alle gleich hell wirken. Wirkt sofort; unter Stufe 0 und über 15 geht es nicht.</p>
 <div class="row"><label style="margin:0;display:flex;gap:6px;align-items:center"><input type="checkbox" id="hwMir"> spiegeln</label>
  <label style="margin:0;display:flex;gap:6px;align-items:center"><input type="checkbox" id="hwRev"> Modulreihenfolge umdrehen</label></div>
 <div class="row"><label style="margin:0">Summer <select id="hwBuz"><option value="-1">keiner</option><option value="0">D0 (GPIO 0)</option><option value="1">D1 (GPIO 1)</option><option value="2">D2 (GPIO 2)</option><option value="21">D3 (GPIO 21)</option><option value="22">D4 (GPIO 22)</option><option value="23">D5 (GPIO 23)</option><option value="16">D6 (GPIO 16)</option><option value="17">D7 (GPIO 17)</option><option value="19">D8 (GPIO 19)</option><option value="20">D9 (GPIO 20)</option><option value="18">D10 (GPIO 18)</option></select></label>
  <label style="margin:0">Lautstärke <select id="hwVol"><option value="1">leise</option><option value="2">mittel</option><option value="3">laut</option></select></label>
  <button onclick="beepTest()" data-live title="Ton über den gespeicherten Summer">Ton testen</button></div>
 <p class="muted" id="hwUart" style="display:none;margin:6px 0 0;color:var(--warn)">GPIO 16/17 sind gerade die serielle Schnittstelle (in der Arduino IDE ist „USB CDC On Boot“ aus) – dort stören die Log-Ausgaben. Werkzeuge → USB CDC On Boot: Enabled und neu flashen.</p>
 <div class="row"><button onclick="hwTest()" id="hwTBtn" data-live>Testbild 20 s</button><span class="muted" id="hwTInfo">Jedes Modul zeigt links oben einen Punkt und darunter seine Nummer, von links nach rechts 1, 2, 3 … Drehung/Spiegeln wie eingestellt.</span></div>
 <details style="margin-top:10px"><summary class="muted" style="cursor:pointer">Pins (GPIO)</summary>
  <div class="row" style="gap:10px"><label style="margin:0">SCK <input type="number" id="hw_sck" min="0" max="23" style="width:62px"></label><label style="margin:0">MOSI <input type="number" id="hw_mosi" min="0" max="23" style="width:62px"></label><label style="margin:0">CS <input type="number" id="hw_cs" min="0" max="23" style="width:62px"></label><label style="margin:0">SDA <input type="number" id="hw_sda" min="0" max="23" style="width:62px"></label><label style="margin:0">SCL <input type="number" id="hw_scl" min="0" max="23" style="width:62px"></label></div>
  <p class="muted" style="margin:6px 0 0">SCK/MOSI/CS = MAX7219, SDA/SCL = Sensor. Am XIAO frei: GPIO 0, 1, 2, 16–23. Standard: <span id="hwDef"></span></p></details>
 
 <div class="fsp"></div><div class="foot"><span class="hint muted">Modulzahl und Pins wirken nach einem Neustart, der Rest (auch der Summer) sofort.</span><span class="state"></span><button onclick="hwReset()" data-live>Werkseinstellung</button><button class="p rsbtn" data-what="Hardware" onclick="rebootNow()" style="display:none">Jetzt neu starten</button></div>
</section>
<section id="secEnv" data-form data-tab="hardware"><h2>Rack-Sensor</h2>
 <div class="kv" id="envLocal"></div>
 <p class="muted" style="margin:8px 0 0">BME280, BMP280, BME680 oder BME688 an SDA/SCL (Pins siehe Hardware), Adresse 0x76 oder 0x77 – wird automatisch erkannt, auch nachträglich angesteckt. Die Messwerte stehen unter <a href="/values" style="color:var(--dim)">Werte</a> und bei den Diensten als Quelle.</p>
 <div class="noslave"><label>Geruchsalarm (BME680/688)</label>
  <div class="row" style="margin-top:2px"><label style="margin:0;display:flex;gap:6px;align-items:center"><input type="checkbox" id="envAl"> an</label>
   <label style="margin:0">bei Abfall um <input type="number" id="envDrop" min="10" max="90" style="width:62px"> % unter den Normalwert</label></div>
  <p class="muted" style="margin:6px 0 0">Riecht es verschmort, blinkt „Geruch im Rack: &lt;Name&gt;!“ auf den Displays mit Prio-Text und geht per MQTT an <code>statusdisplay/alarm</code>. Nach dem Start 10 min Einlaufzeit. Ersetzt keinen Rauchmelder.</p>
 <div class="fsp"></div><div class="foot"><span class="hint muted">Wirkt sofort.</span><span class="state"></span><button onclick="envReset()" data-live title="Normalwerte verwerfen und neu lernen (10 min)">Neu lernen</button></div>
 </div>
</section>
<section class="full noslave" id="secBeep" data-form data-tab="hardware"><h2>Beeper bei Störungen</h2>
 <div class="row" style="margin-top:0"><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpOn"> an</label><span class="muted" id="bpHw"></span></div>
 <label>Piepen bei</label>
 <div class="chk" style="margin-top:4px"><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpErr"> Dienst meldet Fehler („s“:„err“)</label><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpStale"> Dienst liefert keine Daten mehr (Timeout)</label><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpSmell"> Geruchsalarm</label><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpSlave"> Slave nicht erreichbar</label><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpMqtt"> MQTT länger als 2 min getrennt</label><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpPrio"> Prio-Text beginnt (kurzer Ton, ohne Quittieren)</label></div>
 <div class="row"><label style="margin:0">Wiederholen, bis quittiert <select id="bpRep"><option value="0">nie</option><option value="5">alle 5 min</option><option value="15">alle 15 min</option><option value="30">alle 30 min</option><option value="60">jede Stunde</option></select></label></div>
 <div class="chk" style="margin-top:8px"><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpQuiet"> stumm, solange das Display aus ist (Zeitplan / Aus) – außer Geruchsalarm</label><span id="bpSlRow"><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="bpSlaves"> Slaves mit Summer piepen mit</label></span></div>
 <p class="muted" style="margin:8px 0 0">Geruchsalarm piept alle 30 s. <b>Quittieren:</b> Knopf auf der Anzeige-Seite, BOOT-Taste kurz drücken, MQTT <code>cmd/beep</code> = <code>ack</code> oder REST <code>/api/beep?ack=1</code>. Offene Störungen gehen per MQTT an <code>statusdisplay/faults</code>.</p>
 <div class="fsp"></div><div class="foot"><span class="hint muted">Wirkt sofort.</span><span class="state"></span><button onclick="beepTest()" data-live>Test</button></div>
</section>
<section class="full" id="secLink" data-form data-tab="verbund"><h2>Verbund – mehrere Displays per Funk</h2>
 <div class="row" style="margin-top:0"><span class="muted">Seriennummer dieses Geräts</span><b class="key serial" id="lkSer">–</b>
  <span class="muted" style="margin-left:10px">Rolle</span><div class="seg" id="lkRole"></div></div>
 <label>Netzschlüssel (optional – bei allen Geräten eines Verbunds gleich)</label>
 <input type="text" id="lkKey" maxlength="32" placeholder="leer = keiner" autocomplete="off">
 <p class="muted" style="margin:6px 0 0">Ein Rollenwechsel startet das Gerät neu. Alle Geräte müssen im <b>selben WLAN</b> sein (gleicher Funkkanal).
  Der Schlüssel trennt mehrere Verbünde voneinander, er verschlüsselt nicht.</p>
 <div class="row" id="lkAutoRow" style="display:none"><label style="margin:0;display:flex;gap:6px;align-items:center"><input type="checkbox" id="lkAuto"> veraltete Slaves automatisch auf die Firmware des Masters bringen</label></div>
 <div id="lkS" style="display:none;margin-top:12px"><div class="kv" id="lkSInfo"></div>
  <div class="row" data-live><button onclick="lkUnpair()">Kopplung lösen</button><span class="muted">danach kann ein anderer Master das Gerät übernehmen</span></div></div>

 <div class="fsp"></div><div class="foot"><span class="hint muted">Ein Rollenwechsel startet das Gerät neu.</span><span class="state"></span></div>
</section>
<section class="full" id="secSlaves" style="display:none" data-tab="slaves"><h2>Slaves</h2>
 <div id="lkM">
    <div class="tw"><table class="lk" id="lkList"></table></div>
  <div class="row"><button onclick="lkPost({action:'update_all'})" id="lkUAll" style="display:none">Alle veralteten Slaves aktualisieren</button></div>
  <div class="row"><button onclick="lkSearch()" id="lkSBtn">Slaves suchen</button>
   <span class="muted">Neues Gerät in seinen Einstellungen auf „Slave“ stellen – es zeigt dann „SLAVE &lt;Nummer&gt; - warte“ und erscheint hier.</span></div>
  <div id="lkFound" style="display:none;margin-top:8px"><div class="tw"><table class="lk" id="lkFList"></table></div></div>
 </div>
 
</section>
<section class="full noslave" id="secSched" data-form data-tab="zeitplan"><h2>Helligkeit &amp; Zeitplan</h2>
 <div class="row" style="margin-top:0" id="sbase"><span class="muted">Grundhelligkeit (wenn keine Regel greift)</span>
  <input type="range" id="sday" min="0" max="15" style="width:200px" oninput="$('sdayv').textContent=this.value"><b id="sdayv"></b></div>
 <div class="tw" style="margin-top:10px"><table class="ed" id="rules"></table></div>
 <p class="muted" id="sact" style="margin:8px 0 0"></p>
 <div class="row"><button onclick="addRule()" id="addRuleBtn">+ Regel</button>
  <label style="margin:0"><input type="checkbox" id="pwake"> Prio-Text schaltet das Display trotzdem ein</label></div>
 <p class="muted" style="margin:8px 0 0">Überschneiden sich Regeln, gewinnt „aus“, sonst die unterste. „22:00 bis 06:00“ geht über Mitternacht,
  dabei zählt der Starttag. Gleiche Uhrzeit bei von und bis = ganzer Tag.</p>
 
 <div class="fsp"></div><div class="foot"><span class="hint muted">Wirkt sofort, kein Neustart.</span><span class="state"></span><button onclick="resetSched()" data-live>Werkseinstellung</button></div>
</section>
<section class="full noslave" id="secIcons" data-tab="icons"><h2>Icons</h2>
 <div class="icwrap" data-live>
  <div><p class="muted" style="margin:0 0 8px">Icon anklicken zum Bearbeiten. <span style="color:var(--acc)">●</span> = eigenes bzw. geändertes Icon.</p>
   <div class="gal" id="gal"></div></div>
  <div>
   <div class="icgrid" id="icgrid"></div>
   <div class="tools"><button onclick="icT('clear')" title="alles aus">Leeren</button><button onclick="icT('inv')">Invertieren</button>
    <button onclick="icT('l')" title="nach links">←</button><button onclick="icT('r')" title="nach rechts">→</button>
    <button onclick="icT('u')" title="nach oben">↑</button><button onclick="icT('d')" title="nach unten">↓</button>
    <button onclick="icT('mh')" title="waagerecht spiegeln">⇋</button><button onclick="icT('mv')" title="senkrecht spiegeln">⇵</button></div>
   <p class="muted" style="margin:8px 0 0" id="icinfo"></p>
   <label>Name</label><input type="text" id="icname" maxlength="16" placeholder="z.B. feinstaub" style="width:293px">
   <div class="row"><button onclick="icNew(true)">Neu</button>
    <button onclick="icDel()" id="icdel">Löschen</button><span class="state"></span></div>
  </div>
 </div>
</section>
<section id="secAuth" data-form data-tab="sicherheit"><h2>Zugang</h2>
 <label style="display:flex;gap:8px;align-items:center;margin-top:0;color:var(--txt)"><input type="checkbox" id="auOn"> Anmeldung verlangen (Benutzer/Passwort)</label>
 <label>Benutzer</label><input type="text" id="auUser" maxlength="32" autocomplete="off">
 <label>Neues Passwort</label><input type="password" id="auPass" maxlength="63" autocomplete="new-password">
 <label>Passwort wiederholen</label><input type="password" id="auPass2" maxlength="63" autocomplete="new-password">
 <p class="muted" style="margin:8px 0 0">Ohne Anmeldung sind Web-UI und REST-API für jeden im Netz offen. Ein Web-Passwort ab 8 Zeichen schützt auch den Setup-Hotspot.
  <b>Zugang vergessen:</b> BOOT-Taste am XIAO im laufenden Betrieb 5 s halten → Benutzer/Passwort wieder wie in <code>config.h</code>.</p>
 <div class="fsp"></div><div class="foot"><span class="hint muted">Wirkt sofort. Das Passwort für Uploads aus der Arduino IDE steht unter System → Firmware.</span><span class="state"></span></div>
</section>
<section class="noslave" id="secApi" data-tab="sicherheit"><h2>REST-API</h2>
 <div class="row" style="margin-top:0"><span class="muted">API-Schlüssel</span><span class="key" id="akey">–</span>
  <button onclick="apiKey('new')">Neu erzeugen</button><button onclick="apiKey('clear')" id="akeyDel">Entfernen</button>
  <button onclick="copyKey()" id="akeyCopy">Kopieren</button></div>
 <p class="muted" style="margin:8px 0 0">Zugriff mit Benutzer/Passwort der Web-UI oder mit dem Schlüssel als Header <code>X-API-Key</code> bzw. Parameter <code>?apikey=</code>.
  Schreibende Aufrufe nehmen JSON im Body oder einfache Parameter, auch per GET. Alle Endpunkte: <a href="/api" target="_blank" style="color:var(--dim)">/api</a></p>
 <pre class="ex" id="aex"></pre>
</section>
<section id="secFw" data-tab="system" data-form><h2>Firmware</h2>
 <label style="margin-top:0">Datei hochladen</label>
 <p class="muted" style="margin:2px 0 6px">Kompilierte .bin (Arduino IDE: Sketch → Kompilierte Binärdatei exportieren).</p>
 <input type="file" id="fw" accept=".bin">
 <div class="row"><button class="p" onclick="upload()">Hochladen</button></div>
 <progress id="fp" value="0" max="100" style="display:none"></progress><p class="muted" id="fs"></p>
 <label>Upload direkt aus der Arduino IDE (OTA)</label>
 <label style="margin-top:4px;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="otaOn"> OTA aktiv</label>
 <p class="muted" style="margin:4px 0 0">Das Gerät erscheint dann in der IDE unter Werkzeuge → Port als Netzwerk-Port <code id="otaHost"></code>.</p>
 <label>OTA-Passwort</label><input type="password" id="otaPass" maxlength="63" autocomplete="new-password">
 <label style="margin-top:6px"><input type="checkbox" id="otaClr"> ohne Passwort</label>
 <div class="fsp"></div><div class="foot"><span class="hint muted">Wirkt sofort (nur „ohne Passwort“ braucht einen Neustart). Die Datei oben geht immer, auch ohne OTA.</span><span class="state"></span><button class="p rsbtn" data-what="OTA-Passwort" onclick="rebootNow()" style="display:none">Jetzt neu starten</button></div>
</section>
<section id="secSys" data-form data-tab="system"><h2>System</h2>
 <div class="row" style="margin-top:0"><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="syOn"> täglich neu starten um</label><input type="time" id="syAt"></div>
 <div class="row"><label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="syDark"> nur, wenn das Display gerade aus ist (Zeitplan)</label></div>
 <p class="muted" style="margin:6px 0 0">Hält das Gerät über Wochen frisch. Am besten eine Zeit wählen, in der das Display laut Zeitplan aus ist. Der Neustart dauert ein paar Sekunden, Einstellungen und Prio-Text bleiben erhalten.</p>
 <label>Jetzt</label>
 <div class="row" style="margin-top:2px" data-live><button onclick="reboot()">Neu starten</button><button onclick="factory()" title="WLAN, Gerätename, Antenne und MQTT auf config.h zurücksetzen">WLAN &amp; MQTT zurücksetzen</button></div>
 <p class="muted" style="margin:6px 0 0">Status (Speicher, Temperatur, Laufzeit, letzter Neustart …) steht unter <a href="/values" style="color:var(--dim)">Werte</a>.</p>
 <div class="fsp"></div><div class="foot"><span class="hint muted">Wirkt sofort.</span><span class="state"></span></div>
</section>
<section id="secUi" data-form data-tab="system"><h2>Oberfläche</h2>
 <label style="margin-top:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="uiBg"> zufälliges Hintergrundbild (picsum.photos)</label>
 <div class="row"><label style="margin:0">Neues Bild <select id="uiChg"><option value="0">bei jedem Seitenaufruf</option><option value="60">stündlich</option><option value="1440">täglich</option></select></label>
  <label style="margin:0">Unschärfe <select id="uiBlur"><option value="0">aus</option><option value="2">leicht</option><option value="5">stark</option></select></label>
  <label style="margin:0;display:flex;gap:6px;align-items:center"><input type="checkbox" id="uiGray"> schwarz-weiß</label></div>
 <div class="row"><span class="muted">Transparenz</span><input type="range" id="uiTr" min="0" max="100" step="5" style="flex:1;max-width:260px"><b id="uiTrV" style="min-width:42px"></b></div>
 <div class="row"><button onclick="uiNext()" id="uiNext" data-live>Anderes Bild</button>
  <label style="margin:0;display:flex;gap:6px;align-items:center;color:var(--txt)"><input type="checkbox" id="uiPin"> dieses Bild dauerhaft verwenden</label></div>
 <p class="muted" style="margin:8px 0 0">Das Bild lädt dein Browser direkt von picsum.photos – dafür braucht er Internet, das Display selbst lädt nichts.
  Ohne Internet bleibt der normale Hintergrund. „Stündlich“/„täglich“ zeigt auf allen Seiten und Geräten dasselbe Bild.</p>
 <div class="fsp"></div><div class="foot"><span class="hint muted">Wirkt sofort, für alle Browser.</span><span class="state"></span></div>
</section>
</main><footer class="credit">Statusdisplay · entwickelt von Lowtec zusammen mit Claude (Anthropic)</footer><div id="toast"></div>
<script>
const $=id=>document.getElementById(id);
// ---- Automatisch speichern: jede Karte speichert kurz nach einer Aenderung selbst
const AS={};
async function postJ(u,b){const r=await fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});
 try{return await r.json()}catch(e){return{ok:false,msg:'HTTP '+r.status}}}
function asReg(id,fn,ms){AS[id]={fn,ms:ms||700,t:0,busy:0,again:0,pend:0,err:0}}
function asState(id,s,msg){const e=$(id);if(!e)return;e.classList.toggle('dirty',!!s&&s!=='ok');
 const st=e.querySelector('.state');if(!st)return;clearTimeout(st._t);st.className='state'+(s?' s-'+s:'');
 st.textContent=msg||{wait:'geändert …',busy:'speichert …',ok:'✓ gespeichert'}[s]||'';
 if(s==='ok'&&!msg)st._t=setTimeout(()=>{st.textContent='';st.className='state'},2500)}
function asTouch(id,now){const a=AS[id];if(!a)return;a.pend=1;asState(id,'wait');clearTimeout(a.t);a.t=setTimeout(()=>asRun(id),now?0:a.ms)}
async function asRun(id){const a=AS[id];clearTimeout(a.t);if(a.busy){a.again=1;return}a.busy=1;a.pend=0;asState(id,'busy');let j;
 try{j=await a.fn()}catch(e){j={ok:false,msg:String(e)}}
 a.busy=0;if(a.again){a.again=0;return asRun(id)}
 if(j==='skip'){a.err=0;asState(id,'');return}
 a.err=j&&!j.ok?1:0;
 if(a.err)asState(id,j.wait?'hint':'err',j.wait?j.msg:'nicht gespeichert: '+(j.msg||'Fehler'));else asState(id,'ok');
 if(typeof asAfter==='function')asAfter(id,j||{ok:true})}
async function asFlush(id){const a=AS[id];if(a&&a.pend)await asRun(id)}
// Eingabe abgeschlossen (change: Feld verlassen, Enter, Auswahl, Haken) -> kurz danach speichern
function asWire(id,skip){const e=$(id);if(e)e.addEventListener('change',ev=>{if(skip&&ev.target.closest(skip))return;asTouch(id)})}
window.addEventListener('beforeunload',e=>{if(Object.values(AS).some(a=>a.pend||a.busy||a.err)){e.preventDefault();e.returnValue=''}});
document.addEventListener('visibilitychange',()=>{if(document.hidden)Object.keys(AS).forEach(id=>{if(AS[id].pend)asRun(id)})});
const LEDOPT=[['r','rot'],['g','grün'],['b','blau'],['y','gelb'],['w','weiß']],LEDCSS={r:'#ff3024',g:'#46ff64',b:'#4696ff',y:'#ffc428',w:'#ecf2ff'};
function toast(t){const e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(e._t);e._t=setTimeout(()=>e.style.display='none',3500)}
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const dur=s=>s<60?s+' s':s<3600?Math.floor(s/60)+' min':s<86400?Math.floor(s/3600)+' h':Math.floor(s/86400)+' d';
let cfg=null;
// Nach dem Speichern: Hinweis "wirkt nach Neustart" (Karte + Banner oben)
let curHost='',newHost='';
function asAfter(id,j){if(j.pending!==undefined)rsShow(j.pending);
 if(j.ok&&j.restart)asState(id,'ok','✓ gespeichert – wirkt nach dem Neustart');
 if(j.ok&&j.hint)asState(id,'hint',j.hint);
 if(j.ok&&j.wpass)asState(id,'hint','✓ gespeichert – Passwort fürs neue Netz nicht vergessen (sonst gilt das bisherige)')}
function rsShow(p){$('rsnote').style.display=p?'':'none';$('rsWhat').textContent=p;
 document.querySelectorAll('.rsbtn').forEach(b=>b.style.display=p&&p.includes(b.dataset.what)?'':'none')}
async function rebootNow(){for(const id in AS)await asFlush(id);try{await fetch('/api/reboot',{method:'POST'})}catch(e){}
 toast('Neustart … falls die Seite nicht wiederkommt: neue IP im Router nachsehen');
 const h=newHost&&newHost!==curHost?newHost:'';setTimeout(()=>{location.href=h?'http://'+h+'.local/settings':location.href},12000)}
function hdrInfo(i){$('hdr').textContent=i.ip?`${i.ssid} · ${i.rssi} dBm`:(i.ap?'Setup-Hotspot '+i.ap_name:'')}

async function load(){const j=await (await fetch('/api/settings')).json();cfg=j.cfg;const i=j.info;
 $('ssid').value=cfg.ssid;$('pass').value='';$('pass').placeholder=cfg.pass_set?'unverändert':'(kein Passwort)';$('open').checked=false;
 $('host').value=cfg.host;$('antI').checked=!cfg.ext_ant;$('antE').checked=cfg.ext_ant;
 $('mh').value=cfg.mqtt_host;$('mp').value=cfg.mqtt_port;$('mu').value=cfg.mqtt_user;$('mw').value='';
 $('mw').placeholder=cfg.mqtt_pass_set?'unverändert':'(kein Passwort)';$('mwclear').checked=false;$('mb').value=cfg.mqtt_base;
 curHost=cfg.host;rsShow(i.restart_pending||'');$('otaHost').textContent=cfg.host+' at '+(i.ip||'…');
 upd();$('apnote').style.display=i.ap&&!i.ip?'block':'none';
 hdrInfo(i);akey=cfg.api_key||'';apiEx()}
function upd(){$('hostinfo').textContent='http://'+($('host').value||'…')+'.local';$('topicinfo').textContent=($('mb').value||'…')+'/svc/<Name>';
 $('pass').disabled=$('open').checked;$('mw').disabled=$('mwclear').checked}
['host','mb','open','mwclear'].forEach(k=>$(k).addEventListener('input',upd));
async function scan(){$('scanBtn').disabled=true;$('scanBtn').textContent='sucht …';
 await fetch('/api/scan',{method:'POST'});let j;
 for(let k=0;k<25;k++){await new Promise(r=>setTimeout(r,600));j=await (await fetch('/api/scan')).json();if(!j.running)break}
 $('scanBtn').disabled=false;$('scanBtn').textContent='Suchen';const l=$('nets');
 if(!j||!j.nets.length){l.innerHTML='<div>keine Netze gefunden</div>';l.style.display='block';return}
 j.nets.sort((a,b)=>b.rssi-a.rssi);
 l.innerHTML=j.nets.map(n=>`<div data-s="${esc(n.ssid)}"><span>${esc(n.ssid)}${n.open?' (offen)':''}</span><span class="muted">${n.rssi} dBm</span></div>`).join('');
 l.style.display='block';l.querySelectorAll('div[data-s]').forEach(d=>d.onclick=()=>{$('ssid').value=d.dataset.s;l.style.display='none';$('ssid').dispatchEvent(new Event('change',{bubbles:true}));$('pass').focus()})}
async function send(body,okMsg){try{const j=await postJ('/api/settings',body);if(!j.ok){toast('Fehler: '+j.msg);return}
 toast(okMsg);setTimeout(()=>{location.href='http://'+(body.host||cfg.host)+'.local/'},15000)}catch(e){toast('Fehler: '+e)}}
async function saveWlan(){const b={ssid:$('ssid').value.trim(),host:$('host').value.trim(),ext_ant:$('antE').checked,restart:false};
 if($('open').checked)b.pass_clear=true;else if($('pass').value)b.pass=$('pass').value;
 const j=await postJ('/api/settings',b);
 if(j.ok){if(b.pass){$('pass').value='';$('pass').placeholder='unverändert'}if(b.pass_clear)$('pass').placeholder='(kein Passwort)';
  if(b.ssid!==cfg.ssid&&!b.pass&&!b.pass_clear)j.wpass=1;cfg.ssid=b.ssid;newHost=b.host}
 return j}
async function saveMqtt(){const b={mqtt_host:$('mh').value.trim(),mqtt_port:+$('mp').value,mqtt_user:$('mu').value,mqtt_base:$('mb').value.trim(),restart:false};
 if($('mwclear').checked)b.mqtt_pass_clear=true;else if($('mw').value)b.mqtt_pass=$('mw').value;
 const j=await postJ('/api/settings',b);
 if(j.ok){if(b.mqtt_pass){$('mw').value='';$('mw').placeholder='unverändert'}if(b.mqtt_pass_clear)$('mw').placeholder='(kein Passwort)';cfg.mqtt_base=b.mqtt_base;apiEx()}
 return j}
function factory(){if(confirm('WLAN- und MQTT-Einstellungen auf die Werte aus config.h zurücksetzen?'))send({reset:true},'Zurückgesetzt – Neustart …')}
async function reboot(){if(!confirm('Display neu starten?'))return;await fetch('/api/reboot',{method:'POST'});toast('Neustart …');setTimeout(()=>location.reload(),10000)}
function upload(){const f=$('fw').files[0];if(!f){toast('Bitte .bin wählen');return}
 const x=new XMLHttpRequest(),fd=new FormData();fd.append('firmware',f,f.name);
 $('fp').style.display='block';$('fs').textContent='lade hoch …';
 x.upload.onprogress=e=>{if(e.lengthComputable)$('fp').value=e.loaded*100/e.total};
 x.onload=()=>{let j={};try{j=JSON.parse(x.responseText)}catch(e){}
  if(x.status==200&&j.ok){$('fs').textContent='Fertig – Gerät startet neu …';setTimeout(()=>location.reload(),8000)}
  else $('fs').textContent='Fehler: '+(j.msg||x.status)};
 x.onerror=()=>$('fs').textContent='Verbindungsfehler';x.open('POST','/update');x.send(fd)}
// ---- Zeitplan
const DN=['Mo','Di','Mi','Do','Fr','Sa','So'];let rules=[],MAXR=8;
let SACT=null;
async function loadSched(){const j=await (await fetch('/api/schedule')).json();rules=j.rules;MAXR=j.max||8;
 $('sday').value=j.day;$('sdayv').textContent=j.day;$('pwake').checked=j.prio_wake;SACT=j;drawRules()}
// Gerade greifende Regel markieren (wertet das Display aus); waehrend ungespeicherter Aenderungen ausgeblendet
function markSched(){if(!SACT)return;const a=SACT.active,ch=AS.secSched&&(AS.secSched.pend||AS.secSched.busy);
 const rows=$('rules').rows;for(let i=1;i<rows.length;i++)rows[i].classList.toggle('cur',!ch&&a===i-1);
 $('sbase').classList.toggle('curbase',!ch&&a<0);
 $('sact').innerHTML=ch?'':a>=0?`<span style="color:var(--acc)">●</span> Gerade aktiv: <b>Regel ${a+1}</b> – ${SACT.active_off?'Display aus':'Helligkeit '+((SACT.rules[a]||{}).b??'')}`
  :'<span style="color:var(--acc)">●</span> Gerade aktiv: <b>Grundhelligkeit</b> (keine Regel greift)'}
async function schedPoll(force){if(!force&&(document.hidden||TAB!=='zeitplan'||(AS.secSched&&(AS.secSched.pend||AS.secSched.busy))))return;
 try{const j=await (await fetch('/api/schedule')).json();SACT=j;markSched()}catch(e){}}
setInterval(schedPoll,15000);
function drawRules(){
 $('rules').innerHTML='<tr><th style="width:44px">an</th><th>Tage</th><th>von</th><th>bis</th><th>Aktion</th><th></th><th></th></tr>'+
 (rules.length?'':'<tr><td colspan="7" class="muted">Keine Regeln – das Display läuft immer mit der Grundhelligkeit.</td></tr>')+
 rules.map((r,i)=>`<tr><td><label class="sw"><input type="checkbox" ${r.on?'checked':''} onchange="rules[${i}].on=this.checked"><i></i></label></td>
  <td><div class="days">${DN.map((d,k)=>`<button class="${r.days&(1<<k)?'on':''}" onclick="rules[${i}].days^=${1<<k};drawRules();sd()">${d}</button>`).join('')}</div></td>
  <td><input type="time" value="${r.from}" onchange="rules[${i}].from=this.value"></td>
  <td><input type="time" value="${r.to}" onchange="rules[${i}].to=this.value"></td>
  <td><select onchange="rules[${i}].act=this.value;drawRules()"><option value="dim" ${r.act==='dim'?'selected':''}>Helligkeit</option>
   <option value="off" ${r.act==='off'?'selected':''}>Display aus</option></select></td>
  <td>${r.act==='dim'?`<input class="b" type="number" min="0" max="15" value="${r.b}" onchange="rules[${i}].b=+this.value">`:''}</td>
  <td style="white-space:nowrap"><button onclick="mvR(${i},-1)" ${i?'':'disabled'}>↑</button><button onclick="mvR(${i},1)" ${i<rules.length-1?'':'disabled'}>↓</button>
  <button onclick="rules.splice(${i},1);drawRules();sd()">✕</button></td></tr>`).join('');
 $('addRuleBtn').disabled=rules.length>=MAXR;markSched()}
function mvR(i,d){const t=rules[i];rules[i]=rules[i+d];rules[i+d]=t;drawRules();sd()}
function addRule(){rules.push({on:true,days:31,from:'08:00',to:'17:00',act:'off',b:0});drawRules();sd()}
const sd=()=>asTouch('secSched');
async function postSched(b){try{const j=await postJ('/api/schedule',b);if(j.ok){toast('Zeitplan zurückgesetzt');loadSched()}else toast('Fehler: '+j.msg)}catch(e){toast('Fehler: '+e)}}
async function saveSched(){const j=await postJ('/api/schedule',{day:+$('sday').value,prio_wake:$('pwake').checked,rules});
 if(j.ok)setTimeout(()=>schedPoll(true),500);return j}
function resetSched(){if(confirm('Zeitplan auf die Werte aus config.h zurücksetzen?'))postSched({reset:true})}
loadSched();
// ---- REST-API
let akey='';
function apiEx(){const h='http://'+(cfg?cfg.host:'statusdisplay')+'.local',k=akey,q=k?'apikey='+k+'&':'',au=k?`-H "X-API-Key: ${k}" `:(AUON?`-u ${AUU}:PASSWORT `:'');
 const mb=cfg?cfg.mqtt_base:'statusdisplay';
 $('aex').textContent=
`# Lauftext
curl "${h}/api/text?${q}text=Waschmaschine%20fertig"
# Prio-Text, blinkend  /  beenden
curl "${h}/api/text?${q}text=Es%20klingelt&prio=1&blink=1"
curl "${h}/api/cmd?${q}prio_clear=1"
# eigener Prio-Text nur fuer ein Display (Name oder Seriennummer)  /  beenden  /  alle beenden
curl "${h}/api/text?${q}text=Paket%20da&prio=1&zone=Flur"
curl "${h}/api/cmd?${q}prio_clear=Flur"
curl "${h}/api/cmd?${q}prio_clear=alle"
# Dienst-Werte (wie MQTT ${mb}/svc/<Name>)
curl -X POST ${au}-d "6200" ${h}/api/svc/pv
curl "${h}/api/svc/server?${q}s=err"
curl -X POST ${au}-H "Content-Type: application/json" -d '{"t":"21°"}' ${h}/api/svc/rack
# Modus / Helligkeit (-1 = automatisch)
curl "${h}/api/cmd?${q}mode=clock&brightness=5"
# Zustand lesen
curl ${au}${h}/api/state`;
 $('akey').textContent=k||'keiner';$('akeyDel').disabled=!k;$('akeyCopy').disabled=!k}
async function apiKey(a){if(a==='new'&&akey&&!confirm('Neuen Schlüssel erzeugen? Der alte wird ungültig.'))return;
 if(a==='clear'&&!confirm('Schlüssel entfernen? Danach nur noch Zugriff mit Benutzer/Passwort.'))return;
 const j=await (await fetch('/api/apikey',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:a})})).json();
 if(j.ok){akey=j.api_key;apiEx();toast(a==='new'?'Neuer Schlüssel erzeugt':'Schlüssel entfernt')}else toast('Fehler: '+j.msg)}
function copyKey(){const ok=()=>toast('Kopiert');if(navigator.clipboard&&window.isSecureContext)navigator.clipboard.writeText(akey).then(ok);
 else{const r=document.createRange();r.selectNodeContents($('akey'));const sel=getSelection();sel.removeAllRanges();sel.addRange(r);
  try{document.execCommand('copy');ok()}catch(e){toast('Bitte markieren und kopieren')}}}
// ---- Icon-Editor (8x8, Bit 7 = links)
let IC={},ICU=[],ICB=[],ICMAX=32,icCur=[0,0,0,0,0,0,0,0],icSel='',paint=null;
const r2b=r=>r.map(row=>[...row].reduce((a,c,x)=>a|(c==='#'?0x80>>x:0),0));
const b2r=b=>b.map(v=>[...Array(8)].map((_,x)=>v&(0x80>>x)?'#':'.').join(''));
const icW=b=>{const a=b.reduce((x,y)=>x|y,0);let w=0;for(let x=0;x<8;x++)if(a&(0x80>>x))w=x+1;return w};
function icSvg(rows,px){let c='';rows.forEach((row,y)=>{for(let x=0;x<8;x++)if(row[x]==='#')c+=`<circle cx="${x+.5}" cy="${y+.5}" r=".42" fill="#a8ff3e"/>`});
 return `<svg width="${px}" height="${px}" viewBox="0 0 8 8" style="background:#07080a;border-radius:4px">${c}</svg>`}
async function loadIc(sel){const j=await (await fetch('/api/icons')).json();IC=j.icons;ICU=j.custom;ICB=j.builtin;ICMAX=j.max;
 drawGal();if(sel&&IC[sel])icPick(sel);else if(!icSel)icNew()}
function drawGal(){$('gal').innerHTML=Object.keys(IC).map(n=>`<button class="${n===icSel?'sel':''}" onclick="icPick('${n}')">${ICU.includes(n)?'<span class="cu"></span>':''}${icSvg(IC[n],34)}<span>${esc(n)}</span></button>`).join('')}
async function icPick(n){await asFlush('secIcons');icSel=n;icCur=r2b(IC[n]);$('icname').value=n;drawGal();drawGrid()}
async function icNew(focus){await asFlush('secIcons');icSel='';icCur=[0,0,0,0,0,0,0,0];$('icname').value='';drawGal();drawGrid();if(focus)$('icname').focus()}
function drawGrid(){const w=icW(icCur);let h='';for(let y=0;y<8;y++)for(let x=0;x<8;x++)
  h+=`<div data-x="${x}" data-y="${y}" class="${icCur[y]&(0x80>>x)?'on':''}${x<w?'':' wl'}"></div>`;
 $('icgrid').innerHTML=h;const n=$('icname').value.trim(),cu=ICU.includes(n),bi=ICB.includes(n);
 $('icinfo').innerHTML=`Breite ${w||1} px – zeichne linksbündig, die Breite zählt bis zur rechtesten LED. Vorschau: ${icSvg(b2r(icCur),24)}`;
 const d=$('icdel');d.textContent=bi?'Original wiederherstellen':'Löschen';d.disabled=!cu}
function setPx(el,v){if(!el||el.dataset.x===undefined)return;const x=+el.dataset.x,y=+el.dataset.y,m=0x80>>x;
 const now=!!(icCur[y]&m);if(now===v)return;icCur[y]=v?icCur[y]|m:icCur[y]&~m;drawGrid();asTouch('secIcons')}
const g=$('icgrid');
g.addEventListener('contextmenu',e=>e.preventDefault());
g.addEventListener('pointerdown',e=>{const el=e.target;if(el.dataset.x===undefined)return;e.preventDefault();
 const on=!!(icCur[+el.dataset.y]&(0x80>>+el.dataset.x));paint=e.button===2?false:!on;setPx(el,paint)});
g.addEventListener('pointermove',e=>{if(paint===null)return;setPx(document.elementFromPoint(e.clientX,e.clientY),paint)});
window.addEventListener('pointerup',()=>paint=null);
function icT(t){const c=icCur;let n=c.slice();const rv=v=>{let r=0;for(let i=0;i<8;i++)if(v&(1<<i))r|=0x80>>i;return r};
 if(t==='clear')n=[0,0,0,0,0,0,0,0];else if(t==='inv')n=c.map(v=>~v&255);else if(t==='l')n=c.map(v=>(v<<1)&255);
 else if(t==='r')n=c.map(v=>v>>1);else if(t==='u')n=[...c.slice(1),0];else if(t==='d')n=[0,...c.slice(0,7)];
 else if(t==='mh'){const w=icW(c)||8;n=c.map(v=>(rv(v)<<(8-w))&255)}else if(t==='mv')n=c.slice().reverse();
 icCur=n;drawGrid();asTouch('secIcons')}
$('icname').addEventListener('input',drawGrid);
// Icons speichern sich selbst: Pixel/Werkzeuge/Name aendern -> kurz danach gespeichert.
// Ein eingebautes Icon wird dabei durch deine Version ersetzt ("Original wiederherstellen" holt es zurueck).
async function icSave(){const n=$('icname').value.trim();if(!n)return{ok:false,wait:true,msg:'Namen eingeben – dann wird das Icon gespeichert'};
 if(!IC[n]&&ICU.length>=ICMAX)return{ok:false,msg:'höchstens '+ICMAX+' eigene Icons'};
 const rows=b2r(icCur),j=await postJ('/api/icons',{name:n,rows});
 if(j.ok){IC[n]=rows;if(!ICU.includes(n))ICU.push(n);icSel=n;drawGal();drawGrid()}return j}
asReg('secIcons',icSave,900);$('icname').addEventListener('change',()=>asTouch('secIcons'));
async function icDel(){const n=$('icname').value.trim(),bi=ICB.includes(n);
 if(!confirm(bi?`Original von „${n}“ wiederherstellen?`:`Icon „${n}“ löschen? Dienste damit zeigen dann ein Fragezeichen.`))return;
 const j=await (await fetch('/api/icons',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name:n,delete:true})})).json();
 if(j.ok){toast(bi?'Original wiederhergestellt':'Icon gelöscht');if(bi)loadIc(n);else{icSel='';loadIc();icNew()}}else toast('Fehler: '+j.msg)}
// ---- Verbund
let LK=null,lkSel='solo',lkSearching=false;
const ROLES=[['solo','Einzelgerät'],['master','Master'],['slave','Slave']];
const sig=r=>r==null?'':`${r} dBm`;
async function lkLoad(){if(document.hidden&&LK)return;try{LK=await (await fetch('/api/link')).json()}catch(e){return}
 const first=!$('lkRole').dataset.init;if(first){lkSel=LK.role;$('lkKey').value=LK.key||'';$('lkRole').dataset.init=1}
 $('lkSer').textContent=LK.serial;lkDrawRole();
 const slave=LK.role==='slave';$('slavenote').style.display=slave?'':'none';
 document.querySelectorAll('.noslave').forEach(e=>e.style.display=slave?'none':'');$('navA').style.display=slave?'none':'';
 $('secSlaves').style.display=LK.role==='master'?'':'none';$('bpSlRow').style.display=LK.role==='master'?'':'none';$('lkAutoRow').style.display=LK.role==='master'?'':'none';tabsAvail();
 $('lkS').style.display=slave?'':'none';
 const typing=document.activeElement&&$('lkList').contains(document.activeElement)&&/INPUT|SELECT/.test(document.activeElement.tagName);
 if(LK.role==='master'){
  if(first)$('lkAuto').checked=!!LK.autoupd;$('lkUAll').style.display=LK.slaves.some(x=>x.fw&&x.fw!==LK.fw&&x.can_update&&!x.upd)?'':'none';
  if(!typing)$('lkList').innerHTML='<tr><th>Name</th><th>Seriennr.</th><th>Breite</th><th title="Farbe der LED-Module – stellt jeder Slave selbst unter Einstellungen → Hardware ein">LED</th><th>Status</th><th>Empfang M / S</th><th>FW</th><th></th></tr>'+
   (LK.slaves.length?'':'<tr><td colspan="8" class="muted">Noch keine Slaves – „Slaves suchen“.</td></tr>')+
   LK.slaves.map((x,i)=>`<tr><td><input type="text" value="${esc(x.name)}" maxlength="24" style="min-width:120px" onchange="lkPost({action:'rename',serial:'${x.serial}',name:this.value})"></td>
   <td class="serial">${x.serial}</td><td>${x.modules*8} px</td>
   <td style="white-space:nowrap">${x.led?`<span class="ledc" style="background:${LEDCSS[x.led]}"></span>${LEDOPT.find(o=>o[0]===x.led)[1]}`:'<span class="muted" title="meldet der Slave ab Firmware 3.7">–</span>'}</td>
   <td><span class="dot ${x.online?(x.paired?'ok':'warn'):'err'}"></span>${x.online?(x.paired?'verbunden':x.owner?'gehört zu '+x.owner:'koppelt …'):(x.age!=null?'weg seit '+x.age+' s':'nie gesehen')}${x.incompatible?' · andere Version':''}</td>
   <td>${sig(x.rssi)}${x.rssi_slave?' / '+sig(x.rssi_slave):''}</td><td style="white-space:nowrap" title="${x.build?'Build '+esc(x.build):''}">${esc(x.fw||'')}${lkUpd(x)}</td>
   <td style="white-space:nowrap"><button onclick="lkPost({action:'identify',serial:'${x.serial}'})" title="Display blinkt 6 s">Blinken</button>
   <button onclick="lkPost({action:'move',serial:'${x.serial}',dir:-1})" ${i?'':'disabled'}>↑</button><button onclick="lkPost({action:'move',serial:'${x.serial}',dir:1})" ${i<LK.slaves.length-1?'':'disabled'}>↓</button>
   ${x.owner?`<button onclick="lkAdd('${x.serial}',true)" title="vom anderen Master übernehmen">Übernehmen</button>`:''}
   <button onclick="lkDel('${x.serial}')">✕</button></td></tr>`).join('');
  const f=LK.found||[];$('lkFound').style.display=lkSearching?'':'none';
  $('lkFList').innerHTML='<tr><th>gefunden</th><th>Breite</th><th>Empfang</th><th>FW</th><th>Status</th><th></th></tr>'+
   (f.length?'':'<tr><td colspan="6" class="muted">sucht … (Slaves melden sich alle 2 s)</td></tr>')+
   f.map(x=>`<tr><td class="serial">${x.serial}</td><td>${x.modules*8} px</td><td>${sig(x.rssi)}</td><td>${esc(x.fw||'')}</td>
   <td>${x.other_net?'<span style="color:var(--warn)">anderer Netzschlüssel</span>':x.incompatible?'<span style="color:var(--err)">andere Version</span>':x.owner?'gehört zu '+x.owner:'frei'}</td>
   <td style="white-space:nowrap"><button onclick="lkPost({action:'identify',serial:'${x.serial}'})">Blinken</button>
   <button class="p" onclick="lkAdd('${x.serial}',${x.owner?'true':'false'})" ${x.other_net||x.incompatible||LK.slaves.length>=LK.max_slaves?'disabled':''}>${x.owner?'Übernehmen':'Hinzufügen'}</button></td></tr>`).join('')}
 if(slave)$('lkSInfo').innerHTML=`<span>Master</span><span>${LK.master?`<span class="serial">${LK.master}</span>`:'noch keiner – im Master „Slaves suchen“'}</span>`+
  `<span>Verbindung</span><span><span class="dot ${LK.connected?'ok':'err'}"></span>${LK.connected?'ok':LK.contact?'unterbrochen (Display aus)':'wartet auf den Master'}</span>`+
  (LK.contact?`<span>Empfang</span><span>${sig(LK.rssi)} · letztes Paket vor ${LK.age} s</span>`:'')+`<span>WLAN-Kanal</span><span>${LK.channel||'–'}</span>`}
// Firmware-Stand eines Slaves: aktuell / Knopf / laeuft / Fehler
function lkUpd(x){if(!x.fw)return'';
 if(x.upd==='running')return ` <span style="color:var(--warn)">→ ${esc(LK.fw)} läuft (${x.upd_s} s)</span>`;
 if(x.upd==='queued')return ` <span class="muted">→ ${esc(LK.fw)} wartet</span>`;
 let h=x.upd==='failed'?` <span style="color:var(--err)" title="${esc(x.upd_err||'')}">Update fehlgeschlagen</span>`:'';
 if(!x.outdated)return h;
 return h+(x.can_update?` <button onclick="lkPost({action:'update',serial:'${x.serial}'})" title="Firmware des Masters übertragen (v${esc(LK.fw)}, Build ${esc(LK.fw_build||'')})">${x.fw===LK.fw?'aktualisieren':'auf '+esc(LK.fw)}</button>`
  :` <span class="muted" title="v${esc(x.fw)} kann noch keine Firmware vom Master laden">(einmal per Browser)</span>`)}
function lkDrawRole(){$('lkRole').innerHTML=ROLES.map(([k,t])=>`<button class="${lkSel===k?'on':''}" onclick="lkPick('${k}')">${t}</button>`).join('')}
function lkPick(k){if(k===lkSel)return;const prev=lkSel;lkSel=k;lkDrawRole();
 if(k!==LK.role&&!confirm('Rolle wechseln? Das Gerät startet neu.')){lkSel=prev;lkDrawRole();return}
 asTouch('secLink',true)}
async function lkPost(b){try{const r=await fetch('/api/link',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});const j=await r.json();
 toast(j.ok?(j.msg||'OK'):'Fehler: '+(j.msg||r.status));setTimeout(lkLoad,300);return j}catch(e){toast('Fehler: '+e)}}
async function lkRole(){const k=$('lkKey').value.trim();
 if(LK.role==='master'&&$('lkAuto').checked!==!!LK.autoupd){const j=await postJ('/api/link',{action:'autoupd',on:$('lkAuto').checked});if(!j.ok)return j;LK.autoupd=$('lkAuto').checked}
 if(lkSel===LK.role&&k===(LK.key||''))return{ok:true};
 const j=await postJ('/api/link',{action:'role',role:lkSel,key:k});
 if(j.ok){LK.key=k;if(/Neustart/.test(j.msg||'')){toast('Rolle gewechselt – das Gerät startet neu');setTimeout(()=>location.reload(),9000)}}
 return j}
function lkSearch(){lkSearching=!lkSearching;$('lkSBtn').textContent=lkSearching?'Suche beenden':'Slaves suchen';lkLoad()}
function lkAdd(s,force){if(force&&!confirm('Slave '+s+' gehört zu einem anderen Master. Übernehmen?'))return;lkPost({action:'add',serial:s,force})}
function lkDel(s){if(confirm('Slave '+s+' entfernen? Er wird entkoppelt und wartet dann.'))lkPost({action:'remove',serial:s})}
async function lkUnpair(){if(confirm('Kopplung zum Master lösen?'))lkPost({action:'unpair'})}
lkLoad();setInterval(lkLoad,2000);
// ---- Hardware
const HWP=['sck','mosi','cs','sda','scl'];let HW=null;
async function hwLoad(){try{HW=await (await fetch('/api/hw')).json()}catch(e){return}
 $('hwMod').value=HW.modules;$('hwRot').value=HW.rotate;$('hwLed').value=HW.led||'r';$('hwBuz').value=HW.buzzer;$('hwVol').value=HW.volume;$('hwMir').checked=HW.mirror;$('hwRev').checked=HW.reverse;hwPx();
 HWP.forEach(k=>$('hw_'+k).value=HW[k]);const d=HW.defaults;$('hwDef').textContent=HWP.map(k=>k.toUpperCase()+' '+d[k]).join(', ');
 $('hwUart').style.display=HW.uart_pins?'':'none';$('hwTrim').value=HW.trim||0;hwTrimShow(HW.bright_now)}
function hwTrimShow(now,hwv){const v=+$('hwTrim').value;$('hwTrimV').textContent=(v>0?'+':v<0?'−':'±')+Math.abs(v);
 if(now==null){$('hwTrimI').textContent='';return}if(hwv==null)hwv=Math.max(0,Math.min(15,now+v));
 $('hwTrimI').textContent=`gerade Stufe ${now}`+(v?` → ${hwv}`:'')}
let hwTrT=0;
$('hwTrim').addEventListener('input',()=>{hwTrimShow(HW&&HW.bright_now);clearTimeout(hwTrT);const v=+$('hwTrim').value;
 hwTrT=setTimeout(async()=>{try{const j=await (await fetch('/api/hw',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:'trim',trim:v})})).json();
 if(j.ok){if(HW)HW.bright_now=j.bright_now;hwTrimShow(j.bright_now,j.bright_hw)}}catch(e){}},120)});
function hwPx(){$('hwPx').textContent='= '+($('hwMod').value*8)+' × 8 Pixel'}
$('hwMod').oninput=hwPx;
function hwVals(){const b={modules:+$('hwMod').value,rotate:+$('hwRot').value,led:$('hwLed').value,mirror:$('hwMir').checked,reverse:$('hwRev').checked,buzzer:+$('hwBuz').value,volume:+$('hwVol').value,trim:+$('hwTrim').value};HWP.forEach(k=>b[k]=+$('hw_'+k).value);return b}
async function hwPost(b){try{const r=await fetch('/api/hw',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});const j=await r.json();
 toast(j.ok?(j.msg||'OK'):'Fehler: '+j.msg);if(j.ok&&/Neustart/.test(j.msg||''))setTimeout(()=>location.reload(),9000);return j}catch(e){toast('Fehler: '+e)}}
let hwT=0;
async function hwTest(){const v=hwVals();const j=await hwPost({action:'test',sec:20,rotate:v.rotate,mirror:v.mirror,reverse:v.reverse});
 if(j&&j.ok){hwT=20;clearInterval(hwTest.iv);hwTest.iv=setInterval(()=>{hwT--;$('hwTBtn').textContent=hwT>0?`Testbild läuft (${hwT} s)`:'Testbild 20 s';if(hwT<=0)clearInterval(hwTest.iv)},1000)}}
async function hwSave(){const v=hwVals();v.action='save';v.restart=false;const j=await postJ('/api/hw',v);
 if(j.ok){hwT=0;clearInterval(hwTest.iv);$('hwTBtn').textContent='Testbild 20 s';HW=Object.assign(HW||{},v)}return j}
async function hwReset(){if(confirm('Hardware auf die Werte aus config.h zurücksetzen? Das Gerät startet neu.'))hwPost({action:'reset'})}
hwLoad();
// ---- Zugang
let AUU='admin',AUON=true;
async function auLoad(){try{const j=await (await fetch('/api/auth')).json();AUU=j.user;AUON=j.enabled;
 $('auOn').checked=j.enabled;$('auUser').value=j.user;$('auPass').value='';$('auPass2').value='';
 $('auPass').placeholder=j.pass_set?'unverändert':'(keins)';
 OTASET=!!j.ota_set;$('otaOn').checked=j.ota_on!==false;$('otaPass').value='';$('otaPass').placeholder=OTASET?'unverändert':'neues Passwort';$('otaClr').checked=!OTASET;
 auUpd();otaUpd();apiEx()}catch(e){}}
function auUpd(){const on=$('auOn').checked;['auUser','auPass','auPass2'].forEach(k=>$(k).disabled=!on)}
$('auOn').addEventListener('change',auUpd);
async function auSave(){const p=$('auPass').value,p2=$('auPass2').value;
 if(p!==p2)return p2?{ok:false,msg:'die Passwörter stimmen nicht überein'}:{ok:false,wait:true,msg:'Passwort wiederholen – dann wird gespeichert'};
 const b={enabled:$('auOn').checked,user:$('auUser').value.trim(),restart:false};if(p)b.pass=p;
 if(!b.enabled&&AUON&&!confirm('Anmeldung ausschalten? Dann kommt jeder im Netz ohne Passwort an Web-UI und REST-API.')){$('auOn').checked=true;auUpd();return'skip'}
 const j=await postJ('/api/auth',b);
 if(j.ok){const re=b.enabled&&(p||b.user!==AUU||!AUON);AUU=b.user;AUON=b.enabled;
  $('auPass').value='';$('auPass2').value='';if(p)$('auPass').placeholder='unverändert';
  apiEx();if(re)toast('Gespeichert – der Browser fragt gleich nach den neuen Zugangsdaten')}
 return j}
auLoad();
// ---- OTA (Upload aus der Arduino IDE) - gleiche Schnittstelle wie der Zugang
function otaUpd(){const on=$('otaOn').checked;$('otaClr').disabled=!on;$('otaPass').disabled=!on||$('otaClr').checked}
$('otaOn').addEventListener('change',otaUpd);$('otaClr').addEventListener('change',otaUpd);
let OTASET=true;
async function otaSave(){const b={ota_on:$('otaOn').checked,restart:false},clr=$('otaClr').checked;
 if(clr){if(OTASET)b.ota_clear=true}else if($('otaPass').value)b.ota_pass=$('otaPass').value;
 const j=await postJ('/api/auth',b);
 if(j.ok){if(b.ota_pass){OTASET=true;$('otaPass').value='';$('otaPass').placeholder='unverändert'}
  if(b.ota_clear){OTASET=false;$('otaPass').value='';$('otaPass').placeholder='neues Passwort'}
  if(!clr&&!OTASET)j.hint='✓ gespeichert – Passwort eintragen, sonst bleibt OTA ohne Passwort'}
 return j}
// ---- Beeper
const BPK=[['bpOn', 'on'], ['bpErr', 'svc_err'], ['bpStale', 'stale'], ['bpSmell', 'smell'], ['bpSlave', 'slave'], ['bpMqtt', 'mqtt'], ['bpPrio', 'prio'], ['bpQuiet', 'quiet'], ['bpSlaves', 'slaves']];
async function bpLoad(){let j;try{j=await (await fetch('/api/beep')).json()}catch(e){return}
 BPK.forEach(([i,k])=>$(i).checked=!!j[k]);$('bpRep').value=j.repeat;
 $('bpHw').textContent=j.present?'':'– an diesem Gerät ist kein Summer eingestellt (Hardware). Slaves mit Summer piepen trotzdem.'}
async function bpSave(){const b={repeat:+$('bpRep').value};BPK.forEach(([i,k])=>b[k]=$(i).checked);return postJ('/api/beep',b)}
async function beepTest(){try{const r=await fetch('/api/beep',{method:'POST',headers:{'Content-Type':'application/json'},body:'{"play":"fehler"}'});const j=await r.json();
 toast(j.ok?'Piep! ('+(j.msg||'')+')':'Fehler: '+j.msg)}catch(e){toast('Fehler: '+e)}}
bpLoad();
// ---- System: taeglicher Neustart
async function syLoad(){try{const j=await (await fetch('/api/sys')).json();$('syOn').checked=j.daily_on;$('syAt').value=j.daily_at;$('syDark').checked=j.daily_dark}catch(e){}}
async function sySave(){if(!$('syAt').value)return{ok:false,wait:true,msg:'Uhrzeit eintragen'};
 return postJ('/api/sys',{daily_on:$('syOn').checked,daily_at:$('syAt').value,daily_dark:$('syDark').checked})}
syLoad();
// ---- Oberflaeche: Hintergrundbild (das Laden selbst macht /app.js)
function uiUpd(){const on=$('uiBg').checked;['uiBlur','uiGray','uiNext','uiTr','uiPin'].forEach(k=>$(k).disabled=!on);$('uiChg').disabled=!on||$('uiPin').checked}
$('uiPin').addEventListener('change',uiUpd);
// Anderes Bild: ein behaltenes Bild wird dabei wieder freigegeben
function uiNext(){bgNext();if($('uiPin').checked){$('uiPin').checked=false;uiUpd();asTouch('secUi',true)}}
// Schieber: Vorschau schon beim Ziehen, gespeichert wird beim Loslassen (change)
$('uiTr').addEventListener('input',()=>{$('uiTrV').textContent=$('uiTr').value+' %';if(window.bgTrans)bgTrans($('uiTr').value)});
async function uiLoad(){try{const j=await (await fetch('/api/ui')).json();$('uiBg').checked=j.bg;$('uiChg').value=j.change;$('uiBlur').value=j.blur;$('uiGray').checked=j.gray;$('uiTr').value=j.trans??30;$('uiTrV').textContent=$('uiTr').value+' %';$('uiPin').checked=!!j.pin;uiUpd()}catch(e){}}
$('uiBg').addEventListener('change',uiUpd);
async function uiSave(){const b={bg:$('uiBg').checked,change:+$('uiChg').value,blur:+$('uiBlur').value,gray:$('uiGray').checked,trans:+$('uiTr').value,
  pin:$('uiPin').checked&&window.bgSeed?bgSeed():''};
 const j=await postJ('/api/ui',b);if(j.ok&&window.bgApply)bgApply(b);return j}
uiLoad();
// ---- Rack-Sensor (Erkennung + Alarm-Einstellung; Messwerte siehe /values)
async function envLoad(first){if(document.hidden&&!first)return;let j;try{j=await (await fetch('/api/rack')).json()}catch(e){return}
 const l=j.local;$('envLocal').innerHTML=`<span>Sensor</span><span>${l.chip?esc(l.chip)+' an '+l.addr:`<span class="muted">keiner gefunden (SDA GPIO ${j.sda}, SCL GPIO ${j.scl})</span>`}</span>`;
 if(first&&j.devices!==undefined){$('envAl').checked=j.alarm_on;$('envDrop').value=j.drop}}
async function envSave(){return postJ('/api/rack',{alarm_on:$('envAl').checked,drop:+$('envDrop').value})}
async function envReset(){await fetch('/api/rack',{method:'POST',headers:{'Content-Type':'application/json'},body:'{"reset":true}'});toast('Lernt neu (10 min)')}
envLoad(true);setInterval(envLoad,10000);
// ---- Reiter: zeigt nur die Karten eines Bereichs; #reiter oder #secXyz (alte Links) in der Adresse waehlen ihn
let TAB='netz';
function tabShow(t,keep){const ok=[...document.querySelectorAll('#subnav a')].some(a=>a.dataset.tab===t&&!a.classList.contains('tabhide'));if(!ok)t='netz';TAB=t;
 document.querySelectorAll('#subnav a').forEach(a=>a.classList.toggle('on',a.dataset.tab===t));
 document.querySelectorAll('section[data-tab]').forEach(e=>e.classList.toggle('tabhide',e.dataset.tab!==t));
 if(!keep)history.replaceState(null,'','#'+t)}
// Reiter ohne sichtbare Karte (Slave / Einzelgeraet) ausblenden
function tabsAvail(){document.querySelectorAll('#subnav a').forEach(a=>{const t=a.dataset.tab;
  a.classList.toggle('tabhide',![...document.querySelectorAll(`section[data-tab="${t}"]`)].some(e=>e.style.display!=='none'))});
 if(document.querySelector(`#subnav a[data-tab="${TAB}"].tabhide`))tabShow('netz',true)}
function tabFromHash(){const h=location.hash.slice(1);const sec=h&&document.getElementById(h);
 tabShow(sec&&sec.dataset&&sec.dataset.tab?sec.dataset.tab:(h||'netz'),!h)}
document.querySelectorAll('#subnav a').forEach(a=>a.onclick=e=>{e.preventDefault();tabShow(a.dataset.tab);scrollTo(0,0)});
window.addEventListener('hashchange',tabFromHash);
tabFromHash();
// Automatisch speichern: Karte -> Speicherfunktion (Wartezeit nach der letzten Aenderung in ms)
[['secWlan',saveWlan,300],['secMqtt',saveMqtt,300],['secHw',hwSave],['secEnv',envSave],['secBeep',bpSave],['secLink',lkRole,300],
 ['secSched',saveSched,900],['secAuth',auSave,300],['secSys',sySave],['secFw',otaSave,300],['secUi',uiSave,300]].forEach(([id,fn,ms])=>{asReg(id,fn,ms);asWire(id,'[data-live],#lkList,#lkFList,#lkFound,#nets,#fw')});
load();loadIc();
</script></body></html>)HTML";

static const char VALUES_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Statusdisplay – Werte</title><link rel="stylesheet" href="/app.css"><script src="/app.js" defer></script>
</head><body>
<div id="top"><header><h1>Statusdisplay</h1><span id="hdr"></span><nav class="nav"><a href="/" id="navA" title="Anzeige" aria-label="Anzeige"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="2" y="4" width="20" height="12" rx="2"/><path d="M8 20h8M12 16v4"/><path d="M6 10h.01M9 10h.01M12 10h.01M15 10h.01M18 10h.01"/></svg></a><a href="/values" class="on" title="Werte" aria-label="Werte"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M3 3v18h18"/><path d="M7 15l4-4 3 3 6-7"/></svg></a><a href="/settings" title="Einstellungen" aria-label="Einstellungen"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06A1.65 1.65 0 0 0 4.68 15a1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06A1.65 1.65 0 0 0 9 4.68a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06A1.65 1.65 0 0 0 19.4 9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/></svg></a></nav></header></div>
<main>
<section class="full noslave" id="vFaults"><h2>Störungen<button onclick="vAck()" id="vAckBtn" style="display:none;font-size:12px;padding:4px 10px;text-transform:none;letter-spacing:0">Quittieren</button></h2><div id="faults"></div></section>
<section id="vSys"><h2>System</h2><div class="kv" id="sys"></div></section>
<section id="vEnv"><h2>Rack-Sensoren<a href="/settings#secEnv" style="color:var(--dim);font-size:12px;text-transform:none;letter-spacing:0">einrichten</a></h2>
 <div class="kv" id="envLocal"></div>
 <div class="tw"><table id="envList" style="margin-top:10px"></table></div></section>
<section class="full noslave" id="vSens"><h2>Feinstaubsensor</h2>
 <p class="muted" style="margin:0 0 8px">Sensor.Community-Firmware (airRohr): Konfiguration → APIs → <b>An eigene API senden</b> (ohne HTTPS):
  Server <code id="sIp">–</code>, Pfad <code>/api/airrohr</code>, Port <code>80</code>, Benutzer/Passwort wie hier bei der Web-UI.
  Danach im Dienste-Editor bei <b>Quelle</b> den Messwert auswählen. 📌 merkt einen Messwert über Neustarts hinweg.</p>
 <div class="tw"><table class="ed" id="sens"></table></div>
</section>
<section class="full noslave" id="vOsm"><h2>openSenseMap – Außenwerte<label class="sw" title="Messwerte regelmäßig abrufen"><span>aktiv</span><input type="checkbox" id="oOn" onchange="osmSave()"><i></i></label></h2>
 <p class="muted" style="margin:0 0 8px">Messwerte einer senseBox von <a href="https://opensensemap.org" target="_blank" rel="noopener" style="color:var(--acc)">opensensemap.org</a> – ohne Konto.
  Auf der Karte eine Box anklicken und den Link aus der Adresszeile (oder nur die ID) hier einfügen.
  Danach im Dienste-Editor bei <b>Quelle</b> den Messwert auswählen, z. B. <code>osm_temperatur</code>.
  Übernommen wird nur eine <b>neue</b> Messung, die jünger als „max. Alter“ ist – sendet die Box nicht mehr, veraltet der Dienst wie gewohnt.</p>
 <div class="row"><input type="text" id="oBox" placeholder="Link oder Box-ID" style="flex:1;min-width:240px;max-width:460px" onchange="osmSave()">
  <label style="margin:0">Abruf alle <select id="oInt" style="width:auto" onchange="osmSave()"><option value="2">2 min</option><option value="5">5 min</option><option value="10">10 min</option><option value="15">15 min</option><option value="30">30 min</option><option value="60">60 min</option></select></label>
  <label style="margin:0">max. Alter <select id="oAge" style="width:auto" onchange="osmSave()"><option value="15">15 min</option><option value="30">30 min</option><option value="60">1 h</option><option value="180">3 h</option><option value="720">12 h</option><option value="0">egal</option></select></label>
  <button onclick="osmSave({action:'refresh'})">Jetzt abrufen</button></div>
 <div class="muted" id="oInfo" style="margin-top:8px"></div>
 <div class="tw"><table class="ed" id="oList" style="margin-top:6px"></table></div>
</section>
<section class="full noslave" id="vInbox"><h2>Empfangene Werte (MQTT / REST)<button onclick="inboxClear()" title="gemerkte Einträge bleiben" style="font-size:12px;padding:4px 10px;text-transform:none;letter-spacing:0">Liste leeren</button></h2>
 <p class="muted" style="margin:0 0 8px">Alles, was an <code id="ibTopic">statusdisplay/svc/&lt;Name&gt;</code> bzw. <code>/api/svc/&lt;Name&gt;</code> ankommt –
  auch Namen ohne passenden Dienst. Mit „+ als Dienst“ legst du ihn direkt an (Feinschliff dann im Dienste-Editor).
  📌 merkt einen Namen: Er wird nie verdrängt und steht nach einem Neustart wieder hier. Namen mit Dienst sind automatisch geschützt.</p>
 <div class="tw"><table class="ed" id="inbox"></table></div>
</section>
</main><footer class="credit">Statusdisplay · entwickelt von Lowtec zusammen mit Claude (Anthropic)</footer><div id="toast"></div>
<script>
const $=id=>document.getElementById(id);
function toast(t){const e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(e._t);e._t=setTimeout(()=>e.style.display='none',3500)}
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const dur=s=>s<60?s+' s':s<3600?Math.floor(s/60)+' min':s<86400?Math.floor(s/3600)+' h':Math.floor(s/86400)+' d';
let cfg=null;
function sysInfo(i){
 const t=i.temp,tc=t>75?'var(--err)':t>60?'var(--warn)':'var(--txt)',lc=i.load>80?'var(--err)':i.load>50?'var(--warn)':'var(--txt)';
 $('sys').innerHTML=[['Firmware','v'+i.version+(i.build?` <span class="muted">(Build ${i.build})</span>`:'')],['CPU',`ESP32-C6, ${i.cpu_mhz} MHz`],
  ['CPU-Temperatur',t==null?'–':`<span style="color:${tc}">${t.toFixed(1)} °C</span>`],
  ['Last Hauptschleife',`<span style="color:${lc}">${i.load.toFixed(1)} %</span>`],
  ['Heap frei',`${Math.round(i.heap/1024)} kB (min. ${Math.round(i.heap_min/1024)} kB, größter Block ${i.diag?Math.round(i.diag.heap_block/1024):'?'} kB)`],
  ['Sockets belegt',i.diag?(i.diag.sockets<0?'<span style="color:var(--err)">alle</span>':`${i.diag.sockets}`+(i.diag.sockets_max?` von ${i.diag.sockets_max}`:'')):'–'],
  ['HTTP-Anfragen',i.diag?i.diag.requests.toLocaleString('de-DE'):'–'],
  ['Letzter Start',i.diag?esc(i.diag.reset)+(i.diag.reset_why?` – ${esc(i.diag.reset_why)}`:''):'–'],
  ['IP',i.ip||'–'],['WLAN',i.ssid?`${esc(i.ssid)} (Kanal ${i.channel}, ${i.rssi} dBm)`:'–'],
  ['MAC',i.mac],['MQTT',i.mqtt?'verbunden':'getrennt'],['Hotspot',i.ap?esc(i.ap_name):'aus'],['Laufzeit',dur(i.uptime)]]
  .map(([k,v])=>`<span>${k}</span><span>${v}</span>`).join('')}
async function refreshInfo(){if(document.hidden&&cfg)return;try{const j=await (await fetch('/api/settings')).json();cfg=j.cfg;const i=j.info;
 $('hdr').textContent=i.ip?`${i.ssid} · ${i.rssi} dBm`:(i.ap?'Setup-Hotspot '+i.ap_name:'');sysInfo(i);$('sIp').textContent=i.ip||'IP des Displays'}catch(e){}}
async function role(){try{const l=await (await fetch('/api/link')).json();const slave=l.role==='slave';
 document.querySelectorAll('.noslave').forEach(e=>e.style.display=slave?'none':'');$('navA').style.display=slave?'none':''}catch(e){}}
// ---- Feinstaubsensor
const SNAME={SDS_P1:'PM10 (µg/m³)',SDS_P2:'PM2,5 (µg/m³)',SPS30_P0:'PM1 (µg/m³)',SPS30_P1:'PM10 (µg/m³)',SPS30_P2:'PM2,5 (µg/m³)',SPS30_P4:'PM4 (µg/m³)',
 BME280_temperature:'Temperatur (°C)',BME280_humidity:'Luftfeuchte (%)',BME280_pressure:'Luftdruck (hPa)',
 SHT3X_temperature:'Temperatur (°C)',SHT3X_humidity:'Luftfeuchte (%)',DHT22_temperature:'Temperatur (°C)',DHT22_humidity:'Luftfeuchte (%)',
 signal:'WLAN-Signal (dBm)',samples:'Messzyklen',min_micro:'min. Zykluszeit (µs)',max_micro:'max. Zykluszeit (µs)',interval:'Intervall (ms)'};
const pinBtn=(list,k,on,why)=>`<button class="pin${on?' on':''}" title="${on?'gemerkt – klicken zum Vergessen':'merken: bleibt nach Neustart in der Liste und wird nie verdrängt'}${why?' ('+why+')':''}" onclick='pin(${JSON.stringify(list)},${JSON.stringify(k)},${!on})'>📌</button>`;
const notSeen='<span class="muted">seit Start noch nicht empfangen</span>';
async function pin(list,key,on){const j=await (await fetch('/api/pin',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({list,key,pin:on})})).json();
 if(!j.ok)toast('Fehler: '+j.msg);else toast(on?`„${key}“ gemerkt`:`„${key}“ nicht mehr gemerkt`);list==='sensor'?loadSens():loadInbox()}
async function loadSens(){if(document.hidden)return;try{const j=await (await fetch('/api/sensor')).json();j.values=j.values.filter(v=>!v.label);
 $('sens').innerHTML=j.values.length?'<tr><th style="width:36px"></th><th>Messwert (Quelle)</th><th>Bedeutung</th><th>Wert</th><th>Alter</th></tr>'+
  j.values.map(v=>`<tr><td>${pinBtn('sensor',v.type,v.pinned)}</td><td><code>${esc(v.type)}</code>${v.used?' <span class="muted" title="als Quelle eines Dienstes genutzt – wird nie verdrängt">· Dienst</span>':''}</td>
   <td class="muted">${SNAME[v.type]||''}</td><td>${v.seen?esc(v.value):notSeen}</td><td class="muted">${v.seen?dur(v.age):''}</td></tr>`).join('')+
  (j.id?`<tr><td></td><td colspan="4" class="muted">Sensor ${esc(j.id)} · ${esc(j.firmware)}</td></tr>`:'')
  :'<tr><td class="muted">Noch keine Daten empfangen. Der Sensor sendet je nach Einstellung alle 2–3 Minuten.</td></tr>'}catch(e){}}
// ---- openSenseMap
let OSM=null;
const EXPO={outdoor:'draußen',indoor:'drinnen',mobile:'mobil'};
function setSel(id,v){const e=$(id);if(![...e.options].some(o=>o.value==v))e.add(new Option(v+' min',v));e.value=v}
async function loadOsm(){if(document.hidden&&OSM)return;try{const j=await (await fetch('/api/osm')).json();OSM=j;
 if(document.activeElement!==$('oBox'))$('oBox').value=j.box||'';
 $('oOn').checked=j.enabled;setSel('oInt',j.interval);setSel('oAge',j.max_age);
 const p=[];if(j.name)p.push(`<b style="color:var(--txt)">${esc(j.name)}</b>`+(j.exposure?` (${EXPO[j.exposure]||esc(j.exposure)})`:'')+
  ` · <a href="https://opensensemap.org/explore/${esc(j.box)}" target="_blank" rel="noopener" style="color:var(--acc)">auf der Karte</a>`);
 if(j.busy)p.push('wird abgerufen …');else if(j.fetched_ago!=null)p.push('abgerufen vor '+dur(j.fetched_ago));
 if(j.error)p.push(`<span style="color:var(--err)">${esc(j.error)}</span>`);
 if(!j.box)p.push('Noch keine Box eingetragen.');else if(!j.enabled)p.push('ausgeschaltet');
 $('oInfo').innerHTML=p.join(' · ');
 $('oList').innerHTML=j.sensors&&j.sensors.length?'<tr><th>Messwert (Quelle)</th><th>Sensor</th><th>Wert</th><th>Messung vor</th></tr>'+
  j.sensors.map(s=>`<tr class="${s.old?'stale':''}"><td><code>${esc(s.key)}</code></td><td>${esc(s.title)}</td>
   <td>${s.value?esc(s.value)+' '+esc(s.unit):'<span class="muted">keine Messung</span>'}</td>
   <td class="muted">${s.age!=null?dur(s.age):''}${s.old?' – zu alt, nicht übernommen':''}</td></tr>`).join(''):''}catch(e){}}
async function osmSave(extra){const box=$('oBox').value.trim();
 if(!extra&&box&&!$('oOn').checked&&OSM&&!OSM.box)$('oOn').checked=true;   // erste Box: gleich einschalten
 const b=extra||{enabled:$('oOn').checked,box,interval:+$('oInt').value,max_age:+$('oAge').value};
 try{const j=await (await fetch('/api/osm',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)})).json();
  if(!j.ok){toast('openSenseMap: '+j.msg);if(!extra)$('oOn').checked=OSM?OSM.enabled:false}
  else toast(extra?'wird abgerufen …':'gespeichert')}catch(e){toast('Fehler beim Speichern')}
 loadOsm();setTimeout(loadOsm,4000)}
// ---- Empfangene Werte (MQTT/REST)
async function loadInbox(){if(document.hidden)return;try{const j=await (await fetch('/api/inbox')).json();
 if(cfg)$('ibTopic').textContent=cfg.mqtt_base+'/svc/<Name>';
 $('inbox').innerHTML=j.values.length?'<tr><th style="width:36px"></th><th>Name</th><th>Weg</th><th>letzter Wert</th><th>Anzahl</th><th>Alter</th><th>Dienst</th></tr>'+
  j.values.map(v=>`<tr><td>${pinBtn('inbox',v.key,v.pinned)}</td><td><code>${esc(v.key)}</code></td><td class="muted">${v.seen?v.via:''}</td>
   <td>${v.seen?esc(v.value):notSeen}</td><td class="muted">${v.seen?v.count:''}</td>
   <td class="muted">${v.seen?dur(v.age):''}</td><td>${v.mapped?'<span style="color:var(--ok)">✓ zugeordnet</span>':
   /^[A-Za-z0-9_-]{1,24}$/.test(v.key)?`<button onclick='addFromInbox(${JSON.stringify(v.key)},${JSON.stringify(v.value)})'>+ als Dienst</button>`:'<span class="muted">Name ungültig</span>'}</td></tr>`).join('')
  :'<tr><td class="muted">Noch nichts empfangen.</td></tr>'}catch(e){}}
function guessType(v){const l=String(v).trim().toLowerCase();
 if(['ok','warn','err','true','false','on','off'].includes(l))return 'state';
 try{const o=JSON.parse(v);if(o&&typeof o==='object'&&o.v===undefined&&o.t===undefined&&o.s!==undefined)return 'state'}catch(e){}
 return 'text'}
async function addFromInbox(key,val){try{const c=await (await fetch('/api/services')).json();
 if(c.services.length>=c.max){toast('Höchstens '+c.max+' Dienste');return}
 const pages=c.services.map(x=>x.page||1),pg=pages.length?Math.max(...pages):1,cnt=c.services.filter(x=>(x.page||1)===pg).length;
 const page=cnt>=(c.max_per_page||8)?Math.min(pg+1,c.max_pages||6):pg,type=guessType(val);
 c.services.push({key,icon:type==='state'?'check':'unknown',type,page,min:0,max:100,timeout:0,dec:-1,unit:''});
 const r=await (await fetch('/api/services',{method:'POST',headers:{'Content-Type':'application/json'},
  body:JSON.stringify({services:c.services,pages:c.pages,page_sec:c.page_sec,page_titles:c.page_titles,separator:c.separator,align:c.align})})).json();
 if(r.ok){toast(`„${key}“ als ${type==='state'?'Zustand':'Wert'} auf Seite ${page} angelegt`);loadInbox()}else toast('Fehler: '+r.msg)}catch(e){toast('Fehler: '+e)}}
async function inboxClear(){await fetch('/api/inbox',{method:'POST'});loadInbox()}
// ---- Rack-Sensoren
async function envLoad(){if(document.hidden)return;let j;try{j=await (await fetch('/api/rack')).json()}catch(e){return}
 const l=j.local,v=l.values||{};
 $('envLocal').innerHTML=l.chip?`<span>Dieses Gerät</span><span>${esc(l.chip)} an ${l.addr}</span>`+
  (l.values?`<span>Messwerte</span><span>${v.temp!=null?v.temp+' °C':''}${v.hum!=null?' · '+v.hum+' %':''}${v.press!=null?' · '+v.press+' hPa':''}${v.gas!=null?' · Gas '+v.gas+' kΩ':''}</span>`:'<span>Messwerte</span><span class="muted">kommt gleich …</span>')
  :`<span>Dieses Gerät</span><span class="muted">kein Sensor (SDA GPIO ${j.sda}, SCL GPIO ${j.scl})</span>`;
 if(!j.devices){$('envList').innerHTML='';return}
 $('envList').innerHTML=(j.alarm?`<tr><td colspan="3"><b style="color:var(--err)">${esc(j.alarm)}</b></td></tr>`:'')+
  (j.devices.length?'<tr><th>Gerät</th><th>Messwerte</th><th>Gas</th></tr>'+
  j.devices.map(d=>`<tr><td>${esc(d.name)}<div class="muted" style="font-size:12px">${esc(d.chip)} · vor ${d.age} s</div></td>
   <td>${[d.temp!=null?d.temp+' °C':'',d.hum!=null?d.hum+' %':'',d.press!=null?d.press+' hPa':''].filter(x=>x).join(' · ')}</td>
   <td>${d.gas!=null?`${d.gas} kΩ<div class="muted" style="font-size:12px">normal ${d.base} kΩ`+(d.alarm?'<br><b style="color:var(--err)">Alarm</b>':d.warm?'':`<br>lernt noch ${Math.ceil(d.warm_s/60)} min`)+'</div>':'–'}</td></tr>`).join('')
  :'<tr><td class="muted">Noch kein Sensor im Verbund.</td></tr>')}
async function vFaults(){if(document.hidden)return;let j;try{j=await (await fetch('/api/beep')).json()}catch(e){return}
 $('vAckBtn').style.display=j.pending?'':'none';
 $('faults').innerHTML=j.faults.length?'<table>'+j.faults.map(f=>`<tr><td>${f.alarm?'<b style="color:var(--err)">':'<span style="color:var(--warn)">'}${esc(f.text)}${f.alarm?'</b>':'</span>'}</td><td class="muted" style="text-align:right">seit ${dur(f.age)}</td></tr>`).join('')+'</table>'+
  (j.pending?'':'<p class="muted" style="margin:6px 0 0">quittiert – der Beeper ist still, bis eine neue Störung kommt.</p>')
  :'<span style="color:var(--ok)">✓ keine Störungen</span>'}
async function vAck(){await fetch('/api/beep',{method:'POST',headers:{'Content-Type':'application/json'},body:'{"ack":true}'});vFaults()}
vFaults();setInterval(vFaults,3000);
role();refreshInfo();setInterval(refreshInfo,2000);envLoad();setInterval(envLoad,5000);loadSens();setInterval(loadSens,10000);loadOsm();setInterval(loadOsm,10000);loadInbox();setInterval(loadInbox,5000);
</script>
</body></html>)HTML";
