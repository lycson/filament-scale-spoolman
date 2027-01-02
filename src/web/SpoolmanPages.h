#pragma once

// Startseite im Spoolman-Betrieb. Fremde Texte nur per textContent einsetzen.
const char SPOOLMAN_DASHBOARD[] PROGMEM = R"HTML(<!doctype html><html lang=de><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>Filamentwaage</title><script src=/lang.js></script>
<style>
*{box-sizing:border-box}body{font:16px system-ui;margin:0;background:#f5f7fb;color:#102a56}
header{padding:18px 20px;background:#173b78;color:#fff;display:flex;justify-content:space-between;align-items:center}
header b{font-size:20px}header a{color:#fff}
main{max-width:820px;margin:18px auto;padding:0 16px}
.card{background:#fff;border:1px solid #dce4f0;border-radius:12px;padding:18px;margin-bottom:16px}
h2{margin:0 0 12px;font-size:18px}p{margin:8px 0}.muted{color:#52627a;font-size:14px;overflow-wrap:anywhere}
.numbers{display:flex;gap:28px;flex-wrap:wrap}.numbers small{color:#52627a;display:block}.numbers b{font-size:28px}
.dot{display:inline-block;width:18px;height:18px;border-radius:50%;border:1px solid #888;vertical-align:-3px;margin-right:8px}
input,select,button{width:100%;padding:12px;border-radius:8px;border:1px solid #aebacb;font:inherit;margin-top:10px}
button{background:#2563eb;color:#fff;border:0;font-weight:700;cursor:pointer}button:disabled{background:#8b98ab;cursor:default}
button.quiet{background:#fff;color:#b91c1c;border:1px solid #b91c1c}
li{display:flex;justify-content:space-between;gap:12px;padding:10px 0;border-bottom:1px solid #e4e8ef}li button{width:auto;margin:0;padding:6px 10px}ul{list-style:none;margin:0;padding:0}
.ok{color:#047857}.bad{color:#b91c1c}[hidden]{display:none!important}
</style>
<header><b>Filamentwaage</b><a href=/settings>Einstellungen</a></header>
<main>
<section class=card><h2>Spoolman</h2><p id=state role=status>Lade …</p><p id=result role=status></p></section>
<section class=card id=calCard hidden style="border:2px solid #d97706"><h2>Waage noch nicht kalibriert</h2><p>Bis dahin ist das Wiegen gesperrt. Du brauchst etwas mit genau bekanntem Gewicht, am besten 500 g bis 1 kg.</p><p>Tippe am Display auf <strong>KALIBRIEREN</strong> und folge den Schritten.</p></section>
<section class=card><h2>Auf der Waage</h2>
<p id=current>Lade …</p><p id=tag class=muted></p>
<div class=numbers><div><small>Gesamt</small><b id=gross>–</b></div><div><small>Material</small><b id=net>–</b></div><div><small>Rest laut Spoolman</small><b id=rest>–</b></div></div>
<p id=warn class=bad></p>
<button id=weigh hidden>Wiegen und in Spoolman speichern</button>
<p id=openSpool hidden><a target=_blank rel=noopener>In Spoolman öffnen</a></p>
<button id=unlink class=quiet hidden>Zuordnung dieses Tags lösen</button>
<div id=assign hidden><p id=assignText>Dieser Tag ist noch keiner Spule zugeordnet. Welche Spule ist das?</p>
<input id=search type=search placeholder="Suchen: Nummer, Hersteller, Material, Name" aria-label="Spule suchen">
<select id=choice size=6 aria-label="Spule"></select><button id=link>Tag zuordnen</button><p id=createText class=muted>Noch nicht in Spoolman? Die Waage legt eine neue Spule mit diesem Tag an. Das Filament wählst du danach in Spoolman.</p><button id=create>Neue Spule anlegen</button></div></section>
<section class=card id=openCard hidden><h2>Offene Wiegungen</h2><p class=muted>Werden automatisch gesendet, sobald Spoolman wieder erreichbar ist.</p><ul id=open></ul></section>
<section class=card><h2>Zugeordnete Spulen</h2><ul id=list><li>Lade Spulen …</li></ul></section>
</main>
<script>
const $=id=>document.getElementById(id);
let spools=[],state={},sending=false,wasBusy=false,shownTag=null,shownOpen='';
const title=s=>'Nr. '+s.id+' · '+[s.maker,s.material,s.name].filter(Boolean).join(' · ');
const grams=v=>v==null?'–':Number(v).toFixed(state.decimals||0).replace('.',window.EN?'.':',')+' g';
let loading=false,loaded=false;
async function loadSpools(){
  if(loading)return;
  loading=true;
  try{await readSpools();loaded=true}catch{setTimeout(loadSpools,3000)}
  loading=false;
}
async function readSpools(){
  let all=[],total=1;
  while(all.length<total){
    const r=await fetch('/api/spoolman/spools?offset='+all.length,{cache:'no-store'});
    if(!r.ok)throw 0;
    const page=await r.json();
    total=page.total;
    if(!page.spools.length)break;
    all=all.concat(page.spools);
  }
  spools=all;fillChoice();fillList();
}
function fillChoice(){
  const words=$('search').value.toLowerCase().split(/\s+/).filter(Boolean),old=$('choice').value;
  $('choice').replaceChildren(...spools.filter(s=>words.every(w=>title(s).toLowerCase().includes(w))).map(s=>{
    const o=new Option(title(s)+' · Rest '+grams(s.remaining),s.id);return o}));
  if(!$('choice').length)$('choice').append(new Option(!loaded&&!spools.length?'Lade Spulen …':spools.length?'Keine passende Spule':'Keine Spulen in Spoolman angelegt',''));
  $('choice').value=old;
}
function fillList(){
  const rows=spools.filter(s=>s.tags.length).map(s=>{
    const li=document.createElement('li'),name=document.createElement('span'),dot=document.createElement('i'),rest=document.createElement('strong');
    dot.className='dot';dot.style.background=s.color;name.append(dot,title(s));rest.textContent=grams(s.remaining);li.append(name,rest);return li});
  if(!rows.length){const li=document.createElement('li');li.textContent='Noch keine. Rolle mit NFC-Tag auflegen und zuordnen.';rows.push(li)}
  $('list').replaceChildren(...rows);
}
function show(){
  const s=state.spool,on=!!state.tag;
  $('state').textContent=state.message;$('state').className=state.failed?'bad':'ok';
  const r=state.result;
  $('result').textContent=state.busy?'Wird an Spoolman gesendet …':r?r.text:'';
  $('result').className=state.busy||!r?'':r.ok?'ok':'bad';
  $('current').replaceChildren();
  if(s){const dot=document.createElement('i');dot.className='dot';dot.style.background=s.color;$('current').append(dot,title(s))}
  else $('current').textContent=on?'Unbekannter Tag':state.loaded?'Rolle ohne erkannten Tag. Bitte Spule wählen.':state.reader?'Keine Rolle erkannt.':'Kein NFC-Leser gefunden. Rolle auflegen und Spule wählen.';
  $('tag').textContent=state.manual?'Ohne NFC gewählt':on?'Tag: '+state.tag:'';
  $('calCard').hidden=state.calibrated!==false;
  $('gross').textContent=grams(state.gross);
  $('net').textContent=s&&state.gross!=null?grams(Math.max(0,state.gross-(s.tare||0))):'–';
  $('rest').textContent=s?grams(s.remaining):'–';
  $('warn').textContent=!s?'':s.tare==null?'In Spoolman fehlt das Leergewicht dieser Spule. Der Rest wird sonst um das Spulengewicht zu hoch gespeichert.':
    s.remaining==null?'In Spoolman fehlt das Anfangsgewicht. Wiegen wird sonst abgelehnt.':'';
  $('weigh').hidden=!s;$('unlink').hidden=!s||state.manual;
  $('weigh').disabled=sending||state.busy||!state.measured;
  $('unlink').disabled=$('link').disabled=$('create').disabled=sending||state.busy;
  $('assign').hidden=!((on&&!s&&state.ready)||(!on&&state.loaded)||state.manual);
  $('create').hidden=$('createText').hidden=!on||state.manual;
  $('openSpool').hidden=!s;if(s)$('openSpool').firstChild.href=state.url+'/spool/show/'+s.id;
  $('assignText').textContent=state.manual?'Doch eine andere Spule?':on?'Dieser Tag ist noch keiner Spule zugeordnet. Welche Spule ist das?':'Welche Spule liegt auf?';
  $('link').textContent=on&&!state.manual?'Tag zuordnen':'Diese Spule wählen';
  const open=state.pending||[],key=JSON.stringify(open)+spools.length;
  $('openCard').hidden=!open.length;
  if(key!==shownOpen){shownOpen=key;$('open').replaceChildren(...open.map(p=>{
    const li=document.createElement('li'),t=document.createElement('span'),b=document.createElement('button'),s=spools.find(x=>x.id===p.spool);
    t.textContent=(s?title(s):'Nr. '+p.spool)+' · '+grams(p.gross)+' gesamt'+(p.problem?' · Neu wiegen: '+p.problem:'');if(p.problem)t.className='bad';
    b.className='quiet';b.textContent='Verwerfen';b.onclick=()=>confirm('Diese Wiegung verwerfen?')&&send('discard',{spool:p.spool});li.append(t,b);return li}))}
  if(shownTag!==state.tag){shownTag=state.tag;$('search').value='';fillChoice()}
}
async function poll(){
  try{
    const r=await fetch('/api/spoolman/status',{cache:'no-store'});
    if(!r.ok)throw 0;
    state=await r.json();show();
    if(wasBusy&&!state.busy)setTimeout(loadSpools,1500);
    wasBusy=state.busy;
  }catch{$('state').textContent='Waage nicht erreichbar';$('state').className='bad'}
  setTimeout(poll,1500);
}
async function send(path,args){
  sending=true;show();
  try{
    const r=await fetch('/api/spoolman/'+path+'?'+new URLSearchParams(args),{method:'POST',headers:{'X-Setup':'1'}});
    if(!r.ok)alert(await r.text()||'Vorgang fehlgeschlagen');else wasBusy=true;
  }catch{alert('Waage nicht erreichbar')}
  sending=false;
}
$('weigh').onclick=()=>{
  const s=state.spool,light=s&&s.tare!=null&&state.gross<s.tare;
  if(!light)send('weigh',{tag:state.tag});
  else if(confirm('Es liegt weniger auf als die leere Spule wiegt. Wirklich als leer speichern?'))send('weigh',{tag:state.tag,confirm:1});
};
$('unlink').onclick=()=>confirm('Zuordnung in Spoolman lösen? Die Spule selbst bleibt erhalten.')&&send('unlink',{tag:state.tag});
$('link').onclick=()=>$('choice').value?(state.tag&&!state.manual?send('link',{tag:state.tag,spool:$('choice').value}):send('choose',{spool:$('choice').value})):alert('Bitte eine Spule auswählen.');
$('create').onclick=()=>send('create',{tag:state.tag});
$('search').oninput=fillChoice;
poll();loadSpools();setInterval(loadSpools,30000);
</script>)HTML";

// Hinweis auf der Original-Startseite, solange kein Server eingerichtet ist.
extern const char SPOOLMAN_HINT[] PROGMEM = R"HTML(<script>(()=>{
try{if(localStorage.getItem('ohneSpoolman'))return}catch{}
const card=document.createElement('section');card.className='card';
card.style.cssText='margin-bottom:14px;border:2px solid #2563eb';
card.innerHTML='<h2 style="margin-top:0">Nutzt du Spoolman?</h2><p>Trage die Adresse deines Spoolman-Servers ein, dann speichert die Waage alle Rollen dort. Ohne Spoolman verwaltet sie die Rollen selbst.</p><button id=hintGo>Spoolman einrichten</button><button id=hintNo style="background:#64748b">Ohne Spoolman arbeiten</button>';
document.querySelector('.wrap').prepend(card);
card.querySelector('#hintGo').onclick=()=>{location.href='/settings'};
card.querySelector('#hintNo').onclick=()=>{try{localStorage.setItem('ohneSpoolman','1')}catch{}card.remove()};
})()</script>)HTML";

// Dasselbe für die Original-Startseite.
extern const char CALIBRATE_HINT[] PROGMEM = R"HTML(<script>(()=>{
const card=document.createElement('section');card.className='card';
card.style.cssText='margin-bottom:14px;border:2px solid #d97706';
card.innerHTML='<h2 style="margin-top:0">Waage noch nicht kalibriert</h2><p>Das angezeigte Gewicht stimmt noch nicht, das Wiegen ist gesperrt. Halte etwas mit genau bekanntem Gewicht bereit (am besten 500 g bis 1 kg), tippe am Display auf <strong>KALIBRIEREN</strong> und folge den Schritten.</p>';
document.querySelector('.wrap').prepend(card);
})()</script>)HTML";

// Karte auf der Einstellungsseite.
extern const char SETTINGS_SPOOLMAN[] PROGMEM = R"HTML(<script>(()=>{
const section=document.createElement('section');section.className='card';
section.innerHTML='<h2>Spoolman</h2><p>Adresse deines Spoolman-Servers im Heimnetz. Leer lassen, um ohne Spoolman zu arbeiten.</p><label for="smUrl">Adresse</label><input id="smUrl" placeholder="http://192.168.178.5:7912" autocomplete="off"><button id="smSave">Speichern und neu starten</button><p id="smState" role="status"></p>';
document.querySelector('h1').after(section);
const input=section.querySelector('#smUrl'),save=section.querySelector('#smSave'),out=section.querySelector('#smState');
fetch('/api/spoolman/status').then(r=>r.json()).then(s=>{input.value=s.url;out.textContent='Status: '+s.message}).catch(()=>{out.textContent='Status nicht erreichbar'});
save.onclick=async()=>{
  save.disabled=true;
  try{
    const r=await fetch('/api/spoolman/config',{method:'POST',headers:{'Content-Type':'application/json','X-Setup':'1'},body:JSON.stringify({url:input.value})});
    const text=await r.text();
    if(!r.ok)throw Error(text||'Speichern fehlgeschlagen');
    out.textContent='Gespeichert'+(text?': '+text:'')+'. Die Waage startet neu …';
    setTimeout(()=>location.href='/',20000);
  }catch(e){out.textContent=e.message;save.disabled=false}
};
})()</script>)HTML";
