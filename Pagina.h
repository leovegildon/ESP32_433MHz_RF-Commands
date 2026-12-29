#pragma once
static const char PAGINA[] = R"HTML(<!doctype html>
<html lang="pt-BR">
<meta charset="utf-8">
<link rel="icon" href="data:,">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#113e3b">
<title>RF 433 · Configuração</title>
<style>
*{box-sizing:border-box}
:root{color-scheme:light;--ink:#173735;--teal:#08675e;--line:#dbe4df;--soft:#e5f5ed;--sub:#516a66}
body{margin:0;background:#f3f6f3;color:var(--ink);font:15px/1.45 system-ui,sans-serif}
header{background:#113e3b;color:white}
.wrap{width:min(100% - 32px,1000px);margin:auto}
.row,summary{display:flex;align-items:center;gap:12px;justify-content:space-between}
header .row{height:80px}
.brand{display:flex;align-items:center;gap:12px}
svg{width:21px;height:21px;stroke:currentColor;fill:none;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round;flex:none}
.brand svg{width:40px;height:40px;color:#aff3cc}
.brand b{font-size:18px;letter-spacing:.04em}
header small{display:block;color:#c6dfd9;font-size:12px}
main{padding:28px 0 40px}
h1,h2,p{margin:0}h1{font-size:clamp(24px,4vw,32px);letter-spacing:-.04em}
h2{font-size:19px;letter-spacing:-.02em}
p,small{color:var(--sub)}p{font-size:14px;margin:8px 0 16px}
button,input,select{font:inherit;color:inherit;min-width:0}
button,select,summary{cursor:pointer}
button{background:white;border:1px solid #cddad4;border-radius:10px;padding:10px 14px;font-size:14px;font-weight:600;min-height:42px}
button:hover:not(:disabled){border-color:var(--teal);background:#edf8f4}
button:disabled{opacity:.55;cursor:default}
button.primary{background:var(--teal);border-color:var(--teal);color:white}
button.primary:hover:not(:disabled){background:#074f49}
:focus-visible{outline:3px solid #dc971d;outline-offset:2px}
#exit{background:transparent;border-color:#809e98;color:white}
#exit:hover{background:#26534d}
#remaining{font:600 15px monospace;color:#bbefce}
nav{display:none}.grid{display:grid;grid-template-columns:1.25fr 1fr;gap:20px;align-items:start;margin-top:20px}
section{background:white;border:1px solid var(--line);border-radius:18px;padding:22px;min-width:0;box-shadow:0 3px 10px #163d3505}
aside{display:grid;gap:14px;min-width:0}
summary{list-style:none;font-size:17px;font-weight:650}
summary::-webkit-details-marker{display:none}
summary:after{content:"";width:7px;height:7px;border:solid var(--sub);border-width:0 1.6px 1.6px 0;transform:rotate(45deg);margin:0 3px 4px 0;flex:none}
details[open] summary:after{transform:rotate(225deg);margin-bottom:0}
summary span{flex:1;min-width:0}
summary small{display:block;font-size:13px;font-weight:400;overflow-wrap:anywhere}
summary svg{color:var(--teal)}
.tag{font-size:12px;background:#edf1ee;color:#465f5b;padding:5px 10px;border-radius:15px;white-space:nowrap;font-weight:600}
.tag.on{background:var(--soft);color:#066048}
form,details>div{margin-top:16px;border-top:1px solid var(--line);padding-top:14px}
label{font-weight:600;font-size:13px;display:block;margin:12px 0 5px}
input:not([type=checkbox]),select{border:1px solid #b9cbc6;background:white;border-radius:9px;padding:10px;width:100%;font-size:16px}
input[type=checkbox]{vertical-align:middle;accent-color:var(--teal);width:17px;height:17px;margin:0 6px 0 0}
form button.primary{width:100%;margin-top:14px}
#tabs{display:flex;background:#eef3ef;padding:4px;gap:2px;border-radius:12px;margin:18px 0 14px}
#tabs button{flex:1;border:0;background:transparent;padding:8px 3px;color:var(--sub)}
#tabs [aria-pressed=true]{background:white;color:var(--teal);box-shadow:0 1px 5px #234b4220}
#keys{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:16px 0}
#keys button{display:flex;align-items:center;text-align:left;gap:10px;padding:12px 10px;line-height:1.2;min-height:50px}
#keys button:last-child{grid-column:1/-1}
#keys span{color:var(--sub);font:13px monospace}
#keys button:after,.dot{content:"";width:9px;height:9px;border:1px solid #9cb1aa;border-radius:50%;margin-left:auto}
#keys .saved:after,.dot{background:#16805d;border-color:#16805d}
.dot{display:inline-block;margin:0 5px 0 0}
#keys .active{background:var(--soft);opacity:1;border-color:var(--teal)}
#rx{background:#f1f6f3;border-radius:12px;padding:14px;font-size:14px}
#rx small{display:block;margin-top:5px}
#cancel{margin-top:10px}
#monitor{color:var(--teal);padding:8px 12px}
#notice{background:#fff2d8;color:#704007;margin:14px 0 0;border-radius:10px;padding:10px}
#notice:empty,#wifiNote:empty,#ntpNote:empty{display:none}
#list{max-height:195px;overflow:auto}
#list button{display:block;text-align:left;width:100%;border:0;border-radius:0;border-bottom:1px solid var(--line);overflow-wrap:anywhere}
#list small{display:block;font-weight:400}
#clock{font:600 16px monospace;color:var(--ink)}
#rain p:last-child{margin-bottom:0}
a{color:var(--teal);text-decoration:none;font-size:14px;font-weight:600}
@media(max-width:740px){.grid{grid-template-columns:100%;gap:14px}nav{display:flex;gap:20px;margin-top:14px}section{padding:16px}main{padding-top:20px}.wrap{width:min(100% - 24px,530px)}#keys button{font-size:13px;gap:6px;padding:10px 8px}.brand{gap:7px}.brand svg{width:32px}header .row{height:68px}#remaining{font-size:13px}#exit{padding:8px 10px}summary{gap:9px}}
@media(max-width:380px){#keys span{display:none}#tabs button{font-size:12px}.row{gap:6px}#remaining{font-size:12px}h2{font-size:17px}}
</style>
<header><div class="wrap row">
<div class="brand"><svg viewBox="0 0 40 40"><circle cx="20" cy="20" r="3"/>
<path id="blade" d="M17 16Q6 -1 23 3Q32 6 23 16Q20 13 17 16Z"/><use href="#blade" transform="rotate(120 20 20)"/><use href="#blade" transform="rotate(240 20 20)"/></svg>
<div><b>RF 433</b><small>Painel local</small></div></div>
<div class="row"><span id="remaining">--:--</span><button id="exit">Encerrar</button></div>
</div></header>
<main class="wrap">
<h1>Configurações do módulo</h1>
<nav><a href="#wifi">Wi-Fi</a><a href="#ntp">Relógio</a><a href="#rain">RainMaker</a></nav>
<div id="notice" role="alert"></div>
<div class="grid">
<section id="radio">
<div class="row"><h2>Aprender teclas</h2><button id="monitor" disabled>Monitor RX</button></div>
<div id="tabs"></div>
<div class="row"><small><i class="dot"></i><span id="count">Lendo teclas…</span></small><small>433 MHz</small></div>
<div id="keys"></div>
<div id="rx" role="status"><b id="result">Conectando ao módulo…</b><small id="hint"></small><button id="cancel" hidden>Cancelar captura</button></div>
</section>
<aside>
<section id="wifi"><details open>
<summary><svg viewBox="0 0 24 24"><path d="M2 8q10-9 20 0M5 12q7-6 14 0M8.5 16q3.5-3 7 0"/><circle cx="12" cy="20" r="1"/></svg>
<span>Wi-Fi<small id="current">Rede de 2,4 GHz</small></span><b class="tag" id="wifiState">…</b></summary>
<form id="network">
<div class="row"><strong>Redes próximas</strong><button type="button" id="scan" disabled>Buscar redes</button></div>
<div id="list"></div>
<p id="wifiNote" role="status"></p>
<label for="ssid">Nome da rede (SSID)</label><input id="ssid" maxlength="32" autocomplete="off" required placeholder="Selecione ou digite a rede">
<label for="pass">Senha do Wi-Fi</label><input id="pass" type="password" autocomplete="new-password" minlength="8" maxlength="63" required>
<label><input type="checkbox" id="open">Rede aberta, sem senha</label>
<button class="primary" id="saveWifi" disabled>Testar e salvar rede</button>
</form></details></section>
<section id="ntp"><details>
<summary><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"/><path d="M12 6v6l4 2"/></svg>
<span>Relógio NTP<small id="host"></small></span></summary>
<form id="server"><div id="clock">…</div>
<p>Salvador · UTC−3</p>
<label for="address">Servidor NTP</label><input id="address" maxlength="134" autocomplete="off" autocapitalize="off" spellcheck="false" required placeholder="br.pool.ntp.org">
<p>Use um domínio, IPv4 ou ntp://servidor.</p>
<button class="primary" id="saveNtp" disabled>Salvar servidor</button><p id="ntpNote" role="status"></p></form>
</details></section>
<section id="rain"><details>
<summary><svg viewBox="0 0 24 24"><path d="M7 18a5 5 0 0 1 0-10 6 6 0 0 1 11 2 4 4 0 0 1 0 8Z"/></svg>
<span>RainMaker<small id="link"></small></span><b class="tag" id="cloud">…</b></summary>
<div><strong id="broker"></strong><p id="pair"></p>
<p>A conexão MQTT indica comunicação com a nuvem. O ventilador não confirma os comandos RF.</p></div>
</details></section>
</aside></div></main>
<script>
'use strict';
const $=id=>document.getElementById(id), names=['Sala','Quarto','Davi'];
const labels=['Luz','Ventilador','Exaustor',...Array.from({length:7},(_,i)=>'Velocidade '+i),'OFF ALL'];
let s=null,c=1,done=false,busy=false,consulta=-1,timer,dirty=false,received=0;
function button(parent,label,fn){
  let b=document.createElement('button');b.type='button';b.textContent=label;b.onclick=fn;
  $(parent).append(b);return b;
}
const tabs=names.map((n,i)=>button('tabs','Contr. '+n,()=>{c=i+1;draw()}));
const keys=labels.map((label,i)=>{
  const b=button('keys',label,()=>{
    const saved=Boolean(s.teclas[c-1]&(1<<i));
    if(saved&&!confirm('Substituir a gravação de '+label+' do controle '+names[c-1]+'?'))return;
    request('aprender',{controle:c,tecla:i+1,confirmar:saved});
  });
  const num=document.createElement('span');num.textContent=String(i+1).padStart(2,'0');b.prepend(num);b.disabled=true;return b;
});
function tag(id,ok){$(id).classList.toggle('on',ok);$(id).textContent=ok?'Conectado':'Offline'}
function draw(){
  if(!s)return;
  const capture=s.modo!=='livre',blocked=capture||s.buscando||s.testando;
  let count=0;
  tabs.forEach((b,i)=>{b.setAttribute('aria-pressed',c===i+1);b.disabled=capture});
  keys.forEach((b,i)=>{
    const saved=Boolean(s.teclas[c-1]&(1<<i));if(saved)count++;
    b.classList.toggle('saved',saved);b.disabled=blocked;
    b.classList.toggle('active',capture&&s.controle===c&&s.tecla===i+1);
    b.setAttribute('aria-label',labels[i]+(saved?', gravada':', livre'));
  });
  $('count').textContent=count+' de 11 '+(count===1?'gravada':'gravadas');
  ['scan','saveWifi','saveNtp','monitor'].forEach(id=>$(id).disabled=blocked);
  $('cancel').hidden=!capture||!s.web;
  const target=s.controle?names[s.controle-1]+' · '+labels[s.tecla-1]:'';
  $('result').textContent=capture?(s.modo==='monitor'?'Monitor RX ativo':'Segure a tecla por até 10 s. '+target):
    (s.resultado&&(!s.controle||s.controle===c)?target+' '+s.resultado:'Escolha uma tecla para aprender.');
  $('hint').textContent=capture?(s.web?'':'Captura pelo Serial. ')+s.bordas+(s.bordas===1?' borda':' bordas')+
    ' · '+s.candidatos+(s.candidatos===1?' candidato':' candidatos')+(s.repetido?' · Padrão repetido':''):
    'O botão do controle físico também pode acionar o aparelho.';
  $('scan').textContent=s.buscando?'Buscando…':'Buscar redes';
  $('current').textContent=s.ssid?s.ssid+' · '+s.ip:'Sem rede de 2,4 GHz';
  tag('wifiState',!!s.ssid);tag('cloud',s.mqtt);
  $('wifiNote').textContent=s.aviso;
  $('host').textContent=s.ntp;
  if(!dirty)$('address').value=s.ntp;
  $('clock').textContent=s.hora||'Aguardando sincronização';
  $('link').textContent='Conta · '+s.vinculo;
  $('broker').textContent=s.mqtt?'MQTT conectado':'MQTT desconectado';
  $('pair').textContent=s.ble?'Use o aplicativo ESP RainMaker e o QR do Monitor Serial para concluir o vínculo via Bluetooth.':
    'O vínculo da conta é gerenciado no aplicativo ESP RainMaker.';
}
function networks(list){
  $('list').replaceChildren();
  for(const r of list){
    const b=button('list',r.ssid,()=>{
      $('ssid').value=r.ssid;$('pass').value='';$('open').checked=r.aberta;
      $('open').onchange();if(!r.aberta)$('pass').focus();
    });
    const info=document.createElement('small');
    info.textContent=r.sinal+' dBm · Canal '+r.canal+' · '+(r.aberta?'Aberta':'Protegida');b.append(info);
  }
}
function end(){
  done=true;clearTimeout(timer);
  $('exit').disabled=true;$('remaining').textContent='00:00';
  document.querySelector('main').innerHTML='<section><h2>Sessão encerrada</h2><p>Para abrir uma nova sessão, segure BOOT por 3 segundos e consulte a senha no visor.</p></section>';
}
async function request(acao='estado',args={}){
  if(done)return;
  if(busy){
    if(acao==='estado')return;
    if(busy==='estado'){setTimeout(()=>request(acao,args),100);return}
    return;
  }
  busy=acao;clearTimeout(timer);
  const ctl=new AbortController(),limit=setTimeout(()=>ctl.abort(),5500);
  try{
    const res=await fetch('/api',{method:'POST',headers:{'X-Painel':'1','Content-Type':'application/json'},
      body:JSON.stringify({acao,consulta,...args}),signal:ctl.signal,cache:'no-store'});
    if(!res.ok)throw Error();
    const data=await res.json();if(!Array.isArray(data.teclas))throw Error();
    if(done)return;
    s=data;received=Date.now();
    if(acao!=='estado'||$('notice').dataset.offline)$('notice').textContent=s.erro||'';
    delete $('notice').dataset.offline;
    if(s.erro)$('notice').scrollIntoView({block:'nearest'});
    if(s.controle&&s.modo==='aprender')c=s.controle;
    if(s.redes){networks(s.redes);consulta=s.consulta}
    if(!s.erro&&acao==='ntp'){dirty=false;$('ntpNote').textContent='Servidor salvo. O ajuste da hora é automático.'}
    if(!s.erro&&acao==='wifi')$('pass').value='';
    if(acao==='sair'&&!s.erro)return end();
    draw();countdown();
  }catch(e){
    if(done)return;
    $('notice').textContent='Sem resposta. Verifique se o celular continua na rede RF433 e se o painel está ativo.';
    $('notice').dataset.offline='1';
  }finally{
    clearTimeout(limit);busy=false;
    if(!done)timer=setTimeout(()=>request(),s&&(s.modo!=='livre'||s.buscando||s.testando)?600:1800);
  }
}
function countdown(){
  if(done||!s)return;
  let t=Math.max(0,s.restante-Math.floor((Date.now()-received)/1000));
  $('remaining').textContent=Math.floor(t/60)+':'+String(t%60).padStart(2,'0');
  if(!t)end();
}
$('open').onchange=()=>{const open=$('open').checked;$('pass').disabled=open;if(open)$('pass').value=''};
$('network').onsubmit=e=>{
  e.preventDefault();
  if(s.ble&&!confirm('Salvar o Wi-Fi agora encerra o pareamento BLE. Para vincular pelo aplicativo depois, será preciso usar wifi reset no Serial. Continuar?'))return;
  request('wifi',{ssid:$('ssid').value,senha:$('pass').value,aberta:$('open').checked,confirmar:s.ble});
};
$('address').oninput=()=>{dirty=true;$('ntpNote').textContent=''};
$('server').onsubmit=e=>{e.preventDefault();request('ntp',{host:$('address').value.trim()})};
$('scan').onclick=()=>{networks([]);request('buscar')};
$('monitor').onclick=()=>request('monitor');
$('cancel').onclick=()=>request('cancelar');
$('exit').onclick=()=>{if(!s||(!s.testando&&!s.web)||confirm('Encerrar e cancelar a operação em andamento?'))request('sair')};
document.querySelectorAll('nav a').forEach(a=>a.onclick=()=>document.querySelector(a.hash+' details').open=true);
setInterval(countdown,1000);request();
</script>
</html>)HTML";
