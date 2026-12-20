/*
 * morfAnalytics
 * Copyright (C) 2026 morfredus
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "morfanalytics/pages/PhotoPage.h"

#include <QByteArray>

namespace morfanalytics::pages {

// -----------------------------------------------------------------------------
// Page /photo : interface d'EXPLORATION de la pratique photographique.
//
// Rôle de morfAnalytics : agréger, croiser, comparer, filtrer, représenter. La
// donnée reste souveraine chez morfPhoto ; la page ne fait que la lire (via
// /photo/data) et la représenter. Tout le calcul vit côté navigateur.
//
// Moteur de filtres UNIQUE et multi-critères : chaque dimension accepte plusieurs
// valeurs (OR à l'intérieur d'une dimension, AND entre dimensions). Le même moteur
// alimente TOUTES les vues (indicateurs, distributions, chronologie, matrice
// analytique, comparaison de groupes). Les graphiques alimentent les filtres : un
// clic ajoute un critère, un reclic le retire, jamais de remplacement automatique.
//
// CORPUS ≠ PRATIQUE : la présence d'un fichier n'implique ni appartenance ni usage.
// Le PÉRIMÈTRE de pratique (boîtiers exclus) est persistant (config service +
// localStorage) et distinct des filtres analytiques ; « réinitialiser les filtres »
// ne le touche pas. Exclure est une interprétation : elle vit ici, jamais dans
// morfPhoto.
//
// `snapshot` est ignoré : les données arrivent côté client via /photo/data (avec
// ?source= pour le handoff depuis PhotoHub).
// -----------------------------------------------------------------------------
QByteArray PhotoPage::render(const QJsonObject& /*snapshot*/) {
    static const char* kPage = R"PAGE(<!doctype html><html lang="fr"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<!--theme-head-->
<title>morfAnalytics - Photo</title><style>
:root{--a:var(--s-a);--b:var(--s-b)}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:16px system-ui,sans-serif;padding:1.5rem}
.wrap{max-width:82rem;margin:auto}h1{margin:.2rem 0}h2{font-size:1.05rem;margin:1.4rem 0 .5rem}
.muted{color:var(--muted)}a{color:var(--accent)}
.vb{font-size:.8rem;font-weight:600;vertical-align:middle;color:var(--accent);background:color-mix(in srgb,var(--accent) 12%,transparent);border:1px solid color-mix(in srgb,var(--accent) 30%,transparent);border-radius:999px;padding:.1rem .5rem;margin-left:.4rem}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:1rem 1.25rem;margin:1rem 0}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(9.5rem,1fr));gap:.8rem}
.tile{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:.9rem}
.tile .number{font-size:1.55rem;font-weight:700}.tile .sub{font-size:.78rem;color:var(--muted);margin-top:.2rem}
.cols{display:grid;grid-template-columns:repeat(auto-fit,minmax(20rem,1fr));gap:1rem}
.row{display:flex;align-items:center;gap:.6rem;margin:.2rem 0}
.row.click{cursor:pointer;border-radius:6px;padding:.05rem .2rem}
.row.click:hover{background:var(--hover)}.row.on{background:var(--sel)}
.lab{width:9rem;text-align:right;color:var(--soft);white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-size:.9rem}
.bar{flex:1;background:var(--track);border-radius:6px;overflow:hidden}
.bar i{display:block;height:.85rem;background:var(--accent)}
.val{width:5.5rem;color:var(--muted);font-size:.85rem;text-align:right}
.ex{width:1.6rem;text-align:center;cursor:pointer;color:var(--faint);font-weight:700;user-select:none}
.ex:hover{color:var(--warn)}.ex.excluded{color:var(--warn)}
.fg{margin:.2rem 0}.fg b{color:var(--soft);font-size:.85rem;margin-right:.4rem}
.chip{display:inline-block;background:var(--chip);border:1px solid var(--chip-line);color:var(--chip-ink);border-radius:999px;padding:.1rem .55rem;font-size:.82rem;cursor:pointer;margin:.15rem .2rem .15rem 0}
.chip:hover{background:var(--chip-hover)}.chip.excl{background:var(--excl);border-color:var(--excl-line);color:var(--excl-ink)}
.btn{background:var(--field);border:1px solid var(--line);color:var(--soft);border-radius:8px;padding:.3rem .7rem;cursor:pointer;font-size:.85rem;margin:.1rem .2rem 0 0}
.btn:hover{border-color:var(--accent);color:var(--ink)}
.denom{font-size:.78rem;color:var(--muted);margin:.1rem 0 .5rem}
.mono{font-variant-numeric:tabular-nums}
#map{width:100%;height:auto;border:1px solid var(--line);border-radius:8px;background:var(--card);cursor:crosshair}
svg.lc{width:100%;height:auto;max-height:240px}
table.heat td.h{background:transparent}table.heat td.c{text-align:center;font-size:.78rem;min-width:2.6rem}
tr.click{cursor:pointer}tr.click:hover{background:var(--hover)}tr.on{background:var(--sel)}
td.n,th.n{text-align:right}
select,input[type=number]{background:var(--field);border:1px solid var(--line);color:var(--ink);border-radius:8px;padding:.25rem .4rem;font-size:.85rem}
.sources{margin:.3rem 0 .9rem;line-height:1.9}
.srcchip{display:inline-block;margin:.1rem .3rem;padding:.15rem .5rem;border:1px solid var(--line);border-radius:8px;cursor:pointer;font-size:.85rem;user-select:none}
.srcchip.on{border-color:var(--pick-line);background:var(--pick)}
.srcchip.off{opacity:.55}
.srcchip input{vertical-align:middle;margin-right:.35rem}
.tabs{display:flex;gap:.4rem;margin:.2rem 0 1rem;border-bottom:1px solid var(--line)}
.tab{padding:.45rem .9rem;border:1px solid var(--line);border-bottom:none;border-radius:8px 8px 0 0;background:transparent;color:var(--muted);cursor:pointer;font-size:.95rem}
.tab.on{background:var(--pick);color:var(--ink);border-color:var(--pick-line);font-weight:600}
.ownlist{max-height:min(60vh,26rem);overflow:auto;border:1px solid var(--line);border-radius:8px;padding:.4rem .6rem;margin:.5rem 0;columns:2;column-gap:1.4rem}
.ownlist label{display:block;break-inside:avoid;padding:.12rem 0;cursor:pointer;font-size:.9rem}
.ownlist input{vertical-align:middle;margin-right:.45rem}
@media(max-width:640px){.ownlist{columns:1}}
.sec{border:1px solid var(--line);border-radius:10px;margin:.7rem 0}
.sec>summary{cursor:pointer;padding:.6rem .9rem;font-size:1.15rem;font-weight:600;list-style:none}
.sec>summary::-webkit-details-marker{display:none}
.sec>summary::before{content:"\25B8";display:inline-block;margin-right:.5rem;color:var(--muted)}
.sec[open]>summary::before{content:"\25BE"}
.sec>summary:hover{color:var(--pick-line)}
.secbody{padding:0 .9rem .8rem}
.secbody h3{margin:.9rem 0 .3rem;font-size:1rem}
input[type=number]{width:5.5rem}
.tl{display:flex;gap:2px;flex:1;align-items:flex-end;height:1.6rem}
.tl span{flex:1;background:var(--track);border-radius:2px}.tl span.u{background:var(--accent)}
.cmp .A{color:var(--a)}.cmp .B{color:var(--b)}
table{width:100%;border-collapse:collapse;font-size:.86rem}td,th{padding:.2rem .35rem;text-align:left;white-space:nowrap}
th{color:var(--muted);font-weight:600}tr+tr td{border-top:1px solid var(--line)}
.mx{overflow-x:auto}.mx td.n{text-align:right;font-variant-numeric:tabular-nums}
.mx th.h{position:sticky;left:0;background:var(--card)}
.note{font-size:.78rem;color:var(--muted);margin:.3rem 0}
.controls{display:flex;gap:.5rem;flex-wrap:wrap;align-items:center;margin-bottom:.5rem}
</style></head><body><div class="wrap">
<!--nav-back-->
<h1>Analyse de la phototh&egrave;que <span id="vb" class="vb"></span><!--theme-toggle--></h1>
<p class="muted">Poser des questions au corpus&nbsp;: croiser boîtiers, focales, ISO, ouvertures,
vitesses, périodes&hellip; La donnée reste souveraine dans morfPhoto ; ici on l'explore.</p>
<div id="sources" class="sources"><span class="muted">Recherche des postes&hellip;</span></div>
<div class="tabs" id="tabs">
  <button class="tab on" data-tab="explore">Exploration</button>
  <button class="tab" id="tablib" data-tab="library" style="display:none">Tri et retouche</button>
  <button class="tab eng" data-tab="profile" style="display:none">Profil</button>
  <button class="tab eng" data-tab="quality" style="display:none">Qualit&eacute;</button>
  <button class="tab" data-tab="config">Configuration</button>
</div>
<div id="app"><p class="muted">Chargement des donn&eacute;es&hellip;</p></div>
</div>
<script>
"use strict";
const LS_KEY="morfanalytics.photo.excludedCameras";
function loadExcluded(){try{return JSON.parse(localStorage.getItem(LS_KEY)||"[]")}catch(e){return []}}
function saveExcluded(s){try{localStorage.setItem(LS_KEY,JSON.stringify([...s]))}catch(e){}}

// Boîtiers POSSÉDÉS (liste blanche) : on choisit explicitement son matériel dans l'onglet
// Configuration, plutôt que d'exclure ceux qu'on n'a pas. Vide = aucun filtre (tous les
// boîtiers). Non vide = seules ces photos comptent (les autres boîtiers -- smartphone,
// boîtier emprunté à un mariage... -- sont écartés). Persisté, et enregistré dans les vues.
const LS_OWNED="morfanalytics.photo.ownedCameras";
function loadOwned(){try{return JSON.parse(localStorage.getItem(LS_OWNED)||"[]")}catch(e){return []}}
function saveOwned(s,persist){try{localStorage.setItem(LS_OWNED,JSON.stringify([...s]))}catch(e){}
  if(persist!==false) postPractice([...s]);}
function postPractice(list){
  fetch("/photo/practice",{method:"POST",headers:{"Content-Type":"application/json"},
    body:JSON.stringify({owned_cameras:list})})
    .then(r=>r.json()).then(d=>{
      const el=$("#ownsave"); if(!el) return;
      if(d&&d.ok) el.textContent="Enregistré : "+fr((d.owned_cameras||list).length)+" boîtier(s) dans la configuration du service.";
      else el.textContent="Échec d'enregistrement : "+(d&&d.error?d.error:"réponse inattendue");
    }).catch(e=>{const el=$("#ownsave"); if(el) el.textContent="Échec d'enregistrement : "+e;});
}
function reloadPractice(){
  fetch("/photo/practice").then(r=>r.json()).then(d=>{
    S.camOwned=new Set(d.owned_cameras||[]);
    saveOwned(S.camOwned,false);
    render();
    const el=$("#ownsave"); if(el) el.textContent=S.camOwned.size
      ? ("Rechargé : "+fr(S.camOwned.size)+" boîtier(s).")
      : "Rechargé : aucun boîtier enregistré (tous comptent).";
  }).catch(e=>{const el=$("#ownsave"); if(el) el.textContent="Relecture impossible : "+e;});
}
let TAB="explore";   // onglet courant : "explore" | "library" | "profile" | "quality" | "config"

// --- Vues enregistrées : un jeu de filtres nommé, réappliquable d'un clic --------
// Cas type : « ma pratique réelle » qui exclut smartphones et boîtiers jamais possédés
// (photos d'autres photographes récupérées). On sérialise par VALEUR (libellés, pas
// index de dictionnaire) pour que la vue survive à un changement de postes analysés.
const LS_VIEWS="morfanalytics.photo.views";
function loadViews(){try{return JSON.parse(localStorage.getItem(LS_VIEWS)||"{}")||{}}catch(e){return {}}}
function saveViews(v){try{localStorage.setItem(LS_VIEWS,JSON.stringify(v))}catch(e){}}
function serializeFilters(){
  const names=d=>[...S[d]].map(k=>DIMS[d].lab(k));   // index -> libellé (boîtier, objectif, type, dossier)
  return {
    camExcl:[...S.camExcl], camOwned:[...S.camOwned],
    cam:names("cam"), lens:names("lens"), type:names("type"), folder:names("folder"),
    ctx:names("ctx"), subj:names("subj"),
    rate:names("rate"), rej:names("rej"), pick:names("pick"), edit:names("edit"), src:names("src"), lbl:names("lbl"), kw:names("kw"), mode:names("mode"), style:names("style"),
    year:[...S.year], month:[...S.month],
    focal:S.focal.slice(), aperture:S.aperture.slice(), iso:S.iso.slice(), shutter:S.shutter.slice(),
    period:{from:S.period.from,to:S.period.to}
  };
}
// Libellé -> clé dans le dataset COURANT (les libellés absents sont simplement ignorés).
function labelToKey(d,label){
  if(d==="cam")  return D.dict.camera.indexOf(label);
  if(d==="lens") return D.dict.lens.indexOf(label);
  if(d==="type") return D.dict.file_type.indexOf(label);
  if(d==="folder"){for(const k in D.folders)if(D.folders[k]===label)return isNaN(+k)?k:+k;return -1;}
  if(d==="ctx")  return D.dict.context?D.dict.context.indexOf(label):-1;
  if(d==="subj") return D.dict.subject?D.dict.subject.indexOf(label):-1;
  // Bibliothèque : les libellés sont ceux affichés, on retrouve la clé du dataset courant.
  if(d==="rate"){const m=/^(\d+) ★$/.exec(label);return m?+m[1]:-1;}
  if(d==="rej") return label==="rejetée"?1:(label==="non rejetée"?0:-1);
  if(d==="edit")return label==="retouchée"?1:(label==="non retouchée"?0:-1);
  if(d==="pick")return label==="retenue"?1:(label==="non retenue"?0:-1);
  if(d==="src"){const a=D.dict.source||[];for(let k=0;k<a.length;k++)if(a[k]===label||SRC_FR[a[k]]===label)return k;return -1;}
  if(d==="lbl"){const a=D.dict.color_label||[];for(let k=0;k<a.length;k++)if(a[k]===label||LABEL_FR[a[k]]===label)return k;return -1;}
  if(d==="kw")  return D.dict.keyword?D.dict.keyword.indexOf(label):-1;
  if(d==="mode"){const a=D.dict.exposure_mode||[];for(let k=0;k<a.length;k++)if(a[k]===label||MODE_FR[a[k]]===label)return k;return -1;}
  if(d==="style")return D.dict.picture_style?D.dict.picture_style.indexOf(label):-1;
  return -1;
}
// Persiste les exclusions LOCALES (hors périmètre imposé par la config) comme périmètre
// courant : elles survivent alors au rechargement, comme le ∅ des barres.
function persistExcl(){
  const cfg=new Set(D.configExcl||[]);
  saveExcluded(new Set([...S.camExcl].filter(c=>!cfg.has(c))));
}
function applyView(v){
  Object.assign(S,emptyFilters());
  S.camExcl=new Set(v.camExcl||[]);
  S.camOwned=new Set(v.camOwned||[]);
  saveOwned(S.camOwned,false);
  persistExcl();
  ["cam","lens","type","folder","ctx","subj","rate","rej","pick","edit","src","lbl","kw","mode","style"].forEach(d=>(v[d]||[]).forEach(lab=>{
    const k=labelToKey(d,lab); if(k!==-1&&k!==null&&k!==undefined)S[d].add(k);
  }));
  (v.year||[]).forEach(y=>S.year.add(y));
  (v.month||[]).forEach(m=>S.month.add(m));
  S.focal=(v.focal||[]).slice(); S.aperture=(v.aperture||[]).slice();
  S.iso=(v.iso||[]).slice(); S.shutter=(v.shutter||[]).slice();
  S.period={from:(v.period&&v.period.from!==undefined)?v.period.from:null,
            to:(v.period&&v.period.to!==undefined)?v.period.to:null};
  render();
}
const MONTHS=["","janv","févr","mars","avr","mai","juin","juil","août","sept","oct","nov","déc"];
const ISO_RANGES=[[0,100,"≤100"],[101,200,"125-200"],[201,400,"250-400"],[401,800,"500-800"],
  [801,1600,"1000-1600"],[1601,3200,"2000-3200"],[3201,6400,"4000-6400"],[6401,1e9,"≥8000"]];
const APERTURE_RANGES=[[0,1.9,"< f/2"],[1.9,2.9,"f/2-2.8"],[2.9,4.1,"f/2.8-4"],[4.1,5.7,"f/4-5.6"],
  [5.7,8.1,"f/5.6-8"],[8.1,11.1,"f/8-11"],[11.1,16.1,"f/11-16"],[16.1,1e9,"> f/16"]];
const SHUTTER_RANGES=[[0,0.001,"≤1/1000"],[0.001,0.004,"1/1000-1/250"],[0.004,0.008,"1/250-1/125"],
  [0.008,0.0167,"1/125-1/60"],[0.0167,0.033,"1/60-1/30"],[0.033,0.125,"1/30-1/8"],[0.125,1,"1/8-1s"],[1,1e9,"> 1s"]];

