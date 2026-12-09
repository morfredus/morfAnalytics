/*
 * morfAnalytics
 * Copyright (C) 2026 morfredus
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "morfanalytics/pages/MonitorPage.h"

#include <QByteArray>

namespace morfanalytics::pages {

// -----------------------------------------------------------------------------
// Page /monitor : historique des machines du parc.
//
// Rôle de morfAnalytics : agréger, historiser, représenter. morfMonitor reste la
// sonde (« maintenant ») ; ici on montre le TEMPS. Premier incrément : vue
// d'ensemble + séries CPU / RAM / température. Le détail par service, les
// activités, la baseline et les anomalies viendront dans les incréments suivants.
//
// Données via /monitor/data (JSON) ; tout le rendu est fait côté navigateur.
// -----------------------------------------------------------------------------
QByteArray MonitorPage::render() {
    static const char* kPage = R"PAGE(<!doctype html><html lang="fr"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<!--theme-head-->
<title>morfAnalytics - Machines</title><style>
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:16px system-ui,sans-serif;padding:1.5rem}
.wrap{max-width:82rem;margin:auto}h1{margin:.2rem 0}h2{font-size:1.05rem;margin:1.4rem 0 .5rem}
.muted{color:var(--muted)}a{color:var(--accent)}
.vb{font-size:.8rem;font-weight:600;vertical-align:middle;color:var(--accent);background:color-mix(in srgb,var(--accent) 12%,transparent);border:1px solid color-mix(in srgb,var(--accent) 30%,transparent);border-radius:999px;padding:.1rem .5rem;margin-left:.4rem}
.controls{display:flex;flex-wrap:wrap;gap:.8rem 1.2rem;align-items:center;margin:1rem 0}
select{background:var(--field);border:1px solid var(--line);color:var(--ink);border-radius:8px;padding:.3rem .5rem;font-size:.9rem}
.periods{display:flex;gap:.3rem;flex-wrap:wrap}
.pbtn{background:var(--field);border:1px solid var(--line);color:var(--soft);border-radius:8px;padding:.3rem .7rem;cursor:pointer;font-size:.85rem}
.pbtn:hover{border-color:var(--accent);color:var(--ink)}.pbtn.on{background:var(--sel);border-color:var(--accent);color:var(--sel-ink)}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(9rem,1fr));gap:.8rem;margin:1rem 0}
.tile{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:.9rem}
.tile .k{font-size:.72rem;letter-spacing:.05em;text-transform:uppercase;color:var(--muted)}
.tile .number{font-size:1.55rem;font-weight:700;font-variant-numeric:tabular-nums;margin-top:.15rem}
.tile .sub{font-size:.76rem;color:var(--muted);margin-top:.15rem}
.tile.t-good .gauge i{background:var(--ok)}.tile.t-warn .gauge i{background:var(--warn)}.tile.t-bad .gauge i{background:var(--bad)}
.tile.t-warn .number{color:var(--b-warn)}.tile.t-bad .number{color:var(--b-bad)}
.gauge{height:5px;background:var(--track);border-radius:3px;margin-top:.35rem;overflow:hidden}.gauge i{display:block;height:100%;background:var(--accent);border-radius:3px}
.hlp{cursor:help;margin-left:.25rem;font-size:.8rem;text-transform:none;letter-spacing:0}
.ins{padding:.3rem 1rem}.ins-row{display:flex;gap:.7rem;align-items:flex-start;padding:.55rem .2rem;border-bottom:1px solid var(--line);line-height:1.4}.ins-row:last-child{border-bottom:0}
.ins-row .ic{flex:none;width:1.7rem;height:1.7rem;border-radius:50%;display:inline-flex;align-items:center;justify-content:center;font-size:.85rem;font-weight:700;color:#fff;background:var(--accent)}
.ins-row.good .ic{background:var(--ok)}.ins-row.bad .ic{background:var(--bad)}.ins-row.warn .ic{background:var(--warn)}
.chart{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:.9rem 1.1rem;margin:1rem 0}
.chart h3{margin:0 0 .1rem;font-size:1rem}.chart .cur{float:right;font-variant-numeric:tabular-nums;color:var(--soft)}
.chart svg{display:block;width:100%;height:auto;margin-top:.4rem}
.chart .ax{fill:var(--muted);font-size:10px}.chart .grid-l{stroke:var(--line);stroke-width:1}
.dot{width:.55rem;height:.55rem;border-radius:50%;display:inline-block;margin-right:.35rem;vertical-align:middle}
.pill{font-size:.74rem;border:1px solid var(--line);border-radius:999px;padding:.1rem .5rem;color:var(--muted)}
.cols2{display:grid;grid-template-columns:repeat(auto-fit,minmax(20rem,1fr));gap:1rem}
.brow{display:flex;align-items:center;gap:.6rem;margin:.35rem 0}
.blab{width:9rem;text-align:right;color:var(--soft);font-size:.85rem;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.bar{flex:1;background:var(--track);border-radius:6px;overflow:hidden;height:.8rem}
.bar i{display:block;height:100%}
.bval{width:5.5rem;text-align:right;color:var(--muted);font-size:.85rem;font-variant-numeric:tabular-nums}
.tscroll{overflow-x:auto}
table.svc{width:100%;border-collapse:collapse;font-size:.86rem;min-width:32rem}
table.svc th,table.svc td{padding:.3rem .55rem;text-align:right;white-space:nowrap;font-variant-numeric:tabular-nums}
table.svc th:first-child,table.svc td:first-child{text-align:left;font-variant-numeric:normal}
table.svc thead th{color:var(--muted);border-bottom:1px solid var(--line);font-weight:600}
table.svc tbody tr:nth-child(even){background:var(--zebra)}
.evwrap{max-height:28rem;overflow:auto;padding:.2rem .3rem}
.ev{display:flex;gap:.6rem;align-items:baseline;padding:.28rem .2rem;border-bottom:1px solid var(--line);font-size:.86rem}
.ev:last-child{border-bottom:none}
.ev .t{color:var(--muted);font-variant-numeric:tabular-nums;white-space:nowrap;font-size:.8rem;min-width:5.2rem}
.ev .s{color:var(--soft);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.b{font-size:.72rem;font-weight:600;border-radius:999px;padding:.05rem .55rem;white-space:nowrap}
.b-info{color:var(--soft);background:var(--field);border:1px solid var(--line)}
.b-warn{color:var(--b-warn);background:color-mix(in srgb,var(--warn) 15%,transparent);border:1px solid color-mix(in srgb,var(--warn) 35%,transparent)}
.b-bad{color:var(--b-bad);background:color-mix(in srgb,var(--bad) 16%,transparent);border:1px solid color-mix(in srgb,var(--bad) 40%,transparent)}
.b-ok{color:var(--b-ok);background:color-mix(in srgb,var(--ok) 16%,transparent);border:1px solid color-mix(in srgb,var(--ok) 40%,transparent)}
</style></head><body><div class="wrap">
<!--nav-back-->
<h1>Analyse des machines <span id="vb" class="vb"></span><!--theme-toggle--></h1>
<p class="muted">Historique du parc dans le temps, à partir des relevés de morfMonitor.
morfMonitor dit &laquo;&nbsp;maintenant&nbsp;&raquo; ; ici on regarde comment la machine se comporte dans la dur&eacute;e.</p>

<div class="controls">
  <label>Machine&nbsp;
    <select id="machine"></select>
  </label>
  <div class="periods" id="periods"></div>
  <span id="conn" class="pill"></span>
  <button id="forget" class="pbtn" title="Retirer définitivement une machine déconnectée et tout son historique" disabled>Oublier cette machine…</button>
</div>

<div id="app"><p class="muted">Chargement&hellip;</p></div>
<div id="superv"></div>
</div>
<script>
"use strict";
const LS_M="morfanalytics.monitor.machine", LS_P="morfanalytics.monitor.period";
const PERIODS=[["1 h",3600],["6 h",21600],["24 h",86400],["7 j",604800],["30 j",2592000],["90 j",7776000]];
let S={machine:localStorage.getItem(LS_M)||"", period:+(localStorage.getItem(LS_P)||86400)};

const $=s=>document.querySelector(s);
function fmtNum(v,d){return (v===null||v===undefined)?"-":(+v).toFixed(d===undefined?0:d);}
function fmtBytes(b){if(b===null||b===undefined)return "-";const u=["o","Ko","Mo","Go","To"];let i=0;b=+b;while(b>=1024&&i<u.length-1){b/=1024;i++;}return b.toFixed(b<10&&i>0?1:0)+" "+u[i];}
function fmtDur(s){if(s===null||s===undefined||s==="")return "-";s=Math.round(+s);if(!isFinite(s)||s<0)return "-";
  const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60),sec=s%60;
  if(d>0)return d+" j "+h+" h";if(h>0)return h+" h "+m+" min";if(m>0)return sec?m+" min "+sec+" s":m+" min";return sec+" s";}
function fmtClock(ts){const d=new Date(ts*1000);return d.toLocaleString("fr-FR",{day:"2-digit",month:"2-digit",hour:"2-digit",minute:"2-digit"});}
function statusPill(s){const c=s==="success"?"var(--ok)":s==="failed"?"var(--bad)":"var(--muted)";
  const t=s==="success"?"succès":s==="failed"?"échec":s==="cancelled"?"interrompu":(s||"-");
  return '<span class="dot" style="background:'+c+'"></span>'+t;}

// Petit graphe en ligne (SVG), auto-echelle, trous preserves (les null coupent
// le trait au lieu d'inventer une valeur). Grille et valeur courante discretes.
function lineChart(ts, vals, opt){
  opt=opt||{};
  const W=760,H=150,pL=38,pR=10,pT=10,pB=20;
  const known=vals.filter(v=>v!==null&&v!==undefined);
  if(!known.length) return '<div class="muted">pas de mesure sur la période</div>';
  const t0=ts[0], t1=ts[ts.length-1]||t0+1;
  let ymax = opt.max!==undefined?opt.max:Math.max.apply(null,known);
  if(opt.max===undefined) ymax = ymax<=0?1:ymax*1.15;
  const ymin=0;
  const X=t=>pL+(W-pL-pR)*((t-t0)/Math.max(1,(t1-t0)));
  const Y=v=>pT+(H-pT-pB)*(1-(v-ymin)/Math.max(1e-9,ymax-ymin));
  let d="",started=false;
  for(let i=0;i<ts.length;i++){const v=vals[i];if(v===null||v===undefined){started=false;continue;}
    d+=(started?"L":"M")+X(ts[i]).toFixed(1)+" "+Y(v).toFixed(1)+" ";started=true;}
  // grille horizontale : 0, milieu, max
  let grid="",labels="";
  [0,.5,1].forEach(f=>{const y=pT+(H-pT-pB)*(1-f);const val=(ymin+(ymax-ymin)*f);
    grid+='<line class="grid-l" x1="'+pL+'" y1="'+y.toFixed(1)+'" x2="'+(W-pR)+'" y2="'+y.toFixed(1)+'"/>';
    labels+='<text class="ax" x="'+(pL-5)+'" y="'+(y+3).toFixed(1)+'" text-anchor="end">'+val.toFixed(opt.dec||0)+(opt.unit||"")+'</text>';});
  const xt0='<text class="ax" x="'+pL+'" y="'+(H-6)+'">'+fmtClock(t0)+'</text>';
  const xt1='<text class="ax" x="'+(W-pR)+'" y="'+(H-6)+'" text-anchor="end">'+fmtClock(t1)+'</text>';
  const col=opt.color||mfaColor("--s-cpu");
  // dernier point connu, mis en evidence
  let last=null;for(let i=ts.length-1;i>=0;i--){if(vals[i]!==null&&vals[i]!==undefined){last=[ts[i],vals[i]];break;}}
  const dot=last?'<circle cx="'+X(last[0]).toFixed(1)+'" cy="'+Y(last[1]).toFixed(1)+'" r="3" fill="'+col+'"/>':"";
  return '<svg viewBox="0 0 '+W+' '+H+'" preserveAspectRatio="none" role="img">'+
    grid+labels+'<path d="'+d+'" fill="none" stroke="'+col+'" stroke-width="1.8"/>'+dot+xt0+xt1+'</svg>';
}

// Indicateur : valeur, sous-titre, aide au survol, jauge (pct) et niveau de couleur (good/warn/bad).
function tile(k,val,sub,help,pct,lvl){
  return '<div class="tile'+(lvl?' t-'+lvl:'')+'"><div class="k">'+k+(help?'<span class="hlp" title="'+help+'">ⓘ</span>':'')+'</div><div class="number">'+val+'</div>'+
    (pct!=null&&isFinite(pct)?'<div class="gauge"><i style="width:'+Math.max(2,Math.min(100,pct))+'%"></i></div>':'')+
    '<div class="sub">'+(sub||"")+'</div></div>';}
const HELP={cpu:"Part du processeur utilisée au dernier relevé. 100 % = toute la puissance est utilisée.",
  mem:"Mémoire vive utilisée. Une valeur durablement haute ralentit la machine.",
  temp:"Température du processeur. Vers 80 °C, la machine ralentit pour se protéger.",
  load:"Nombre moyen de tâches en attente du processeur sur la dernière minute. Au-dessus du nombre de coeurs, la machine est saturée.",
  disk:"Occupation de la partition principale. Au-delà de 90 %, la place peut manquer.",
  svc:"Services systemd actifs sur la machine.",up:"Temps écoulé depuis le dernier démarrage."};
const lvlOf=(v,warn,bad)=>v==null?"":v>=bad?"bad":v>=warn?"warn":"good";

// ---- « À retenir » : constats en phrases simples (données + supervision), points d'attention en premier ----
const INS={d:[],h:[]};
const ins=(lvl,icon,html)=>({lvl,icon,html});
function showIns(){
  const box=$("#insights");if(!box)return;
  const L=INS.d.concat(INS.h).filter(Boolean);
  if(!L.length){box.innerHTML="";return;}
  if(!L.some(x=>x.lvl==="bad"||x.lvl==="warn"))L.unshift(ins("good","✓","<b>Aucun point d’attention</b> sur cette période."));
  const ord={bad:0,warn:1,good:2,info:3};L.sort((a,b)=>ord[a.lvl]-ord[b.lvl]);
  box.innerHTML='<h2>À retenir</h2><div class="chart ins">'+L.map(x=>'<div class="ins-row '+x.lvl+'"><span class="ic">'+x.icon+'</span><div>'+x.html+'</div></div>').join("")+'</div>';
}
const knownOf=a=>(a||[]).filter(v=>v!==null&&v!==undefined);
const maxOf=a=>{const k=knownOf(a);return k.length?Math.max.apply(null,k):null;};
const meanOf=a=>{const k=knownOf(a);return k.length?k.reduce((x,y)=>x+y,0)/k.length:null;};
function dataInsights(ov,sr,svc,bd,online){
  const L=[],per=(PERIODS.find(x=>x[1]===S.period)||["la période"])[0];
  const age=ov.ts?Math.round(Date.now()/1000-ov.ts):null;
  if(!online)L.push(ins("bad","!","<b>La machine est hors ligne</b>"+(age!=null?" : dernier relevé il y a "+fmtDur(age)+".":".")));
  else if(age!=null&&age>180)L.push(ins("warn","!","Le dernier relevé date de "+fmtDur(age)+" : la remontée des mesures est peut-être interrompue."));
  const tmax=maxOf(sr.temp_max),tm=tmax!=null?tmax:ov.temp_cpu;
  if(tm!=null){const l=tm>=80?"bad":tm>=70?"warn":"good";
    L.push(ins(l,l==="good"?"✓":"!","Température : maximum <b>"+fmtNum(tm,0)+" °C</b> sur "+per+(l==="good"?", dans la normale.":l==="bad"?" : proche de la limite, la machine ralentit pour se protéger.":" : élevée, à surveiller.")));}
  const cavg=meanOf(sr.cpu),cmax=maxOf(sr.cpu_max);
  if(cavg!=null)L.push(ins(cavg>=70?"warn":"info",cavg>=70?"!":"•","Le processeur travaille à <b>"+fmtNum(cavg,0)+" %</b> en moyenne sur "+per+(cmax!=null?" (pic à "+fmtNum(cmax,0)+" %).":".")));
  if(ov.mem_percent!=null)L.push(ins(ov.mem_percent>=90?"bad":ov.mem_percent>=80?"warn":"info",ov.mem_percent>=80?"!":"•","Mémoire utilisée à <b>"+fmtNum(ov.mem_percent,0)+" %</b> ("+fmtBytes(ov.mem_used)+" sur "+fmtBytes(ov.mem_total)+")."));
  if(ov.swap_percent!=null&&ov.swap_percent>=50)L.push(ins("warn","!","Le swap est utilisé à <b>"+fmtNum(ov.swap_percent,0)+" %</b> : la machine manque de mémoire vive."));
  if(ov.disk_percent!=null&&ov.disk_percent>=80)L.push(ins(ov.disk_percent>=90?"bad":"warn","!","Stockage rempli à <b>"+fmtNum(ov.disk_percent,0)+" %</b> : prévoir de libérer de la place."));
  if(ov.uptime_s!=null&&ov.uptime_s<3600)L.push(ins("warn","!","La machine a <b>redémarré il y a "+fmtDur(ov.uptime_s)+"</b>."));
  const tc=svc.filter(x=>x.cpu_avg!=null&&x.cpu_avg>0).sort((a,b)=>b.cpu_avg-a.cpu_avg)[0];
  if(tc)L.push(ins("info","★","<b>"+tc.service+"</b> est le service le plus gourmand en processeur (<b>"+tc.cpu_avg.toFixed(1)+" %</b> en moyenne)."));
  const tmem=svc.filter(x=>x.mem_avg!=null).sort((a,b)=>b.mem_avg-a.mem_avg)[0];
  if(tmem)L.push(ins("info","▣","<b>"+tmem.service+"</b> utilise le plus de mémoire (<b>"+fmtBytes(tmem.mem_avg)+"</b> en moyenne)."));
  const bt=(bd&&bd.total)||{};
  if(bt.count>0)L.push(ins(bt.failed>0?"warn":"info","⚙",fmtNum(bt.count)+" compilation(s) sur "+per+(bt.failed>0?", dont <b>"+fmtNum(bt.failed)+" échouée(s)</b>":"")+", pour "+fmtDur(bt.total_duration_s)+" de travail."));
  INS.d=L;
}

function render(data){
  // Selecteur de machines
  const sel=$("#machine");const machs=data.machines||[];
  sel.innerHTML=machs.map(m=>'<option value="'+m.key+'"'+(m.key===data.machine?" selected":"")+'>'+
      (m.hostname||m.key)+(m.online?"":" (hors ligne)")+'</option>').join("");
  const app=$("#app");
  if(!machs.length){app.innerHTML='<div class="chart"><p class="muted">Aucune machine encore historisée. '+
    'Vérifiez qu’un morfMonitor est configuré comme source du module <code>monitor</code>, et laissez passer un relevé.</p></div>';
    $("#conn").textContent="";INS.d=[];return;}

  const ov=data.overview||{}, sr=data.series||{};
  const online = (machs.find(m=>m.key===data.machine)||{}).online;
  $("#conn").innerHTML='<span class="dot" style="background:'+(online?"var(--ok)":"var(--bad)")+'"></span>'+(online?"en ligne":"hors ligne");
  // On n'oublie qu'une machine DECONNECTEE : une machine en ligne se
  // réintégrerait aussitôt par découverte. Le bouton n'est donc actif que hors ligne.
  const fb=$("#forget");
  if(fb){fb.disabled=!!online;
    fb.title=online?"Une machine en ligne ne peut pas être oubliée (elle serait réintégrée aussitôt)."
                   :"Retirer définitivement cette machine déconnectée et tout son historique";}

  // Vue d'ensemble
  dataInsights(ov,sr,(data.services||[]).filter(x=>x.service),data.builds,online);
  let html='<div id="insights"></div><h2>Vue d’ensemble</h2><div class="grid">'+
    tile("CPU", fmtNum(ov.cpu_percent,1)+" %", "charge processeur", HELP.cpu, ov.cpu_percent, lvlOf(ov.cpu_percent,70,90))+
    tile("Mémoire", fmtNum(ov.mem_percent,1)+" %", fmtBytes(ov.mem_used)+" / "+fmtBytes(ov.mem_total), HELP.mem, ov.mem_percent, lvlOf(ov.mem_percent,80,90))+
    tile("Température", fmtNum(ov.temp_cpu,1)+" °C", "CPU", HELP.temp, ov.temp_cpu, lvlOf(ov.temp_cpu,70,80))+
    tile("Charge (1 min)", fmtNum(ov.load1,2), "load average", HELP.load)+
    tile("Stockage", fmtNum(ov.disk_percent,1)+" %", "occupation /", HELP.disk, ov.disk_percent, lvlOf(ov.disk_percent,80,90))+
    tile("Services actifs", fmtNum(ov.services_active), "systemd", HELP.svc)+
    tile("Uptime", fmtDur(ov.uptime_s), "depuis le démarrage", HELP.up)+
    tile("Dernier relevé", ov.ts?fmtClock(ov.ts):"-", "")+
    '</div>';

  // Graphiques temporels
  const ts=sr.ts||[];
  function card(title,vals,cur,opt){
    return '<div class="chart"><span class="cur">'+cur+'</span><h3>'+title+'</h3>'+lineChart(ts,vals,opt)+'</div>';}
  html+='<h2>Dans le temps</h2>';
  html+=card("CPU","cpu" in sr?sr.cpu:[], fmtNum(ov.cpu_percent,1)+" %", {max:100,unit:"%",color:mfaColor("--s-cpu")});
  html+=card("Mémoire","mem" in sr?sr.mem:[], fmtNum(ov.mem_percent,1)+" %", {max:100,unit:"%",color:mfaColor("--s-mem")});
  html+=card("Température CPU","temp" in sr?sr.temp:[], fmtNum(ov.temp_cpu,1)+" °C", {unit:"°",dec:0,color:mfaColor("--s-temp")});
  html+=card("Charge (load 1 min)","load" in sr?sr.load:[], fmtNum(ov.load1,2), {dec:1,color:mfaColor("--s-load")});
  if(sr.bucket_s)html+='<p class="muted" style="font-size:.8rem">Résolution&nbsp;: 1 point ≈ '+fmtDur(sr.bucket_s)+'. Les trous (source hors ligne) restent visibles, jamais comblés par des zéros.</p>';

  // Qui consomme quoi : consommation par service, agrégée sur la période.
  const svc=(data.services||[]).filter(s=>s.service);
  html+='<h2>Qui consomme quoi <span class="muted" style="font-size:.8rem;font-weight:400">(moyenne sur la période)</span></h2>';
  if(!svc.length){
    html+='<div class="chart"><p class="muted">Aucun service supervisé remonté par cette machine sur la période. '+
      'La consommation par service dépend de <code>systemd_services</code> côté morfMonitor '+
      '(sous Windows, des processus <code>&lt;unit&gt;.exe</code>).</p></div>';
  } else {
    const cpuTop=svc.filter(s=>s.cpu_avg!=null).slice(0,8);
    const cpuMax=Math.max.apply(null,[1].concat(cpuTop.map(s=>s.cpu_avg)));
    const memTop=svc.filter(s=>s.mem_avg!=null).slice().sort((a,b)=>b.mem_avg-a.mem_avg).slice(0,8);
    const memMax=Math.max.apply(null,[1].concat(memTop.map(s=>s.mem_avg)));
    function bars(rows,val,mx,fmt,col){return rows.map(s=>{const v=val(s);const w=Math.max(1,100*v/mx);
      return '<div class="brow"><span class="blab">'+s.service+'</span><span class="bar"><i style="width:'+w.toFixed(0)+'%;background:'+col+'"></i></span><span class="bval">'+fmt(v)+'</span></div>';}).join("");}
    html+='<div class="cols2">'+
      '<div class="chart"><h3>CPU</h3>'+(cpuTop.length?bars(cpuTop,s=>s.cpu_avg,cpuMax,v=>v.toFixed(1)+" %",mfaColor("--s-cpu")):'<span class="muted">-</span>')+'</div>'+
      '<div class="chart"><h3>Mémoire</h3>'+(memTop.length?bars(memTop,s=>s.mem_avg,memMax,fmtBytes,mfaColor("--s-mem")):'<span class="muted">-</span>')+'</div></div>';
    html+='<div class="chart tscroll"><table class="svc"><thead><tr><th>Service</th><th>CPU moy</th><th>CPU max</th><th>RAM moy</th><th>RAM max</th><th>relevés</th></tr></thead><tbody>'+
      svc.map(s=>'<tr><td>'+s.service+'</td><td>'+(s.cpu_avg==null?"-":s.cpu_avg.toFixed(1)+" %")+'</td><td>'+(s.cpu_max==null?"-":s.cpu_max.toFixed(1)+" %")+'</td><td>'+fmtBytes(s.mem_avg)+'</td><td>'+fmtBytes(s.mem_max)+'</td><td>'+fmtNum(s.samples)+'</td></tr>').join("")+
      '</tbody></table></div>';
  }

  // Activités & compilations : signalées par le composant qui les connaît (morfDeploy
  // pour un build), historisées, et croisées avec le coût système de leur fenêtre.
  const bd=data.builds||{}, bt=bd.total||{}, acts=data.activities||[];
  html+='<h2>Activités &amp; compilations</h2>';
  if(!(bt.count>0)&&!acts.length){
    html+='<div class="chart"><p class="muted">Aucune activité enregistrée sur la période. '+
      'Les compilations y apparaissent quand morfDeploy signale un build '+
      '(<code>POST /api/monitor/activity</code>) ; même mécanisme pour indexations, sauvegardes, déploiements.</p></div>';
  } else {
    if(bt.count>0){
      html+='<div class="grid">'+
        tile("Compilations",fmtNum(bt.count),fmtNum(bt.success)+" réussies · "+fmtNum(bt.failed)+" échouées")+
        tile("Temps total",fmtDur(bt.total_duration_s),"compilations réussies")+
        '</div>';
      const pj=bd.projects||[];
      if(pj.length)html+='<div class="chart tscroll"><table class="svc"><thead><tr><th>Projet</th><th>Builds</th><th>Réussis</th><th>Échoués</th><th>Temps total</th><th>Durée moy</th><th>min</th><th>max</th></tr></thead><tbody>'+
        pj.map(p=>'<tr><td>'+p.project+'</td><td>'+fmtNum(p.count)+'</td><td>'+fmtNum(p.success)+'</td><td>'+fmtNum(p.failed)+'</td><td>'+fmtDur(p.total_duration_s)+'</td><td>'+fmtDur(p.avg_duration_s)+'</td><td>'+fmtDur(p.min_duration_s)+'</td><td>'+fmtDur(p.max_duration_s)+'</td></tr>').join("")+
        '</tbody></table></div>';
    }
    if(acts.length){
      html+='<h3>Dernières activités</h3><div class="chart tscroll"><table class="svc"><thead><tr><th>Quand</th><th>Type</th><th>Projet</th><th>Durée</th><th>Résultat</th><th>CPU max</th><th>Temp max</th></tr></thead><tbody>'+
        acts.map(a=>{const w=a.window||{};return '<tr><td>'+fmtClock(a.start_ts)+'</td><td>'+a.type+'</td><td>'+(a.project||"-")+'</td><td>'+fmtDur(a.duration_s)+'</td><td>'+statusPill(a.status)+'</td><td>'+(w.cpu_max==null?"-":w.cpu_max.toFixed(0)+" %")+'</td><td>'+(w.temp_max==null?"-":w.temp_max.toFixed(0)+" °C")+'</td></tr>';}).join("")+
        '</tbody></table></div>';
    }
  }
  app.innerHTML=html;
  showIns();
}

// --- Supervision (contrat morfhistory/1) : disponibilite + chronologie 24 h ----
// La memoire des evenements appartient a morfMonitor ; morfAnalytics la LIT et la
// represente. Ici : la vie (totaux), le jour par service, et le ruban 24 h.
const EV={
  service_crashed:["crash","b-bad"], service_stuck:["bloqué","b-warn"],
  heartbeat_lost:["heartbeat perdu","b-warn"], heartbeat_recovered:["heartbeat retrouvé","b-ok"],
  service_recovered:["rétabli","b-ok"], restart_succeeded:["relance OK","b-ok"],
  restart_failed:["relance échouée","b-bad"], restart_requested:["relance demandée","b-info"],
  service_started:["démarré","b-info"], service_stopped:["arrêté","b-info"],
  service_first_seen:["découvert","b-info"], monitor_started:["morfMonitor démarré","b-info"],
  monitor_gap:["trou d’observation","b-warn"]};
function evBadge(e){const m=EV[e]||[e,"b-info"];return '<span class="b '+m[1]+'">'+m[0]+'</span>';}
function pct(v){return (v===null||v===undefined)?"-":(100*v).toFixed(v>0.999?3:2)+" %";}

function renderHistory(h){
  const box=$("#superv"); if(!box) return;
  const life=(h&&h.life)||{}, g=life.global||{};
  const days=((h&&h.daily)||{}).days||[];
  const today=days.length?days[days.length-1]:null;
  const evs=((h&&h.events)||{}).events||[];
  if(!h||(!evs.length&&!today&&!(g&&g.observed_seconds))){
    INS.h=[];showIns();
    box.innerHTML='<h2>Supervision</h2><div class="chart"><p class="muted">Aucune mémoire de supervision pour cette machine. '+
      'Elle apparaît dès que le morfMonitor de cette machine tourne en 0.20+ (contrat <code>morfhistory/1</code>) et a émis un premier relevé.</p></div>';
    return;}
  let todayInc=0, todayObs=0;
  if(today){todayObs=today.observed_seconds||0;const sv=today.services||{};for(const k in sv)todayInc+=(sv[k].incidents?sv[k].incidents.count:0);}
  {
    const H=[],sv=(today&&today.services)||{};
    const bad=Object.entries(sv).filter(e=>((e[1].incidents||{}).count||0)>0).sort((a,b)=>b[1].incidents.count-a[1].incidents.count);
    if(todayInc>0)H.push(ins("warn","!","<b>"+todayInc+" incident(s) aujourd’hui</b> sur "+bad.length+" service(s) : "+bad.slice(0,3).map(e=>e[0]+" ("+e[1].incidents.count+")").join(", ")+(bad.length>3?"…":"")+"."));
    else if(today)H.push(ins("good","✓","<b>Aucun incident aujourd’hui</b> sur les services supervisés."));
    const crashes=evs.filter(e=>e.event==="service_crashed").length;
    if(crashes>0)H.push(ins("bad","!","<b>"+crashes+" crash(s) de service</b> sur les dernières 24 h."));
    if(g.availability!=null)H.push(ins("info","•","Disponibilité depuis le début du suivi : <b>"+pct(g.availability)+"</b>, pour "+fmtNum(g.total_incidents)+" incident(s) au total."));
    INS.h=H;showIns();
  }
  let html='<h2>Supervision <span class="muted" style="font-size:.8rem;font-weight:400">(mémoire de morfMonitor · 24 h détaillé, agrégats permanents)</span></h2>';
  html+='<div class="grid">'+
    tile("Disponibilité globale", pct(g.availability), "depuis le début")+
    tile("Incidents (total)", fmtNum(g.total_incidents), fmtNum(g.total_crashes)+" crashs · "+fmtNum(g.total_restarts)+" relances")+
    tile("Indispo cumulée", fmtDur(g.total_downtime_seconds), "temps observé")+
    (today?tile("Aujourd’hui", fmtNum(todayInc)+" incident(s)", "observé "+fmtDur(todayObs)):"")+
    '</div>';
  if(today&&today.services&&Object.keys(today.services).length){
    const rows=Object.entries(today.services).sort((a,b)=>((b[1].incidents||{}).count||0)-((a[1].incidents||{}).count||0));
    html+='<h3>Aujourd’hui, par service</h3><div class="chart tscroll"><table class="svc"><thead><tr>'+
      '<th>Service</th><th>Incidents</th><th>crash</th><th>bloqué</th><th>silence</th><th>Indispo</th><th>Dispo</th></tr></thead><tbody>'+
      rows.map(function(e){const k=e[0],s=e[1],i=s.incidents||{},c=i.by_cause||{};
        return '<tr><td>'+k+'</td><td>'+fmtNum(i.count)+'</td><td>'+fmtNum(c.crash)+'</td><td>'+fmtNum(c.stuck)+'</td><td>'+fmtNum(c.silent)+'</td><td>'+fmtDur(i.downtime_seconds)+'</td><td>'+(s.availability==null?"-":pct(s.availability))+'</td></tr>';}).join("")+
      '</tbody></table></div>';
  }
  // Tendance : graphes dérivés des jours (source de vérité permanente de morfMonitor).
  if(days.length>=2){
    const dts=days.map(d=>Date.parse(d.day+"T12:00:00")/1000);
    const dInc=days.map(d=>{let n=0;const sv=d.services||{};for(const k in sv)n+=(sv[k].incidents?sv[k].incidents.count:0);return n;});
    const dMin=days.map(d=>{let s=0;const sv=d.services||{};for(const k in sv)s+=(sv[k].incidents?(sv[k].incidents.downtime_seconds||0):0);return s/60;});
    html+='<h3>Tendance</h3>';
    html+='<div class="chart"><span class="cur">'+dInc.reduce((a,b)=>a+b,0)+' au total</span><h3 style="font-size:.95rem;margin:0 0 .1rem">Incidents par jour</h3>'+lineChart(dts,dInc,{dec:0,color:mfaColor("--s-inc")})+'</div>';
    html+='<div class="chart"><h3 style="font-size:.95rem;margin:0 0 .1rem">Indisponibilité par jour</h3>'+lineChart(dts,dMin,{dec:0,unit:" min",color:mfaColor("--s-temp")})+'</div>';
  }
  // Trimestres (roll-up long, dérivé des jours côté morfMonitor).
  const qs=((h&&h.quarterly)||{}).periods||[];
  if(qs.length){
    html+='<h3>Trimestres</h3><div class="chart tscroll"><table class="svc"><thead><tr>'+
      '<th>Trimestre</th><th>Incidents</th><th>Crashs</th><th>Relances</th><th>Indispo</th><th>Dispo</th></tr></thead><tbody>'+
      qs.map(function(p){const g=p.global||{};return '<tr><td>'+p.period+'</td><td>'+fmtNum(g.incidents)+'</td><td>'+fmtNum(g.crashes)+'</td><td>'+fmtNum(g.restarts)+'</td><td>'+fmtDur(g.downtime_seconds)+'</td><td>'+(g.availability==null?"-":pct(g.availability))+'</td></tr>';}).join("")+
      '</tbody></table></div>';
  }
  html+='<h3>Chronologie (24 h)</h3>';
  if(!evs.length){html+='<div class="chart"><p class="muted">Aucun événement sur les 24 dernières heures. Bon signe.</p></div>';}
  else{
    const sorted=evs.slice().sort((a,b)=>b.ts-a.ts).slice(0,120);
    html+='<div class="chart evwrap">'+sorted.map(e=>
      '<div class="ev"><span class="t">'+fmtClock(e.ts)+'</span>'+evBadge(e.event)+
      '<span class="s">'+(e.service||"")+(e.host?' <span class="muted">· '+e.host+'</span>':"")+'</span></div>').join("")+'</div>';
    if(evs.length>120)html+='<p class="muted" style="font-size:.8rem">120 événements les plus récents sur '+evs.length+'.</p>';
  }
  box.innerHTML=html;
}
function loadHistory(){
  if(!S.machine){const b=$("#superv");if(b)b.innerHTML="";return;}
  fetch("/monitor/history?machine="+encodeURIComponent(S.machine))
    .then(r=>r.json()).then(renderHistory)
    .catch(()=>{const b=$("#superv");if(b)b.innerHTML='<h2>Supervision</h2><div class="chart"><p class="muted">Historique indisponible.</p></div>';});
}

function load(){
  fetch("/monitor/data?machine="+encodeURIComponent(S.machine)+"&period="+S.period)
    .then(r=>r.json()).then(d=>{
      // Adopter la machine REELLEMENT servie : le serveur retombe sur une machine
      // connue si la cle demandee (localStorage d'avant une reinstallation, machine
      // oubliee) n'existe plus. On persiste la correction, sinon la page resterait
      // figee « hors ligne » sur une machine absente a chaque rafraichissement.
      if(d.machine && d.machine!==S.machine){S.machine=d.machine;localStorage.setItem(LS_M,S.machine);}
      render(d); loadHistory(); })
    .catch(e=>{$("#app").innerHTML='<div class="chart"><p class="muted">Données indisponibles : '+e+'</p></div>';});
}

// Boutons de periode
$("#periods").innerHTML=PERIODS.map(p=>'<button class="pbtn'+(p[1]===S.period?" on":"")+'" data-s="'+p[1]+'">'+p[0]+'</button>').join("");
$("#periods").addEventListener("click",e=>{const b=e.target.closest(".pbtn");if(!b)return;
  S.period=+b.dataset.s;localStorage.setItem(LS_P,S.period);
  document.querySelectorAll(".pbtn").forEach(x=>x.classList.toggle("on",+x.dataset.s===S.period));load();});
$("#machine").addEventListener("change",e=>{S.machine=e.target.value;localStorage.setItem(LS_M,S.machine);load();});

// Oublier une machine : suppression DEFINITIVE (machine + historique). Confirmation
// ferme, puis on repart sur la premiere machine restante.
$("#forget").addEventListener("click",()=>{
  const key=S.machine; if(!key) return;
  if(!confirm("Oublier définitivement la machine « "+key+" » ?\n\nToutes ses données historiques (relevés, services, activités) seront supprimées. Cette action est irréversible.")) return;
  fetch("/api/monitor/forget",{method:"POST",headers:{"Content-Type":"application/json"},
      body:JSON.stringify({machine:key})})
    .then(r=>r.json()).then(d=>{
      if(d.forgotten){S.machine="";localStorage.removeItem(LS_M);load();}
      else alert("Suppression impossible : "+(d.error||"erreur inconnue"));})
    .catch(e=>alert("Suppression impossible : "+e));
});

// Badge de version (comme les autres pages)
fetch("/status").then(r=>r.json()).then(s=>{const b=$("#vb");if(b)b.textContent=s.version?"v"+s.version:"";}).catch(()=>{});

load();
setInterval(load, 15000);   // rafraichissement doux
</script>
</body></html>)PAGE";
    return QByteArray(kPage);
}

} // namespace morfanalytics::pages
