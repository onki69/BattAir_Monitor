#pragma once
// Übersichtsseite des Webservers. Lädt die Daten per /api/status nach.

#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>BattAir Monitor</title>
<style>
:root{
  --bg:#f4f5f7;--panel:#fff;--text:#1d2129;--muted:#6b7280;--line:#e3e6eb;
  --accent:#2563eb;--accent-text:#fff;--ok:#15803d;--ok-bg:#dcfce7;--warn:#b45309;--warn-bg:#fef3c7;
  --bad:#b91c1c;--bad-bg:#fee2e2;--idle-bg:#eef0f3;--bar:#e5e7eb;--shadow:0 1px 2px rgba(0,0,0,.06),0 1px 8px rgba(0,0,0,.04);
}
@media (prefers-color-scheme:dark){:root{
  --bg:#111418;--panel:#1a1e24;--text:#e7e9ee;--muted:#9aa1ad;--line:#2b313a;
  --accent:#3b82f6;--ok:#4ade80;--ok-bg:#14301f;--warn:#fbbf24;--warn-bg:#33270c;
  --bad:#f87171;--bad-bg:#3a1616;--idle-bg:#242a32;--bar:#2b313a;--shadow:none;
}}
*{box-sizing:border-box}
body{margin:0;font:15px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--text)}
.wrap{max-width:1280px;margin:0 auto;padding:16px}
header{display:flex;flex-wrap:wrap;gap:12px;align-items:center;justify-content:space-between;margin-bottom:14px}
h1{font-size:22px;margin:0}
.fw{color:var(--muted);font-size:13px;margin-left:8px}
.actions{display:flex;flex-wrap:wrap;gap:8px}
button{font:inherit;border:1px solid var(--line);background:var(--panel);color:var(--text);padding:8px 14px;border-radius:8px;cursor:pointer}
button:hover:not(:disabled){border-color:var(--accent)}
button.primary{background:var(--accent);border-color:var(--accent);color:var(--accent-text);font-weight:600}
button:disabled{opacity:.5;cursor:default}
.panel{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:14px 16px;box-shadow:var(--shadow);margin-bottom:14px}
.status-line{display:flex;align-items:center;gap:10px;flex-wrap:wrap}
.pill{display:inline-block;padding:2px 10px;border-radius:999px;font-size:13px;font-weight:600;background:var(--idle-bg);color:var(--muted)}
.pill.ok{background:var(--ok-bg);color:var(--ok)}.pill.warn{background:var(--warn-bg);color:var(--warn)}
.pill.bad{background:var(--bad-bg);color:var(--bad)}.pill.run{background:var(--accent);color:var(--accent-text)}
.progress{height:6px;background:var(--bar);border-radius:3px;overflow:hidden;margin-top:10px}
.progress>div{height:100%;background:var(--accent);transition:width .5s}
.meta{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:10px 16px;margin-top:12px}
.meta div span{display:block;color:var(--muted);font-size:12px}
.toolbar{display:flex;flex-wrap:wrap;gap:12px;align-items:center;justify-content:space-between;margin-bottom:12px}
.seg{display:inline-flex;border:1px solid var(--line);border-radius:8px;overflow:hidden}
.seg button{border:0;border-radius:0;padding:6px 12px}
.seg button.on{background:var(--accent);color:var(--accent-text)}
.summary{color:var(--muted);font-size:14px}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(330px,1fr));gap:14px}
.card{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:14px;box-shadow:var(--shadow);display:flex;flex-direction:column;gap:10px}
.card.reading{outline:2px solid var(--accent)}
.card.stale{opacity:.8}
.head{display:flex;gap:10px;align-items:flex-start}
.slot{flex:none;min-width:40px;text-align:center;font-weight:700;font-size:13px;padding:4px 6px;border-radius:8px;background:var(--idle-bg)}
.title{flex:1;min-width:0}
.title h2{font-size:16px;margin:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.sub{color:var(--muted);font-size:13px}
.volt{display:flex;align-items:baseline;gap:6px;flex-wrap:wrap}
.big{font-size:30px;font-weight:700;letter-spacing:-.5px}
.unit{color:var(--muted)}
.kpi{color:var(--muted);font-size:13px;margin-left:auto;text-align:right}
.cells{display:flex;gap:6px;align-items:flex-end}
.cell{flex:1;text-align:center;font-size:12px}
.cell .bar{height:64px;background:var(--bar);border-radius:6px;position:relative;overflow:hidden}
.cell .fill{position:absolute;left:0;right:0;bottom:0;background:var(--ok);opacity:.85}
.cell.warn .fill{background:var(--warn)}.cell.bad .fill{background:var(--bad)}
.cell .cv{font-weight:600;margin-top:3px;font-variant-numeric:tabular-nums}
.cell .cn{color:var(--muted)}
dl.facts{display:grid;grid-template-columns:repeat(3,1fr);gap:6px 10px;margin:0}
dl.facts div{min-width:0}
dl.facts dt{color:var(--muted);font-size:12px}
dl.facts dd{margin:0;font-weight:600;font-variant-numeric:tabular-nums;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
details{border-top:1px solid var(--line);padding-top:8px}
details summary{cursor:pointer;color:var(--muted);font-size:13px;user-select:none}
details table{width:100%;border-collapse:collapse;margin-top:6px;font-size:13px}
details td{padding:3px 0;border-bottom:1px dashed var(--line)}
details td:last-child{text-align:right;font-variant-numeric:tabular-nums}
.empty{text-align:center;color:var(--muted);padding:40px 10px}
.tablewrap{overflow-x:auto}
table.list{width:100%;border-collapse:collapse;font-size:14px}
table.list th,table.list td{padding:8px 10px;border-bottom:1px solid var(--line);text-align:left;white-space:nowrap}
table.list th{color:var(--muted);font-weight:600;font-size:12px;cursor:pointer;user-select:none}
table.list td.n{text-align:right;font-variant-numeric:tabular-nums}
table.list tr.reading td{background:var(--idle-bg)}
.err{color:var(--bad)}
footer{color:var(--muted);font-size:12px;text-align:center;margin:20px 0 8px}
.banner{background:var(--warn-bg);color:var(--warn);border-radius:8px;padding:10px 12px;margin-top:12px;font-size:14px}
.banner b{color:inherit}
#settings h2{font-size:18px;margin:0 0 4px}
form fieldset{border:1px solid var(--line);border-radius:10px;padding:12px 14px 14px;margin:14px 0 0}
form legend{font-weight:600;padding:0 6px}
form label{display:block;margin-top:10px;font-size:13px;color:var(--muted)}
form label.check{display:flex;gap:8px;align-items:center;color:var(--text);font-size:14px}
form input[type=text],form input[type=password],form input[type=number]{display:block;width:100%;margin-top:4px;font:inherit;color:var(--text);background:var(--bg);border:1px solid var(--line);border-radius:8px;padding:8px 10px}
form input:focus{outline:2px solid var(--accent);outline-offset:-1px}
form input:disabled{opacity:.5}
.row{display:flex;gap:8px;align-items:stretch}
.row input{flex:1}
.row button{margin-top:4px;white-space:nowrap}
.cols{display:grid;grid-template-columns:2fr 1fr;gap:0 12px}
.cols2{display:grid;grid-template-columns:1fr 1fr;gap:0 12px}
@media (max-width:560px){.cols,.cols2{grid-template-columns:1fr}}
.netlist{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px}
.netlist button{padding:4px 10px;font-size:13px}
.netlist button small{color:var(--muted);margin-left:6px}
.hint{font-size:12px;color:var(--muted);margin-top:4px}
.formmsg{margin-top:12px;font-size:14px;min-height:1.4em}
.formmsg.err{color:var(--bad)}.formmsg.ok{color:var(--ok)}
.formactions{display:flex;flex-wrap:wrap;gap:8px;margin-top:8px}
.formactions .right{margin-left:auto}
.overlay{position:fixed;inset:0;background:rgba(0,0,0,.45);display:flex;align-items:center;justify-content:center;padding:16px;z-index:10}
.overlay .panel{max-width:460px;margin:0}
</style>
</head>
<body>
<div class="wrap">
<header>
  <div><h1>BattAir Monitor<span class="fw" id="fw"></span></h1></div>
  <div class="actions">
    <button class="primary" id="btnScan">Neue Abfrage starten</button>
    <button id="btnRange" title="Nur nach Plugs suchen und die Signalstärke messen, ohne Verbindung">Nur Signal prüfen</button>
    <button id="btnReset" title="Gespeicherte Reihenfolge der Akkus löschen">Reihenfolge zurücksetzen</button>
    <button id="btnSettings" title="WLAN- und MQTT-Einstellungen">Einstellungen</button>
  </div>
</header>

<section class="panel">
  <div class="status-line"><span class="pill" id="pill">…</span><span id="statusText">Lade Daten…</span></div>
  <div class="progress" id="progress" hidden><div id="progressBar" style="width:0"></div></div>
  <div class="meta">
    <div><span>Letzte Abfrage</span><b id="mLast">–</b></div>
    <div><span>Gefundene Plugs</span><b id="mFound">–</b></div>
    <div><span>Nächste Abfrage</span><b id="mNext">–</b></div>
    <div><span>Home Assistant</span><b id="mMqtt">–</b></div>
    <div><span>WLAN</span><b id="mWifi">–</b></div>
    <div><span>Betrieb</span><b id="mMode">–</b></div>
  </div>
  <div class="banner" id="apBanner" hidden></div>
</section>

<div id="mainView">
<div class="toolbar">
  <div class="seg" id="viewSeg"><button data-v="cards" class="on">Karten</button><button data-v="table">Tabelle</button></div>
  <div class="seg" id="filterSeg"><button data-f="all" class="on">Alle</button><button data-f="ok">OK</button><button data-f="problem">Probleme</button></div>
  <div class="summary" id="summary"></div>
</div>

<section id="cards" class="grid"></section>
<section id="table" class="panel tablewrap" hidden></section>
</div>

<section id="settings" class="panel" hidden>
  <h2>Einstellungen</h2>
  <div class="sub" id="setSource"></div>
  <form id="setForm" autocomplete="off">
    <fieldset>
      <legend>WLAN</legend>
      <label>Netzwerk (SSID)
        <div class="row"><input type="text" name="wifiSsid" maxlength="32" spellcheck="false"><button type="button" id="btnWifiScan">Netzwerke suchen</button></div>
      </label>
      <div class="netlist" id="netList"></div>
      <label>Passwort
        <input type="password" name="wifiPassword" maxlength="63" autocomplete="new-password">
      </label>
      <div class="hint" id="wifiPwHint"></div>
      <label class="check"><input type="checkbox" name="wifiPasswordClear" value="1"> Passwort entfernen (offenes Netz)</label>
      <label>Hostname
        <input type="text" name="hostname" maxlength="32" pattern="[A-Za-z0-9]([A-Za-z0-9\-]*[A-Za-z0-9])?" spellcheck="false" required>
      </label>
      <div class="hint" id="hostHint"></div>
    </fieldset>
    <fieldset>
      <legend>MQTT / Home Assistant</legend>
      <label class="check"><input type="checkbox" name="mqttEnabled" value="1"> Daten per MQTT an Home Assistant senden</label>
      <div id="mqttFields">
        <div class="cols">
          <label>Broker (IP oder Hostname)<input type="text" name="mqttBroker" maxlength="64" spellcheck="false"></label>
          <label>Port<input type="number" name="mqttPort" min="1" max="65535"></label>
        </div>
        <div class="cols2">
          <label>Benutzer<input type="text" name="mqttUser" maxlength="64" spellcheck="false" autocomplete="off"></label>
          <label>Passwort<input type="password" name="mqttPassword" maxlength="64" autocomplete="new-password"></label>
        </div>
        <div class="hint" id="mqttPwHint"></div>
        <label class="check"><input type="checkbox" name="mqttPasswordClear" value="1"> MQTT-Passwort entfernen</label>
        <div class="hint">Benutzer leer lassen, wenn der Broker keinen Login verlangt.</div>
      </div>
    </fieldset>
    <label class="check"><input type="checkbox" id="showPw"> Passwörter beim Tippen anzeigen</label>
    <div class="formmsg" id="setMsg"></div>
    <div class="formactions">
      <button type="submit" class="primary" id="btnSave">Speichern &amp; neu starten</button>
      <button type="button" id="btnSetCancel">Abbrechen</button>
      <button type="button" class="right" id="btnSetDefaults" title="Gespeicherte Einstellungen löschen, danach gelten wieder die Werte aus config.h">Auf Standard zurücksetzen</button>
      <button type="button" id="btnRestart">Neustart</button>
    </div>
  </form>
</section>

<footer>BattAirMonitor · Daten werden automatisch aktualisiert</footer>
</div>

<script>
"use strict";
const $=id=>document.getElementById(id);
let data=null,view=localStorage.getItem("view")||"cards",filter="all",sortKey="slot",sortDir=1,timer=null,openDetails=new Set();

const esc=s=>String(s??"").replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
const V=mv=>(mv/1000).toFixed(2);
const V3=mv=>(mv/1000).toFixed(3);
function age(s){
  if(s==null)return "–";
  if(s<60)return "gerade eben";
  if(s<3600)return "vor "+Math.floor(s/60)+" min";
  if(s<86400)return "vor "+Math.floor(s/3600)+" h "+Math.floor(s%3600/60)+" min";
  return "vor "+Math.floor(s/86400)+" d";
}
const abs=e=>e?new Date(e*1000).toLocaleString("de-DE",{dateStyle:"short",timeStyle:"short"}):"";
function dur(s){
  if(s<0)return "–";
  if(s<60)return s+" s";
  if(s<3600)return Math.floor(s/60)+" min "+(s%60)+" s";
  return Math.floor(s/3600)+" h "+Math.floor(s%3600/60)+" min";
}
function prodDate(v){
  const s=String(v);
  if(/^20\d{6}$/.test(s))return s.slice(6,8)+"."+s.slice(4,6)+"."+s.slice(0,4);
  if(v>1.3e9&&v<2.2e9)return new Date(v*1000).toLocaleDateString("de-DE");
  return s+" (0x"+v.toString(16).toUpperCase()+")";
}
const yn=b=>b?"✔":"–";

function stats(b){
  const c=(b.cellsMv||[]).filter(v=>v>0);
  if(!c.length)return null;
  const sum=c.reduce((a,v)=>a+v,0),min=Math.min(...c),max=Math.max(...c);
  return {sum,min,max,avg:sum/c.length,delta:max-min};
}
// Zustand eines Akkus: ok | stale | lost | reading | new
function state(b){
  if(b.reading)return "reading";
  if(b.readOk)return "ok";
  if(b.hasData)return b.seen?"stale":"lost";
  return b.seen?"failed":"new";
}
const STATE={
  ok:["ok","OK"],stale:["warn","Auslesen fehlgeschlagen"],lost:["bad","Nicht gefunden"],
  reading:["run","Wird gelesen…"],failed:["bad","Nicht auslesbar"],new:["","Noch keine Daten"]
};
function deltaClass(d){return d>=60?"bad":d>=30?"warn":"ok"}

function cellBars(b,s){
  const lo=3000,hi=4400;
  return '<div class="cells">'+b.cellsMv.map((mv,i)=>{
    const pct=Math.max(3,Math.min(100,(mv-lo)/(hi-lo)*100));
    const dev=Math.abs(mv-s.avg);
    const cls=mv<3300||dev>=30?"bad":dev>=15?"warn":"";
    return `<div class="cell ${cls}" title="Zelle ${i+1}: ${mv} mV (${mv>=s.avg?"+":""}${Math.round(mv-s.avg)} mV zum Mittel)"><div class="bar"><div class="fill" style="height:${pct}%"></div></div><div class="cv">${V3(mv)}</div><div class="cn">Z${i+1}</div></div>`;
  }).join("")+"</div>";
}

function rows(list){return "<table>"+list.map(([k,v])=>`<tr><td>${esc(k)}</td><td>${esc(v)}</td></tr>`).join("")+"</table>"}
function det(b,key,title,list){
  const id=b.slot+"-"+key,open=openDetails.has(id)?" open":"";
  return `<details data-id="${id}"${open}><summary>${title}</summary>${rows(list)}</details>`;
}

function card(b){
  const st=state(b),[cls,label]=STATE[st],s=b.hasData?stats(b):null;
  let h=`<article class="card ${st==="reading"?"reading":""} ${st==="stale"||st==="lost"?"stale":""}">
  <div class="head"><span class="slot">${esc(b.label)}</span>
   <div class="title"><h2 title="${esc(b.name)}">${esc(b.name)||"–"}</h2>
   <div class="sub">${b.hasData?esc(b.type||"?")+" · "+b.cells+"S · ":""}${esc(b.address||"")}${b.ha?"":" · nicht in HA"}</div></div>
   <span class="pill ${cls}">${label}</span></div>`;
  if(s){
    h+=`<div class="volt"><span class="big">${V(s.sum)}</span><span class="unit">V</span>
      <span class="kpi">Ø ${V3(s.avg)} V<br><span class="pill ${deltaClass(s.delta)}">Δ ${s.delta} mV</span></span></div>`;
    h+=cellBars(b,s);
    h+=`<dl class="facts">
      <div><dt>Zyklen</dt><dd>${b.cycles}</dd></div>
      <div><dt>Temperatur</dt><dd>${b.temp} °C</dd></div>
      <div><dt>Signal</dt><dd>${b.seen?b.rssi+" dBm":"–"}</dd></div>
      <div><dt>Min / Max</dt><dd>${V3(s.min)} / ${V3(s.max)}</dd></div>
      <div><dt>Versuche</dt><dd>${b.attempts||"–"}</dd></div>
      <div><dt>Gelesen</dt><dd title="${abs(b.epoch)}">${age(b.age)}</dd></div></dl>`;
    const hw=b.hw,u=b.user,o=b.oem,x=b.stats,rt=b.rt;
    h+=det(b,"stats","Statistik & Fehler",[["Ladezyklen",x.cycles],["Fehlerprotokoll",x.errorLog],["Ausfälle",x.outages],
      ["Temperatur-Anomalien",x.abnormalTemp],["Überspannung",x.overpressure],["Tiefentladung",x.overdischarge],
      ["Zyklus-Aufzeichnung Nr.",x.loopRecord],["Zyklus Nr.",x.loopCycle]]);
    h+=det(b,"user","Benutzer-Einstellungen",[["Lagerspannung",u.storageMv+" mV"],["Ladeschlussspannung",u.fullChargeMv+" mV"],
      ["Nachladestrom (roh)",u.recharge],["Selbstentlade-Timer",u.selfDischargeTiming],["LED",u.led?"an":"aus"]]);
    h+=det(b,"oem","Hersteller-Parameter",[["Tiefentladeschwelle",o.overDischargeMv+" mV"],["Entladeschluss",o.dischargeMv+" mV"],
      ["Vollladespannung",o.fullChargeMv+" mV"],["Lagerspannung",o.storageMv+" mV"],["Laderate (roh)",o.chargeRate],
      ["Entladerate (roh)",o.dischargeRate],["Betrieb Temp.",o.useTempLow+" … "+o.useTempHigh+" °C"],
      ["Lagerung Temp.",o.storeTempLow+" … "+o.storeTempHigh+" °C"],["Selbstentladung",o.selfDischarge?"an":"aus"]]);
    h+=det(b,"hw","Hardware & Firmware",[["Hardware",hw.hwVersion],["Firmware",hw.swVersion],["BLE-Name",b.bleName||"–"],
      ["Produktionsdatum",prodDate(hw.productionDate)],["OEM-Kunde",hw.oemCustomer],["App-ID",hw.appId],["BLE-ID",hw.bleId],
      ["Balancer",yn(hw.balance)],["Akku-Temperatur",yn(hw.battTemp)],["Umgebungs-Temperatur",yn(hw.ambientTemp)],
      ["Zellspannung",yn(hw.cellVoltage)],["Überladeschutz",yn(hw.overcharge)],["Tiefentladeschutz",yn(hw.overdischarge)]]);
    h+=det(b,"rt","Echtzeit-Rohwerte",[["Laden (roh)",rt.charge],["Entladen (roh)",rt.discharge],["Ladung (roh)",rt.electricity]]);
  }else{
    h+=`<div class="sub">${b.seen?"Gefunden mit "+b.rssi+" dBm, aber noch nicht ausgelesen.":"In der letzten Suche nicht gefunden."}</div>`;
  }
  return h+"</article>";
}

const COLS=[["slot","Platz"],["name","Name"],["type","Typ"],["cells","Zellen"],["sum","Spannung"],["min","Min"],["max","Max"],
  ["delta","Δ mV"],["cycles","Zyklen"],["temp","Temp."],["rssi","RSSI"],["state","Status"],["age","Gelesen"]];
function rowVals(b){
  const s=b.hasData?stats(b):null;
  return {slot:b.slot,name:b.name,type:b.type||"",cells:b.cells??null,sum:s?s.sum:null,min:s?s.min:null,max:s?s.max:null,
    delta:s?s.delta:null,cycles:b.hasData?b.cycles:null,temp:b.hasData?b.temp:null,rssi:b.seen?b.rssi:null,state:state(b),age:b.age};
}
function table(list){
  const r=list.map(b=>({b,v:rowVals(b)}));
  r.sort((a,c)=>{const x=a.v[sortKey],y=c.v[sortKey];if(x==null)return 1;if(y==null)return -1;return (x>y?1:x<y?-1:0)*sortDir;});
  let h='<table class="list"><thead><tr>'+COLS.map(([k,t])=>`<th data-k="${k}">${t}${sortKey===k?(sortDir>0?" ▲":" ▼"):""}</th>`).join("")+"</tr></thead><tbody>";
  for(const {b,v} of r){
    const [cls,label]=STATE[v.state];
    h+=`<tr class="${v.state==="reading"?"reading":""}"><td>${esc(b.label)}</td><td>${esc(v.name)}</td><td>${esc(v.type)}</td>
     <td class="n">${v.cells?v.cells+"S":"–"}</td><td class="n">${v.sum!=null?V(v.sum)+" V":"–"}</td>
     <td class="n">${v.min!=null?V3(v.min):"–"}</td><td class="n">${v.max!=null?V3(v.max):"–"}</td>
     <td class="n">${v.delta!=null?`<span class="pill ${deltaClass(v.delta)}">${v.delta}</span>`:"–"}</td>
     <td class="n">${v.cycles??"–"}</td><td class="n">${v.temp!=null?v.temp+" °C":"–"}</td><td class="n">${v.rssi!=null?v.rssi:"–"}</td>
     <td><span class="pill ${cls}">${label}</span></td><td title="${abs(b.epoch)}">${age(v.age)}</td></tr>`;
  }
  return h+"</tbody></table>";
}

function isProblem(b){const s=state(b);if(s!=="ok"&&s!=="reading")return true;const st=stats(b);return !!st&&st.delta>=30;}

function render(){
  if(!data)return;
  const sc=data.scan,sys=data.sys;
  $("fw").textContent="v"+data.fw;
  const busy=sc.busy;
  ["btnScan","btnRange"].forEach(id=>$(id).disabled=busy);
  const pill=$("pill"),prog=$("progress"),bar=$("progressBar");
  if(sc.state==="scanning"){
    pill.className="pill run";pill.textContent="Suche";
    const p=Math.min(100,sc.phaseElapsed/sc.scanDuration*100);
    $("statusText").textContent=`Suche nach BattAir-Plugs … ${sc.phaseElapsed} / ${sc.scanDuration} s`+(sc.mode==="range"?" (nur Signal)":"");
    prog.hidden=false;bar.style.width=(sc.mode==="range"?p:p*0.25)+"%";
  }else if(sc.state==="reading"){
    pill.className="pill run";pill.textContent="Auslesen";
    const cur=data.batteries.find(b=>b.slot===sc.currentSlot);
    $("statusText").textContent=`Lese Akku ${sc.progress+1} von ${sc.total}`+(cur?`: ${cur.name}`:"");
    prog.hidden=false;bar.style.width=(25+75*(sc.progress/Math.max(1,sc.total)))+"%";
  }else if(busy){
    pill.className="pill run";pill.textContent="Start";$("statusText").textContent="Abfrage wird gestartet …";prog.hidden=true;
  }else{
    prog.hidden=true;
    if(sc.count===0){pill.className="pill";pill.textContent="Bereit";$("statusText").textContent="Noch keine Abfrage seit dem Start.";}
    else{
      const n=data.batteries.length,ok=data.batteries.filter(b=>b.readOk).length;
      const good=sc.lastMode==="range"||ok===n;
      pill.className="pill "+(good?"ok":"warn");pill.textContent=good?"Fertig":"Teilweise";
      $("statusText").textContent=sc.lastMode==="range"?`Signal-Test beendet: ${sc.lastFound} Plugs gefunden.`:`${ok} von ${n} bekannten Akkus ausgelesen.`;
    }
  }
  $("mLast").innerHTML=sc.lastAge!=null?`${age(sc.lastAge)} <span class="sub">${abs(sc.lastEpoch)}</span>`:"–";
  $("mFound").textContent=sc.count?sc.lastFound:"–";
  $("mNext").textContent=sys.deepSleep?"nach dem Aufwachen":sc.nextAuto<0?(busy?"läuft":"nur manuell"):"in "+dur(sc.nextAuto);
  $("mMqtt").innerHTML=!sys.mqttEnabled?"aus":sys.mqttConnected?'<span style="color:var(--ok)">verbunden</span>':'<span class="err">getrennt</span>';
  $("mWifi").innerHTML=sys.wifiConnected?esc(`${sys.ssid} · ${sys.ip} (${sys.wifiRssi} dBm)`):'<span class="err">nicht verbunden</span>';
  const ban=$("apBanner");
  if(sys.restarting){ban.hidden=false;ban.textContent="Das Gerät startet neu …";}
  else if(sys.apActive){
    ban.hidden=false;
    ban.innerHTML=`<b>Einrichtungsmodus:</b> ${sys.wifiConnected?"Das WLAN ist wieder verbunden, der Zugang":"Keine Verbindung zum WLAN"+(sys.ssid?` „${esc(sys.ssid)}“`:"")+". Der ESP"} stellt den Zugang „${esc(sys.apSsid)}“ bereit (http://${esc(sys.apIp)}/). Unter <a href="#" id="banSet">Einstellungen</a> kannst du das WLAN einrichten.`;
    const l=$("banSet");if(l)l.onclick=e=>{e.preventDefault();showSettings(true);};
  }else ban.hidden=true;
  $("mMode").textContent=sys.deepSleep?"Deep Sleep":"Dauerbetrieb"+(sys.autoInterval>0?`, alle ${sys.autoInterval} min`:"");

  let list=data.batteries;
  if(filter==="ok")list=list.filter(b=>state(b)==="ok");
  if(filter==="problem")list=list.filter(isProblem);
  const all=data.batteries,okN=all.filter(b=>b.readOk).length;
  $("summary").textContent=`${all.length} Akkus bekannt · ${okN} OK · ${all.filter(isProblem).length} mit Problemen`;

  const cards=$("cards"),tbl=$("table");
  cards.hidden=view!=="cards";tbl.hidden=view!=="table";
  if(!list.length){
    const msg=all.length?"Keine Akkus für diesen Filter.":"Noch keine BattAir-Plugs bekannt. Starte eine Abfrage.";
    cards.innerHTML=`<div class="empty">${msg}</div>`;tbl.innerHTML=`<div class="empty">${msg}</div>`;return;
  }
  if(view==="cards")cards.innerHTML=list.map(card).join("");else tbl.innerHTML=table(list);
}

// ------------------------------------------------------------ Einstellungen
let settings=null;
const F=()=>$("setForm").elements;
function showSettings(on){
  $("settings").hidden=!on;$("mainView").hidden=on;
  $("btnSettings").classList.toggle("primary",on);
  if(on){loadSettings();window.scrollTo(0,0);}
}
function setMsg(t,cls){const m=$("setMsg");m.textContent=t||"";m.className="formmsg "+(cls||"");}
async function loadSettings(){
  setMsg("Lade Einstellungen …");
  try{
    const r=await fetch("api/settings",{cache:"no-store"});
    if(!r.ok)throw new Error("HTTP "+r.status);
    settings=await r.json();
  }catch(e){setMsg("Einstellungen konnten nicht geladen werden: "+e.message,"err");return;}
  const f=F();
  f.wifiSsid.value=settings.wifiSsid;f.hostname.value=settings.hostname;
  f.wifiPassword.value="";f.wifiPasswordClear.checked=false;
  f.mqttEnabled.checked=settings.mqttEnabled;f.mqttBroker.value=settings.mqttBroker;f.mqttPort.value=settings.mqttPort;
  f.mqttUser.value=settings.mqttUser;f.mqttPassword.value="";f.mqttPasswordClear.checked=false;
  $("setSource").textContent=settings.stored?"Diese Werte wurden im Webinterface gespeichert.":"Es gelten die Standardwerte aus config.h.";
  updateForm();setMsg("");
}
function updateForm(){
  const f=F();
  const pw=(set,clear,input,hint)=>{
    input.disabled=clear.checked;
    input.placeholder=clear.checked?"":set?"•••••• (leer lassen = unverändert)":"kein Passwort gespeichert";
    $(hint).textContent=set&&!clear.checked?"Ein Passwort ist gespeichert. Es wird aus Sicherheitsgründen nicht angezeigt.":"";
  };
  pw(settings&&settings.wifiPasswordSet,f.wifiPasswordClear,f.wifiPassword,"wifiPwHint");
  pw(settings&&settings.mqttPasswordSet,f.mqttPasswordClear,f.mqttPassword,"mqttPwHint");
  const changedSsid=settings&&f.wifiSsid.value.trim()!==settings.wifiSsid;
  if(changedSsid&&settings.wifiPasswordSet&&!f.wifiPassword.value&&!f.wifiPasswordClear.checked)
    $("wifiPwHint").textContent="Neues Netzwerk: Bitte das Passwort eingeben, sonst wird das bisherige verwendet.";
  $("hostHint").textContent="Webseite danach unter http://"+(f.hostname.value.trim()||"…")+".local/";
  $("mqttFields").querySelectorAll("input").forEach(i=>{if(i.name!=="mqttPassword")i.disabled=!f.mqttEnabled.checked;});
  f.mqttPassword.disabled=!f.mqttEnabled.checked||f.mqttPasswordClear.checked;
}
async function wifiScan(start){
  const btn=$("btnWifiScan");btn.disabled=true;btn.textContent="Suche …";
  try{
    const r=await fetch("api/wifi-scan"+(start?"?start=1":""),{cache:"no-store"});
    const j=await r.json();
    if(j.running){setTimeout(()=>wifiScan(false),1500);return;}
    const nets=j.networks.sort((a,b)=>b.rssi-a.rssi);
    $("netList").innerHTML=nets.length?nets.map(n=>`<button type="button" data-ssid="${esc(n.ssid)}">${esc(n.ssid)}<small>${n.rssi} dBm${n.open?" · offen":""}</small></button>`).join(""):'<span class="hint">Keine Netzwerke gefunden.</span>';
  }catch(e){$("netList").innerHTML='<span class="hint err">Suche fehlgeschlagen.</span>';}
  btn.disabled=false;btn.textContent="Netzwerke suchen";
}
function restartOverlay(text){
  const o=document.createElement("div");o.className="overlay";
  o.innerHTML=`<div class="panel"><h2 style="margin-top:0">Neustart</h2><p>${text}</p><p class="sub" id="rsState">Warte auf das Gerät …</p></div>`;
  document.body.appendChild(o);
  const t0=Date.now();
  const poll=async()=>{
    if(Date.now()-t0>4000){
      try{const r=await fetch("api/status",{cache:"no-store"});if(r.ok){location.reload();return;}}catch(e){}
    }
    if(Date.now()-t0>90000){$("rsState").textContent="Das Gerät ist unter dieser Adresse nicht mehr erreichbar. Wurde das WLAN geändert, verbinde dich wieder mit deinem WLAN und öffne die neue Adresse.";return;}
    setTimeout(poll,2000);
  };
  setTimeout(poll,2000);
}
async function postSettings(url,body){
  const r=await fetch(url,{method:"POST",body});
  const j=await r.json().catch(()=>({}));
  if(!r.ok||!j.ok)throw new Error(j.error||("HTTP "+r.status));
  return j;
}
$("setForm").addEventListener("input",updateForm);
$("setForm").addEventListener("change",updateForm);
$("netList").addEventListener("click",e=>{
  const b=e.target.closest("button[data-ssid]");if(!b)return;
  F().wifiSsid.value=b.dataset.ssid;updateForm();F().wifiPassword.focus();
});
$("btnWifiScan").onclick=()=>wifiScan(true);
$("showPw").onchange=e=>{const t=e.target.checked?"text":"password";F().wifiPassword.type=t;F().mqttPassword.type=t;};
$("btnSettings").onclick=()=>showSettings($("settings").hidden);
$("btnSetCancel").onclick=()=>showSettings(false);
$("setForm").onsubmit=async e=>{
  e.preventDefault();
  const f=F();
  if(!f.hostname.checkValidity()){setMsg("Der Hostname darf nur Buchstaben, Ziffern und '-' enthalten.","err");return;}
  const body=new URLSearchParams();
  body.set("wifiSsid",f.wifiSsid.value.trim());body.set("hostname",f.hostname.value.trim());
  if(f.wifiPassword.value&&!f.wifiPasswordClear.checked)body.set("wifiPassword",f.wifiPassword.value);
  if(f.wifiPasswordClear.checked)body.set("wifiPasswordClear","1");
  body.set("mqttEnabled",f.mqttEnabled.checked?"1":"0");
  if(f.mqttEnabled.checked){
    body.set("mqttBroker",f.mqttBroker.value.trim());body.set("mqttPort",f.mqttPort.value);body.set("mqttUser",f.mqttUser.value.trim());
    if(f.mqttPassword.value&&!f.mqttPasswordClear.checked)body.set("mqttPassword",f.mqttPassword.value);
    if(f.mqttPasswordClear.checked)body.set("mqttPasswordClear","1");
  }
  const wifiChanged=f.wifiSsid.value.trim()!==settings.wifiSsid||!!f.wifiPassword.value||f.wifiPasswordClear.checked;
  const host=f.hostname.value.trim();
  $("btnSave").disabled=true;setMsg("Speichere …");
  try{
    await postSettings("api/settings",body);
    restartOverlay(wifiChanged
      ?`Die Einstellungen sind gespeichert. Der ESP verbindet sich jetzt mit „${esc(f.wifiSsid.value.trim())}“. Danach ist er unter <b>http://${esc(host)}.local/</b> erreichbar. Klappt die Verbindung nicht, öffnet er nach etwa einer Minute wieder den Zugang „${esc(data?data.sys.apSsid:"")}“.`
      :`Die Einstellungen sind gespeichert. Die Seite lädt neu, sobald das Gerät wieder da ist.`);
  }catch(err){setMsg(err.message,"err");}
  $("btnSave").disabled=false;
};
$("btnSetDefaults").onclick=async()=>{
  if(!confirm("Alle im Webinterface gespeicherten WLAN- und MQTT-Einstellungen löschen?\nDanach gelten wieder die Werte aus config.h und das Gerät startet neu."))return;
  try{await postSettings("api/settings/reset");restartOverlay("Es gelten wieder die Werte aus config.h.");}catch(err){setMsg(err.message,"err");}
};
$("btnRestart").onclick=async()=>{
  if(!confirm("Gerät jetzt neu starten?"))return;
  try{await postSettings("api/restart");restartOverlay("Das Gerät startet neu.");}catch(err){setMsg(err.message,"err");}
};

async function load(){
  clearTimeout(timer);
  try{
    const r=await fetch("api/status",{cache:"no-store"});
    if(!r.ok)throw new Error("HTTP "+r.status);
    data=await r.json();render();
  }catch(e){
    if(data&&data.scan.busy&&data.sys.wifiOffDuringScan){
      // Erwartet: Das WLAN ist während der Abfrage abgeschaltet
      $("pill").className="pill run";$("pill").textContent="Abfrage";
      $("statusText").textContent="Abfrage läuft. Das WLAN ist dafür abgeschaltet, die Seite verbindet sich danach automatisch wieder.";
      $("progress").hidden=true;
      timer=setTimeout(load,3000);return;
    }
    $("pill").className="pill bad";$("pill").textContent="Offline";
    $("statusText").textContent="Keine Verbindung zum BattAirMonitor ("+e.message+")";
  }
  timer=setTimeout(load,data&&data.scan.busy?2000:15000);
}

async function post(url){
  try{
    const r=await fetch(url,{method:"POST"});
    const j=await r.json().catch(()=>({}));
    if(!r.ok)alert(j.error||("Fehler: HTTP "+r.status));
    else if(url.startsWith("api/scan")&&data){
      data.scan.busy=true;  // damit der WLAN-Ausfall während der Abfrage richtig angezeigt wird
      if(data.sys.wifiOffDuringScan){
        $("pill").className="pill run";$("pill").textContent="Abfrage";
        $("statusText").textContent="Abfrage startet. Das WLAN wird dafür gleich abgeschaltet, die Seite verbindet sich danach automatisch wieder.";
      }
    }
  }catch(e){alert("Keine Verbindung: "+e.message)}
  setTimeout(load,300);
}

$("btnScan").onclick=()=>post("api/scan?mode=full");
$("btnRange").onclick=()=>post("api/scan?mode=range");
$("btnReset").onclick=()=>{
  if(confirm("Gespeicherte Reihenfolge der Akkus löschen?\nDie Plätze (A1, B2 …) und damit die Zuordnung zu den Home-Assistant-Sensoren werden bei der nächsten Abfrage neu vergeben."))post("api/reset-order");
};
document.querySelectorAll("#viewSeg button").forEach(b=>b.onclick=()=>{
  view=b.dataset.v;localStorage.setItem("view",view);
  document.querySelectorAll("#viewSeg button").forEach(x=>x.classList.toggle("on",x===b));render();
});
document.querySelectorAll("#filterSeg button").forEach(b=>b.onclick=()=>{
  filter=b.dataset.f;document.querySelectorAll("#filterSeg button").forEach(x=>x.classList.toggle("on",x===b));render();
});
document.querySelectorAll("#viewSeg button").forEach(x=>x.classList.toggle("on",x.dataset.v===view));
// aufgeklappte Details beim Neuzeichnen offen halten
$("cards").addEventListener("toggle",e=>{
  const id=e.target.dataset&&e.target.dataset.id;if(!id)return;
  e.target.open?openDetails.add(id):openDetails.delete(id);
},true);
$("table").addEventListener("click",e=>{
  const k=e.target.dataset&&e.target.dataset.k;if(!k)return;
  if(sortKey===k)sortDir=-sortDir;else{sortKey=k;sortDir=1;}render();
});
load();
</script>
</body>
</html>
)HTML";
