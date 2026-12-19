// Testet src/web_index.h im Browser-Simulator (jsdom) gegen eine simulierte API.
// Aufruf (im Ordner tools/webtest): npm install && npm test
const fs = require("fs");
const http = require("http");
const { JSDOM, VirtualConsole } = require("jsdom");

const src = fs.readFileSync(process.argv[2] || require("path").join(__dirname, "../../src/web_index.h"), "utf8");
const html = src.match(/R"HTML\(([\s\S]*)\)HTML"/)[1];

const battery = (slot, label, name, extra) => Object.assign({
  slot, label, name, address: "aa:bb:cc:dd:ee:0" + slot, seen: true, readOk: true, hasData: true, reading: false, ha: true,
  rssi: -70, attempts: 1, age: 125, epoch: 1766150000, type: "LiPo", cells: 4, cellsMv: [3851, 3849, 3812, 3855],
  temp: 21, cycles: 42, bleName: "X",
  hw: { hwVersion: "1.2", swVersion: "3.4", versionFlag: 0, appId: 1, bleId: 2, oemCustomer: 3, productionDate: 20230514,
        balance: true, battTemp: true, ambientTemp: false, cellVoltage: true, overcharge: true, overdischarge: false },
  rt: { charge: 0, discharge: 0, electricity: 0 },
  stats: { cycles: 42, errorLog: 0, outages: 0, abnormalTemp: 0, overpressure: 0, overdischarge: 1, loopRecord: 0, loopCycle: 0 },
  user: { storageMv: 3850, fullChargeMv: 4200, recharge: 0, selfDischargeTiming: 3, led: 1 },
  oem: { overDischargeMv: 3000, dischargeMv: 3300, fullChargeMv: 4200, storageMv: 3850, chargeRate: 1, dischargeRate: 2,
         useTempLow: -10, useTempHigh: 60, storeTempLow: 0, storeTempHigh: 45, selfDischarge: 1 },
}, extra);

const state = {
  apActive: true, posts: [],
  settings: { stored: false, wifiSsid: "AltesNetz", wifiPasswordSet: true, hostname: "battairmonitor", mqttEnabled: true,
              mqttBroker: "192.168.178.21", mqttPort: 1883, mqttUser: "xxx", mqttPasswordSet: true },
};
const status = () => ({
  fw: "2.1.0", host: "battairmonitor", uptime: 1000, now: 1766150100,
  scan: { state: "idle", busy: !!state.busy, mode: "full", phaseElapsed: 0, scanDuration: 60, progress: 0, total: 0, currentSlot: -1,
          count: 1, lastAge: 100, lastEpoch: 1766150000, lastMode: "full", lastFound: 2, nextAuto: 3500 },
  sys: { deepSleep: false, autoInterval: 60, option: 0, mqttEnabled: true, mqttConnected: false, haMax: 25,
         wifiConnected: false, ssid: "AltesNetz", wifiRssi: 0, ip: "", apActive: state.apActive, apSsid: "BattAirMonitor-Setup",
         apIp: "192.168.4.1", restarting: false, heap: 100000, wifiOffDuringScan: true },
  batteries: [battery(0, "A1", "Lipo <b>4S</b>"),
              battery(1, "B2", "Akku2", { seen: false, readOk: false, hasData: false, age: null, epoch: null })],
});

const server = http.createServer((req, res) => {
  let body = "";
  req.on("data", c => body += c);
  req.on("end", () => {
    const url = new URL(req.url, "http://x");
    const json = (code, o) => { res.writeHead(code, { "Content-Type": "application/json" }); res.end(JSON.stringify(o)); };
    if (url.pathname === "/") { res.writeHead(200, { "Content-Type": "text/html; charset=utf-8" }); return res.end(html); }
    if (state.offline) { req.socket.destroy(); return; }
    if (url.pathname === "/api/scan" && req.method === "POST") { state.busy = true; return json(202, { ok: true }); }
    if (url.pathname === "/api/status") return json(200, status());
    if (url.pathname === "/api/settings" && req.method === "GET") return json(200, state.settings);
    if (url.pathname === "/api/settings" && req.method === "POST") {
      const p = Object.fromEntries(new URLSearchParams(body));
      state.posts.push(p);
      if (p.wifiPassword && p.wifiPassword.length < 8) return json(400, { ok: false, error: "Das WLAN-Passwort muss 8 bis 63 Zeichen lang sein." });
      return json(200, { ok: true, restart: true });
    }
    if (url.pathname === "/api/wifi-scan") {
      return json(200, { running: false, networks: [{ ssid: "Netz-B", rssi: -80, open: false }, { ssid: "Netz-A", rssi: -50, open: false }, { ssid: "Gast", rssi: -60, open: true }] });
    }
    json(404, {});
  });
});

const sleep = ms => new Promise(r => setTimeout(r, ms));
let failures = 0;
const check = (cond, msg) => { console.log((cond ? "  ok   " : "  FAIL ") + msg); if (!cond) failures++; };

