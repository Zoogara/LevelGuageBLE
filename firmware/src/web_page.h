// The iOS-mode web page, served at http://level.local (or 192.168.4.1) on the gauge's own
// Wi-Fi hotspot. It mirrors the Android app: gauge cards, display options kept in the
// browser, and the calibration stored on the device. Data comes from /api/state (JSON),
// polled 5 times a second.
#pragma once
#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="Level Gauge">
<title>Level Gauge</title>
<style>
:root { color-scheme: light dark; --bg:#fff; --fg:#1c1b1f; --muted:#666; --line:#ccc; --accent:#3f51b5; }
@media (prefers-color-scheme: dark) { :root { --bg:#141218; --fg:#e6e1e5; --muted:#aaa; --line:#444; --accent:#9fa8ff; } }
* { box-sizing: border-box; }
[hidden] { display:none !important; }
html, body { margin:0; height:100%; background:var(--bg); color:var(--fg);
  font: 16px -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
body { display:flex; flex-direction:column; height:100dvh; }
#status { font-size:14px; padding:8px 16px 0; color:var(--muted); }
main { flex:1; min-height:0; overflow:auto; }
#gauge { height:100%; display:flex; flex-direction:column; gap:12px; padding:8px 16px 12px; }
@media (orientation: landscape) { #gauge { flex-direction:row; padding:6px 8px; } }
.card { flex:1; min-height:0; min-width:0; border-radius:16px; padding:12px; display:flex; flex-direction:column;
  align-items:center; justify-content:center; text-align:center; background:#888; color:#fff; }
.card h2 { font-size:18px; font-weight:normal; margin:0; }
.pic { flex:1; min-height:60px; width:100%; position:relative; }
.van { position:absolute; left:21%; width:58%; top:7.5%; height:85%; background:currentColor;
  -webkit-mask:var(--img) center/contain no-repeat; mask:var(--img) center/contain no-repeat; }
.pic canvas { position:absolute; inset:0; width:100%; height:100%; }
.angle { font-size:40px; font-weight:bold; }
.advice { font-size:24px; }
@media (orientation: landscape) and (max-height: 500px) {
  .card { padding:6px; } .card h2 { font-size:14px; } .angle { font-size:28px; } .advice { font-size:18px; } }
#wait { margin:auto; font-size:20px; }
#setup { padding:16px; max-width:600px; margin:0 auto; }
#setup h3 { margin:20px 0 8px; }
label.row { display:flex; justify-content:space-between; align-items:center; padding:6px 0; gap:12px; }
input[type=number] { width:100%; font-size:17px; padding:10px; border:1px solid var(--line); border-radius:6px;
  background:var(--bg); color:var(--fg); }
.field { margin:8px 0; } .field span { display:block; font-size:14px; color:var(--muted); margin-bottom:4px; }
.chips { display:flex; flex-wrap:wrap; gap:8px; margin:6px 0; }
.chips button { border:1px solid var(--line); border-radius:8px; padding:8px 12px; background:transparent; color:var(--fg); font-size:15px; }
.chips button.on { background:var(--accent); border-color:var(--accent); color:#fff; }
button.main, button.alt { width:100%; font-size:17px; padding:12px; border-radius:22px; margin:6px 0; }
button.main { background:var(--accent); color:#fff; border:none; }
button.main:disabled { opacity:.4; }
button.alt { background:transparent; color:var(--accent); border:1px solid var(--line); }
.note { font-size:13px; color:var(--muted); }
nav { display:flex; border-top:1px solid var(--line); padding-bottom:env(safe-area-inset-bottom); }
nav button { flex:1; padding:14px; font-size:16px; background:none; border:none; color:var(--muted); }
nav button.on { color:var(--accent); font-weight:bold; }
input[type=range] { width:100%; }
input[type=file] { width:100%; margin:6px 0; font-size:15px; }
</style>
</head>
<body>
<div id="status">Connecting…</div>
<main>
  <div id="gauge">
    <div id="wait">Waiting for data…</div>
    <div class="card" id="rollCard" hidden><h2>Roll (left / right)</h2>
      <div class="pic"><div class="van" style="--img:url(van_back.png)"></div><canvas></canvas></div>
      <div class="angle"></div><div class="advice"></div></div>
    <div class="card" id="pitchCard" hidden><h2>Pitch (nose / tail)</h2>
      <div class="pic"><div class="van" style="--img:url(van_side.png)"></div><canvas></canvas></div>
      <div class="angle"></div><div class="advice"></div></div>
  </div>
  <div id="setup" hidden>
    <h3>Display (this phone)</h3>
    <label class="row">Reverse roll direction <input type="checkbox" id="flipRoll"></label>
    <label class="row">Reverse pitch direction <input type="checkbox" id="flipPitch"></label>
    <div>Damping (steadier numbers, slower response)</div>
    <div class="chips" id="damping"></div>
    <div id="tiltLabel"></div>
    <input type="range" id="tilt" min="1" max="5" step="0.5">

    <h3>Calibration (stored on the device)</h3>
    <div class="field"><span>Roll level zone (± degrees)</span><input type="number" id="rz" step="0.01" min="0" max="10" inputmode="decimal"></div>
    <div class="field"><span>Pitch level zone (± degrees)</span><input type="number" id="pz" step="0.01" min="0" max="10" inputmode="decimal"></div>
    <div class="field"><span>Wheelbase / track width (cm)</span><input type="number" id="wb" min="0" max="2000" inputmode="numeric"></div>
    <div class="field"><span>Drawbar length (cm)</span><input type="number" id="db" min="0" max="2000" inputmode="numeric"></div>
    <div>Mounting of the sensor unit</div>
    <div class="chips" id="mount"></div>
    <p class="note" id="mountNote" hidden>Changing the mounting clears the zero offsets. Save, level the van, then use
      Zero angles now, and check the reverse switches.</p>
    <button class="main" id="save">Save to device</button>
    <button class="alt" id="zero">Zero angles now</button>
    <button class="alt" id="clear">Clear zero offsets</button>

    <div id="ota" hidden>
      <h3>Firmware</h3>
      <p class="note" id="fwVer"></p>
      <input type="file" id="fwFile" accept=".bin">
      <button class="alt" id="fwGo" disabled>Install firmware</button>
      <progress id="fwBar" value="0" max="100" hidden style="width:100%"></progress>
      <p class="note" id="fwMsg"></p>
    </div>

    <h3>iOS mode</h3>
    <p class="note">This page works while iOS mode is on. Turning it off stops the Wi-Fi hotspot (saving battery);
      double-tap the BOOT button, or use the Android app, to turn it on again.</p>
    <button class="alt" id="iosOff">Turn off iOS mode</button>
  </div>
</main>
<nav><button id="tabGauge" class="on">Gauge</button><button id="tabSetup">Setup</button></nav>
<script>
"use strict";
const $ = id => document.getElementById(id);
const MOUNTS = ["Flat (FRONT arrow forward)", "Upright, FRONT up, lid faces front/rear", "Upright, FRONT up, lid faces a side"];
const DAMPING = { Off: [0, 0], Low: [0.7, 0.1], Medium: [2, 0.2], High: [4, 0.3] };  // tau s, deadband deg
const GREEN = "#2E7D32", AMBER = "#F9A825", RED = "#C62828";

// Display options, kept in this browser like the app keeps them on the phone.
const opt = {
  flipRoll: localStorage.flipRoll === "1",
  flipPitch: localStorage.flipPitch === "1",
  damping: DAMPING[localStorage.damping] ? localStorage.damping : "Medium",
  tilt: Math.min(5, Math.max(1, parseFloat(localStorage.tilt) || 1.5)),
};
function saveOpt() {
  localStorage.flipRoll = opt.flipRoll ? "1" : "0";
  localStorage.flipPitch = opt.flipPitch ? "1" : "0";
  localStorage.damping = opt.damping;
  localStorage.tilt = String(opt.tilt);
}

// Same smoothing as the app: moving average, deadband, big steps pass straight through.
function damper() {
  let smoothed = 0, shown = 0, last = 0, started = false;
  const r1 = x => Math.round(x * 10) / 10;
  return {
    reset() { started = false; },
    update(raw, now) {
      if (!started || Math.abs(raw - smoothed) > 3) {
        started = true; smoothed = raw; shown = r1(raw); last = now; return shown;
      }
      const [tau, band] = DAMPING[opt.damping];
      const dt = Math.max(0, now - last) / 1000; last = now;
      smoothed += (tau <= 0 ? 1 : 1 - Math.exp(-dt / tau)) * (raw - smoothed);
      if (Math.abs(smoothed - shown) >= band) shown = r1(smoothed);
      return shown;
    },
  };
}
const dRoll = damper(), dPitch = damper();

function status(a, zone) { a = Math.abs(a); return a <= zone ? GREEN : a <= zone * 3 ? AMBER : RED; }
function fmt(d) { const r = Math.round(d * 10) / 10; return (r === 0 ? 0 : r).toFixed(1) + "°"; }
function rollAdvice(roll, wb, flip) {
  const x = wb * Math.sin((flip ? -roll : roll) * Math.PI / 180), cm = Math.round(Math.abs(x));
  return cm === 0 ? "Level" : (x < 0 ? "Raise right " : "Raise left ") + cm + " cm";
}
function pitchAdvice(pitch, db, flip) {
  const x = db * Math.sin((flip ? -pitch : pitch) * Math.PI / 180), cm = Math.round(Math.abs(x));
  return cm === 0 ? "Level" : (x < 0 ? "Raise jockey wheel " : "Lower jockey wheel ") + cm + " cm";
}
const tiltDeg = a => Math.max(-20, Math.min(20, a * opt.tilt));

// Two curved +-5 degree scales, one each side of the picture, with a marker line on each.
function scales(canvas, leftDeg, rightDeg, color, marker) {
  const dpr = window.devicePixelRatio || 1, W = canvas.clientWidth, H = canvas.clientHeight;
  if (canvas.width !== Math.round(W * dpr) || canvas.height !== Math.round(H * dpr)) {
    canvas.width = Math.round(W * dpr); canvas.height = Math.round(H * dpr);
  }
  const c = canvas.getContext("2d");
  c.setTransform(dpr, 0, 0, dpr, 0, 0);
  c.clearRect(0, 0, W, H);
  const cx = W / 2, cy = H / 2, r = W / 2 - 10, room = cy - 14;
  if (r <= 20 || room <= 0) return;
  const sweep = Math.asin(Math.min(0.5, Math.max(0, room / r)));
  const pt = (side, deg, rad) => { const a = deg / 5 * sweep; return [cx + side * rad * Math.cos(a), cy - rad * Math.sin(a)]; };
  const line = (p, q, w, col) => { c.strokeStyle = col; c.lineWidth = w; c.beginPath(); c.moveTo(p[0], p[1]); c.lineTo(q[0], q[1]); c.stroke(); };
  c.font = "10px sans-serif"; c.textAlign = "center"; c.fillStyle = color;
  for (const side of [-1, 1]) {
    c.strokeStyle = color; c.lineWidth = 2; c.beginPath();
    if (side > 0) c.arc(cx, cy, r, -sweep, sweep); else c.arc(cx, cy, r, Math.PI - sweep, Math.PI + sweep);
    c.stroke();
    for (let d = -5; d <= 5; d++) {
      const len = d === 0 ? 9 : d % 5 === 0 ? 7 : 4;
      line(pt(side, d, r - len), pt(side, d, r + len), 1, color);
    }
    const top = pt(side, 5, r), bot = pt(side, -5, r);
    c.textBaseline = "bottom"; c.fillText("+5°", top[0], top[1] - 7);
    c.textBaseline = "top"; c.fillText("−5°", bot[0], bot[1] + 7);
  }
  for (const [side, deg] of [[-1, leftDeg], [1, rightDeg]]) {
    const v = Math.max(-5, Math.min(5, deg));
    line(pt(side, v, r - 16), pt(side, v, r + 16), 4, marker);
  }
}

function drawCard(card, angle, zone, advice, picTilt, leftDeg, rightDeg) {
  const bg = status(angle, zone), fg = bg === AMBER ? "#000" : "#fff";
  card.style.background = bg; card.style.color = fg;
  card.querySelector(".van").style.transform = "rotate(" + picTilt + "deg)";
  card.querySelector(".angle").textContent = fmt(angle);
  card.querySelector(".advice").textContent = advice;
  scales(card.querySelector("canvas"), leftDeg, rightDeg, fg, bg === AMBER ? "#0D47A1" : "#00E5FF");
}

let cfg = null, last = null;
function render() {
  const ok = last && last.ok && cfg;
  $("wait").hidden = !!ok; $("rollCard").hidden = !ok; $("pitchCard").hidden = !ok;
  if (!ok) { dRoll.reset(); dPitch.reset(); return; }
  const now = Date.now();
  const rawRoll = dRoll.update(last.r / 100, now), rawPitch = dPitch.update(last.p / 100, now);
  const roll = opt.flipRoll ? -rawRoll : rawRoll, pitch = opt.flipPitch ? -rawPitch : rawPitch;
  // Rear view: positive roll = "raise left" = left side low = anticlockwise.
  drawCard($("rollCard"), roll, cfg.rz / 100, rollAdvice(rawRoll, cfg.wb, opt.flipRoll), -tiltDeg(roll), -roll, roll);
  // Side view, hitch on the left: positive pitch = nose high = clockwise.
  drawCard($("pitchCard"), pitch, cfg.pz / 100, pitchAdvice(rawPitch, cfg.db, opt.flipPitch), tiltDeg(pitch), pitch, -pitch);
}

// ---- Setup form ----
let mountSel = 0, formFor = "";
function chips(el, labels, isOn, onPick) {
  el.innerHTML = "";
  labels.forEach((l, i) => {
    const b = document.createElement("button"); b.textContent = l; b.className = isOn(i, l) ? "on" : "";
    b.onclick = () => onPick(i, l); el.appendChild(b);
  });
}
function drawChips() {
  chips($("damping"), Object.keys(DAMPING), (i, l) => l === opt.damping, (i, l) => { opt.damping = l; saveOpt(); drawChips(); });
  chips($("mount"), MOUNTS, i => i === mountSel, i => { mountSel = i; drawChips(); checkForm(); });
  $("mountNote").hidden = !cfg || mountSel === cfg.m;
  $("tiltLabel").textContent = "Picture tilt: " + opt.tilt.toFixed(1) + "x the real angle";
}
function fillForm() {
  // Re-seed the fields when the device reports a different config (like the app).
  const key = JSON.stringify(cfg);
  if (!cfg || key === formFor) return;
  formFor = key;
  $("rz").value = (cfg.rz / 100).toFixed(2); $("pz").value = (cfg.pz / 100).toFixed(2);
  $("wb").value = cfg.wb; $("db").value = cfg.db; mountSel = cfg.m;
  drawChips(); checkForm();
}
function parsed() {
  const rz = Math.round(parseFloat($("rz").value) * 100), pz = Math.round(parseFloat($("pz").value) * 100);
  const wb = parseInt($("wb").value, 10), db = parseInt($("db").value, 10);
  const inRange = (v, max) => Number.isFinite(v) && v >= 0 && v <= max;
  if (!inRange(rz, 1000) || !inRange(pz, 1000) || !inRange(wb, 2000) || !inRange(db, 2000)) return null;
  return { rz, pz, wb, db, m: mountSel };
}
function checkForm() {
  const p = parsed();
  const same = p && cfg && p.rz === cfg.rz && p.pz === cfg.pz && p.wb === cfg.wb && p.db === cfg.db && p.m === cfg.m;
  $("save").disabled = !p || same;
  $("save").textContent = p ? "Save to device" : "Check values";
}
for (const id of ["rz", "pz", "wb", "db"]) $(id).addEventListener("input", checkForm);

async function post(path) {
  try {
    const r = await fetch(path, { method: "POST" });
    if (!r.ok) alert("The gauge refused that: " + (await r.text()));
  } catch (e) { alert("Could not reach the gauge."); }
  formFor = "";  // refill from what the device kept
}
$("save").onclick = () => {
  const p = parsed(); if (!p) return;
  post("/api/config?" + new URLSearchParams(p));
};
$("zero").onclick = () => {
  if (confirm("Zero angles?\n\nMake sure the gauge is firmly mounted on a known level surface. The current roll and pitch will become 0."))
    post("/api/zero");
};
$("clear").onclick = () => post("/api/clear");
$("iosOff").onclick = () => {
  if (confirm("Turn off iOS mode?\n\nThe gauge's Wi-Fi hotspot stops and this page loses its connection. Double-tap the BOOT button to turn it on again."))
    post("/api/ios?on=0");
};
$("flipRoll").checked = opt.flipRoll; $("flipPitch").checked = opt.flipPitch; $("tilt").value = opt.tilt;
$("flipRoll").onchange = e => { opt.flipRoll = e.target.checked; saveOpt(); };
$("flipPitch").onchange = e => { opt.flipPitch = e.target.checked; saveOpt(); };
$("tilt").oninput = e => { opt.tilt = parseFloat(e.target.value); saveOpt(); drawChips(); };

// ---- Firmware update (only when the gauge reports it supports it) ----
let fwBusy = false, fwWas = null;
$("fwFile").onchange = () => { $("fwGo").disabled = fwBusy || !$("fwFile").files.length; };
$("fwGo").onclick = () => {
  const f = $("fwFile").files[0]; if (!f) return;
  if (!confirm("Install " + f.name + " (" + Math.round(f.size / 1024) + " kB)?\n\nThe gauge restarts when it is done. Keep it powered and stay on this Wi-Fi.")) return;
  const fd = new FormData(); fd.append("firmware", f, f.name);
  const x = new XMLHttpRequest();
  fwBusy = true; fwWas = last && last.v; $("fwGo").disabled = true; $("fwBar").hidden = false; $("fwBar").value = 0;
  $("fwMsg").textContent = "Uploading…";
  x.upload.onprogress = e => { if (e.lengthComputable) $("fwBar").value = e.loaded / e.total * 100; };
  x.onload = () => {
    if (x.status === 200) { $("fwMsg").textContent = "Installed. The gauge is restarting; this page reconnects by itself. The new firmware is kept once it has run for 30 seconds."; }
    else { fwBusy = false; $("fwBar").hidden = true; $("fwMsg").textContent = "Not installed: " + x.responseText; $("fwGo").disabled = false; }
  };
  x.onerror = () => { fwBusy = false; $("fwBar").hidden = true; $("fwMsg").textContent = "The upload was interrupted. The old firmware is still in place."; $("fwGo").disabled = false; };
  x.open("POST", "/api/ota"); x.send(fd);
};
function showFirmware() {
  const ok = last && last.ota; $("ota").hidden = !ok; if (!ok) return;
  $("fwVer").textContent = "Installed firmware: " + last.v;
  if (fwBusy && fwWas !== null && last.v !== fwWas) {  // restarted into the new one
    fwBusy = false; fwWas = null; $("fwBar").hidden = true; $("fwFile").value = ""; $("fwGo").disabled = true;
    $("fwMsg").textContent = "Now running " + last.v + ". It is kept once it has run for 30 seconds.";
  }
}

function tab(setup) {
  $("gauge").hidden = setup; $("setup").hidden = !setup;
  $("tabGauge").className = setup ? "" : "on"; $("tabSetup").className = setup ? "on" : "";
  if (!setup) render();
}
$("tabGauge").onclick = () => tab(false);
$("tabSetup").onclick = () => tab(true);

// ---- Polling ----
let failures = 0;
async function poll() {
  try {
    const ctl = new AbortController(), t = setTimeout(() => ctl.abort(), 2000);
    const r = await fetch("/api/state", { cache: "no-store", signal: ctl.signal });
    clearTimeout(t);
    last = await r.json();
    cfg = { rz: last.rz, pz: last.pz, wb: last.wb, db: last.db, m: last.m };
    failures = 0;
    let st = last.ok ? "Connected" : "Connected, but the gauge cannot read its sensor";
    if (last.b) st += " · Battery " + (last.b / 1000).toFixed(2) + " V (" + last.bp + "%)" + (last.bp <= 15 ? ", low: charge soon" : "");
    $("status").textContent = st;
    fillForm();
    showFirmware();
  } catch (e) {
    if (++failures >= 3) {
      last = null;
      $("status").textContent = "Not connected: join the gauge's LevelGuage Wi-Fi, then reload this page";
    }
  }
  render();
  setTimeout(poll, 200);
}
drawChips();
window.addEventListener("resize", render);
poll();
</script>
</body>
</html>
)rawliteral";
