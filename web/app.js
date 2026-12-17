(function(){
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
})();// ---- Datenpunkt-Auswahl: sucht im ioBroker-Objektbaum, ueber den WebSocket des Displays und den Adapter
// window.dpPick({cur:'id',type:'number'|'boolean'|'string'|'',write:true,label:'Dienst pv'}, d=>{...d.id,d.name,d.unit,d.min,d.max,d.type})
(function(){
let W=null,P={req:0,list:[],sel:-1,fit:true,ex:{},cb:null,t:0};
const $=id=>document.getElementById(id);
const E=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const TYP={number:'Zahl',boolean:'Logik',string:'Text',mixed:'gemischt',json:'JSON',object:'Objekt',array:'Liste'};
function build(){if($('dpM'))return;const m=document.createElement('div');m.id='dpM';m.className='dpm';m.hidden=true;
 m.innerHTML=`<div class="dpbox" role="dialog" aria-labelledby="dpT"><div class="dph"><div style="flex:1;min-width:0"><b id="dpT">Datenpunkt aus ioBroker</b><div id="dpS" class="muted"></div></div><button id="dpX" aria-label="Schließen">✕</button></div>
 <div class="dpbar"><input type="text" id="dpQ" placeholder="ID, Name oder Raum, z. B. flur licht" aria-label="Suche"><button id="dpF" class="on" title="nur Datenpunkte, die vom Typ her passen">nur passende</button><select id="dpR" aria-label="Raum"><option value="">Alle Räume</option></select><select id="dpA" aria-label="Adapter"><option value="">Alle Adapter</option></select></div>
 <div class="dpbody"><div id="dpL" class="dpl"></div><div id="dpD" class="dpd"></div></div>
 <div class="dpf"><span id="dpN" class="muted"></span><button id="dpC">Abbrechen</button><button id="dpOk" class="p" disabled>Übernehmen</button></div></div>`;
 document.body.appendChild(m);
 const close=()=>{m.hidden=true};$('dpX').onclick=$('dpC').onclick=close;m.onclick=e=>{if(e.target===m)close()};
 $('dpQ').oninput=query;$('dpR').onchange=query;$('dpA').onchange=query;$('dpOk').onclick=apply;
 $('dpF').onclick=()=>{P.fit=!P.fit;$('dpF').classList.toggle('on',P.fit);query()};
 $('dpQ').onkeydown=e=>{if(e.key==='Enter'&&P.list[P.sel])apply();if(e.key==='Escape')close();
  if(e.key==='ArrowDown'||e.key==='ArrowUp'){e.preventDefault();P.sel=Math.max(0,Math.min(P.list.length-1,P.sel+(e.key==='ArrowDown'?1:-1)));draw()}}}
async function conn(){if(W&&W.readyState<2)return;
 try{const t=await (await fetch('/api/wstoken',{cache:'no-store'})).json();
  if(!t.running){result({error:'Die Verbindung zu ioBroker läuft nur auf dem Master bzw. Einzelgerät.'});return}
  if(!t.adapter)$('dpN').textContent='ioBroker-Adapter noch nicht verbunden …';
  W=new WebSocket(`ws://${location.hostname}:${t.port}/`);
  W.onopen=()=>W.send(JSON.stringify({t:'hello',role:'ui',key:t.token}));
  W.onmessage=e=>{let m;try{m=JSON.parse(e.data)}catch(x){return}if(m.t==='info'){if(!$('dpM').hidden)query()}else if(m.t==='objr')result(m)};
  W.onclose=()=>{W=null};W.onerror=()=>result({error:`Keine WebSocket-Verbindung zum Display (Port ${t.port}).`})}
 catch(e){result({error:'Keine Verbindung zum Display.'})}}
function query(){clearTimeout(P.t);P.t=setTimeout(()=>{if(!W||W.readyState!==1){conn();return}
 P.req++;$('dpN').textContent='suche …';
 W.send(JSON.stringify({t:'objq',req:P.req,q:$('dpQ').value.trim(),room:$('dpR').value,adapter:$('dpA').value,type:P.fit?P.ex.type||'':'',write:P.fit?!!P.ex.write:false}))},250)}
function fitOf(d){const x=P.ex;if(x.write&&d.write===false)return 'nur lesbar';
 if(x.type&&d.type&&d.type!=='mixed'&&d.type!==x.type)return `${TYP[d.type]||d.type}, erwartet ${TYP[x.type]}`;return ''}
function val(d){if(d.val===null||d.val===undefined)return '–';if(typeof d.val==='boolean')return d.val?'true':'false';return String(d.val)+(d.unit&&typeof d.val==='number'?' '+d.unit:'')}
function result(m){if(m.req!==undefined&&m.req!==P.req)return;
 if(m.error){P.list=[];$('dpL').innerHTML=`<div class="muted dpe">${E(m.error)}</div>`;$('dpD').innerHTML='';$('dpN').textContent='';$('dpOk').disabled=true;return}
 P.list=m.list||[];
 const fill=(el,v,first)=>{const c=el.value;el.innerHTML=`<option value="">${first}</option>`+(v||[]).map(x=>`<option ${x===c?'selected':''}>${E(x)}</option>`).join('')};
 if(m.rooms)fill($('dpR'),m.rooms,'Alle Räume');if(m.adapters)fill($('dpA'),m.adapters,'Alle Adapter');
 P.sel=P.list.findIndex(d=>d.id===P.cur);if(P.sel<0&&P.list.length===1)P.sel=0;draw();
 $('dpN').textContent=`${P.list.length}${m.more?'+':''} Datenpunkte${m.more?' – Suche eingrenzen für mehr':''}`}
function draw(){$('dpL').innerHTML=P.list.map((d,i)=>`<button type="button" class="dpr${i===P.sel?' sel':''}${fitOf(d)?' unfit':''}" data-i="${i}"><span><b>${E(d.name||d.id)}</b><code>${E(d.id)}</code></span><span class="dpt">${E(TYP[d.type]||d.type||'?')}</span><span class="dpv">${E(val(d))}</span></button>`).join('')||'<div class="muted dpe">Nichts gefunden. Suchbegriff kürzen oder „nur passende“ ausschalten.</div>';
 document.querySelectorAll('#dpL .dpr').forEach(b=>{b.onclick=()=>{P.sel=+b.dataset.i;draw()};b.ondblclick=()=>{P.sel=+b.dataset.i;apply()}});
 const d=P.list[P.sel];$('dpOk').disabled=!d;
 if(!d){$('dpD').innerHTML='<span class="muted">Datenpunkt in der Liste anklicken.</span>';return}
 const f=fitOf(d),rg=typeof d.min==='number'||typeof d.max==='number'?`${d.min??'…'}–${d.max??'…'}${d.unit?' '+d.unit:''}`:'–';
 $('dpD').innerHTML=`<b>${E(d.name||d.id)}</b><code>${E(d.id)}</code><div class="kv" style="margin-top:8px"><span>Typ</span><span>${E(TYP[d.type]||d.type||'?')}</span><span>Wert</span><span>${E(val(d))}</span>
  <span>Bereich</span><span>${E(rg)}</span><span>Raum</span><span>${E(d.room||'–')}</span><span>Schreibbar</span><span>${d.write===false?'nein':'ja'}</span></div>
  <div class="muted" style="margin-top:8px;color:${f?'var(--warn)':'var(--ok)'}">${f?'Passt nicht: '+E(f):'Passt.'}</div>`}
function apply(){const d=P.list[P.sel];if(!d)return;$('dpM').hidden=true;if(P.cb)P.cb(d)}
window.dpPick=(o,cb)=>{build();P.ex={type:o.type||'',write:!!o.write};P.cur=o.cur||'';P.cb=cb;P.sel=-1;P.list=[];
 $('dpS').textContent=(o.label?o.label+' · ':'')+'erwartet: '+[o.type?TYP[o.type]:'beliebiger Typ',o.write?'beschreibbar':''].filter(Boolean).join(', ');
 $('dpQ').value=o.cur||o.q||'';$('dpF').classList.toggle('on',P.fit);$('dpL').innerHTML='';$('dpD').innerHTML='';$('dpM').hidden=false;$('dpQ').focus();$('dpQ').select();
 if(W&&W.readyState===1)query();else{$('dpN').textContent='verbinde …';conn()}};
})();