server.listen(0, async () => {
  const base = `http://127.0.0.1:${server.address().port}/`;
  const errors = [];
  const vc = new VirtualConsole();
  vc.on("jsdomError", e => errors.push(e.message));
  vc.on("error", e => errors.push(String(e)));
  const dom = await JSDOM.fromURL(base, { runScripts: "dangerously", resources: "usable", pretendToBeVisual: true, virtualConsole: vc,
    beforeParse(win) {
      win.fetch = (u, opt) => fetch(new URL(u, base), opt);
      win.URLSearchParams = URLSearchParams;
      win.scrollTo = () => {};
    } });
  const w = dom.window, d = w.document, $ = id => d.getElementById(id);
  w.confirm = () => true;
  w.alert = m => errors.push("alert: " + m);
  await sleep(800);

  console.log("Übersicht");
  check(d.querySelectorAll("#cards .card").length === 2, "2 Akku-Karten");
  check($("cards").innerHTML.includes("15.37") && $("cards").innerHTML.includes("&lt;b&gt;4S"), "Spannung und HTML-Escaping");
  check(!$("apBanner").hidden && $("apBanner").textContent.includes("BattAirMonitor-Setup"), "Einrichtungsmodus-Banner sichtbar");
  check($("mWifi").textContent.includes("nicht verbunden"), "WLAN als getrennt angezeigt");
  d.querySelector('#viewSeg button[data-v="table"]').click();
  check(!$("table").hidden && d.querySelectorAll("#table tbody tr").length === 2, "Tabellenansicht");

  console.log("Einstellungen");
  $("banSet").click();
  await sleep(400);
  const f = $("setForm").elements;
  check(!$("settings").hidden && $("mainView").hidden, "Einstellungsseite über Banner-Link geöffnet");
  check(f.wifiSsid.value === "AltesNetz" && f.mqttBroker.value === "192.168.178.21" && f.mqttPort.value === "1883", "Werte geladen");
  check(f.wifiPassword.value === "" && f.wifiPassword.placeholder.includes("unverändert"), "Passwort nicht vorbelegt, Platzhalter 'unverändert'");
  check($("setSource").textContent.includes("config.h"), "Herkunft der Werte angezeigt");

  $("btnWifiScan").click();
  await sleep(400);
  const nets = [...d.querySelectorAll("#netList button")].map(b => b.dataset.ssid);
  check(nets.join(",") === "Netz-A,Gast,Netz-B", "Netzwerkliste nach Signal sortiert: " + nets.join(","));
  d.querySelector('#netList button[data-ssid="Netz-A"]').click();
  check(f.wifiSsid.value === "Netz-A", "Klick auf Netzwerk übernimmt SSID");
  check($("wifiPwHint").textContent.includes("Neues Netzwerk"), "Hinweis: Passwort für neues Netz eingeben");

  f.mqttEnabled.checked = false; f.mqttEnabled.dispatchEvent(new w.Event("change", { bubbles: true }));
  check(f.mqttBroker.disabled && f.mqttUser.disabled, "MQTT-Felder gesperrt, wenn MQTT aus");
  f.mqttEnabled.checked = true; f.mqttEnabled.dispatchEvent(new w.Event("change", { bubbles: true }));
  check(!f.mqttBroker.disabled, "MQTT-Felder wieder frei");

  // zu kurzes Passwort -> Fehlermeldung vom Server
  f.wifiPassword.value = "kurz";
  $("setForm").dispatchEvent(new w.Event("submit", { cancelable: true }));
  await sleep(400);
  check($("setMsg").classList.contains("err") && $("setMsg").textContent.includes("8 bis 63"), "Server-Fehler wird angezeigt");

  f.wifiPassword.value = "geheim12345";
  f.mqttBroker.value = " broker.local ";
  f.mqttPort.value = "1884";
  f.mqttPasswordClear.checked = true; f.mqttPasswordClear.dispatchEvent(new w.Event("change", { bubbles: true }));
  check(f.mqttPassword.disabled, "MQTT-Passwortfeld gesperrt bei 'entfernen'");
  $("setForm").dispatchEvent(new w.Event("submit", { cancelable: true }));
  await sleep(400);
  const p = state.posts[state.posts.length - 1];
  check(p.wifiSsid === "Netz-A" && p.wifiPassword === "geheim12345" && p.hostname === "battairmonitor", "WLAN-Daten gesendet");
  check(p.mqttEnabled === "1" && p.mqttBroker === "broker.local" && p.mqttPort === "1884" && p.mqttUser === "xxx", "MQTT-Daten gesendet (getrimmt)");
  check(p.mqttPasswordClear === "1" && !("mqttPassword" in p), "MQTT-Passwort entfernen gesendet");
  const ov = d.querySelector(".overlay");
  check(!!ov && ov.textContent.includes("battairmonitor.local") && ov.textContent.includes("Netz-A"), "Neustart-Hinweis mit neuer Adresse");

  // ungültiger Hostname wird im Browser abgefangen
  ov.remove();
  f.hostname.value = "mein host";
  const n = state.posts.length;
  $("setForm").dispatchEvent(new w.Event("submit", { cancelable: true }));
  await sleep(200);
  check(state.posts.length === n && $("setMsg").textContent.includes("Hostname"), "Ungültiger Hostname nicht gesendet");

  $("btnSetCancel").click();
  check($("settings").hidden && !$("mainView").hidden, "Abbrechen zeigt wieder die Übersicht");

  console.log("WLAN aus während der Abfrage");
  state.offline = false;
  state.busy = false;
  $("btnScan").click();
  await sleep(300);
  check($("statusText").textContent.includes("WLAN wird dafür gleich abgeschaltet"), "Hinweis beim Start der Abfrage");
  state.offline = true;               // ESP nicht mehr erreichbar
  await sleep(2600);
  check($("pill").textContent === "Abfrage" && $("statusText").textContent.includes("verbindet sich danach"), "kein 'Offline', sondern Hinweis auf abgeschaltetes WLAN");
  state.offline = false;

    check(errors.length === 0, "keine JavaScript-Fehler" + (errors.length ? ": " + errors.join(" | ") : ""));
  console.log(failures ? `\n${failures} Test(s) fehlgeschlagen` : "\nAlle Tests bestanden");
  w.close();
  server.close();
  process.exit(failures ? 1 : 0);
});