const $=s=>document.querySelector(s);
const fr=n=>new Intl.NumberFormat("fr-FR").format(n);
const esc=s=>String(s).replace(/[&<>"]/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));
function fmtShutter(s){if(s===null||s===undefined)return "-";return s<1?("1/"+Math.round(1/s)):(s+" s");}
function fmtF(v,d){return (v===null||v===undefined)?"-":v.toFixed(d===undefined?1:d);}

// ---- Filtres : état multi-critères ------------------------------------------
// Catégoriel = Set de clés ; numérique = tableau de plages [min,max,libellé].
// period = fenêtre continue d'années (from..to) sur taken_at. camExcl = périmètre.
function emptyFilters(){return {cam:new Set(),lens:new Set(),type:new Set(),folder:new Set(),
  ctx:new Set(),subj:new Set(),
  rate:new Set(),rej:new Set(),pick:new Set(),edit:new Set(),src:new Set(),lbl:new Set(),kw:new Set(),mode:new Set(),style:new Set(),place:new Set(),
  year:new Set(),month:new Set(),focal:[],aperture:[],iso:[],shutter:[],
  period:{from:null,to:null},camExcl:new Set(),camOwned:new Set()};}
const S=emptyFilters();
const MX={row:"cam",col:"focal",measure:"count"};   // matrice analytique
const GRP={a:null,b:null};                           // comparaison par groupes
let D=null;
let LIGHT=false;   // mode moteur : la page ne reçoit que les noms, jamais le jeu de données complet
let ENGP=null;      // promesse de la sonde du moteur (reload() l'attend pour choisir le mode)

// ---- Modèle de DIMENSIONS (moteur commun à toutes les vues) ------------------
let DIMS={};
function buildDims(){
  DIMS={
    cam:   {label:"Boîtier",  kind:"cat", col:"camera",    key:i=>D.cols.camera[i],   lab:k=>D.dict.camera[k]??("#"+k)},
    lens:  {label:"Objectif", kind:"cat", col:"lens",      key:i=>D.cols.lens[i],     lab:k=>D.dict.lens[k]??("#"+k)},
    type:  {label:"Type",     kind:"cat", col:"file_type", key:i=>D.cols.file_type[i],lab:k=>D.dict.file_type[k]??("#"+k)},
    folder:{label:"Dossier",  kind:"cat", col:"folder_id", key:i=>D.cols.folder_id[i],lab:k=>D.folders[k]??("#"+k)},
    ctx:   {label:"Contexte", kind:"cat", col:"context", key:i=>(D.cols.context?D.cols.context[i]:null), lab:k=>((D.dict.context&&D.dict.context[k])||("#"+k))},
    subj:  {label:"Sujet",    kind:"cat", col:"subject", key:i=>(D.cols.subject?D.cols.subject[i]:null), lab:k=>((D.dict.subject&&D.dict.subject[k])||("#"+k))},
    // Façon de prendre la photo : null si ce morfPhoto ne fournit pas la colonne (version < 0.26.0).
    mode:  {label:"Mode d'exposition", kind:"cat", key:i=>libVal("exposure_mode",i), lab:k=>{const n=(D.dict.exposure_mode||[])[k];return MODE_FR[n]||n||("#"+k);}},
    style: {label:"Style d'image",     kind:"cat", key:i=>libVal("picture_style",i), lab:k=>(D.dict.picture_style&&D.dict.picture_style[k])??("#"+k)},
    year:  {label:"Année",    kind:"cat", key:i=>D.years[i],  lab:k=>String(k)},
    month: {label:"Mois",     kind:"cat", key:i=>D.months[i], lab:k=>MONTHS[k]||("#"+k)},
    // Bibliothèque (morfphoto-library/1) : null = inconnu, jamais une valeur par défaut.
    // `edit` s'appuie sur edited_any (une des versions retouchée) pour ne pas compter les copies.
    rate:  {label:"Note",     kind:"cat", key:i=>libVal("rating",i),   lab:k=>k+" ★"},
    rej:   {label:"Rejet",    kind:"cat", key:i=>libBool("rejected",i), lab:k=>k?"rejetée":"non rejetée"},
    // Retenue : drapeau posé dans Lightcraft (« pick »). Inconnu si aucun sidecar n'en parle.
    pick:  {label:"Sélection", kind:"cat", key:i=>libBool("picked",i), lab:k=>k?"retenue":"non retenue"},
    edit:  {label:"Retouche", kind:"cat", key:i=>libBool("edited_any",i), lab:k=>k?"retouchée":"non retouchée"},
    src:   {label:"Logiciel", kind:"cat", key:i=>libVal("source",i),   lab:k=>{const n=(D.dict.source||[])[k];return SRC_FR[n]||n||("#"+k);}},
    lbl:   {label:"Étiquette",kind:"cat", multi:true, keys:i=>libVal("color_labels",i), lab:k=>{const n=(D.dict.color_label||[])[k];return LABEL_FR[n]||n||("#"+k);}},
    kw:    {label:"Mot-clé",  kind:"cat", multi:true, keys:i=>libVal("keywords",i),     lab:k=>(D.dict.keyword&&D.dict.keyword[k])??("#"+k)},
    // Lieu : case de la grille géographique (taille réglable), null si la photo n'a pas de position.
    place: {label:"Lieu",     kind:"cat", key:i=>D.placeKeys?D.placeKeys[i]:null, lab:placeLab},
    focal: {label:"Focale",   kind:"range", col:"focal_length", ranges:()=>(D.buckets||[]).map(b=>[b.min,b.max,b.label])},
    aperture:{label:"Ouverture",kind:"range", col:"aperture", ranges:()=>APERTURE_RANGES},
    iso:   {label:"ISO",      kind:"range", col:"iso", ranges:()=>ISO_RANGES},
    shutter:{label:"Vitesse", kind:"range", col:"shutter_speed_s", ranges:()=>SHUTTER_RANGES},
  };
}
const CAT_DIMS=["cam","lens","type","folder","ctx","subj","year","month"];
const LIB_DIMS=["rate","rej","pick","edit","src","lbl","kw","mode","style"];
const FDIMS=CAT_DIMS.concat(LIB_DIMS,["place"]);   // toutes les dimensions catégorielles filtrables
const MODE_FR={manual:"manuel",program:"programme",aperture_priority:"priorité ouverture",shutter_priority:"priorité vitesse",creative:"créatif",action:"action",portrait:"portrait",landscape:"paysage"};
const LABEL_FR={red:"rouge",yellow:"jaune",green:"vert",blue:"bleu",purple:"violet"};
const SRC_FR={darktable:"darktable",xmp:"XMP générique",dxo:"DxO PhotoLab",lightcraft:"Lightcraft",file:"XMP embarqué"};
// Lecture d'une colonne de la bibliothèque : null si ce morfPhoto ne la fournit pas.
function libVal(col,i){const c=D.cols[col];if(!c)return null;const v=c[i];return v===undefined?null:v;}
function libBool(col,i){const v=libVal(col,i);return v===null?null:(v?1:0);}
const RANGE_DIMS=["focal","aperture","iso","shutter"];

// ---- Sélecteur de postes (multi-sources) -------------------------------------
// Chaque morfPhoto a sa base par machine ; on choisit lesquelles inclure. La liste
// vient de /photo/sources (déclarés + découverts par beacon). L'analyse combine les
// postes cochés et DÉDOUBLONNE côté service (une photo indexée sur deux postes ne
// compte qu'une fois). Changer la sélection recharge en temps réel.
let SOURCES=[];        // [{url,host,online,configured,local,aliases}]
let SEL=new Set();     // urls cochées

function hostnameOf(u){
  try{return new URL(u).hostname.toLowerCase();}catch(e){return "";}
}
function isLoopHost(h){
  return !h||h==="localhost"||h==="::1"||h.startsWith("127.");
}
function isIpv4(h){return /^\d{1,3}(?:\.\d{1,3}){3}$/.test(h);}
function prettyHost(s){
  const raw=String(s.host||"");
  const name=raw.replace(/\s*\(local\)\s*$/i,"").replace(/\.local$/i,"");
  if(name && !isIpv4(name) && name!=="localhost")
    return s.local ? (name+" (local)") : name;
  const h=hostnameOf(s.url);
  if(h && !isIpv4(h) && !isLoopHost(h)) return h;
  return h||s.url;
}
function sameMachine(a,bUrl){
  const ua=a.url, ub=bUrl;
  if(ua===ub) return true;
  const ha=hostnameOf(ua), hb=hostnameOf(ub);
  if(ha && ha===hb) return true;
  const aliases=a.aliases||[];
  if(aliases.some(x=>x===ub||hostnameOf(x)===hb)) return true;
  // Handoff PhotoHub = IP LAN de CETTE machine, déjà listée en « local ».
  if(a.local && (isLoopHost(hb)||isIpv4(hb))) return true;
  if((isLoopHost(ha)||a.local) && isLoopHost(hb)) return true;
  return false;
}

function sourcesParam(){return [...SEL].map(encodeURIComponent).join(",");}

function renderSources(){
  const box=$("#sources"); if(!box) return;
  if(!SOURCES.length){box.innerHTML='<span class="muted">Aucun poste morfPhoto découvert. '+
    'Vérifiez qu’un morfPhoto tourne et s’annonce (capacité photo_index).</span>';return;}
  const chips=SOURCES.map(s=>{
    const on=SEL.has(s.url);
    const lab=esc(prettyHost(s))+(s.online?"":" (hors ligne)");
    return '<label class="srcchip'+(on?" on":"")+(s.online?"":" off")+'">'+
      '<input type="checkbox" data-url="'+esc(s.url)+'"'+(on?" checked":"")+'>'+lab+'</label>';
  }).join("");
  box.innerHTML='<b>Postes analysés :</b> '+chips+'<span id="srcinfo" class="muted"></span>';
  box.querySelectorAll('input[type=checkbox]').forEach(cb=>{
    cb.addEventListener("change",()=>{
      const u=cb.getAttribute("data-url");
      if(cb.checked)SEL.add(u);else SEL.delete(u);
      renderSources();          // reflète l'état coché tout de suite
      resetCatFilters();        // les index de dictionnaire changent avec l'ensemble des sources
      reload();                 // temps réel
    });
  });
}

// Les filtres CATÉGORIELS (boîtier, objectif, type, dossier) portent des index de
// dictionnaire qui n'ont de sens que pour un ensemble de sources donné : on les remet
// à zéro au changement de sélection. Les plages, l'année, le périmètre restent.
function resetCatFilters(){
  S.cam=new Set();S.lens=new Set();S.type=new Set();S.folder=new Set();
  S.ctx=new Set();S.subj=new Set();
}

function updateSrcInfo(snap){
  const el=$("#srcinfo"); if(!el) return;
  const parts=[];
  const dup=snap.duplicates_removed||0;
  if(dup) parts.push(dup+" doublon"+(dup>1?"s":"")+" écarté"+(dup>1?"s":""));
  (snap.sources||[]).forEach(s=>{ if(s.reachable===false) parts.push(esc(s.host||s.url)+" injoignable"); });
  el.textContent = parts.length ? ("  -  "+parts.join(" · ")) : "";
}

function loadSources(){
  fetch("/photo/sources").then(r=>r.json()).then(d=>{
    SOURCES=(d.items||[]);
    const handoff=new URLSearchParams(location.search).get("source");
    SEL=new Set();
    if(handoff){
      const hit=SOURCES.find(s=>sameMachine(s,handoff));
      if(hit) SEL.add(hit.url);
      else {
        let h=handoff; try{h=new URL(handoff).hostname;}catch(e){}
        SOURCES.unshift({url:handoff,host:h,online:true,configured:false,local:false,aliases:[handoff]});
        SEL.add(handoff);
      }
    } else {
      SOURCES.filter(s=>s.online).forEach(s=>SEL.add(s.url));
      if(!SEL.size&&SOURCES.length) SEL.add(SOURCES[0].url);
    }
    renderSources();
    reload();
  }).catch(()=>{ reload(); });
}

// ---- Chargement --------------------------------------------------------------
// Garde de séquence : cocher/décocher vite lance plusieurs requêtes ; la fusion est
// synchrone côté service, donc les réponses peuvent revenir dans le désordre. On ne rend
// QUE la réponse de la dernière requête émise (les périmées sont ignorées).
let reqSeq=0;
function reload(force){
  // Mode moteur (une seule photothèque, morfPhoto sait calculer) : on ne rapatrie que les noms ;
  // chaque bloc est ensuite calculé par le moteur avec les filtres courants. Sinon (plusieurs
  // postes fusionnés, morfPhoto ancien) : le jeu de données complet, calculé ici comme avant.
  const my=++reqSeq;
  $("#app").innerHTML='<p class="muted">Chargement des donn&eacute;es&hellip;</p>';
  // La sonde vise la photothèque choisie (pas forcément la source configurée) et ne dure jamais plus de 8 s.
  (ENGSRC===engineSource()&&ENGP?ENGP:probeEngine()).then(()=>{
    if(my!==reqSeq)return;
    const light=!force&&ENG===true&&SEL.size<=1;
    let qs=SEL.size?("?sources="+sourcesParam()):location.search;
    if(light){qs=SEL.size?("?source="+encodeURIComponent([...SEL][0])):location.search; qs+=(qs?"&":"?")+"light=1";}
    return fetch("/photo/data"+qs).then(r=>r.json()).then(snap=>{
      if(my!==reqSeq)return;
      if(light&&!(snap&&snap.reachable))return reload(true);   // morfPhoto sans export léger : jeu complet
      init(snap);
    });
  }).catch(e=>{
    if(my!==reqSeq)return;
    $("#app").innerHTML='<section class="card"><strong>Donn&eacute;es indisponibles.</strong>'+
      '<p class="muted">'+esc(e)+'</p></section>';
  });
}
function init(snap){
  ENGC={}; ENGLAB=null;   // nouvelles données : les réponses du moteur ne valent plus
  if(!snap||!snap.reachable){
    const src=snap&&snap.source_url?esc(snap.source_url):"(non configur&eacute;e)";
    const err=snap&&snap.last_error?esc(snap.last_error):"";
    $("#app").innerHTML='<section class="card"><strong>morfPhoto injoignable.</strong>'+
      '<p class="muted">Source&nbsp;: '+src+'<br>'+err+'</p></section>';
    updateSrcInfo(snap||{});
    return;
  }
  LIGHT=!!snap.light;
  D=decode(snap); buildDims();
  if(!LIGHT){computePlaces(); start(snap); return;}
  // Mode moteur : ce que le jeu de données disait de sa forme (bibliothèque, position, mode d'exposition)
  // vient du moteur. Sans réponse, retour au jeu complet.
  const my=reqSeq;
  engineLabels().then(()=>Promise.all([engineCall({op:"count"}),engineCall({op:"places",query:{},step:1})])).then(([c,p])=>{
    if(my!==reqSeq)return;
    const k=c.known||{};
    D.n=c.total;
    D.lib=(k.rating||0)+(k.edited||0)+(k.source||0)+(k.rejected||0)>0;
    D.hasMode=(k.exposure_program||0)>0;
    D.gps=(p.located||0)>0;
    start(snap);
  }).catch(()=>{if(my===reqSeq){LIGHT=false;reload(true);}});
}
function start(snap){
  // L'onglet « Tri et retouche » n'existe que si au moins un morfPhoto fournit la
  // bibliotheque ; sinon un filtre ou un onglet vide laisserait croire a « aucune note ».
  $("#tablib").style.display=D.lib?"":"none";
  if(!D.lib&&TAB==="library")setTab("explore");
  const fromService=(D.ownedCameras||[]);
  S.camOwned=new Set(fromService.length?fromService:loadOwned());
  if(fromService.length) saveOwned(S.camOwned,false);
  S.camExcl=new Set([...(D.configExcl||[]),...loadExcluded()]);
  render();
  updateSrcInfo(snap);
}
function decode(snap){
  const ds=snap.dataset||{}, cols=ds.columns||{}, dict=ds.dictionaries||{};
  // Comme le moteur Sillage : une focale, une ouverture, une vitesse ou un ISO à 0 (ou moins) est une
  // valeur inutilisable, jamais une mesure. Sans cela, un 0 tirerait les médianes vers le bas.
  ["focal_length","aperture","iso","shutter_speed_s"].forEach(c=>{
    if(Array.isArray(cols[c])) cols[c]=cols[c].map(v=>(typeof v==="number"&&v<=0)?null:v);});
  const nCols=(cols.taken_at||[]).length;
  const n=Math.max(ds.count||0,nCols);
  const years=new Array(n), months=new Array(n);
  const ta=cols.taken_at||[];
  for(let i=0;i<n;i++){
    const t=ta[i];
    if(typeof t==="string"&&t.length>=7){years[i]=+t.slice(0,4);months[i]=+t.slice(5,7);}
    else{years[i]=null;months[i]=null;}
  }
  return {n,cols,dict,years,months,hasMode:!!cols.exposure_mode,lib:Array.isArray(cols.rating),gps:Array.isArray(cols.latitude),
          buckets:snap.focal_buckets||[], folders:ds.folders||{},
          configExcl:snap.exclude_cameras||[],
          ownedCameras:snap.owned_cameras||[],
          sources:snap.sources||[],
          duplicates:snap.duplicates_removed||0,
          source:snap.source_url||"", fetched:snap.fetched_at||null};
}

// ---- Moteur de filtre --------------------------------------------------------
function inAnyRange(v,ranges){return v!==null&&v!==undefined&&ranges.some(r=>v>=r[0]&&v<=r[1]);}
function rangeOn(ranges,k){return ranges.some(x=>x[0]===k[0]&&x[1]===k[1]&&x[2]===k[2]);}
function rmRange(arr,r){const i=arr.findIndex(x=>x[0]===r[0]&&x[1]===r[1]&&x[2]===r[2]);if(i>=0)arr.splice(i,1);}
// Un fichier passe-t-il un jeu de filtres F ? (OR interne, AND entre dimensions)
function matchesWith(i,F){
  for(const d of FDIMS){
    if(!F[d].size)continue;
    if(DIMS[d].multi){const a=DIMS[d].keys(i); if(!a||!a.some(k=>F[d].has(k)))return false;}   // l'un des mots-clés / étiquettes
    else{const k=DIMS[d].key(i); if(k===null||k===undefined||!F[d].has(k))return false;}
  }
  if(F.camExcl.size){const k=D.cols.camera[i]; if(k!==null&&F.camExcl.has(D.dict.camera[k]))return false;}
  // Boîtiers possédés (liste blanche) : si définie, un boîtier CONNU hors liste est écarté.
  // Les photos sans boîtier identifié (EXIF absent) passent toujours (souvent les vôtres).
  if(F.camOwned&&F.camOwned.size){const k=D.cols.camera[i]; if(k!==null&&!F.camOwned.has(D.dict.camera[k]))return false;}
  for(const d of RANGE_DIMS){
    if(F[d].length){const v=D.cols[DIMS[d].col][i]; if(!inAnyRange(v,F[d]))return false;}
  }
  if(F.period.from!==null||F.period.to!==null){
    const y=D.years[i]; if(y===null)return false;
    if(F.period.from!==null&&y<F.period.from)return false;
    if(F.period.to!==null&&y>F.period.to)return false;
  }
  return true;
}
function filteredWith(F){const o=[];for(let i=0;i<D.n;i++)if(matchesWith(i,F))o.push(i);return o;}
function filtered(){return filteredWith(S);}

// ---- Agrégations -------------------------------------------------------------
function countCat(idx,dim){
  const D_=DIMS[dim]; const m=new Map(); let known=0;
  for(const i of idx){
    if(D_.multi){   // une photo compte une fois par valeur ; liste vide = connue, sans valeur
      const a=D_.keys(i); if(a===null||a===undefined)continue; known++;
      for(const k of a)m.set(k,(m.get(k)||0)+1); continue;}
    const k=D_.key(i); if(k===null||k===undefined)continue; known++; m.set(k,(m.get(k)||0)+1);}
  const rows=[...m.entries()].map(([k,count])=>({key:k,label:D_.lab(k),count}));
  rows.sort((a,b)=>b.count-a.count||String(a.label).localeCompare(String(b.label)));
  return {rows,known};
}
function histoRows(idx,dim){
  const D_=DIMS[dim], ranges=D_.ranges(), col=D_.col, counts=ranges.map(()=>0); let known=0;
  for(const i of idx){const v=D.cols[col][i]; if(v===null)continue; known++;
    for(let r=0;r<ranges.length;r++)if(v>=ranges[r][0]&&v<=ranges[r][1]){counts[r]++;break;}}
  const rows=ranges.map((r,k)=>({label:r[2],count:counts[k],k:[r[0],r[1],r[2]]})).filter(r=>r.count>0);
  return {rows,known};
}
function values(idx,col){const c=D.cols[col];const out=[];for(const i of idx){const v=c[i];if(v!==null&&v!==undefined)out.push(v);}return out;}
function median(a){if(!a.length)return null;const s=[...a].sort((x,y)=>x-y);const m=s.length>>1;return s.length%2?s[m]:(s[m-1]+s[m])/2;}
function topFocals(idx,limit){
  const c=D.cols.focal_length,m=new Map();
  for(const i of idx){const f=c[i];if(f===null)continue;const k=Math.round(f);m.set(k,(m.get(k)||0)+1);}
  return [...m.entries()].map(([k,count])=>({label:k+" mm",count,k:[k-0.5,k+0.5,k+" mm"]}))
                         .sort((a,b)=>b.count-a.count).slice(0,limit||12);
}
function topLenses(idx,limit){return countCat(idx,"lens").rows.slice(0,limit||3).map(r=>r.label+" ("+r.count+")").join(", ")||"-";}

// ---- Rendu de base -----------------------------------------------------------
function bars(rows,opts){
  opts=opts||{};
  if(!rows.length) return '<p class="muted">aucune donn&eacute;e</p>';
  const max=Math.max(1,...rows.map(r=>r.count));
  return rows.map(r=>{
    const pct=Math.round(r.count*100/max);
    const on=opts.isOn&&opts.isOn(r)?" on":"";
    const exCol=opts.excludable
      ? '<span class="ex'+(opts.isExcluded(r)?" excluded":"")+'" data-ex="'+esc(r.label)+
        '" title="Inclure/exclure ce bo&icirc;tier de ma pratique">&empty;</span>':"";
    const attr=opts.filterKey?' data-f="'+opts.filterKey+'" data-k="'+esc(JSON.stringify(r.k!==undefined?r.k:r.key))+'"':"";
    return '<div class="row click'+on+'"'+attr+'><span class="lab" title="'+esc(r.label)+'">'+esc(r.label)+
      '</span><span class="bar"><i style="width:'+pct+'%"></i></span>'+
      '<span class="val mono">'+fr(r.count)+'</span>'+exCol+'</div>';
  }).join("");
}
function denom(known,total){
  if(known>=total) return '<div class="denom">calcul&eacute; sur '+fr(total)+' photo(s)</div>';
  return '<div class="denom">calcul&eacute; sur '+fr(known)+' / '+fr(total)+
         ' photo(s) - '+fr(total-known)+' sans cette donn&eacute;e</div>';
}
function chip(label,cls,onClear){const id="c"+(chip._n=(chip._n||0)+1);chip._h=chip._h||{};chip._h[id]=onClear;
  return '<span class="chip'+(cls?" "+cls:"")+'" data-chip="'+id+'"><b>'+esc(label)+'</b> &times;</span>';}

// Sections génériques (même moteur, mêmes interactions partout).
function catCard(dim,extra){
  if(LIGHT)return lcard("cat",dim,extra);
  const idx=filtered(), a=countCat(idx,dim);
  return '<div class="card">'+denom(a.known,idx.length)+
    bars(a.rows,{filterKey:dim,isOn:r=>S[dim].has(r.key)})+(extra||'')+'</div>';
}
function rangeCard(dim){
  if(LIGHT)return lcard("rng",dim);
  const idx=filtered(), a=histoRows(idx,dim);
  return '<div class="card">'+denom(a.known,idx.length)+
    bars(a.rows,{filterKey:dim,isOn:r=>rangeOn(S[dim],r.k)})+'</div>';
}

// ---- Presets d'analyse (contexte / sujet) ------------------------------------
// Raccourcis de filtres, JAMAIS une regle codee dans les donnees : un preset pose
// une combinaison context/subject dans les filtres, ensuite combinable et comparable
// comme n'importe quel autre filtre. « Focale naturelle » = DECOUVERTE + GENERAL est
// le preset de reference, a comparer aux autres (LIBRE+ANIMAUX, SPECIALISEE+ANIMAUX...).
// Le PERIMETRE de pratique (boitiers possedes/exclus) n'est pas un filtre : on le garde.
function applyPreset(ctxLabel,subjLabel){
  const owned=new Set(S.camOwned), excl=new Set(S.camExcl);
  Object.assign(S,emptyFilters());
  S.camOwned=owned; S.camExcl=excl;
  if(ctxLabel){const k=D.dict.context?D.dict.context.indexOf(ctxLabel):-1; if(k>=0)S.ctx.add(k);}
  if(subjLabel){const k=D.dict.subject?D.dict.subject.indexOf(subjLabel):-1; if(k>=0)S.subj.add(k);}
  render();
}
function presetsBar(){
  const P=[
    ["Focale naturelle","DECOUVERTE","GENERAL"],
    ["Découverte","DECOUVERTE",""],
    ["Libre","LIBRE",""],
    ["Animalier spontané","LIBRE","ANIMAUX"],
    ["Animalier préparé","SPECIALISEE","ANIMAUX"],
    ["Événements","EVENEMENT",""],
    ["Spectacles","SPECTACLE",""],
    ["Missions","MISSION",""],
  ];
  const btns=P.map(p=>'<button class="btn preset" data-pctx="'+esc(p[1])+'" data-psubj="'+esc(p[2])+'">'+esc(p[0])+'</button>').join("");
  return '<div class="fg"><b>Analyses prêtes</b> '+btns+
    ' <button class="btn" id="presetclr">tout le périmètre</button>'+
    '<p class="note">Raccourcis de filtres (contexte / sujet), ensuite combinables avec boîtier, '+
    'focale, ISO… « Focale naturelle » = DECOUVERTE + GENERAL, à comparer aux autres pour voir '+
    'si une focale est une préférence générale ou liée à un sujet. Enregistrez une combinaison '+
    'comme « Vue » pour la retrouver.</p></div>';
}

// ---- Filtres actifs (périmètre séparé, groupés par dimension) -----------------
function filtersPanel(){
  chip._h={};
  // Vues enregistrées : mémoriser le jeu de filtres courant pour le réappliquer.
  const views=loadViews(); const vnames=Object.keys(views).sort();
  let vh='<div class="fg"><b>Vues enregistrées</b> '
    +'<select id="viewsel"><option value="">- choisir -</option>'
    +vnames.map(n=>'<option value="'+esc(n)+'">'+esc(n)+'</option>').join("")+'</select> '
    +'<button class="btn" id="viewapply">Appliquer</button> '
    +'<button class="btn" id="viewsave">Enregistrer la sélection actuelle…</button> '
    +'<button class="btn" id="viewdel">Supprimer</button>'
    +(vnames.length?'':' <span class="muted">aucune pour l’instant</span>')
    +'</div>';
  // Périmètre de pratique : boîtiers possédés (réglés dans l'onglet Configuration).
  const total=(D.dict.camera||[]).length;
  let per=vh+'<div class="fg"><b>Périmètre</b> ';
  if(S.camOwned.size)
    per+='mon matériel &middot; <b>'+fr(S.camOwned.size)+'</b> boîtier(s) possédé(s) sur '+fr(total)
        +' &middot; <a href="#" id="gotoconf">Configuration</a>';
  else
    per+='<span class="muted">tous les boîtiers (aucun matériel déclaré) &middot; </span><a href="#" id="gotoconf">choisir mes boîtiers</a>';
  // Rappel des exclusions héritées (config serveur / anciennes vues), s'il y en a.
  if(S.camExcl.size) per+=' &middot; <span class="muted">exclus&nbsp;: '+fr(S.camExcl.size)+'</span>';
  per+='</div>';

  // Filtres analytiques, groupés par dimension.
  const lines=[];
  const pad=m=>String(m).padStart(2,"0");
  for(const d of FDIMS){
    if(!S[d].size)continue;
    let vals=[...S[d]];
    if(d==="year"||d==="month")vals.sort((a,b)=>a-b);
    const cs=vals.map(k=>chip(DIMS[d].lab(k),null,()=>S[d].delete(k))).join("");
    lines.push('<div class="fg"><b>'+DIMS[d].label+'</b> '+cs+'</div>');
  }
  for(const d of RANGE_DIMS){
    if(!S[d].length)continue;
    const cs=S[d].map(r=>chip(r[2],null,()=>rmRange(S[d],r))).join("");
    lines.push('<div class="fg"><b>'+DIMS[d].label+'</b> '+cs+'</div>');
  }
  if(S.period.from!==null||S.period.to!==null)
    lines.push('<div class="fg"><b>Période</b> '+
      chip((S.period.from??"…")+"–"+(S.period.to??"…"),null,()=>{S.period={from:null,to:null};})+'</div>');

  let filt='<div class="fg" style="margin-top:.4rem"><b>Filtres actifs</b> ';
  if(!lines.length) filt+='<span class="muted">aucun - tout le périmètre</span></div>';
  else filt+='</div>'+lines.join("")+'<button class="btn" id="resetf">réinitialiser les filtres</button>';
  return '<section class="card">'+per+filt+'</section>';
}

// ---- Indicateurs -------------------------------------------------------------
function tiles(idx){
  if(LIGHT)return '<div id="eng-tiles"><p class="muted">calcul en cours&hellip;</p></div>';
  const c=D.cols; let minT=null,maxT=null,exifUsable=0,incomplete=0;
  const cams=new Set(),lenses=new Set(),focals=new Set();
  for(const i of idx){
    const t=c.taken_at[i]; if(t){if(minT===null||t<minT)minT=t; if(maxT===null||t>maxT)maxT=t;}
    if(c.camera[i]!==null)cams.add(c.camera[i]);
    if(c.lens[i]!==null)lenses.add(c.lens[i]);
    if(c.focal_length[i]!==null)focals.add(c.focal_length[i]);
    const hasExp=c.focal_length[i]!==null||c.aperture[i]!==null||c.iso[i]!==null;
    if(c.camera[i]!==null&&hasExp)exifUsable++;
    if(c.focal_length[i]===null||c.aperture[i]===null||c.iso[i]===null)incomplete++;
  }
  const period=(minT&&maxT)?(minT.slice(0,10)+" → "+maxT.slice(0,10)):"-";
  const t=(num,lab)=>'<div class="tile"><div class="number mono">'+num+'</div><div class="sub">'+lab+'</div></div>';
  return '<div class="grid">'+t(fr(idx.length),"Photos (périmètre courant)")+t(esc(period),"Période couverte")+
    t(fr(cams.size),"Boîtiers")+t(fr(lenses.size),"Objectifs")+t(fr(focals.size),"Focales distinctes")+
    t(fr(exifUsable),"EXIF exploitable")+t(fr(incomplete),"Métadonnées incomplètes")+'</div>';
}
function statTiles(idx){
  if(LIGHT)return "";   // rempli par le moteur (#eng-stat)
  const f=values(idx,"focal_length"),a=values(idx,"aperture"),s=values(idx,"iso"),sh=values(idx,"shutter_speed_s");
  const t=(num,lab,kn)=>'<div class="tile"><div class="number mono">'+num+'</div><div class="sub">'+lab+' &middot; '+fr(kn)+' conn.</div></div>';
  return '<div class="grid">'+
    t(f.length?Math.round(median(f))+" mm":"-","Focale médiane",f.length)+
    t(a.length?"f/"+fmtF(median(a),1):"-","Ouverture médiane",a.length)+
    t(s.length?fr(Math.round(median(s))):"-","ISO médian",s.length)+
    t(sh.length?fmtShutter(median(sh)):"-","Vitesse médiane",sh.length)+'</div>';
}
function cameraTimeline(idx){
  if(LIGHT)return '<p class="muted">calcul en cours&hellip;</p>';
  const c=D.cols; let y0=Infinity,y1=-Infinity; const per=new Map();
  for(const i of idx){const k=c.camera[i]; if(k===null)continue; const y=D.years[i];
    let e=per.get(k); if(!e){e={count:0,years:new Set(),min:null,max:null};per.set(k,e);}
    e.count++; const t=c.taken_at[i];
    if(t){if(e.min===null||t<e.min)e.min=t; if(e.max===null||t>e.max)e.max=t;}
    if(y!==null){e.years.add(y); if(y<y0)y0=y; if(y>y1)y1=y;}}
  if(!per.size||!isFinite(y0)) return timelineHtml(null);
  const rows=[...per.entries()].sort((a,b)=>b[1].count-a[1].count).map(([k,e])=>({name:D.dict.camera[k]||("#"+k),count:e.count,years:e.years,
    p:(e.min&&e.max)?(e.min.slice(0,7)+"→"+e.max.slice(0,7)):""}));
  return timelineHtml({y0,y1,rows});
}
// Le dessin de la chronologie, que les données viennent du calcul local ou du moteur.
function timelineHtml(t){
  if(!t) return '<p class="muted">aucune donn&eacute;e datée</p>';
  const {y0,y1,rows}=t;
  let head='<div class="row"><span class="lab muted">bo&icirc;tier</span><span class="tl">';
  for(let y=y0;y<=y1;y++)head+='<span style="background:transparent;color:var(--muted);font-size:.6rem;text-align:center">'+("'"+String(y).slice(2))+'</span>';
  head+='</span><span class="val muted">photos</span></div>';
  const body=rows.map(e=>{let cells="";for(let y=y0;y<=y1;y++)cells+='<span class="'+(e.years.has(y)?"u":"")+'" title="'+y+'"></span>';
    return '<div class="row"><span class="lab" title="'+esc(e.name)+'">'+esc(e.name)+'</span><span class="tl">'+cells+
      '</span><span class="val mono">'+fr(e.count)+'</span></div><div class="note" style="margin-left:9.6rem">'+esc(e.p)+'</div>';}).join("");
  return head+body;
}

// ---- Matrice analytique (croisement libre X × Y × mesure) --------------------
const MEASURES={count:"Nombre de photos",medfocal:"Focale médiane (mm)",medaperture:"Ouverture médiane",
  mediso:"ISO médian",medshutter:"Vitesse médiane",avgrate:"Note moyenne",edrate:"Taux de retouche"};
const MX_DIMS=["cam","lens","type","folder","ctx","subj","year","month","focal","aperture","iso","shutter","rate","rej","pick","edit","src","mode","style"];
const LIB_MX=["rate","rej","pick","edit","src"], LIB_MEASURES=["avgrate","edrate"];
// Étiquette de bucket d'une photo pour une dimension (null si non classable).
function bucketLabel(dim,i){
  const D_=DIMS[dim];
  if(D_.kind==="cat"){const k=D_.key(i);return (k===null||k===undefined)?null:D_.lab(k);}
  const v=D.cols[D_.col][i]; if(v===null||v===undefined)return null;
  const rs=D_.ranges(); for(const r of rs)if(v>=r[0]&&v<=r[1])return r[2]; return null;
}
// Ordre d'affichage des étiquettes d'une dimension.
function orderLabels(dim,set){
  const D_=DIMS[dim], arr=[...set];
  if(dim==="year"||dim==="month")return arr.sort((a,b)=>(+a)-(+b));
  if(D_.kind==="range"){const order=D_.ranges().map(r=>r[2]);return arr.sort((a,b)=>order.indexOf(a)-order.indexOf(b));}
  return arr.sort((a,b)=>String(a).localeCompare(String(b)));
}
function measureVal(idx,measure){
  if(!idx.length)return "";
  if(measure==="count")return fr(idx.length);
  if(measure==="medfocal"){const m=median(values(idx,"focal_length"));return m===null?"-":Math.round(m)+"";}
  if(measure==="medaperture"){const m=median(values(idx,"aperture"));return m===null?"-":"f/"+fmtF(m,1);}
  if(measure==="mediso"){const m=median(values(idx,"iso"));return m===null?"-":fr(Math.round(m));}
  if(measure==="medshutter"){const m=median(values(idx,"shutter_speed_s"));return fmtShutter(m);}
  if(measure==="avgrate"){const r=values(idx,"rating");return r.length?(r.reduce((a,b)=>a+b,0)/r.length).toFixed(1)+" ★":"-";}
  if(measure==="edrate"){const e=values(idx,"edited_any");return e.length?Math.round(e.filter(x=>x).length*100/e.length)+" %":"-";}
  return "";
}
function matrixBlock(){
  const mxd=MX_DIMS.filter(d=>(D.lib||!LIB_MX.includes(d))&&(D.hasMode||(d!=="mode"&&d!=="style")));
  const opts=(cur)=>mxd.map(d=>'<option value="'+d+'"'+(cur===d?" selected":"")+'>'+DIMS[d].label+'</option>').join("");
  const mopts=Object.keys(MEASURES).filter(k=>MEASURES[k]&&(D.lib||!LIB_MEASURES.includes(k))).map(k=>'<option value="'+k+'"'+(MX.measure===k?" selected":"")+'>'+MEASURES[k]+'</option>').join("");
  let h='<div class="controls"><label class="muted">Lignes</label><select id="mxrow">'+opts(MX.row)+'</select>'+
    '<label class="muted">Colonnes</label><select id="mxcol">'+opts(MX.col)+'</select>'+
    '<label class="muted">Mesure</label><select id="mxmea">'+mopts+'</select></div>';
  if(MX.row===MX.col){h+='<p class="note">Choisir deux dimensions différentes.</p>';return h;}
  if(LIGHT)return h+'<div id="eng-mx"><p class="muted">calcul en cours&hellip;</p></div>';
  const idx=filtered();
  const rowSet=new Set(),colSet=new Set(),cell=new Map();
  for(const i of idx){
    const r=bucketLabel(MX.row,i), c=bucketLabel(MX.col,i);
    if(r===null||c===null)continue;
    rowSet.add(r);colSet.add(c);
    const key=r+""+c; let arr=cell.get(key); if(!arr){arr=[];cell.set(key,arr);} arr.push(i);
  }
  if(!rowSet.size){h+='<div id="eng-mx"><p class="muted">aucune donn&eacute;e pour ce croisement</p></div>';return h;}
  const rows=orderLabels(MX.row,rowSet), colsL=orderLabels(MX.col,colSet);
  const cap=40;   // garde-fou d'affichage
  const rowsC=rows.slice(0,cap), colsC=colsL.slice(0,cap);
  let t='<div class="mx"><table><tr><th class="h">'+esc(DIMS[MX.row].label)+' \\ '+esc(DIMS[MX.col].label)+'</th>';
  for(const c of colsC)t+='<th class="n">'+esc(c)+'</th>';
  t+='</tr>';
  for(const r of rowsC){
    t+='<tr><td class="h">'+esc(r)+'</td>';
    for(const c of colsC){const arr=cell.get(r+""+c)||[];t+='<td class="n">'+(arr.length?measureVal(arr,MX.measure):'·')+'</td>';}
    t+='</tr>';
  }
  t+='</table></div>';
  if(rows.length>cap||colsL.length>cap)t+='<p class="note">Affichage limité à '+cap+' lignes/colonnes ; affinez les filtres.</p>';
  return h+'<div id="eng-mx">'+t+'</div>';
}

// ---- Comparaison par groupes de filtres --------------------------------------
function snapFilters(){return {cam:new Set(S.cam),lens:new Set(S.lens),type:new Set(S.type),folder:new Set(S.folder),
  ctx:new Set(S.ctx),subj:new Set(S.subj),
  rate:new Set(S.rate),rej:new Set(S.rej),pick:new Set(S.pick),edit:new Set(S.edit),src:new Set(S.src),lbl:new Set(S.lbl),kw:new Set(S.kw),mode:new Set(S.mode),style:new Set(S.style),place:new Set(S.place),
  year:new Set(S.year),month:new Set(S.month),focal:S.focal.map(r=>r.slice()),aperture:S.aperture.map(r=>r.slice()),
  iso:S.iso.map(r=>r.slice()),shutter:S.shutter.map(r=>r.slice()),period:{...S.period},camExcl:new Set(S.camExcl),camOwned:new Set(S.camOwned)};}
function describeFilters(F){
  const parts=[];
  for(const d of FDIMS)if(F[d].size)parts.push(DIMS[d].label+": "+[...F[d]].map(k=>DIMS[d].lab(k)).join("/"));
  for(const d of RANGE_DIMS)if(F[d].length)parts.push(DIMS[d].label+": "+F[d].map(r=>r[2]).join("/"));
  if(F.period.from!==null||F.period.to!==null)parts.push("Période: "+(F.period.from??"…")+"–"+(F.period.to??"…"));
  return parts.length?parts.join(" · "):"tout le périmètre";
}
function groupMetrics(F){
  const idx=filteredWith(F);
  const f=values(idx,"focal_length"),a=values(idx,"aperture"),s=values(idx,"iso"),sh=values(idx,"shutter_speed_s");
  return {n:idx.length,
    mf:f.length?Math.round(median(f))+" mm":"-", ma:a.length?"f/"+fmtF(median(a),1):"-",
    mi:s.length?fr(Math.round(median(s))):"-", ms:sh.length?fmtShutter(median(sh)):"-",
    tf:topFocals(idx,3).map(x=>x.label).join(", ")||"-", tl:topLenses(idx,3)};
}
// Lignes « bibliothèque » d'un tableau A/B (comparaison rapide ET groupes de filtres) : même
// calcul, mêmes dénominateurs. Une valeur inconnue n'entre jamais dans un taux ni dans une
// moyenne ; le nombre de photos connues est affiché à côté de chaque chiffre.
function libCompareRows(iA,iB){
  if(!D.lib) return "";
  const a=libStats(iA), b=libStats(iB);
  const r=(l,x,y)=>'<tr><td class="muted">'+l+'</td><td>'+x+'</td><td>'+y+'</td></tr>';
  const avg=s=>s.avg===null?"-":s.avg.toFixed(1).replace(".",",")+" ★ ("+fr(s.rated)+" notées)";
  const rate=(n,k)=>pctOf(n,k)+(k?" ("+fr(k)+" conn.)":"");
  const top=(idx,dim)=>countCat(idx,dim).rows.slice(0,3).map(x=>x.label+" ("+fr(x.count)+")").join(", ")||"-";
  return r("Note moyenne",avg(a),avg(b))+
    r("Retouchées",rate(a.ed,a.edK),rate(b.ed,b.edK))+
    r("Rejetées",rate(a.rej,a.rejK),rate(b.rej,b.rejK))+
    r("Retenues",rate(a.pick,a.pickK),rate(b.pick,b.pickK))+
    r("Avec mot-clé",rate(a.kwN,a.kwK),rate(b.kwN,b.kwK))+
    r("Étiquettes les plus fréquentes",top(iA,"lbl"),top(iB,"lbl"))+
    r("Mots-clés les plus utilisés",top(iA,"kw"),top(iB,"kw"))+
    r("Logiciels",top(iA,"src"),top(iB,"src"));
}
function grpTable(A,B,lib){
  const r=(lab,x,y)=>'<tr><td class="muted">'+lab+'</td><td>'+x+'</td><td>'+y+'</td></tr>';
  return '<table><tr><th></th><th class="A">Groupe A</th><th class="B">Groupe B</th></tr>'+
    r("Photos",fr(A.n),fr(B.n))+r("Focale médiane",A.mf,B.mf)+r("Ouverture médiane",A.ma,B.ma)+
    r("ISO médian",A.mi,B.mi)+r("Vitesse médiane",A.ms,B.ms)+r("Top focales",A.tf,B.tf)+
    r("Objectifs les plus utilisés",A.tl,B.tl)+(lib!==undefined?lib:libCompareRows(filteredWith(GRP.a),filteredWith(GRP.b)))+'</table>';
}
function groupsBlock(){
  let h='<div class="controls"><button class="btn" id="capA">capturer les filtres → Groupe A</button>'+
    '<button class="btn" id="capB">→ Groupe B</button><button class="btn" id="capClr">vider</button></div>';
  h+='<div class="cmp"><p class="note"><span class="A">■</span> A&nbsp;: '+(GRP.a?esc(describeFilters(GRP.a)):"<span class='muted'>non défini</span>")+
     '<br><span class="B">■</span> B&nbsp;: '+(GRP.b?esc(describeFilters(GRP.b)):"<span class='muted'>non défini</span>")+'</p></div>';
  if(GRP.a&&GRP.b&&LIGHT){
    h+='<div id="eng-grp"><p class="muted">calcul en cours&hellip;</p></div>';
  } else if(GRP.a&&GRP.b){
    const A=groupMetrics(GRP.a),B=groupMetrics(GRP.b);
    const r=(lab,x,y)=>'<tr><td class="muted">'+lab+'</td><td>'+x+'</td><td>'+y+'</td></tr>';
    h+='<div id="eng-grp">'+grpTable(A,B)+'</div>';
  } else h+='<p class="note">Construisez un sous-ensemble avec les filtres, capturez-le comme Groupe A, changez les filtres, capturez le Groupe B.</p>';
  return h;
}

// ---- Comparaison rapide (une dimension, A vs B) ------------------------------
function quickDims(){
  return [["year","année"],["cam","boîtier"],["lens","objectif"],["ctx","contexte"],["subj","sujet"]]
    .concat(D.lib?[["src","logiciel"],["edit","retouche"],["rate","note"]]:[]);
}
function quickCompare(idx){
  // Années, matériel, contexte et sujet photographiques ; avec la bibliothèque, aussi le logiciel,
  // l'état de retouche et la note (« mes photos à 5 étoiles contre celles à 3 »).
  if(LIGHT)return '<div id="eng-qc"><p class="muted">calcul en cours&hellip;</p></div>';
  const dims=quickDims();
  const valuesFor=dim=>{const set=new Map();
    for(const i of idx){let v=null,lab=null;
      if(dim==="year"){v=D.years[i];lab=v;}else{v=DIMS[dim].key(i);lab=v===null?null:DIMS[dim].lab(v);}
      if(v===null||v===undefined)continue;set.set(String(v),lab);}
    return [...set.entries()].sort((a,b)=>String(a[1]).localeCompare(String(b[1])));};
  let h='<div class="controls"><label class="muted">Comparer par</label><select id="qcd"><option value="">-</option>'+
    dims.map(d=>'<option value="'+d[0]+'"'+(QC.dim===d[0]?" selected":"")+'>'+d[1]+'</option>').join("")+'</select>';
  if(QC.dim){const vals=valuesFor(QC.dim);
    const sel=(id,cur)=>'<select id="'+id+'"><option value="">-</option>'+
      vals.map(v=>'<option value="'+esc(v[0])+'"'+(cur===v[0]?" selected":"")+'>'+esc(v[1])+'</option>').join("")+'</select>';
    h+='<span class="A">A</span>'+sel("qca",QC.a)+'<span class="B">B</span>'+sel("qcb",QC.b);}
  h+='</div>';
  if(QC.dim&&QC.a&&QC.b){
    const pick=val=>idx.filter(i=>{if(QC.dim==="year")return String(D.years[i])===val;const k=DIMS[QC.dim].key(i);return k!==null&&String(k)===val;});
    const A=pick(QC.a),B=pick(QC.b);
    const labOf=v=>QC.dim==="year"?v:DIMS[QC.dim].lab(+v);
    const met=idx2=>{const f=values(idx2,"focal_length"),a=values(idx2,"aperture"),s=values(idx2,"iso"),sh=values(idx2,"shutter_speed_s");
      return {n:idx2.length,mf:f.length?Math.round(median(f))+" mm":"-",ma:a.length?"f/"+fmtF(median(a),1):"-",
        mi:s.length?fr(Math.round(median(s))):"-",ms:sh.length?fmtShutter(median(sh)):"-",tf:topFocals(idx2,3).map(x=>x.label).join(", ")||"-"};};
    const mA=met(A),mB=met(B),r=(l,x,y)=>'<tr><td class="muted">'+l+'</td><td>'+x+'</td><td>'+y+'</td></tr>';
    h+='<table><tr><th></th><th class="A">'+esc(labOf(QC.a))+'</th><th class="B">'+esc(labOf(QC.b))+'</th></tr>'+
      r("Photos",fr(mA.n),fr(mB.n))+r("Focale médiane",mA.mf,mB.mf)+r("Ouverture médiane",mA.ma,mB.ma)+
      r("ISO médian",mA.mi,mB.mi)+r("Vitesse médiane",mA.ms,mB.ms)+r("Top focales",mA.tf,mB.tf)+libCompareRows(A,B)+'</table>';
  }
  return h;
}
const QC={dim:null,a:null,b:null};

// ---- Onglet Configuration ----------------------------------------------------
// Boîtiers POSSÉDÉS : choix explicite de son matériel. Paramètre rarement touché, donc
// hors de la page d'exploration. La liste est une vraie liste de cases (pas un <select
// multiple> qui « remonte » au clic) dans un conteneur défilable : cocher une case ne
// re-rend PAS le panneau (le défilement reste en place), on met juste à jour l'état, la
// persistance et le compteur.
// ---- Indexation automatique de morfPhoto : cadence réglable, ou coupée --------------
// Le réglage vit dans morfPhoto (son dossier d'état : valable sur tout système où il tourne) ;
// la page le lit et l'écrit par le relais /photo/settings, elle n'en garde rien.
function watchSection(){
  return '<section class="card"><h2>Indexation automatique</h2>'+
    '<p class="muted">Cadence à laquelle morfPhoto repasse sur les dossiers suivis pour garder le catalogue à jour. '+
    'Une passe ne relit que ce qui a changé. Désactivée, l\'indexation ne se fait qu\'à la demande (PhotoHub).</p>'+
    '<div id="idxset"><p class="muted">lecture du réglage&hellip;</p></div></section>';
}
const WATCH_PRESETS=[[0,"Désactivée (à la demande seulement)"],[900000,"Toutes les 15 minutes"],[1800000,"Toutes les 30 minutes"],
  [3600000,"Toutes les heures"],[21600000,"Toutes les 6 heures"],[86400000,"Une fois par jour"]];
function watchEvery(ms){
  if(!(ms>0))return "désactivée";
  if(ms%86400000===0)return ms===86400000?"une fois par jour":"tous les "+(ms/86400000)+" jours";
  if(ms%3600000===0)return "toutes les "+(ms/3600000)+" h";
  return "toutes les "+Math.round(ms/60000)+" min";
}
function loadWatch(){
  const box=document.getElementById("idxset"); if(!box)return;
  fetch("/photo/settings"+engineSource()).then(r=>r.json()).then(d=>{
    const w=d&&d.watch; if(!w)throw new Error(d&&d.error||"réponse inattendue");
    const el=document.getElementById("idxset"); if(!el)return;
    const cur=w.interval_ms||0, minM=Math.round((w.min_ms||60000)/60000), maxM=Math.round((w.max_ms||604800000)/60000);
    const known=WATCH_PRESETS.some(p=>p[0]===cur);
    const opts=WATCH_PRESETS.map(p=>'<option value="'+p[0]+'"'+(known&&p[0]===cur?" selected":"")+'>'+p[1]+'</option>').join("")+
      '<option value="custom"'+(known?"":" selected")+'>Personnalisée…</option>'+
      '<option value="config">Valeur de la configuration du serveur ('+watchEvery(w.config_interval_ms)+')</option>';
    el.innerHTML='<div class="controls"><select id="idxsel">'+opts+'</select>'+
      '<span id="idxcust"'+(known?' style="display:none"':'')+'><input type="number" id="idxmin" min="'+minM+'" max="'+maxM+'" value="'+(cur>0?Math.round(cur/60000):60)+'" style="width:6rem"> min</span>'+
      '<button class="btn" id="idxsave">Appliquer</button></div>'+
      '<p class="muted" id="idxmsg">Actuellement : <b>'+watchEvery(cur)+'</b> ('+(w.overridden?"réglage fait depuis la page ou PhotoHub":"configuration du serveur")+').</p>';
    const sel=document.getElementById("idxsel");
    sel.addEventListener("change",()=>{document.getElementById("idxcust").style.display=sel.value==="custom"?"":"none";});
    document.getElementById("idxsave").addEventListener("click",()=>{
      let ms; if(sel.value==="config")ms=null; else if(sel.value==="custom")ms=Math.round(+document.getElementById("idxmin").value*60000); else ms=+sel.value;
      fetch("/photo/settings"+engineSource(),{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({watch:{interval_ms:ms}})})
        .then(r=>r.json()).then(x=>{
          if(x&&x.watch){loadWatch();return;}
          const m=document.getElementById("idxmsg"); if(m)m.textContent="Refusé : "+(x&&(x.detail||x.error)||"réponse inattendue");
        }).catch(e=>{const m=document.getElementById("idxmsg"); if(m)m.textContent="Échec : "+e;});
    });
  }).catch(e=>{const el=document.getElementById("idxset"); if(el)el.innerHTML='<p class="muted">Réglage indisponible ('+esc(e&&e.message||e)+'). Il demande morfPhoto 0.30.0 ou plus.</p>';});
}
function configPanel(){
  const cams=(D.dict.camera||[]).slice().sort((a,b)=>String(a).localeCompare(String(b)));
  let h=watchSection();
  h+='<section class="card"><h2>Boîtiers possédés</h2>'
    +'<p class="muted">Cochez le matériel que vous possédez réellement. Les analyses ne '
    +'compteront alors que vos boîtiers ; les autres (smartphone, boîtier emprunté à un '
    +'mariage, photos d\'autres photographes…) sont écartés. <b>Aucune coche = tous les '
    +'boîtiers</b> (pas de filtre). Réglage mémorisé et enregistré dans les vues.</p>';
  if(!cams.length){
    h+='<p class="muted">Aucun boîtier dans le corpus courant.</p>';
    h+=coherencePanel();
    h+='</section>';
    return h;
  }
  h+='<div class="controls"><button class="btn" id="ownall">Tout cocher</button>'
    +'<button class="btn" id="ownnone">Tout décocher</button>'
    +'<button class="btn" id="ownsavebtn">Enregistrer</button>'
    +'<button class="btn" id="ownreload">Recharger</button>'
    +'<span class="muted" id="owncount"></span></div>';
  h+='<p class="muted" id="ownsave">Cochez, puis Enregistrer : la sélection est rappelée au prochain chargement, sur n\'importe quel navigateur.</p>';
  h+='<div class="ownlist" id="ownlist">'
    +cams.map(c=>'<label><input type="checkbox" data-cam="'+esc(c)+'"'
      +(S.camOwned.has(c)?" checked":"")+'>'+esc(c)+'</label>').join("")
    +'</div>';
  h+='<p class="muted">Astuce&nbsp;: une fois vos boîtiers cochés et enregistrés, vous pouvez encore les modifier ici, puis ré-enregistrer.</p>';
  h+=coherencePanel();
  h+='</section>';
  return h;
}
function coherencePanel(){
  const srcs=D.sources||[];
  const rows=[];
  srcs.forEach(s=>{
    const key=prettyHost({host:s.host,url:s.url,local:!!s.local});
    const i=rows.findIndex(x=>x.key===key);
    if(i<0) rows.push({key,s});
  });
  let h='<h2>Cohérence PhotoHub / analyse</h2>'
    +'<p class="muted">PhotoHub (morfPhoto) expose plusieurs compteurs. L\'analyse lit l\'export compact <code>dataset</code>. '
    +'Un écart entre « liste » et « dataset » vient de morfPhoto ; un dataset plus petit que PhotoHub signalait souvent un timeout trop court côté analyse.</p>';
  if(!rows.length){
    h+='<p class="muted">Ouvrez cette page avec au moins un poste coché pour comparer les compteurs.</p>';
    return h;
  }
  h+='<table><tr><th>Poste</th><th>Liste PhotoHub</th><th>Résumé (présents)</th><th>Export dataset</th><th>Gardées ici</th></tr>';
  rows.forEach(r=>{
    const s=r.s;
    const warn=(a,b)=> (a>=0&&b>=0&&a!==b)?' class="A"':'';
    h+='<tr><td>'+esc(r.key)+'</td>'
      +'<td'+warn(s.list_total,s.count)+'>'+fmtCount(s.list_total)+'</td>'
      +'<td'+warn(s.files_present,s.count)+'>'+fmtCount(s.files_present)+'</td>'
      +'<td>'+fmtCount(s.count)+'</td>'
      +'<td>'+fmtCount(s.kept)+'</td></tr>';
  });
  h+='</table>';
  if(D.duplicates) h+='<p class="muted">'+fr(D.duplicates)+' doublon(s) écarté(s) entre postes.</p>';
  h+='<p class="muted">Photos dans l\'analyse courante&nbsp;: <b>'+fr(D.n)+'</b>.</p>';
  return h;
}
function fmtCount(v){return (v===undefined||v===null||v<0)?"-":fr(v);}
function ownCountText(){
  const total=(D.dict.camera||[]).length;
  return S.camOwned.size? (fr(S.camOwned.size)+' / '+fr(total)+' boîtier(s) possédé(s)')
                        : ('0 coché - tous les boîtiers comptent ('+fr(total)+')');
}
function wireConfig(){
  loadWatch();
  const el=$("#owncount"); if(el)el.textContent=ownCountText();
  const list=$("#ownlist");
  if(list) list.addEventListener("change",e=>{
    const cb=e.target.closest("input[type=checkbox]"); if(!cb)return;
    const name=cb.getAttribute("data-cam");
    if(cb.checked)S.camOwned.add(name); else S.camOwned.delete(name);
    saveOwned(S.camOwned,false);
    const c=$("#owncount"); if(c)c.textContent=ownCountText();   // pas de re-render : défilement conservé
  });
  const cams=(D.dict.camera||[]);
  on("ownall","click",()=>{S.camOwned=new Set(cams);saveOwned(S.camOwned,false);render();});
  on("ownnone","click",()=>{S.camOwned=new Set();saveOwned(S.camOwned,false);render();});
  on("ownsavebtn","click",()=>saveOwned(S.camOwned,true));
  on("ownreload","click",()=>reloadPractice());
}

// ---- Rendu principal ---------------------------------------------------------
// État déplié/replié des sections, conservé d'un render() à l'autre. Sans cela,
// toute interaction interne (changer un croisement, cliquer une barre dans les
// réglages...) reconstruit #app et refermerait la section qu'on est en train de
// consulter. La clé est le titre de la section (unique). `open` reste la valeur
// par défaut au tout premier rendu, tant que l'utilisateur n'a rien basculé.
let SEC_OPEN={};
// Section repliable : titre cliquable + corps. `open` = dépliée d'emblée.
function sec(title,inner,open){
  const isOpen=(title in SEC_OPEN)?SEC_OPEN[title]:open;
  return '<details class="sec" data-sec="'+esc(title)+'"'+(isOpen?' open':'')+'><summary>'+title+'</summary>'+
    '<div class="secbody">'+inner+'</div></details>';
}
function render(){
  // Mémoriser l'état des sections encore présentes avant de reconstruire #app.
  document.querySelectorAll("#app details.sec").forEach(d=>{SEC_OPEN[d.getAttribute("data-sec")]=d.open;});
  if(TAB==="config"){ $("#app").innerHTML=configPanel(); wireConfig(); return; }
  if(TAB==="library"&&D.lib){ $("#app").innerHTML=libraryPanel(); wire(); engineOverlay(); return; }
  if(TAB==="profile"||TAB==="quality"){ engineTab(TAB); return; }
  const idx=LIGHT?null:filtered();
  let h="";
  h+=filtersPanel();

  // Lecture progressive : l'essentiel est ouvert, l'avancé replié. Un non-initié voit
  // d'abord la vue d'ensemble, le temporel et le matériel ; les réglages fins et les
  // analyses croisées ne se déplient que si on les demande.
  h+=sec("Vue d'ensemble",
      tiles(idx)+'<h3>Tendances (médianes)</h3><div id="eng-stat">'+statTiles(idx)+'</div>', true);

  h+=sec("Contexte et sujet",
      presetsBar()+
      '<div class="cols"><div><h3>Contexte</h3>'+catCard("ctx")+'</div>'+
      '<div><h3>Sujet</h3>'+catCard("subj")+'</div></div>', true);

  h+=sec("Quand - années et mois",
      '<div class="cols"><div><h3>Par année</h3>'+catCard("year",
        '<div class="controls" style="margin-top:.5rem"><label class="muted">Période</label>'+
        '<input type="number" id="pfrom" placeholder="de" value="'+(S.period.from??"")+'">'+
        '<input type="number" id="pto" placeholder="à" value="'+(S.period.to??"")+'">'+
        '<button class="btn" id="pset">appliquer</button><button class="btn" id="pclr">effacer</button></div>')+'</div>'+
      '<div><h3>Par mois</h3>'+catCard("month")+'</div></div>', true);

  h+=sec("Avec quoi - matériel",
      '<div class="cols"><div><h3>Boîtiers</h3>'+catCard("cam")+'</div>'+
      '<div><h3>Objectifs</h3>'+catCard("lens",
        (S.lens.size?(LIGHT?'<p class="note" id="eng-lcam"></p>':'<p class="note">Boîtiers associés&nbsp;: '+esc(countCat(idx,"cam").rows.map(r=>r.label+" ("+r.count+")").join(", ")||"-")+'</p>'):''))+'</div></div>'+
      '<h3>Boîtiers - chronologie</h3><div class="card" id="eng-tl">'+cameraTimeline(idx)+'</div>', true);

  if(D.gps)h+=sec("Où - lieux",mapPanel(),false);

  h+=sec("Réglages - focales, ISO, ouvertures, vitesses",
      '<div class="cols"><div><h3>Focales usuelles</h3>'+rangeCard("focal")+'</div>'+
      '<div><h3>Focales - détail (top)</h3><div class="card">'+
        (LIGHT?'<div id="eng-tf"><p class="muted">calcul en cours&hellip;</p></div>':bars(topFocals(idx,12),{filterKey:"focal",isOn:r=>rangeOn(S.focal,r.k)}))+
        '<p class="note">Focales exactes (au mm) les plus fréquentes.</p></div></div></div>'+
      '<div class="cols"><div><h3>Sensibilité ISO</h3>'+rangeCard("iso")+'</div>'+
      '<div><h3>Ouvertures</h3>'+rangeCard("aperture")+'</div></div>'+
      '<div class="cols"><div><h3>Vitesses d\'obturation</h3>'+rangeCard("shutter")+'</div>'+
      '<div><h3>Type de fichier</h3>'+catCard("type")+'</div></div>'+
      (D.hasMode?'<div class="cols"><div><h3>Mode d\'exposition</h3>'+catCard("mode")+'</div>'+
        '<div><h3>Style d\'image</h3>'+catCard("style")+'</div></div>':''), false);

  h+=sec("Analyses croisées",
      '<h3>Matrice analytique</h3><div class="card">'+matrixBlock()+'</div>'+
      '<h3>Comparaison rapide (une dimension)</h3><div class="card cmp">'+quickCompare(idx)+'</div>'+
      '<h3>Comparaison de groupes de filtres</h3><div class="card cmp">'+groupsBlock()+'</div>', false);

  h+=sec("Dossiers", catCard("folder"), false);

  h+='<div class="card"><button class="btn" id="reload">recharger les données</button>'+
     '<div class="denom">'+(D.fetched?('actualisé '+esc(D.fetched)):'')+'<br>source&nbsp;: '+esc(D.source||"")+'</div></div>';

  $("#app").innerHTML=h;
  wire();
  engineOverlay();
}

// ---- Lieux : carte de chaleur sans fond de carte -------------------------------
// La position vient de morfPhoto (EXIF du fichier, à défaut un sidecar). On regroupe les photos
// en cases d'une grille géographique ; une case est un filtre comme les autres (dimension
// « Lieu »), donc un clic sur la carte filtre TOUTE la page. Aucun fond de carte n'est chargé :
// la page ne contacte aucun serveur extérieur, les positions de la photothèque restent ici.
let PLACE_STEP=0.1;
function placeDigits(){return PLACE_STEP>=1?0:(PLACE_STEP>=0.1?1:2);}
function fmtDeg(v,pos,neg){return Math.abs(v).toFixed(placeDigits()).replace(".",",")+"° "+(v>=0?pos:neg);}
function placeLab(k){const p=String(k).split(",");return fmtDeg(+p[0]*PLACE_STEP,"N","S")+" · "+fmtDeg(+p[1]*PLACE_STEP,"E","O");}   // coin sud-ouest de la case
function computePlaces(){
  const la=D.cols.latitude, lo=D.cols.longitude; D.placeKeys=null;
  if(!la||!lo)return;
  const out=new Array(D.n);
  for(let i=0;i<D.n;i++){const a=la[i],b=lo[i];
    out[i]=(a===null||a===undefined||b===null||b===undefined)?null:(Math.floor(a/PLACE_STEP)+","+Math.floor(b/PLACE_STEP));}
  D.placeKeys=out;
}
// Photos du périmètre SANS le filtre de lieu : les autres cases restent visibles pour en choisir plusieurs.
function mapIdx(){const F=snapFilters();F.place=new Set();return filteredWith(F);}
function mapCells(idx){if(LIGHT)return (MAPENG&&MAPENG.sig===mapSig())?MAPENG.cells:new Map();if(MAPENG&&MAPENG.sig===mapSig())return MAPENG.cells;const m=new Map();for(const i of idx){const k=D.placeKeys?D.placeKeys[i]:null;if(k===null||k===undefined)continue;m.set(k,(m.get(k)||0)+1);}return m;}
let MAPST=null, MAPENG=null;   // MAPENG : cases calculées par le moteur pour la requête courante
function mapSig(){const F=snapFilters();F.place=new Set();return JSON.stringify([PLACE_STEP,engineQuery(F)]);}
// Contours des pays (Natural Earth 1:110m, embarqués dans le service) : le fond de la carte, sans aucun
// appel extérieur. Grossier à dessein (dizaines de km d'erreur) : il situe les amas, il ne cadastre rien.
let OUTLINE=null, OUTLINE_REQ=false;
function loadOutline(){
  if(OUTLINE||OUTLINE_REQ)return; OUTLINE_REQ=true;
  fetch("/photo/outline.json").then(r=>r.json()).then(rings=>{
    OUTLINE=rings.map(r=>{let a=1e9,b=-1e9,c=1e9,d=-1e9;
      for(let i=0;i<r.length;i+=2){a=Math.min(a,r[i]);b=Math.max(b,r[i]);c=Math.min(c,r[i+1]);d=Math.max(d,r[i+1]);}
      return {p:r,lon0:a,lon1:b,lat0:c,lat1:d};});
    if(document.getElementById("map"))drawMap();
  }).catch(()=>{OUTLINE=[];});
}
function drawOutline(ctx,X,Y,W,H,pad,lat0,lat1,lon0,lon1,color){
  if(!OUTLINE)return;
  ctx.save(); ctx.beginPath(); ctx.rect(pad,pad,W-2*pad,H-2*pad); ctx.clip();
  ctx.strokeStyle=color; ctx.lineWidth=1;
  for(const r of OUTLINE){
    if(r.lon1<lon0||r.lon0>lon1||r.lat1<lat0||r.lat0>lat1)continue;   // contour hors de la vue
    ctx.beginPath(); ctx.moveTo(X(r.p[0]),Y(r.p[1]));
    for(let i=2;i<r.p.length;i+=2)ctx.lineTo(X(r.p[i]),Y(r.p[i+1]));
    ctx.stroke();
  }
  ctx.restore();
}
function topPlaces(rows){return bars(rows.slice(0,12),{filterKey:"place",isOn:r=>S.place.has(r.key)});}
function mapPanel(){
  if(LIGHT){
    const steps=[[1,"1° (≈ 110 km)"],[0.1,"0,1° (≈ 11 km)"],[0.01,"0,01° (≈ 1 km)"]];
    const sel=steps.map(s=>'<option value="'+s[0]+'"'+(s[0]===PLACE_STEP?" selected":"")+'>'+s[1]+'</option>').join("");
    return '<div class="controls"><label class="muted">Taille des cases</label><select id="mapstep">'+sel+'</select>'+
      (S.place.size?'<button class="btn" id="mapclr">effacer le lieu</button>':'')+'</div>'+
      '<div id="eng-mden"></div><canvas id="map" width="900" height="380" style="display:none"></canvas>'+
      '<p class="muted" id="eng-mnone" style="display:none">aucune photo géolocalisée dans ce périmètre</p>'+
      '<div class="note" id="mapinfo">Un clic sur une case filtre toute la page sur ce lieu ; plusieurs cases se cumulent.</div>'+
      '<h3>Lieux les plus photographiés</h3><div class="card" id="eng-top"><p class="muted">calcul en cours&hellip;</p></div>'+
      '<p class="note">Carte de chaleur avec un fond de contours de pays embarqué (grossier : il situe, il ne cadastre pas) : aucune image n\'est chargée depuis l\'extérieur. '+
      'La position vient du fichier (EXIF) ou, à défaut, d\'un sidecar. Une case est désignée par son coin sud-ouest.</p>';
  }
  const idx=mapIdx(), cells=mapCells(idx); let located=0; cells.forEach(v=>{located+=v;});
  const steps=[[1,"1° (≈ 110 km)"],[0.1,"0,1° (≈ 11 km)"],[0.01,"0,01° (≈ 1 km)"]];
  const sel=steps.map(s=>'<option value="'+s[0]+'"'+(s[0]===PLACE_STEP?" selected":"")+'>'+s[1]+'</option>').join("");
  const top=countCat(idx,"place");
  return '<div class="controls"><label class="muted">Taille des cases</label><select id="mapstep">'+sel+'</select>'+
    (S.place.size?'<button class="btn" id="mapclr">effacer le lieu</button>':'')+'</div>'+
    denom(located,idx.length)+
    (cells.size?'<canvas id="map" width="900" height="380"></canvas>':'<p class="muted">aucune photo géolocalisée dans ce périmètre</p>')+
    '<div class="note" id="mapinfo">Un clic sur une case filtre toute la page sur ce lieu ; plusieurs cases se cumulent.</div>'+
    '<h3>Lieux les plus photographiés</h3><div class="card" id="eng-top">'+topPlaces(top.rows)+'</div>'+
    '<p class="note">Carte de chaleur avec un fond de contours de pays embarqué (grossier : il situe, il ne cadastre pas) : aucune image n\'est chargée depuis l\'extérieur. '+
    'La position vient du fichier (EXIF) ou, à défaut, d\'un sidecar. Une case est désignée par son coin sud-ouest.</p>';
}
function drawMap(){
  const cv=document.getElementById("map"); if(!cv||!(D.placeKeys||LIGHT))return;
  const cells=mapCells(LIGHT?null:mapIdx()); if(!cells.size)return;
  const cs=getComputedStyle(document.body), col=(n,f)=>(cs.getPropertyValue(n).trim()||f);
  const ctx=cv.getContext("2d"), W=cv.width, H=cv.height; ctx.clearRect(0,0,W,H);
  let a0=1e9,a1=-1e9,b0=1e9,b1=-1e9,max=0;
  for(const [k,n] of cells){const p=k.split(",").map(Number);a0=Math.min(a0,p[0]);a1=Math.max(a1,p[0]);b0=Math.min(b0,p[1]);b1=Math.max(b1,p[1]);max=Math.max(max,n);}
  const lat0=(a0-1)*PLACE_STEP, lat1=(a1+2)*PLACE_STEP, lon0=(b0-1)*PLACE_STEP, lon1=(b1+2)*PLACE_STEP;
  const kx=Math.max(0.2,Math.cos(((lat0+lat1)/2)*Math.PI/180));
  const wDeg=(lon1-lon0)*kx, hDeg=lat1-lat0, pad=34;
  const sc=Math.min((W-2*pad)/wDeg,(H-2*pad)/hDeg), ox=(W-wDeg*sc)/2, oy=(H-hDeg*sc)/2;
  const X=lon=>ox+(lon-lon0)*kx*sc, Y=lat=>oy+(lat1-lat)*sc;
  MAPST={cells,lat1,lon0,kx,sc,ox,oy};
  loadOutline();
  drawOutline(ctx,X,Y,W,H,pad,lat0,lat1,lon0,lon1,col("--muted","#888"));
  // graduations : le pas le plus fin qui laisse au moins 70 px entre deux traits
  const nice=[0.01,0.02,0.05,0.1,0.2,0.5,1,2,5,10,20,30]; let gs=nice[nice.length-1];
  for(const g of nice)if(g*sc>=70&&g*sc*kx>=70){gs=g;break;}
  ctx.font="11px sans-serif"; ctx.fillStyle=col("--muted","#888"); ctx.strokeStyle=col("--line","#444"); ctx.lineWidth=1;
  for(let la=Math.ceil(lat0/gs)*gs;la<=lat1;la+=gs){ctx.beginPath();ctx.moveTo(pad,Y(la));ctx.lineTo(W-pad,Y(la));ctx.stroke();ctx.fillText(la.toFixed(gs<0.1?2:(gs<1?1:0))+"°",2,Y(la)+4);}
  for(let lo=Math.ceil(lon0/gs)*gs;lo<=lon1;lo+=gs){ctx.beginPath();ctx.moveTo(X(lo),pad);ctx.lineTo(X(lo),H-pad);ctx.stroke();ctx.fillText(lo.toFixed(gs<0.1?2:(gs<1?1:0))+"°",X(lo)-10,H-10);}
  for(const [k,n] of cells){
    const p=k.split(",").map(Number), x=X(p[1]*PLACE_STEP), y=Y((p[0]+1)*PLACE_STEP);
    const w=Math.max(3,PLACE_STEP*kx*sc), h=Math.max(3,PLACE_STEP*sc), t=Math.log(1+n)/Math.log(1+max);
    ctx.fillStyle="rgba(90,155,255,"+(0.25+0.75*t).toFixed(2)+")"; ctx.fillRect(x,y,w,h);
    if(S.place.has(k)){ctx.strokeStyle="#e0a030";ctx.lineWidth=2;ctx.strokeRect(x,y,w,h);ctx.lineWidth=1;}
  }
}
function mapCellAt(ev){
  const cv=document.getElementById("map"); if(!cv||!MAPST)return null;
  const r=cv.getBoundingClientRect(), px=(ev.clientX-r.left)*cv.width/r.width, py=(ev.clientY-r.top)*cv.height/r.height;
  const lon=MAPST.lon0+((px-MAPST.ox)/MAPST.sc)/MAPST.kx, lat=MAPST.lat1-(py-MAPST.oy)/MAPST.sc;
  const k=Math.floor(lat/PLACE_STEP)+","+Math.floor(lon/PLACE_STEP);
  return MAPST.cells.has(k)?k:null;
}
function wireMap(){
  const cv=document.getElementById("map");
  if(cv){
    drawMap();
    cv.addEventListener("mousemove",ev=>{const k=mapCellAt(ev),i=document.getElementById("mapinfo");
      if(i)i.textContent=k?(placeLab(k)+" : "+fr(MAPST.cells.get(k))+" photo(s)"):"Un clic sur une case filtre toute la page sur ce lieu ; plusieurs cases se cumulent.";});
    cv.addEventListener("click",ev=>{const k=mapCellAt(ev); if(k===null)return; if(S.place.has(k))S.place.delete(k);else S.place.add(k); render();});
  }
  on("mapstep","change",e=>{PLACE_STEP=+e.target.value;S.place.clear();if(!LIGHT)computePlaces();render();});
  on("mapclr","click",()=>{S.place.clear();render();});
}

// ---- Dérive sur le temps long (par année) -------------------------------------
function yearStats(idx){
  const c=D.cols, ra=c.rating||[], ea=c.edited_any||[], rj=c.rejected||[], m=new Map();
  for(const i of idx){const y=D.years[i]; if(y===null||y===undefined)continue;
    let e=m.get(y); if(!e){e={y,n:0,rt:0,rs:0,edK:0,ed:0,rjK:0,rj:0};m.set(y,e);}
    e.n++;
    const r=ra[i]; if(r!==null&&r!==undefined){e.rt++;e.rs+=r;}
    const x=ea[i]; if(x!==null&&x!==undefined){e.edK++;if(x)e.ed++;}
    const j=rj[i]; if(j!==null&&j!==undefined){e.rjK++;if(j)e.rj++;}}
  return [...m.values()].sort((a,b)=>a.y-b.y);
}
// Courbe par année. Un point creux = moins de 5 photos connues cette année-là : la valeur est fragile.
function lineChart(title,rows,series,opts){
  const W=640,H=210,L=44,R=14,T=14,B=30, ys=rows.map(r=>r.y), x0=Math.min(...ys), x1=Math.max(...ys);
  const X=y=>L+(x1===x0?(W-L-R)/2:(y-x0)*(W-L-R)/(x1-x0)), Y=v=>T+(1-v/opts.max)*(H-T-B);
  let s='<svg viewBox="0 0 '+W+' '+H+'" class="lc" role="img" aria-label="'+esc(title)+'">';
  for(let k=0;k<=4;k++){const v=opts.max*k/4;
    s+='<line x1="'+L+'" x2="'+(W-R)+'" y1="'+Y(v)+'" y2="'+Y(v)+'" stroke="var(--line)"/><text x="'+(L-6)+'" y="'+(Y(v)+4)+'" text-anchor="end" font-size="10" fill="var(--muted)">'+opts.fmt(v)+'</text>';}
  ys.forEach(y=>{s+='<text x="'+X(y)+'" y="'+(H-10)+'" text-anchor="middle" font-size="10" fill="var(--muted)">'+y+'</text>';});
  for(const se of series){
    const pts=rows.filter(r=>se.val(r)!==null);
    if(pts.length>1)s+='<polyline fill="none" stroke="'+se.color+'" stroke-width="2" points="'+pts.map(r=>X(r.y)+','+Y(se.val(r))).join(" ")+'"/>';
    for(const r of pts){const k=se.known(r), weak=k<5;
      s+='<circle cx="'+X(r.y)+'" cy="'+Y(se.val(r))+'" r="4" fill="'+(weak?"var(--card)":se.color)+'" stroke="'+se.color+'" stroke-width="2"><title>'+
        esc(se.name+" "+r.y+" : "+opts.fmt(se.val(r))+" ("+fr(k)+" photos connues)")+'</title></circle>';}
  }
  const legend=series.map(se=>'<span style="color:'+se.color+'">&#9632;</span> '+esc(se.name)).join(" &nbsp; ");
  return s+'</svg><div class="note">'+legend+' &middot; point creux&nbsp;: moins de 5 photos connues cette année-là (valeur fragile)</div>';
}
// Mots-clés par année : part des photos DE CETTE ANNÉE (qui ont une liste de mots-clés connue) portant le mot-clé.
function keywordDrift(idx,years){
  const kw=D.cols.keywords||[], tot=new Map(), per=new Map(), known=new Map();
  for(const i of idx){const y=D.years[i], a=kw[i]; if(y===null||y===undefined||a===null||a===undefined)continue;
    known.set(y,(known.get(y)||0)+1);
    for(const k of a){tot.set(k,(tot.get(k)||0)+1); const key=k+"|"+y; per.set(key,(per.get(key)||0)+1);}}
  const top=[...tot.entries()].sort((a,b)=>b[1]-a[1]).slice(0,10).map(e=>({label:DIMS.kw.lab(e[0]),n:e[0]}));
  return keywordTable(top,(k,y)=>per.get(k+"|"+y)||0,y=>known.get(y)||0,years);
}
// Le tableau des mots-clés, que les nombres viennent du calcul local ou du moteur.
function keywordTable(top,perFn,knownFn,years){
  if(!top.length)return '<p class="muted">aucun mot-clé connu dans ce périmètre</p>';
  let h='<table class="heat"><tr><th>Mot-clé</th>'+years.map(y=>'<th class="n">'+y+'</th>').join("")+'</tr>';
  for(const t of top){
    h+='<tr><td class="h">'+esc(t.label)+'</td>';
    for(const y of years){const kn=knownFn(y), n=perFn(t.n,y), p=kn?n/kn:null;
      h+='<td class="c" style="'+(p===null?"":"background:rgba(90,155,255,"+(0.08+0.8*p).toFixed(2)+")")+'" title="'+esc(t.label+" "+y+" : "+n+" / "+kn+" photos avec une liste connue")+'">'+(p===null?"·":Math.round(p*100)+"%")+'</td>';}
    h+='</tr>';}
  return h+'</table><p class="note">Part des photos de l\'année portant le mot-clé, parmi celles dont les mots-clés sont connus.</p>';
}
function driftPanel(idx){if(LIGHT)return '<div id="eng-drift"><p class="muted">calcul en cours&hellip;</p></div>';return '<div id="eng-drift">'+driftHtml(yearStats(idx),()=>keywordDrift(idx,yearStats(idx).map(r=>r.y)))+'</div>';}
function driftHtml(rows,kwHtml){
  if(rows.length<2)return '<p class="muted">Au moins deux années datées sont nécessaires pour une dérive.</p>';
  const avg=r=>r.rt?r.rs/r.rt:null, pc=(a,b)=>b?a*100/b:null, B="#5a9bff", O="#e0a030", G="#4cc38a";
  const fmtStar=v=>v.toFixed(1).replace(".",",")+" ★", fmtPct=v=>Math.round(v)+" %";
  return '<p class="note">Ce que les sidecars disent, année après année. Chaque point est calculé sur les photos de l\'année dont la valeur est connue.</p>'+
    '<div class="cols"><div><h3>Note moyenne</h3><div class="card">'+
      lineChart("Note moyenne par année",rows,[{name:"note moyenne",color:B,val:avg,known:r=>r.rt}],{max:5,fmt:fmtStar})+'</div></div>'+
    '<div><h3>Part retouchée et part rejetée</h3><div class="card">'+
      lineChart("Retouche et rejet par année",rows,[
        {name:"retouchées",color:O,val:r=>pc(r.ed,r.edK),known:r=>r.edK},
        {name:"rejetées",color:G,val:r=>pc(r.rj,r.rjK),known:r=>r.rjK}],{max:100,fmt:fmtPct})+'</div></div></div>'+
    '<h3>Mots-clés par année</h3><div class="card" style="overflow-x:auto">'+kwHtml()+'</div>';
}

// ---- Onglet « Tri et retouche » (bibliothèque photo) -------------------------
// Même moteur, mêmes filtres : un clic sur une note, un logiciel ou un mot-clé filtre TOUTE
// la page, y compris l'onglet Exploration. Aucune interprétation n'est codée ici : on
// compte ce que les sidecars disent, avec le dénominateur de ce qui est connu.
function pctOf(a,b){return b?(Math.round(a*1000/b)/10).toString().replace(".",",")+" %":"-";}
function libStats(idx){
  const c=D.cols, ra=c.rating||[], rj=c.rejected||[], ea=c.edited_any||[], ve=c.versions||[], kw=c.keywords||[], pk=c.picked||[];
  let rated=0,sum=0,rej=0,rejK=0,ed=0,edK=0,lib=0,kwN=0,kwK=0,pick=0,pickK=0;
  for(const i of idx){
    const r=ra[i]; if(r!==null&&r!==undefined){rated++;sum+=r;}
    const j=rj[i]; if(j!==null&&j!==undefined){rejK++; if(j)rej++;}
    const e=ea[i]; if(e!==null&&e!==undefined){edK++; if(e)ed++;}
    const q=pk[i]; if(q!==null&&q!==undefined){pickK++; if(q)pick++;}
    const v=ve[i]; if(v!==null&&v!==undefined&&v>0)lib++;   // 0 version = lue, sans sidecar ni XMP
    const k=kw[i]; if(k!==null&&k!==undefined){kwK++; if(k.length)kwN++;}
  }
  return {n:idx.length,rated,avg:rated?sum/rated:null,rej,rejK,ed,edK,lib,kwN,kwK,pick,pickK};
}
function libTiles(idx){
  if(LIGHT)return '<div id="eng-libtiles"><p class="muted">calcul en cours&hellip;</p></div>';
  const s=libStats(idx);
  const t=(num,lab,sub)=>'<div class="tile"><div class="number mono">'+num+'</div><div class="sub">'+lab+(sub?' &middot; '+sub:'')+'</div></div>';
  return '<div class="grid">'+
    t(fr(s.n),"Photos (périmètre courant)")+
    t(pctOf(s.lib,s.n),"Avec sidecar ou XMP",fr(s.lib)+" / "+fr(s.n))+
    t(s.avg===null?"-":s.avg.toFixed(1).replace(".",",")+" ★","Note moyenne",fr(s.rated)+" notées")+
    t(pctOf(s.rej,s.rejK),"Rejetées",fr(s.rejK)+" conn.")+
    t(pctOf(s.pick,s.pickK),"Retenues",fr(s.pickK)+" conn.")+
    t(pctOf(s.ed,s.edK),"Retouchées",fr(s.edK)+" conn.")+
    t(pctOf(s.kwN,s.kwK),"Avec mot-clé",fr(s.kwK)+" conn.")+'</div>'+
    '<p class="note">Une valeur absente d\'un sidecar reste inconnue : elle n\'entre ni dans le taux ni dans la moyenne '+
    '(une photo sans note n\'est pas « 0 étoile »). Les copies d\'une même photo ne sont pas comptées à part.</p>';
}
// Une ligne par valeur d'une dimension : photos, part retouchée, note moyenne. Les lignes
// sont cliquables : elles posent le même filtre que les barres de l'onglet Exploration.
function libTable(idx,dim,title,opts){
  opts=opts||{};
  if(LIGHT)return '<div data-eng="lt" data-dim="'+dim+'" data-title="'+esc(title)+'" data-limit="'+(opts.limit||15)+'"'+(opts.byKey?' data-bykey="1"':'')+
    '><p class="muted">calcul en cours&hellip;</p></div>';
  const D_=DIMS[dim], c=D.cols, ea=c.edited_any||[], ra=c.rating||[], m=new Map();
  for(const i of idx){
    let keys;
    if(D_.multi){keys=D_.keys(i); if(!keys||!keys.length)continue;}
    else{const k=D_.key(i); if(k===null||k===undefined)continue; keys=[k];}
    for(const k of keys){
      let e=m.get(k); if(!e){e={n:0,ed:0,edK:0,rt:0,rs:0,rj:0,rjK:0};m.set(k,e);}
      e.n++;
      const x=ea[i]; if(x!==null&&x!==undefined){e.edK++; if(x)e.ed++;}
      const j=(c.rejected||[])[i]; if(j!==null&&j!==undefined){e.rjK++; if(j)e.rj++;}
      const r=ra[i]; if(r!==null&&r!==undefined){e.rt++; e.rs+=r;}
    }
  }
  let rows=[...m.entries()];
  if(opts.byKey)rows.sort((a,b)=>(+a[0])-(+b[0]));
  else rows.sort((a,b)=>b[1].n-a[1].n||String(D_.lab(a[0])).localeCompare(String(D_.lab(b[0]))));
  const more=rows.length>(opts.limit||15); rows=rows.slice(0,opts.limit||15);
  if(!rows.length)return '<p class="muted">aucune donn&eacute;e</p>';
  const body=rows.map(([k,e])=>'<tr class="click'+(S[dim].has(k)?" on":"")+'" data-f="'+dim+'" data-k="'+esc(JSON.stringify(k))+'">'+
    '<td>'+esc(D_.lab(k))+'</td><td class="n mono">'+fr(e.n)+'</td><td class="n mono">'+pctOf(e.ed,e.edK)+
    '</td><td class="n mono">'+pctOf(e.rj,e.rjK)+'</td><td class="n mono">'+(e.rt?(e.rs/e.rt).toFixed(1).replace(".",",")+" ★":"-")+'</td></tr>').join("");
  return '<table><tr><th>'+esc(title)+'</th><th class="n">Photos</th><th class="n">Retouchées</th><th class="n">Rejetées</th><th class="n">Note moy.</th></tr>'+body+'</table>'+
    (more?'<p class="note">Les '+(opts.limit||15)+' plus fréquents ; affinez les filtres pour en voir d\'autres.</p>':'');
}
function libraryPanel(){
  document.querySelectorAll("#app details.sec").forEach(d=>{SEC_OPEN[d.getAttribute("data-sec")]=d.open;});
  const idx=LIGHT?null:filtered();
  let h=filtersPanel();
  h+=sec("Vue d'ensemble",libTiles(idx),true);
  h+=sec("Notes, rejets, étiquettes",
    '<div class="cols"><div><h3>Notes</h3>'+catCard("rate")+'</div><div><h3>Rejet</h3>'+catCard("rej")+'</div></div>'+
    '<div class="cols"><div><h3>Sélection (drapeau « retenue »)</h3>'+catCard("pick")+'</div><div></div></div>'+
    '<div class="cols"><div><h3>Étiquettes de couleur</h3>'+catCard("lbl")+'</div><div><h3>Logiciel</h3>'+catCard("src")+'</div></div>',true);
  h+=sec("Retouche et notes, par année et par matériel",
    '<div class="cols"><div><h3>Par année</h3><div class="card">'+libTable(idx,"year","Année",{byKey:true,limit:40})+'</div></div>'+
    '<div><h3>Par boîtier</h3><div class="card">'+libTable(idx,"cam","Boîtier")+'</div></div></div>'+
    '<div class="cols"><div><h3>Par objectif</h3><div class="card">'+libTable(idx,"lens","Objectif")+'</div></div>'+
    '<div><h3>Par contexte</h3><div class="card">'+libTable(idx,"ctx","Contexte")+'</div></div></div>',true);
  h+=sec("Contexte et sujet photographiques",
    '<p class="note">Ce que l\'on fait des photos selon la séance (contexte) et ce que l\'on photographie (sujet) : '+
    'part retouchée, rejetée et note moyenne. Les photos d\'un dossier non qualifié n\'y figurent pas '+
    '(les qualifier se fait dans PhotoHub).</p>'+
    '<div class="cols"><div><h3>Par contexte</h3><div class="card">'+libTable(idx,"ctx","Contexte",{limit:20})+'</div></div>'+
    '<div><h3>Par sujet</h3><div class="card">'+libTable(idx,"subj","Sujet",{limit:20})+'</div></div></div>',true);
  h+=sec("Comparer deux ensembles",
    '<p class="note">Deux années, deux logiciels, deux niveaux de note, deux contextes : mêmes mesures de part et d\'autre, '+
    'avec le nombre de photos connues. Pour comparer deux périodes de notation, filtrer sur des années '+
    '(clic dans « Par année » ou champ « Période » de l\'onglet Exploration), capturer le groupe A, puis le groupe B.</p>'+
    '<h3>Comparaison rapide (une dimension)</h3><div class="card cmp">'+quickCompare(idx)+'</div>'+
    '<h3>Comparaison de groupes de filtres</h3><div class="card cmp">'+groupsBlock()+'</div>',false);
  h+=sec("Dérive sur le temps long",driftPanel(idx),true);
  h+=sec("Mots-clés",'<div class="card">'+libTable(idx,"kw","Mot-clé",{limit:30})+
    '<p class="note">Les mots-clés hiérarchiques sont comptés avec leur chemin complet (« Lieux | France »). '+
    'Un clic filtre sur ce mot-clé.</p></div>',false);
  h+=sec("Croiser avec le matériel et les réglages",
    '<p class="note">La matrice de l\'onglet Exploration accepte la note, la retouche, le rejet et le logiciel comme lignes ou colonnes, '+
    'et « note moyenne » ou « taux de retouche » comme mesure.</p>',false);
  h+='<div class="card"><button class="btn" id="reload">recharger les données</button>'+
     '<div class="denom">'+(D.fetched?('actualisé '+esc(D.fetched)):'')+'<br>source&nbsp;: '+esc(D.source||"")+'</div></div>';
  return h;
}

// ---- Interactions ------------------------------------------------------------
function toggleFilter(field,val){
  if(DIMS[field].kind==="cat"){if(S[field].has(val))S[field].delete(val);else S[field].add(val);}
  else{rangeOn(S[field],val)?rmRange(S[field],val):S[field].push(val);}
}
function wireRows(root){
  root.querySelectorAll("[data-f]").forEach(el=>{
    el.addEventListener("click",e=>{if(e.target.classList.contains("ex"))return;
      toggleFilter(el.getAttribute("data-f"),JSON.parse(el.getAttribute("data-k")));render();});});
}
function on(id,ev,fn){const el=$("#"+id);if(el)el.addEventListener(ev,fn);}
function wire(){
  wireRows(document);
  document.querySelectorAll("[data-chip]").forEach(el=>{
    el.addEventListener("click",()=>{const fn=chip._h[el.getAttribute("data-chip")];if(fn)fn();render();});});
  on("resetf","click",()=>{const ex=S.camExcl;const f=emptyFilters();f.camExcl=ex;Object.assign(S,f);render();});
  on("reload","click",()=>reload());
  // Presets contexte/sujet (raccourcis de filtres).
  document.querySelectorAll(".preset").forEach(el=>el.addEventListener("click",
    ()=>applyPreset(el.getAttribute("data-pctx"),el.getAttribute("data-psubj"))));
  on("presetclr","click",()=>{const owned=new Set(S.camOwned),excl=new Set(S.camExcl);
    Object.assign(S,emptyFilters());S.camOwned=owned;S.camExcl=excl;render();});
  // Vues enregistrées
  on("viewsave","click",()=>{
    const name=(prompt("Nom de la vue à enregistrer :","")||"").trim();
    if(!name)return;
    const v=loadViews(); v[name]=serializeFilters(); saveViews(v); render();});
  on("viewapply","click",()=>{const n=$("#viewsel").value; if(!n)return;
    const v=loadViews()[n]; if(v)applyView(v);});
  on("viewdel","click",()=>{const n=$("#viewsel").value; if(!n)return;
    const v=loadViews(); delete v[n]; saveViews(v); render();});
  // Lien « Configuration » depuis le résumé de périmètre.
  on("gotoconf","click",e=>{e.preventDefault();setTab("config");});
  // Période
  on("pset","click",()=>{const a=$("#pfrom").value,b=$("#pto").value;
    S.period={from:a===""?null:+a,to:b===""?null:+b};render();});
  on("pclr","click",()=>{S.period={from:null,to:null};render();});
  // Matrice
  on("mxrow","change",e=>{MX.row=e.target.value;render();});
  on("mxcol","change",e=>{MX.col=e.target.value;render();});
  on("mxmea","change",e=>{MX.measure=e.target.value;render();});
  // Comparaison rapide
  on("qcd","change",e=>{QC.dim=e.target.value||null;QC.a=QC.b=null;render();});
  on("qca","change",e=>{QC.a=e.target.value||null;render();});
  on("qcb","change",e=>{QC.b=e.target.value||null;render();});
  // Groupes
  on("capA","click",()=>{GRP.a=snapFilters();render();});
  on("capB","click",()=>{GRP.b=snapFilters();render();});
  on("capClr","click",()=>{GRP.a=GRP.b=null;render();});
  wireMap();
}

// ---- Moteur d'analyse (Sillage, embarqué dans morfPhoto) ----------------------
// Les onglets Profil et Qualité n'ont aucun calcul ici : la page envoie les filtres au
// moteur (POST /photo/analysis, relayé à morfPhoto) et affiche ce qui revient. Une seule
// photothèque par requête (la première cochée) : une base, un moteur. Les mots sont d'ici,
// le moteur ne renvoie que des chiffres. La note 0 y est « non noté », comme dans la page.
let ENG=null;          // null = pas encore sondé, true/false = moteur disponible ou non
let ENGC={};           // réponses déjà reçues, par requête (vidé à chaque rechargement des données)
let engSeq=0;
function engineSource(){return SEL.size?"?source="+encodeURIComponent([...SEL][0]):"";}
function engineCall(req,timeoutMs){
  // `timeoutMs` : la sonde ne doit jamais retenir la page (un morfPhoto injoignable = repli sur le jeu complet).
  const ctl=timeoutMs?new AbortController():null, timer=ctl?setTimeout(()=>ctl.abort(),timeoutMs):null;
  return fetch("/photo/analysis"+engineSource(),{method:"POST",headers:{"Content-Type":"application/json"},
    signal:ctl?ctl.signal:undefined,
    body:JSON.stringify(Object.assign({v:1},req))}).then(r=>r.json()).finally(()=>{if(timer)clearTimeout(timer);}).then(d=>{
      if(d&&d.ok) return d.result;
      throw new Error(d&&d.error?(d.error.message||d.error):"réponse inattendue");});
}
function engineCached(req){
  const k=JSON.stringify(req); if(ENGC[k]) return Promise.resolve(ENGC[k]);
  return engineCall(req).then(r=>{ENGC[k]=r;return r;});
}
// Boîtiers et objectifs : la page et le moteur n'écrivent pas toujours le même nom (« Nikon D7200 »
// contre « D7200 »). On retrouve l'étiquette du moteur ; sans correspondance, le filtre est signalé
// au lieu de renvoyer zéro photo sans explication.
let ENGLAB=null, ENGMISS=[];
function engineLabels(){
  if(ENGLAB) return Promise.resolve(ENGLAB);
  return Promise.all([engineCall({op:"histogram",dim:"camera"}),engineCall({op:"histogram",dim:"lens"})]).then(([c,l])=>{
    ENGLAB={camera:c.rows.map(r=>r.key),lens:l.rows.map(r=>r.key)}; return ENGLAB;});
}
function engineLabel(kind,label,quiet){
  const list=(ENGLAB&&ENGLAB[kind])||[], x=String(label).toLowerCase();
  let hit=list.find(e=>e.toLowerCase()===x);
  if(!hit) hit=list.filter(e=>{const y=e.toLowerCase();return x.endsWith(" "+y)||y.endsWith(" "+x);}).sort((a,b)=>b.length-a.length)[0];
  if(!hit&&!quiet) ENGMISS.push(label);
  return hit||null;
}
// Sens inverse, pour afficher les noms de la page (« Nikon D7200 ») et non ceux du moteur (« D7200 »).
function pageLabel(kind,engLabel){
  const arr=(D.dict&&D.dict[kind])||[];
  return arr.find(p=>engineLabel(kind,p,true)===engLabel)||engLabel;
}
// Filtres de la page -> requête du moteur : mêmes critères, étiquettes brutes du jeu de données.
function engineQuery(F){
  F=F||S;
  ENGMISS=[];
  const f={}, q={filters:f}, dict=D.dict||{};
  const gear=(kind,set,arr)=>[...set].map(k=>(arr||[])[k]).filter(v=>v!==undefined&&v!==null).map(v=>engineLabel(kind,v)).filter(Boolean);
  const names=(set,arr)=>[...set].map(k=>(arr||[])[k]).filter(v=>v!==undefined&&v!==null);
  const put=(dim,vals)=>{if(vals.length)f[dim]=vals;};
  put("folder",[...F.folder].map(k=>(D.folders||{})[k]).filter(v=>v!==undefined&&v!==null));
  if(F.place.size)f.place={step:PLACE_STEP,cells:[...F.place].map(k=>String(k).split(",").map(Number))};
  put("camera",gear("camera",F.cam,dict.camera)); put("lens",gear("lens",F.lens,dict.lens));
  put("file_type",names(F.type,dict.file_type)); put("context",names(F.ctx,dict.context));
  put("subject",names(F.subj,dict.subject)); put("source",names(F.src,dict.source));
  put("color_label",names(F.lbl,dict.color_label)); put("keyword",names(F.kw,dict.keyword));
  put("exposure_program",names(F.mode,dict.exposure_mode)); put("picture_style",names(F.style,dict.picture_style));
  put("rating",[...F.rate].map(String));
  const yn=set=>[...set].map(v=>v?"true":"false");
  put("rejected",yn(F.rej)); put("picked",yn(F.pick)); put("edited",yn(F.edit));
  put("month",[...F.month].map(Number));
  if(F.year.size) f.year=[...F.year].map(Number);
  else if(F.period.from!==null||F.period.to!==null){f.year={};if(F.period.from!==null)f.year.from=F.period.from;if(F.period.to!==null)f.year.to=F.period.to;}
  const rg=a=>a.map(r=>({min:r[0],max:r[1]}));
  if(F.focal.length) f.focal_length=rg(F.focal); if(F.aperture.length) f.aperture=rg(F.aperture);
  if(F.iso.length) f.iso=rg(F.iso); if(F.shutter.length) f.shutter_speed=rg(F.shutter);
  if(F.camExcl.size) q.excluded_cameras=[...F.camExcl].map(c=>engineLabel("camera",c)).filter(Boolean);
  if(F.camOwned.size) q.owned_cameras=[...F.camOwned].map(c=>engineLabel("camera",c)).filter(Boolean);
  return q;
}
const WEEKDAYS={mon:"lundi",tue:"mardi",wed:"mercredi",thu:"jeudi",fri:"vendredi",sat:"samedi",sun:"dimanche"};
const MONTHS_LONG=["","janvier","février","mars","avril","mai","juin","juillet","août","septembre","octobre","novembre","décembre"];
const pc=x=>(x===null||x===undefined)?"-":(x>0&&x<0.001?"< 0,1 %":(x*100).toFixed(x<0.1&&x>0?1:0).replace(".",",")+" %");
function stV(s,fmt){return (!s||s.value===null||s.value===undefined)?"-":fmt(s.value);}
function stSub(s){return s?fr(s.known)+" / "+fr(s.total)+" photos":"";}
function tl(num,lab,sub){return '<div class="tile"><div class="number mono">'+num+'</div><div class="sub">'+lab+(sub?' &middot; '+sub:'')+'</div></div>';}
function crows(c,labf){return (c&&c.rows||[]).map(r=>({label:labf?labf(r.key):r.key,count:r.count}));}
function dcard(c,labf){return '<div class="card">'+(c?denom(c.known,c.total):'')+bars(crows(c,labf))+'</div>';}
function gearTable(g){
  if(!g||!g.length) return '<p class="muted">aucune donn&eacute;e</p>';
  return '<table><tr><th></th><th class="n">Prises de vue</th><th class="n">Premi&egrave;re ann&eacute;e</th><th class="n">Derni&egrave;re ann&eacute;e</th></tr>'+
    g.map(r=>'<tr><td>'+esc(r.key)+'</td><td class="n mono">'+fr(r.shots)+'</td><td class="n mono">'+(r.first_year??"-")+'</td><td class="n mono">'+(r.last_year??"-")+'</td></tr>').join("")+'</table>';
}
function focalTable(list,title){
  if(!list||!list.length) return '<p class="muted">aucune donn&eacute;e</p>';
  return '<table><tr><th>'+title+'</th><th class="n">Prises</th><th class="n">Connues</th><th class="n">Min</th><th class="n">M&eacute;diane</th><th class="n">Max</th><th>Les plus utilis&eacute;es</th></tr>'+
    list.map(r=>'<tr><td>'+esc(r.label||r.key||"")+'</td><td class="n mono">'+fr(r.shots)+'</td><td class="n mono">'+fr(r.known)+'</td><td class="n mono">'+(r.lowest??"-")+'</td><td class="n mono">'+(r.median??"-")+'</td><td class="n mono">'+(r.highest??"-")+'</td><td class="mono">'+((r.top||[]).map(t=>typeof t==="object"?t.key:t).join(", "))+'</td></tr>').join("")+'</table>';
}
// Chaque observation est un chiffre du moteur ; la phrase est d'ici, et décrit sans qualifier la personne.
function obsText(o){
  const s=pc(o.share), e=pc(o.expected);
  if(o.kind==="aperture") return "L'ouverture la plus utilis&eacute;e est f/"+o.value+" : "+s+" des "+fr(o.shots)+" prises de vue.";
  if(o.kind==="zoom_ends") return "Avec le "+esc(o.subject)+", "+s+" des prises de vue se font aux deux extr&eacute;mit&eacute;s de sa plage de focales (ce serait "+e+" si l'usage &eacute;tait r&eacute;gulier).";
  if(o.kind==="season"){const m=o.value, m3=((m+1)%12)+1; return "Les trois mois les plus actifs vont de "+MONTHS_LONG[m]+" &agrave; "+MONTHS_LONG[m3]+" : "+s+" des prises de vue ("+e+" si elles &eacute;taient r&eacute;parties &eacute;galement).";}
  if(o.kind==="weekend") return s+" des prises de vue datent d'un samedi ou d'un dimanche ("+e+" si elles &eacute;taient r&eacute;parties &eacute;galement).";
  if(o.kind==="main_camera") return "Le bo&icirc;tier le plus utilis&eacute; est le "+esc(o.subject)+" : "+s+" des prises de vue ; "+fr(o.value)+" bo&icirc;tier(s) d&eacute;passent 5 %.";
  return esc(o.kind);
}
function profileView(p,ctxs){
  let h='';
  h+='<p class="note">'+fr(p.photos)+' photos dans la s&eacute;lection, '+fr(p.shots)+' prises de vue (un RAW et son JPEG sont une seule prise de vue). Chaque chiffre dit sur combien de photos il s\'appuie.</p>';
  h+=sec("Vue d'ensemble",
    '<div class="grid">'+
      tl(stV(p.median_focal_length_35,v=>Math.round(v)+" mm"),"Focale m&eacute;diane (&eacute;q. 35 mm)",stSub(p.median_focal_length_35))+
      tl(stV(p.median_aperture,v=>"f/"+v.toFixed(1)),"Ouverture m&eacute;diane",stSub(p.median_aperture))+
      tl(stV(p.median_iso,v=>fr(Math.round(v))),"ISO m&eacute;dian",stSub(p.median_iso))+
      tl(stV(p.median_shutter_speed,fmtShutter),"Vitesse m&eacute;diane",stSub(p.median_shutter_speed))+
      tl(stV(p.median_exposure_compensation,v=>(v>0?"+":"")+v.toFixed(1)+" IL"),"Correction d'exposition m&eacute;diane",stSub(p.median_exposure_compensation))+
      tl(stV(p.average_rating,v=>v.toFixed(1).replace(".",",")+" ★"),"Note moyenne",stSub(p.average_rating))+
      tl(stV(p.edited_rate,pc),"Retouch&eacute;es",stSub(p.edited_rate))+
      tl(stV(p.developed_rate,pc),"D&eacute;velopp&eacute;es",stSub(p.developed_rate))+
      tl(stV(p.rejected_rate,pc),"Rejet&eacute;es",stSub(p.rejected_rate))+
      tl(stV(p.picked_rate,pc),"Retenues",stSub(p.picked_rate))+
    '</div>',true);
  if((p.observations||[]).length)
    h+=sec("Ce que la pratique montre",'<ul>'+p.observations.map(o=>'<li>'+obsText(o)+'</li>').join("")+'</ul>'+
      '<p class="note">Des chiffres lus dans les m&eacute;tadonn&eacute;es, sans jugement : &agrave; chacun de les interpr&eacute;ter.</p>',true);
  h+=sec("Technique",
    '<div class="cols"><div><h3>Focales (&eacute;q. 35 mm)</h3>'+dcard(p.focal_lengths)+'</div><div><h3>Ouvertures</h3>'+dcard(p.apertures)+'</div></div>'+
    '<div class="cols"><div><h3>Vitesses</h3>'+dcard(p.shutter_speeds)+'</div><div><h3>ISO</h3>'+dcard(p.isos)+'</div></div>'+
    '<div class="cols"><div><h3>Correction d\'exposition</h3>'+dcard(p.exposure_compensations)+'</div><div><h3>Focales les plus utilis&eacute;es</h3>'+
      '<div class="card">'+bars((p.top_focal_lengths_35||[]).map(r=>({label:r.key+" mm",count:r.count})))+'</div>'+
      '<p class="note">'+stV(p.top_focal_share,pc)+' des prises de vue sont faites aux trois focales les plus utilis&eacute;es ; '+fr(p.focal_lengths_used||0)+' focale(s) pèsent au moins 2 %.</p></div></div>',true);
  h+=sec("Habitudes",
    '<div class="cols"><div><h3>Mode d\'exposition</h3>'+dcard(p.exposure_program,k=>MODE_FR[k]||k)+'</div>'+
    '<div><h3>Fixe ou zoom</h3>'+dcard(p.lens_kind,k=>k==="prime"?"focale fixe":(k==="zoom"?"zoom":k))+'</div></div>'+
    '<div class="cols"><div><h3>Type de fichier</h3>'+dcard(p.file_kind,k=>k==="raw+jpeg"?"RAW + JPEG":k.toUpperCase())+'</div>'+
    '<div><h3>Style d\'image</h3>'+dcard(p.picture_style)+'</div></div>',false);
  h+=sec("Rythme",
    '<div class="cols"><div><h3>Par ann&eacute;e</h3>'+dcard(p.by_year)+'</div><div><h3>Par mois</h3>'+dcard(p.by_month,k=>MONTHS_LONG[+k]||k)+'</div></div>'+
    '<div class="cols"><div><h3>Par jour de la semaine</h3>'+dcard(p.by_weekday,k=>WEEKDAYS[k]||k)+'</div><div><h3>Par heure</h3>'+dcard(p.by_hour,k=>k+" h")+'</div></div>'+
    '<p class="note">'+fr(p.active_days||0)+' jours avec au moins une prise de vue ; '+stV(p.shots_per_active_day,v=>fr(Math.round(v)))+' prises de vue par jour actif (m&eacute;diane).</p>',false);
  h+=sec("Mat&eacute;riel",
    '<div class="cols"><div><h3>Bo&icirc;tiers</h3>'+gearTable(p.cameras)+'</div><div><h3>Objectifs</h3>'+gearTable(p.lenses)+'</div></div>',false);
  h+=sec("Focales r&eacute;ellement utilis&eacute;es",
    '<h3>Par objectif</h3>'+focalTable(p.focal_by_lens,"Objectif")+'<h3>Par bo&icirc;tier</h3>'+focalTable(p.focal_by_camera,"Bo&icirc;tier")+
    '<p class="note">Focales &eacute;quivalent 35 mm. '+fr(p.focal_computed||0)+' calcul&eacute;es par ExifTool, '+fr(p.focal_estimated||0)+' estim&eacute;es par Sillage.</p>',false);
  if(p.crop_known)
    h+=sec("Recadrage",'<p>'+fr(p.crop_known)+' prises de vue ont un recadrage connu (sidecars), dont '+fr(p.cropped||0)+' gardent moins que le cadre entier.</p>'+
      '<div class="grid">'+tl(stV(p.median_focal_length_35_effective,v=>Math.round(v)+" mm"),"Focale m&eacute;diane, recadrage compt&eacute;",stSub(p.median_focal_length_35_effective))+'</div>',false);
  if(ctxs&&ctxs.length>1)
    h+=sec("Par contexte",'<table><tr><th>Contexte</th><th class="n">Prises</th><th class="n">Focale 35</th><th class="n">Ouverture</th><th class="n">ISO</th><th class="n">Retouch&eacute;es</th></tr>'+
      ctxs.map(c=>{const q=c.profile;return '<tr><td>'+esc(c.context)+'</td><td class="n mono">'+fr(q.shots)+'</td><td class="n mono">'+stV(q.median_focal_length_35,v=>Math.round(v)+" mm")+
        '</td><td class="n mono">'+stV(q.median_aperture,v=>"f/"+v.toFixed(1))+'</td><td class="n mono">'+stV(q.median_iso,v=>fr(Math.round(v)))+'</td><td class="n mono">'+stV(q.edited_rate,pc)+'</td></tr>';}).join("")+'</table>'+
      '<p class="note">Les contextes viennent des dossiers qualifi&eacute;s ou des r&egrave;gles de mots-cl&eacute;s ; le moteur ne dit jamais ce qu\'est un contexte.</p>',false);
  return h;
}
const FIELD_FR={taken_at:"date de prise de vue",camera:"bo&icirc;tier",lens:"objectif",focal_length:"focale",aperture:"ouverture",iso:"ISO",shutter_speed_s:"vitesse",
  latitude:"latitude",longitude:"longitude",rating:"note",rejected:"rejet",edited_any:"retouche",picked:"s&eacute;lection",developed:"d&eacute;veloppement",keywords:"mots-cl&eacute;s",color_labels:"&eacute;tiquettes",source:"logiciel"};
const GROUP_FR={shooting:"Prise de vue",place:"Lieu",development:"Tri et d&eacute;veloppement"};
function qualityView(q){
  let h='<p class="note">Sur combien de photos chaque information est r&eacute;ellement l&agrave; : <b>connue</b>, <b>absente</b> (personne ne l\'a donn&eacute;e) ou <b>illisible</b>. '+
    'Une note de 0 compte comme &laquo;&nbsp;non not&eacute;&nbsp;&raquo;. &Agrave; lire avant de s\'appuyer sur une statistique.</p>';
  const groups=["shooting","place","development"];
  groups.forEach(g=>{
    const fs=(q.fields||[]).filter(f=>f.group===g), gs=(q.groups||[]).find(x=>x.group===g);
    if(!fs.length) return;
    h+=sec(GROUP_FR[g]||g,'<table><tr><th>Information</th><th class="n">Connue</th><th class="n">Absente</th><th class="n">Illisible</th><th style="width:40%">Part connue</th></tr>'+
      fs.map(f=>'<tr><td>'+(FIELD_FR[f.field]||esc(f.field))+'</td><td class="n mono">'+fr(f.known)+'</td><td class="n mono">'+fr(f.absent)+'</td><td class="n mono">'+fr(f.unusable)+
        '</td><td><span class="bar"><i style="width:'+Math.round(f.known_rate*100)+'%"></i></span> <span class="mono">'+pc(f.known_rate)+'</span></td></tr>').join("")+'</table>'+
      (gs?'<p class="note">'+fr(gs.complete)+' photos ont tous ces champs ; '+fr(gs.empty)+' n\'en ont aucun.</p>':''),true);
  });
  const k=q.keyword_rules;
  if(k&&k.active) h+=sec("R&egrave;gles de mots-cl&eacute;s",'<p>'+fr(k.active)+' r&egrave;gle(s) active(s). '+fr(k.with_keywords)+' photos portent des mots-cl&eacute;s ; '+
    fr(k.unassociated)+' n\'en ont aucun que les r&egrave;gles citent ; '+fr(k.ambiguous)+' en ont de plusieurs r&egrave;gles (la premi&egrave;re l\'emporte).</p>',false);
  return '<p class="muted">'+fr(q.photos)+' photos dans la s&eacute;lection.</p>'+h;
}
// Onglet Profil / Qualité : appel du moteur avec les filtres courants, puis rendu.
function engineTab(kind){
  const my=++engSeq;
  $("#app").innerHTML=filtersPanel()+'<p class="muted">Calcul par le moteur&hellip;</p>'; wire();
  engineLabels().then(()=>{
    const q=engineQuery(), miss=ENGMISS.slice();
    const reqs=kind==="profile"?[{op:"profile",query:q},{op:"profile_by_context",query:q}]:[{op:"quality",query:q}];
    return Promise.all(reqs.map(engineCached)).then(rs=>[rs,miss]);
  }).then(([rs,miss])=>{
    if(my!==engSeq||TAB!==kind) return;
    const warn=miss.length?'<p class="note">Le moteur ne conna&icirc;t pas ces mat&eacute;riels, ils sont ignor&eacute;s : '+miss.map(esc).join(", ")+'.</p>':'';
    const body=kind==="profile"?profileView(rs[0],(rs[1]&&rs[1].contexts)||[]):qualityView(rs[0]);
    $("#app").innerHTML=filtersPanel()+warn+body; wire();
  }).catch(e=>{
    if(my!==engSeq||TAB!==kind) return;
    $("#app").innerHTML=filtersPanel()+'<section class="card"><strong>Le moteur d\'analyse ne r&eacute;pond pas.</strong><p class="muted">'+esc(e.message||e)+
      '</p><p class="note">Il faut un morfPhoto r&eacute;cent (route /api/v1/analysis).</p></section>';
  });
}

// ---- Exploration : calculs du moteur Sillage --------------------------------------
// La matrice, les médianes et la comparaison de groupes sont calculées par le moteur de morfPhoto
// (mêmes règles que l'application Sillage : une note à 0 = non notée). Le calcul local reste la
// base : il s'affiche d'abord, puis le moteur le remplace quand il répond. Il ne remplace rien quand
// il ne peut pas reproduire le filtre (dossier, lieu, plusieurs postes, matériel inconnu du moteur).
let OVSEQ=0;
const ENGDIM={cam:"camera",lens:"lens",type:"file_type",folder:"folder",ctx:"context",subj:"subject",year:"year",month:"month",
  focal:"focal_length",aperture:"aperture",iso:"iso",shutter:"shutter_speed",rate:"rating",rej:"rejected",pick:"picked",edit:"edited",
  src:"source",mode:"exposure_program",style:"picture_style",lbl:"color_label",kw:"keyword"};
const ENGMEAS={count:"count",medfocal:"median_focal_length",medaperture:"median_aperture",mediso:"median_iso",
  medshutter:"median_shutter_speed",avgrate:"average_rating",edrate:"edited_rate"};
function engineCan(F){ return ENG&&SEL.size<=1&&(LIGHT||(!F.folder.size&&!F.place.size)); }
function engLab(dim,l){
  if(dim==="cam")return pageLabel("camera",l);
  if(dim==="lens")return pageLabel("lens",l);
  if(dim==="month")return MONTHS[+l]||l;
  if(dim==="rate")return l+" ★";
  if(dim==="rej")return l==="true"?"rejetée":"non rejetée";
  if(dim==="pick")return l==="true"?"retenue":"non retenue";
  if(dim==="edit")return l==="true"?"retouchée":"non retouchée";
  if(dim==="src")return SRC_FR[l]||l;
  if(dim==="lbl")return LABEL_FR[l]||l;
  if(dim==="mode")return MODE_FR[l]||l;
  return l;
}
function engVal(measure,c){
  if(!c||c.photos===0)return "";
  if(measure==="count")return fr(c.photos);
  const v=c.value; if(v===null||v===undefined)return "-";
  if(measure==="medfocal")return Math.round(v)+"";
  if(measure==="medaperture")return "f/"+fmtF(v,1);
  if(measure==="mediso")return fr(Math.round(v));
  if(measure==="medshutter")return fmtShutter(v);
  if(measure==="avgrate")return v.toFixed(1)+" ★";
  if(measure==="edrate")return Math.round(v*100)+" %";
  return "";
}
// Un résumé du moteur -> les mêmes textes que groupMetrics().
function engMetrics(s){
  const m=k=>s[k]&&s[k].value!==null&&s[k].value!==undefined?s[k].value:null;
  const top=(a,n,f)=>(a||[]).slice(0,n).map(f).join(", ")||"-";
  return {n:s.photos,
    mf:m("median_focal_length")===null?"-":Math.round(m("median_focal_length"))+" mm",
    ma:m("median_aperture")===null?"-":"f/"+fmtF(m("median_aperture"),1),
    mi:m("median_iso")===null?"-":fr(Math.round(m("median_iso"))),
    ms:m("median_shutter_speed")===null?"-":fmtShutter(m("median_shutter_speed")),
    tf:top(s.top_focal_lengths,3,x=>x.key), tl:top(s.top_lenses,3,x=>x.key+" ("+x.count+")")};
}
// Axe numérique : les tranches de la page (focales regroupées par morfAnalytics, ISO, ouvertures...) sont
// passées au moteur, pour que les deux calculs découpent pareil.
function matrixReq(q){
  const req={op:"matrix",query:q,rows:ENGDIM[MX.row],cols:ENGDIM[MX.col],measure:ENGMEAS[MX.measure]||"count"};
  [["rows",MX.row],["cols",MX.col]].forEach(([f,d])=>{
    if(DIMS[d].kind==="range")req[f+"_ranges"]=DIMS[d].ranges().map(r=>({min:r[0],max:r[1],label:r[2]}));});
  return req;
}
// ---- Mode moteur : blocs calculés par Sillage ---------------------------------
// En mode moteur la page n'a pas le jeu de données : chaque bloc naît avec un emplacement
// (« calcul en cours ») que engineOverlay() remplit avec la réponse du moteur pour les filtres
// courants. Les filtres restent dans l'état S (indices du dictionnaire) : les clics, les vues
// enregistrées et les puces fonctionnent comme avant.
function lcard(kind,dim,extra){
  return '<div class="card" data-eng="'+kind+'" data-dim="'+dim+'"><div class="eb"><p class="muted">calcul en cours&hellip;</p></div>'+(extra||'')+'</div>';
}
const DICTOF={type:"file_type",ctx:"context",subj:"subject",mode:"exposure_mode",style:"picture_style",src:"source",lbl:"color_label",kw:"keyword"};
// Étiquette du moteur -> clé de filtre de la page (indice du dictionnaire, valeur, ou identifiant de dossier).
function pageKey(dim,k){
  if(dim==="cam"||dim==="lens"){const kind=dim==="cam"?"camera":"lens", arr=D.dict[kind]||[];
    const i=arr.findIndex(p=>engineLabel(kind,p,true)===k); return i<0?null:i;}
  if(DICTOF[dim]){const i=(D.dict[DICTOF[dim]]||[]).indexOf(k); return i<0?null:i;}
  if(dim==="year"||dim==="month"||dim==="rate")return +k;
  if(dim==="rej"||dim==="pick"||dim==="edit")return k==="true"?1:0;
  if(dim==="folder"){const id=Object.keys(D.folders||{}).find(x=>D.folders[x]===k); return id===undefined?null:(isNaN(+id)?id:+id);}
  return null;
}
function keyAndLabel(dim,engKey){
  const k=pageKey(dim,engKey);
  return k===null?{key:engKey,label:engLab(dim,engKey)}:{key:k,label:DIMS[dim].lab(k)};
}
function engRows(dim,rows){return rows.map(r=>{const x=keyAndLabel(dim,r.key);return {key:x.key,label:x.label,count:r.count};});}
function pctS(t){return(!t||t.value===null||t.value===undefined||!t.known)?"-":(Math.round(t.value*1000)/10).toString().replace(".",",")+" %";}
function avgS(t){return(!t||!t.known||t.value===null||t.value===undefined)?"-":t.value.toFixed(1).replace(".",",")+" ★";}
function fillCat(el,dim,c){
  const b=el.querySelector(".eb"); if(!b)return;
  b.innerHTML=denom(c.known,c.total)+bars(engRows(dim,c.rows),{filterKey:dim,isOn:r=>S[dim].has(r.key)}); wireRows(b);
}
function rangeReq(dim,q){
  return {op:"histogram",dim:ENGDIM[dim],query:q,ranges:DIMS[dim].ranges().map(r=>({min:r[0],max:r[1],label:r[2]}))};
}
function fillRng(el,dim,c){
  const b=el.querySelector(".eb"); if(!b)return;
  const rg=DIMS[dim].ranges();
  const rows=(c.rows||[]).filter(r=>r.count>0).map(r=>{const x=rg.find(z=>z[2]===r.key)||[r.min,r.max,r.key];
    return {label:r.key,count:r.count,k:[x[0],x[1],x[2]]};});
  b.innerHTML=denom(c.known,c.total)+bars(rows,{filterKey:dim,isOn:r=>rangeOn(S[dim],r.k)}); wireRows(b);
}
function tilesHtml(r){
  const t=(num,lab)=>'<div class="tile"><div class="number mono">'+num+'</div><div class="sub">'+lab+'</div></div>';
  const period=(r.first&&r.last)?(String(r.first).slice(0,10)+" → "+String(r.last).slice(0,10)):"-";
  return '<div class="grid">'+t(fr(r.photos),"Photos (périmètre courant)")+t(esc(period),"Période couverte")+
    t(fr(r.cameras),"Boîtiers")+t(fr(r.lenses),"Objectifs")+t(fr(r.focal_lengths),"Focales distinctes")+
    t(fr(r.exif_usable),"EXIF exploitable")+t(fr(r.incomplete),"Métadonnées incomplètes")+'</div>';
}
function statTilesHtml(r){
  const m=k=>r[k]||{}, v=k=>m(k).value;
  const t=(num,lab,kn)=>'<div class="tile"><div class="number mono">'+num+'</div><div class="sub">'+lab+' &middot; '+fr(kn)+' conn.</div></div>';
  return '<div class="grid">'+
    t(v("median_focal_length")==null?"-":Math.round(v("median_focal_length"))+" mm","Focale médiane",m("median_focal_length").known||0)+
    t(v("median_aperture")==null?"-":"f/"+fmtF(v("median_aperture"),1),"Ouverture médiane",m("median_aperture").known||0)+
    t(v("median_iso")==null?"-":fr(Math.round(v("median_iso"))),"ISO médian",m("median_iso").known||0)+
    t(v("median_shutter_speed")==null?"-":fmtShutter(v("median_shutter_speed")),"Vitesse médiane",m("median_shutter_speed").known||0)+'</div>';
}
// Comparaison de deux ensembles : les lignes « bibliothèque » (note, retouche, rejet, mots-clés...).
function libCompareEng(a,b){
  if(!D.lib)return "";
  const r=(l,x,y)=>'<tr><td class="muted">'+l+'</td><td>'+x+'</td><td>'+y+'</td></tr>';
  const avg=s=>{const t=s.average_rating;return t&&t.known?avgS(t)+" ("+fr(t.known)+" notées)":"-";};
  const rate=k=>s=>{const t=s[k];return pctS(t)+(t&&t.known?" ("+fr(t.known)+" conn.)":"");};
  const top=(rows,f)=>(rows||[]).slice(0,3).map(x=>f(x.key)+" ("+fr(x.count)+")").join(", ")||"-";
  const two=(l,f)=>r(l,f(a),f(b));
  return two("Note moyenne",avg)+two("Retouchées",rate("edited_rate"))+two("Rejetées",rate("rejected_rate"))+
    two("Retenues",rate("picked_rate"))+two("Avec mot-clé",rate("keyword_rate"))+
    two("Étiquettes les plus fréquentes",s=>top(s.top_color_labels,k=>LABEL_FR[k]||k))+
    two("Mots-clés les plus utilisés",s=>top(s.top_keywords,k=>k))+
    two("Logiciels",s=>top(s.top_sources,k=>SRC_FR[k]||k));
}
function matrixHtml(r){
  const ord=(dim,labels)=>{const ix=labels.map((_,i)=>i);
    if(DIMS[dim].kind==="cat"&&!["year","month","rate"].includes(dim))
      ix.sort((a,b)=>String(engLab(dim,labels[a])).localeCompare(String(engLab(dim,labels[b]))));
    return ix;};
  const ro=ord(MX.row,r.rows).slice(0,40), co=ord(MX.col,r.cols).slice(0,40);
  let t='<div class="mx"><table><tr><th class="h">'+esc(DIMS[MX.row].label)+' \\ '+esc(DIMS[MX.col].label)+'</th>';
  for(const c of co)t+='<th class="n">'+esc(engLab(MX.col,r.cols[c]))+'</th>'; t+='</tr>';
  for(const i of ro){t+='<tr><td class="h">'+esc(engLab(MX.row,r.rows[i]))+'</td>';
    for(const c of co){const cell=r.cells[i][c];t+='<td class="n">'+(cell.photos?engVal(MX.measure,cell):'·')+'</td>';}
    t+='</tr>';}
  t+='</table></div>';
  if(r.rows.length>40||r.cols.length>40)t+='<p class="note">Affichage limité à 40 lignes/colonnes ; affinez les filtres.</p>';
  return t+'<p class="note">Calculé par le moteur Sillage.</p>';
}
function fillDrift(el,r){
  const rows=r.years.map(y=>{const rt=y.average_rating.known,edK=y.edited_rate.known,rjK=y.rejected_rate.known;
    return {y:y.year,n:y.photos,rt,rs:(y.average_rating.value||0)*rt,edK,ed:Math.round((y.edited_rate.value||0)*edK),rjK,rj:Math.round((y.rejected_rate.value||0)*rjK)};});
  const idxOf=new Map(r.years.map((y,i)=>[y.year,i]));
  el.innerHTML=driftHtml(rows,()=>keywordTable(r.keywords.map((k,i)=>({label:k.keyword,n:i})),
    (i,y)=>r.keywords[i].per_year[idxOf.get(y)]||0,y=>r.years[idxOf.get(y)].keyword_known,rows.map(x=>x.y)));
}
function libTilesHtml(s,o){
  return '<div class="grid">'+
    tl(fr(o.photos),"Photos (périmètre courant)")+
    tl(pctOf(o.with_library,o.photos),"Avec sidecar ou XMP",fr(o.with_library)+" / "+fr(o.photos))+
    tl(avgS(s.average_rating),"Note moyenne",fr((s.average_rating||{}).known||0)+" notées")+
    tl(pctS(s.rejected_rate),"Rejetées",fr((s.rejected_rate||{}).known||0)+" conn.")+
    tl(pctS(s.picked_rate),"Retenues",fr((s.picked_rate||{}).known||0)+" conn.")+
    tl(pctS(s.edited_rate),"Retouchées",fr((s.edited_rate||{}).known||0)+" conn.")+
    tl(pctS(s.keyword_rate),"Avec mot-clé",fr((s.keyword_rate||{}).known||0)+" conn.")+'</div>'+
    '<p class="note">Une valeur absente d\'un sidecar reste inconnue : elle n\'entre ni dans le taux ni dans la moyenne '+
    '(une photo sans note n\'est pas « 0 étoile »). Les copies d\'une même photo ne sont pas comptées à part.</p>';
}
function fillLt(el,r){
  const dim=el.getAttribute("data-dim"), title=el.getAttribute("data-title"), lim=+el.getAttribute("data-limit");
  const rows=r.rows.slice();
  if(el.hasAttribute("data-bykey"))rows.sort((a,b)=>(+a.key)-(+b.key));
  if(!rows.length){el.innerHTML='<p class="muted">aucune donn&eacute;e</p>';return;}
  const body=rows.map(x=>{const y=keyAndLabel(dim,x.key);
    return '<tr class="click'+(S[dim].has(y.key)?" on":"")+'" data-f="'+dim+'" data-k="'+esc(JSON.stringify(y.key))+'">'+
      '<td>'+esc(y.label)+'</td><td class="n mono">'+fr(x.photos)+'</td><td class="n mono">'+pctS(x.edited_rate)+
      '</td><td class="n mono">'+pctS(x.rejected_rate)+'</td><td class="n mono">'+avgS(x.average_rating)+'</td></tr>';}).join("");
  el.innerHTML='<table><tr><th>'+esc(title)+'</th><th class="n">Photos</th><th class="n">Retouchées</th><th class="n">Rejetées</th><th class="n">Note moy.</th></tr>'+body+'</table>'+
    (r.total>lim?'<p class="note">Les '+lim+' plus fréquents ; affinez les filtres pour en voir d\'autres.</p>':'');
  wireRows(el);
}
// Comparaison rapide : deux valeurs d'une dimension, chacune ajoutée aux filtres courants.
function withDim(q,dim,v){
  const c=JSON.parse(JSON.stringify(q)); c.filters=c.filters||{};
  c.filters[ENGDIM[dim]]=[dim==="year"?+v:v]; return c;
}
function wireQuick(){
  on("qcd","change",e=>{QC.dim=e.target.value||null;QC.a=QC.b=null;render();});
  on("qca","change",e=>{QC.a=e.target.value||null;render();});
  on("qcb","change",e=>{QC.b=e.target.value||null;render();});
}
function fillQuick(el,q){
  const head=vals=>{
    let h='<div class="controls"><label class="muted">Comparer par</label><select id="qcd"><option value="">-</option>'+
      quickDims().map(d=>'<option value="'+d[0]+'"'+(QC.dim===d[0]?" selected":"")+'>'+d[1]+'</option>').join("")+'</select>';
    if(QC.dim){
      const sel=(id,cur)=>'<select id="'+id+'"><option value="">-</option>'+
        vals.map(v=>'<option value="'+esc(v[0])+'"'+(cur===v[0]?" selected":"")+'>'+esc(v[1])+'</option>').join("")+'</select>';
      h+='<span class="A">A</span>'+sel("qca",QC.a)+'<span class="B">B</span>'+sel("qcb",QC.b);
    }
    return h+'</div>';
  };
  if(!QC.dim){el.innerHTML=head([]);wireQuick();return Promise.resolve();}
  return engineCached({op:"histogram",dim:ENGDIM[QC.dim],query:q}).then(c=>{
    if(!el.isConnected)return;
    const vals=c.rows.map(r=>[r.key,keyAndLabel(QC.dim,r.key).label]).sort((a,b)=>String(a[1]).localeCompare(String(b[1])));
    const lab=v=>keyAndLabel(QC.dim,v).label;
    if(!(QC.a&&QC.b)){el.innerHTML=head(vals);wireQuick();return;}
    return engineCached({op:"compare",query_a:withDim(q,QC.dim,QC.a),query_b:withDim(q,QC.dim,QC.b)}).then(cmp=>{
      if(!el.isConnected)return;
      const mA=engMetrics(cmp.a), mB=engMetrics(cmp.b), r=(l,x,y)=>'<tr><td class="muted">'+l+'</td><td>'+x+'</td><td>'+y+'</td></tr>';
      el.innerHTML=head(vals)+'<table><tr><th></th><th class="A">'+esc(lab(QC.a))+'</th><th class="B">'+esc(lab(QC.b))+'</th></tr>'+
        r("Photos",fr(mA.n),fr(mB.n))+r("Focale médiane",mA.mf,mB.mf)+r("Ouverture médiane",mA.ma,mB.ma)+
        r("ISO médian",mA.mi,mB.mi)+r("Vitesse médiane",mA.ms,mB.ms)+r("Top focales",mA.tf,mB.tf)+libCompareEng(cmp.a,cmp.b)+'</table>';
      wireQuick();
    });
  });
}
function engineOverlay(){
  if(!ENG||(TAB!=="explore"&&TAB!=="library"))return;
  const my=++OVSEQ;
  engineLabels().then(()=>{
    if(my!==OVSEQ)return;
    const q=engineQuery();
    if(ENGMISS.length){   // un boîtier ou un objectif filtré n'existe pas côté moteur : le dire, ne rien inventer
      if(LIGHT)document.querySelectorAll(".eb").forEach(b=>{b.innerHTML='<p class="note">Filtre sans équivalent dans le moteur : '+esc(ENGMISS.join(", "))+'</p>';});
      return;
    }
    if(!engineCan(S))return;
    const jobs=[];
    // Un emplacement, une requête, une fonction de remplissage ; une réponse périmée est ignorée.
    const job=(el,req,fn)=>{if(el)jobs.push(engineCached(req).then(r=>{if(my===OVSEQ&&el.isConnected)fn(el,r);}));};
    const byId=id=>document.getElementById(id);
    job(byId("eng-tiles"),{op:"overview",query:q},(e,r)=>{e.innerHTML=tilesHtml(r);});
    job(byId("eng-stat"),{op:"summary",query:q},(e,r)=>{e.innerHTML=statTilesHtml(r);});
    document.querySelectorAll('[data-eng="cat"]').forEach(el=>{const dim=el.getAttribute("data-dim");
      job(el,{op:"histogram",dim:ENGDIM[dim],query:q},(e,c)=>fillCat(e,dim,c));});
    document.querySelectorAll('[data-eng="rng"]').forEach(el=>{const dim=el.getAttribute("data-dim");
      job(el,rangeReq(dim,q),(e,c)=>fillRng(e,dim,c));});
    job(byId("eng-tf"),{op:"top_focals",query:q,limit:12},(e,r)=>{
      e.innerHTML=bars(r.rows.map(x=>{const mm=parseInt(x.key,10);return {label:x.key,count:x.count,k:[mm-0.5,mm+0.5,mm+" mm"]};}),
        {filterKey:"focal",isOn:r=>rangeOn(S.focal,r.k)});
      wireRows(e);});
    job(byId("eng-lcam"),{op:"histogram",dim:"camera",query:q},(e,c)=>{
      e.innerHTML="Boîtiers associés&nbsp;: "+esc(c.rows.map(r=>pageLabel("camera",r.key)+" ("+r.count+")").join(", ")||"-");});
    const mx=byId("eng-mx");
    if(mx&&MX.row!==MX.col&&ENGDIM[MX.row]&&ENGDIM[MX.col])
      job(mx,matrixReq(q),(e,r)=>{
        e.innerHTML=r.rows.length?matrixHtml(r):'<p class="muted">aucune donn&eacute;e pour ce croisement</p>';});
    const gr=byId("eng-grp");
    if(gr&&GRP.a&&GRP.b&&engineCan(GRP.a)&&engineCan(GRP.b)){
      const qa=engineQuery(GRP.a), qb=engineQuery(GRP.b);
      if(!ENGMISS.length)job(gr,{op:"compare",query_a:qa,query_b:qb},(e,r)=>{
        e.innerHTML=grpTable(engMetrics(r.a),engMetrics(r.b),libCompareEng(r.a,r.b))+'<p class="note">Calculé par le moteur Sillage.</p>';});
    }
    job(byId("eng-tl"),{op:"timeline",query:q},(e,r)=>{
      if(!r.cameras.length||!r.first_year){e.innerHTML=timelineHtml(null);return;}
      e.innerHTML=timelineHtml({y0:r.first_year,y1:r.last_year,rows:r.cameras.map(c=>({name:engLab("cam",c.camera),count:c.shots,
        years:new Set(c.years),p:(c.first&&c.last)?(c.first+"→"+c.last):""}))});});
    const qc=byId("eng-qc"); if(qc)jobs.push(fillQuick(qc,q));
    const lt=byId("eng-libtiles");
    if(lt)jobs.push(Promise.all([engineCached({op:"summary",query:q}),engineCached({op:"overview",query:q})]).then(([s2,o])=>{
      if(my===OVSEQ&&lt.isConnected)lt.innerHTML=libTilesHtml(s2,o);}));
    document.querySelectorAll('[data-eng="lt"]').forEach(el=>{
      job(el,{op:"breakdown",dim:ENGDIM[el.getAttribute("data-dim")],limit:+el.getAttribute("data-limit"),query:q},fillLt);});
    job(byId("eng-drift"),{op:"drift",query:q},fillDrift);
    if(byId("map")||byId("eng-top")){
      const F=snapFilters(); F.place=new Set(); const sig=mapSig();
      if(engineCan(F)){const qp=engineQuery(F);
        jobs.push(engineCached({op:"places",query:qp,step:PLACE_STEP}).then(r=>{
          if(my!==OVSEQ)return;
          const cells=new Map(); r.cells.forEach(c=>cells.set(c.lat_index+","+c.lon_index,c.photos));
          MAPENG={sig,cells};
          const den=byId("eng-mden"); if(den)den.innerHTML=denom(r.located,r.total);
          const cv=byId("map"); if(cv&&LIGHT)cv.style.display=cells.size?"":"none";
          const none=byId("eng-mnone"); if(none)none.style.display=cells.size?"none":"";
          if(cv)drawMap();
          const top=byId("eng-top");
          if(top){top.innerHTML=topPlaces([...cells.entries()].map(([k,count])=>({key:k,label:placeLab(k),count}))
            .sort((a,b)=>b.count-a.count||String(a.label).localeCompare(String(b.label))));wireRows(top);}
        }));}
    }
    return Promise.all(jobs);
  }).catch(e=>{   // le calcul local reste affiché ; en mode moteur, dire pourquoi un bloc reste vide
    if(my===OVSEQ&&LIGHT)document.querySelectorAll(".eb,[id^=eng-]").forEach(b=>{if(/calcul en cours/.test(b.textContent))b.innerHTML='<p class="note">Le moteur n\'a pas répondu : '+esc(e&&e.message||e)+'</p>';});
  });
}

// Sonde au chargement : les onglets n'apparaissent que si morfPhoto sait répondre.
let ENGSRC=null;   // source pour laquelle ENG a ete sonde
function probeEngine(){
  ENG=null; ENGSRC=engineSource();
  ENGP=engineCall({op:"describe"},8000).then(()=>{ENG=true;},()=>{ENG=false;}).then(()=>{
    document.querySelectorAll("#tabs .tab.eng").forEach(b=>b.style.display=ENG?"":"none");
    if(ENG&&D&&!LIGHT)engineOverlay();});   // les données sont déjà là : le moteur répond après coup
}

// Badge de version : lit /status (comme la page MeteoHub) pour afficher la version
// du service courant a cote du titre. Silencieux si /status est indisponible.
// Onglets Exploration / Configuration : bascule sans recharger les données (le dataset
// est déjà en mémoire). Câblés une seule fois, hors de #app qui est reconstruit à chaque
// rendu. setTab est aussi appelé par le lien « Configuration » du résumé de périmètre.
function setTab(t){
  TAB=t;
  document.querySelectorAll("#tabs .tab").forEach(b=>b.classList.toggle("on",b.getAttribute("data-tab")===t));
  if(D)render();   // rien à rendre tant que les données ne sont pas chargées
}
document.querySelectorAll("#tabs .tab").forEach(b=>{
  b.addEventListener("click",()=>setTab(b.getAttribute("data-tab")));
});

fetch("/status").then(r=>r.json()).then(s=>{const b=document.getElementById("vb");if(b)b.textContent=s.version?"v"+s.version:"";}).catch(()=>{});
loadSources();
</script>
</body></html>)PAGE";
    return QByteArray(kPage);
}

} // namespace morfanalytics::pages
