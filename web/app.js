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
})();