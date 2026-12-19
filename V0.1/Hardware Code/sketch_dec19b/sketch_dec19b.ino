#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PIN_X 34
#define PIN_Y 35
#define PIN_SW 25

#define INV_X false
#define INV_Y false
#define DZ 340

U8G2_SSD1306_128X64_NONAME_1_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
WebServer srv(80);
WebSocketsServer ws(81);

const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>DRIFT 32</title>
<style>
*{margin:0;padding:0;box-sizing:border-box}
body{background:#05070d;color:#fff;font-family:'Courier New',monospace;height:100vh;width:100vw;overflow:hidden;display:flex;align-items:center;justify-content:center;user-select:none}
#wrap{position:relative;width:100vw;height:100vh;display:flex;align-items:center;justify-content:center}
canvas{width:100%;height:100%;max-width:100vw;max-height:100vh;object-fit:contain;display:block}
#hud{position:fixed;top:12px;left:14px;right:14px;display:flex;justify-content:space-between;align-items:center;pointer-events:none;font-weight:bold;gap:8px;flex-wrap:wrap}
.pill{background:rgba(6,10,22,0.72);border:1px solid rgba(255,255,255,0.22);border-radius:8px;padding:6px 12px;font-size:14px;letter-spacing:1px;backdrop-filter:blur(4px)}
#link.ok{border-color:#22ff99;color:#22ff99}
#link.wait{border-color:#ff5577;color:#ff8899}
#drfBadge.on{background:#ff3b5c;border-color:#ff9eb0;color:#fff;box-shadow:0 0 14px rgba(255,59,92,0.7)}
#ctrls{position:fixed;bottom:14px;right:14px;display:flex;gap:8px}
button{background:rgba(12,18,34,0.85);color:#fff;border:1px solid rgba(255,255,255,0.35);border-radius:8px;padding:8px 14px;font-family:inherit;font-size:13px;font-weight:bold;cursor:pointer}
button:active{transform:scale(0.96)}
#waitBox{position:fixed;bottom:16px;left:14px;background:rgba(6,10,22,0.75);border:1px solid rgba(255,255,255,0.2);border-radius:8px;padding:6px 12px;font-size:12px;color:#cfd8ff}
.touch{position:fixed;bottom:64px;left:14px;display:grid;grid-template-columns:repeat(3,48px);grid-template-rows:repeat(2,48px);gap:6px;touch-action:none}
.touch button{width:48px;height:48px;padding:0;font-size:18px;opacity:.78}
.touch #touchLeft{grid-column:1;grid-row:2}
.touch #touchRight{grid-column:3;grid-row:2}
.touch #touchThrottle{grid-column:2;grid-row:1}
.touch #touchBrake{grid-column:2;grid-row:2}
.touch #touchDrift{position:fixed;right:14px;bottom:64px;width:68px;height:48px}
@media (min-width:900px){.touch{opacity:.38}}
</style>
</head>
<body>
<div id="wrap">
<canvas id="cv" width="640" height="360"></canvas>
<div id="hud">
  <div style="display:flex;gap:8px;align-items:center">
    <div class="pill" id="spdBox">0 KMH</div>
    <div class="pill" id="clkBox">00:00.0</div>
    <div class="pill" id="drfBadge">GRIP</div>
    <div class="pill" id="rdBox">DRY</div>
  </div>
  <div style="display:flex;gap:8px;align-items:center">
    <div class="pill" id="scrBox">0</div>
    <div class="pill wait" id="link">ESP32 WAIT</div>
  </div>
</div>
<div id="waitBox">STR: 0.00 | THR: 0.00</div>
<div class="touch" aria-label="Touch controls">
  <button id="touchThrottle" aria-label="Accelerate">▲</button>
  <button id="touchLeft" aria-label="Steer left">◀</button>
  <button id="touchBrake" aria-label="Brake">▼</button>
  <button id="touchRight" aria-label="Steer right">▶</button>
</div>
<button class="touch" id="touchDrift" aria-label="Toggle drift">DRIFT</button>
<div id="ctrls">
  <button id="sndBtn">ENABLE SOUND</button>
  <button id="rstBtn">RESET</button>
</div>
</div>
<script>
const cv = document.getElementById("cv");
const cx2 = cv.getContext("2d");
const W = 640, H = 360, HZ = 148, MAX_SPD = 240;

const elSpd = document.getElementById("spdBox");
const elClk = document.getElementById("clkBox");
const elDrf = document.getElementById("drfBadge");
const elRd = document.getElementById("rdBox");
const elScr = document.getElementById("scrBox");
const elLink = document.getElementById("link");
const elDbg = document.getElementById("waitBox");
const sndBtn = document.getElementById("sndBtn");
const rstBtn = document.getElementById("rstBtn");

let ws = null, link = false, lastRx = 0;
let rawX = 0, rawY = 0, tx = 0, ty = 0;
let keySteer = 0, keyThrottle = 0, touchSteer = 0, touchThrottle = 0;
let carX = 0, spd = 0, dst = 0, crv = 0, tCrv = 0, ang = 0, skyOff = 0;
let nxtSeg = 180, nxtRd = 420;
let rdSt = 0;
let drf = false, offRd = false, started = false;
let gameSec = 0, scr = 0, cmb = 0, frm = 0;
let prevT = performance.now();

const puffs = [];
for (let i = 0; i < 42; i++) puffs.push({x:0,y:0,vx:0,vy:0,lf:0,ml:1,r:2});
const skids = [];

let aCtx = null, engOsc = null, engFlt = null, engGain = null, scrGain = null, rainGain = null, sndOn = false;

function initAudio() {
  if (aCtx) {
    if (aCtx.state === "suspended") aCtx.resume();
    return;
  }
  const AC = window.AudioContext || window.webkitAudioContext;
  if (!AC) return;
  aCtx = new AC();
  engOsc = aCtx.createOscillator();
  engOsc.type = "sawtooth";
  engOsc.frequency.value = 55;
  engFlt = aCtx.createBiquadFilter();
  engFlt.type = "lowpass";
  engFlt.frequency.value = 260;
  engGain = aCtx.createGain();
  engGain.gain.value = 0.0;
  engOsc.connect(engFlt);
  engFlt.connect(engGain);
  engGain.connect(aCtx.destination);
  engOsc.start();

  const bLen = aCtx.sampleRate * 2;
  const nBuf = aCtx.createBuffer(1, bLen, aCtx.sampleRate);
  const nd = nBuf.getChannelData(0);
  for (let i = 0; i < bLen; i++) nd[i] = Math.random() * 2 - 1;

  const sSrc = aCtx.createBufferSource();
  sSrc.buffer = nBuf;
  sSrc.loop = true;
  const sFlt = aCtx.createBiquadFilter();
  sFlt.type = "bandpass";
  sFlt.frequency.value = 1150;
  sFlt.Q.value = 3.2;
  scrGain = aCtx.createGain();
  scrGain.gain.value = 0.0;
  sSrc.connect(sFlt);
  sFlt.connect(scrGain);
  scrGain.connect(aCtx.destination);
  sSrc.start();

  const rSrc = aCtx.createBufferSource();
  rSrc.buffer = nBuf;
  rSrc.loop = true;
  const rFlt = aCtx.createBiquadFilter();
  rFlt.type = "lowpass";
  rFlt.frequency.value = 850;
  rainGain = aCtx.createGain();
  rainGain.gain.value = 0.0;
  rSrc.connect(rFlt);
  rFlt.connect(rainGain);
  rainGain.connect(aCtx.destination);
  rSrc.start();
}

sndBtn.onclick = () => {
  initAudio();
  sndOn = !sndOn;
  sndBtn.textContent = sndOn ? "SOUND: ON" : "SOUND: OFF";
};

rstBtn.onclick = () => {
  carX = 0; spd = 0; dst = 0; crv = 0; tCrv = 0; ang = 0;
  nxtSeg = 180; nxtRd = 420; rdSt = 0; drf = false;
  started = false; gameSec = 0; scr = 0; cmb = 0;
  skids.length = 0;
  for (const p of puffs) p.lf = 0;
};

function toggleDrift() {
  drf = !drf;
  if (!drf && cmb > 0) {
    scr += cmb;
    cmb = 0;
  }
}

window.addEventListener("keydown", (e) => {
  if (e.code === "ArrowLeft" || e.code === "KeyA") keySteer = -1;
  if (e.code === "ArrowRight" || e.code === "KeyD") keySteer = 1;
  if (e.code === "ArrowUp" || e.code === "KeyW") keyThrottle = 1;
  if (e.code === "ArrowDown" || e.code === "KeyS") keyThrottle = -1;
  if (e.code === "Space" && !e.repeat) toggleDrift();
  if (e.code === "KeyR" && !e.repeat) rstBtn.click();
});

window.addEventListener("keyup", (e) => {
  if (e.code === "ArrowLeft" || e.code === "KeyA") keySteer = 0;
  if (e.code === "ArrowRight" || e.code === "KeyD") keySteer = 0;
  if (e.code === "ArrowUp" || e.code === "KeyW") keyThrottle = 0;
  if (e.code === "ArrowDown" || e.code === "KeyS") keyThrottle = 0;
});

function bindHold(id, setPressed) {
  const button = document.getElementById(id);
  if (!button) return;
  const start = (e) => { e.preventDefault(); setPressed(true); };
  const stop = (e) => { e.preventDefault(); setPressed(false); };
  button.addEventListener("pointerdown", start);
  button.addEventListener("pointerup", stop);
  button.addEventListener("pointercancel", stop);
  button.addEventListener("pointerleave", stop);
}

bindHold("touchLeft", (pressed) => { touchSteer = pressed ? -1 : 0; });
bindHold("touchRight", (pressed) => { touchSteer = pressed ? 1 : 0; });
bindHold("touchThrottle", (pressed) => { touchThrottle = pressed ? 1 : 0; });
bindHold("touchBrake", (pressed) => { touchThrottle = pressed ? -1 : 0; });
document.getElementById("touchDrift").addEventListener("pointerdown", (e) => {
  e.preventDefault();
  toggleDrift();
});

function fmtClk(s) {
  const m = Math.floor(s / 60);
  const r = s % 60;
  const w = Math.floor(r);
  const d = Math.floor((r - w) * 10);
  return String(m).padStart(2, "0") + ":" + String(w).padStart(2, "0") + "." + d;
}

function connectWs() {
  try {
    ws = new WebSocket("ws://" + location.hostname + ":81/");
    ws.onopen = () => { link = true; lastRx = performance.now(); };
    ws.onclose = () => { link = false; setTimeout(connectWs, 1200); };
    ws.onerror = () => { link = false; };
    ws.onmessage = (e) => {
      const p = String(e.data).split(",");
      if (p.length < 3) return;
      const sx = parseFloat(p[0]);
      const sy = parseFloat(p[1]);
      const bt = parseInt(p[2], 10);
      if (!Number.isNaN(sx)) rawX = Math.max(-1, Math.min(1, sx));
      if (!Number.isNaN(sy)) rawY = Math.max(-1, Math.min(1, sy));
      if (bt === 1) {
        toggleDrift();
      }
      lastRx = performance.now();
      link = true;
    };
  } catch (err) {
    setTimeout(connectWs, 1500);
  }
}
connectWs();

setInterval(() => {
  const clk = fmtClk(gameSec);
  const rc = rdSt === 2 ? "W" : (rdSt === 1 ? "G" : "D");
  const rpm = Math.round(Math.min(100, Math.max(0, (spd / MAX_SPD) * 88 + Math.max(0, ty) * 12)));
  if (ws && ws.readyState === 1) {
    ws.send(Math.round(spd) + "," + clk + "," + (drf ? 1 : 0) + "," + rc + "," + rpm);
  }
  elSpd.textContent = Math.round(spd) + " KMH";
  elClk.textContent = clk;
  elDrf.textContent = drf ? "DRIFT" : "GRIP";
  elDrf.className = drf ? "pill on" : "pill";
  elRd.textContent = rdSt === 2 ? "WET" : (rdSt === 1 ? "WRN" : "DRY");
  elScr.textContent = cmb > 0 ? (scr + " +" + cmb) : String(scr);
  elLink.textContent = link ? "ESP32 LIVE" : "ESP32 WAIT";
  elLink.className = link ? "pill ok" : "pill wait";
  elDbg.textContent = "STR: " + tx.toFixed(2) + " | THR: " + ty.toFixed(2);
}, 100);

function spawnPuff(x, y, vx, vy, r) {
  for (let i = 0; i < puffs.length; i++) {
    const q = puffs[i];
    if (q.lf <= 0) {
      q.x = x; q.y = y; q.vx = vx; q.vy = vy;
      q.lf = 0.52; q.ml = 0.52; q.r = r;
      return;
    }
  }
}

function update(dt, now) {
  if (!link || now - lastRx > 400) {
    if (now - lastRx > 400) link = false;
    tx = touchSteer || keySteer;
    ty = touchThrottle || keyThrottle;
  } else {
    tx = rawX;
    ty = rawY;
    if (touchSteer !== 0 || keySteer !== 0) tx = touchSteer || keySteer;
    if (touchThrottle !== 0 || keyThrottle !== 0) ty = touchThrottle || keyThrottle;
  }

  if (ty > 0.08 && !started) started = true;
  if (started) gameSec += dt;

  if (ty > 0) spd += ty * 95 * dt;
  else if (ty < 0) spd += ty * 155 * dt;
  else spd -= 14 * dt;

  if (offRd && spd > 95) spd -= 55 * dt;
  spd = Math.max(0, Math.min(MAX_SPD, spd));

  if (dst >= nxtSeg) {
    const choices = [0, 0.5, -0.5, 0.95, -0.95];
    tCrv = choices[Math.floor(Math.random() * choices.length)];
    nxtSeg = dst + 140 + Math.random() * 190;
  }
  if (dst >= nxtRd) {
    rdSt = (rdSt + 1) % 3;
    nxtRd = dst + 460;
  }
  crv += (tCrv - crv) * Math.min(dt * 1.45, 1) * (0.25 + 0.75 * (spd / MAX_SPD));

  const sr = spd / MAX_SPD;
  const grip = rdSt === 2 ? 1.28 : 1.0;
  const steerPow = drf ? 1.48 * grip : 1.08;
  carX += tx * steerPow * (0.28 + sr * 0.92) * dt;
  carX -= crv * sr * (drf ? 1.18 : 0.74) * grip * dt;
  carX = Math.max(-1.32, Math.min(1.32, carX));
  offRd = Math.abs(carX) > 1.02;

  let tAng = 0;
  if (spd > 12) {
    tAng = drf ? (tx * 1.15 - crv * 0.35) : (tx * 0.32);
    tAng = Math.max(-1.05, Math.min(1.05, tAng));
  }
  ang += (tAng - ang) * Math.min(dt * (drf ? 7.5 : 10), 1);

  dst += spd * 0.32 * dt;
  skyOff += crv * spd * 0.24 * dt;

  if (drf && spd > 32 && Math.abs(ang) > 0.22 && !offRd) {
    cmb += Math.round((spd * 0.38 + Math.abs(ang) * 40) * dt);
  } else {
    if (cmb > 0) { scr += cmb; cmb = 0; }
    if (spd > 20 && !offRd) scr += Math.round(spd * 0.1 * dt);
  }

  const carSX = W * 0.5 + carX * 75;
  const carSY = 316;
  const driftingNow = drf && spd > 28 && Math.abs(ang) > 0.2;
  if ((driftingNow || (offRd && spd > 20)) && (frm & 1) === 0) {
    spawnPuff(carSX - 34 + ang * 8, carSY + 4, -ang * 45 - 22, -26 - Math.random() * 24, 5);
    spawnPuff(carSX + 34 + ang * 8, carSY + 4, -ang * 45 + 22, -26 - Math.random() * 24, 5);
  }
  if (driftingNow) {
    skids.push({x1: carSX - 32, x2: carSX + 32, y: carSY + 12, a: rdSt === 2 ? 0.55 : 0.48});
    if (skids.length > 48) skids.shift();
  }
  for (let i = skids.length - 1; i >= 0; i--) {
    skids[i].y += (65 + spd * 1.15) * dt;
    skids[i].a -= 0.9 * dt;
    if (skids[i].a <= 0 || skids[i].y > H + 10) skids.splice(i, 1);
  }
  for (const q of puffs) {
    if (q.lf > 0) {
      q.x += q.vx * dt;
      q.y += q.vy * dt;
      q.r += 24 * dt;
      q.lf -= dt;
    }
  }

  if (aCtx && sndOn) {
    const t = aCtx.currentTime;
    engOsc.frequency.setTargetAtTime(52 + sr * 185, t, 0.04);
    engFlt.frequency.setTargetAtTime(220 + sr * 900, t, 0.05);
    engGain.gain.setTargetAtTime(0.05 + sr * 0.09, t, 0.06);
    const scVol = (driftingNow && !offRd) ? Math.min(0.11, sr * Math.abs(ang) * 0.14) : 0;
    scrGain.gain.setTargetAtTime(scVol, t, 0.05);
    rainGain.gain.setTargetAtTime(rdSt === 2 ? 0.045 : 0, t, 0.25);
  } else if (aCtx) {
    const t = aCtx.currentTime;
    engGain.gain.setTargetAtTime(0, t, 0.05);
    scrGain.gain.setTargetAtTime(0, t, 0.05);
    rainGain.gain.setTargetAtTime(0, t, 0.05);
  }
}

function drawSky() {
  const g = cx2.createLinearGradient(0, 0, 0, HZ);
  if (rdSt === 0) {
    g.addColorStop(0, "#1c194f");
    g.addColorStop(0.48, "#8c2c69");
    g.addColorStop(0.82, "#f0683c");
    g.addColorStop(1, "#ffca62");
  } else if (rdSt === 1) {
    g.addColorStop(0, "#15122e");
    g.addColorStop(0.55, "#4c2649");
    g.addColorStop(0.88, "#bd5e32");
    g.addColorStop(1, "#e5a64a");
  } else {
    g.addColorStop(0, "#040712");
    g.addColorStop(0.6, "#0b1a36");
    g.addColorStop(1, "#1b3a63");
  }
  cx2.fillStyle = g;
  cx2.fillRect(0, 0, W, HZ);

  const sx = W * 0.72 - crv * 68;
  const so = ((skyOff % 640) + 640) % 640;

  if (rdSt === 0) {
    cx2.save();
    cx2.beginPath();
    cx2.arc(sx, HZ - 34, 34, 0, Math.PI * 2);
    cx2.clip();
    const sg = cx2.createLinearGradient(0, HZ - 68, 0, HZ);
    sg.addColorStop(0, "#fff29a");
    sg.addColorStop(1, "#ff4d6d");
    cx2.fillStyle = sg;
    cx2.fillRect(sx - 36, HZ - 70, 72, 72);
    cx2.fillStyle = "#f0683c";
    for (let k = 0; k < 5; k++) cx2.fillRect(sx - 36, HZ - 26 + k * 6, 72, 2 + k * 0.5);
    cx2.restore();
  } else if (rdSt === 1) {
    cx2.fillStyle = "rgba(255,212,128,0.88)";
    cx2.beginPath();
    cx2.arc(sx, HZ - 24, 24, 0, Math.PI * 2);
    cx2.fill();
  } else {
    cx2.fillStyle = "#dfefff";
    for (let i = 0; i < 36; i++) {
      const rx = ((i * 97 + so * 0.25) % W);
      const ry = 10 + ((i * 37) % (HZ - 35));
      if (((frm + i * 11) % 30) !== 0) cx2.fillRect(rx, ry, (i % 4 === 0) ? 2 : 1, (i % 4 === 0) ? 2 : 1);
    }
    cx2.fillStyle = "#eef6ff";
    cx2.beginPath();
    cx2.arc(sx, 48, 17, 0, Math.PI * 2);
    cx2.fill();
    cx2.fillStyle = "#08142b";
    cx2.beginPath();
    cx2.arc(sx + 7, 44, 15, 0, Math.PI * 2);
    cx2.fill();
  }

  const mCol = rdSt === 0 ? "#2d1a47" : (rdSt === 1 ? "#2b1c30" : "#070f21");
  const mCol2 = rdSt === 0 ? "#472158" : (rdSt === 1 ? "#3d2638" : "#0d1b36");
  const pts = [18,46,24,62,30,52,16,58,28,44];

  for (let layer = 0; layer < 2; layer++) {
    cx2.fillStyle = layer === 0 ? mCol2 : mCol;
    const shift = layer === 0 ? so * 0.5 : so;
    const scale = layer === 0 ? 1.0 : 0.62;
    cx2.beginPath();
    cx2.moveTo(0, HZ);
    for (let x = 0; x <= W; x += 8) {
      const wx = ((x + shift) % W + W) % W;
      const fi = (wx / W) * pts.length;
      const i0 = Math.floor(fi) % pts.length;
      const i1 = (i0 + 1) % pts.length;
      const f = fi - Math.floor(fi);
      const h = (pts[i0] + (pts[i1] - pts[i0]) * f) * scale;
      cx2.lineTo(x, HZ - h);
    }
    cx2.lineTo(W, HZ);
    cx2.closePath();
    cx2.fill();
  }
}

function drawProp(x, y, p, right, wz) {
  if (x < -80 || x > W + 80) return;
  const sc = 0.25 + p * 1.45;
  if (rdSt === 2) {
    const ph = 52 * sc;
    const arm = (right ? -14 : 14) * sc;
    cx2.strokeStyle = "#48607e";
    cx2.lineWidth = Math.max(1.5, 3 * sc);
    cx2.beginPath();
    cx2.moveTo(x, y);
    cx2.lineTo(x, y - ph);
    cx2.lineTo(x + arm, y - ph);
    cx2.stroke();
    cx2.fillStyle = "rgba(130,235,255,0.28)";
    cx2.beginPath();
    cx2.arc(x + arm, y - ph + 2, 10 * sc, 0, Math.PI * 2);
    cx2.fill();
    cx2.fillStyle = "#c8f8ff";
    cx2.beginPath();
    cx2.arc(x + arm, y - ph + 2, 3 * sc, 0, Math.PI * 2);
    cx2.fill();
  } else if (rdSt === 0) {
    const th = 42 * sc;
    cx2.strokeStyle = "#2b162e";
    cx2.lineWidth = Math.max(2, 5 * sc);
    cx2.beginPath();
    cx2.moveTo(x, y);
    cx2.quadraticCurveTo(x + (right ? 4 : -4) * sc, y - th * 0.6, x, y - th);
    cx2.stroke();
    cx2.fillStyle = "#196e46";
    for (let k = -2; k <= 2; k++) {
      cx2.beginPath();
      cx2.ellipse(x + k * 9 * sc, y - th + Math.abs(k) * 3 * sc, 11 * sc, 3.6 * sc, k * 0.42, 0, Math.PI * 2);
      cx2.fill();
    }
  } else {
    const h = 30 * sc;
    cx2.fillStyle = "#3f2e1f";
    cx2.fillRect(x - 3 * sc, y - h, 6 * sc, h);
    cx2.fillStyle = (wz % 36 === 0) ? "#3a5a3c" : "#4b6b3e";
    cx2.beginPath();
    cx2.moveTo(x, y - h - 18 * sc);
    cx2.lineTo(x - 14 * sc, y - h + 6 * sc);
    cx2.lineTo(x + 14 * sc, y - h + 6 * sc);
    cx2.closePath();
    cx2.fill();
  }
}

function drawRoad() {
  for (let y = HZ; y < H; y++) {
    const p = (y - HZ) / (H - HZ);
    const inv = 1 - p;
    const rc = W * 0.5 - carX * (p * 185 + 8) + crv * inv * inv * 240;
    const rw = 18 + p * 265;
    const cw = 3 + p * 20;
    const z = 14 / (p + 0.06) + dst;
    const band = Math.floor(z * 0.35) & 1;
    const dash = Math.floor(z * 0.55) & 1;

    if (rdSt === 0) cx2.fillStyle = band ? "#1a5c35" : "#134729";
    else if (rdSt === 1) cx2.fillStyle = band ? "#865732" : "#704728";
    else cx2.fillStyle = band ? "#0b1c1f" : "#081417";
    cx2.fillRect(0, y, W, 1);

    const lx = rc - rw;
    const rx = rc + rw;

    if (rdSt === 0) cx2.fillStyle = band ? "#e63946" : "#f1f5f9";
    else if (rdSt === 1) cx2.fillStyle = band ? "#eab308" : "#27272a";
    else cx2.fillStyle = band ? "#00e5ff" : "#cbd5e1";
    cx2.fillRect(lx - cw, y, cw + 1, 1);
    cx2.fillRect(rx, y, cw + 1, 1);

    if (rdSt === 0) cx2.fillStyle = band ? "#393c4a" : "#303340";
    else if (rdSt === 1) cx2.fillStyle = band ? "#4a4440" : "#403b37";
    else cx2.fillStyle = band ? "#182233" : "#131b29";
    cx2.fillRect(lx, y, rw * 2 + 1, 1);

    if (dash === 0) {
      const mw = Math.max(1.5, p * 7);
      cx2.fillStyle = rdSt === 2 ? "#7dd3fc" : (rdSt === 1 ? "#fde047" : "#f8fafc");
      cx2.fillRect(rc - mw * 0.5, y, mw, 1);
    }

    if (rdSt === 1 && ((y * 13 + Math.floor(z * 4)) % 31) === 0) {
      cx2.fillStyle = "rgba(218,176,120,0.45)";
      const ox = lx + 10 + ((y * 47) % Math.max(12, Math.floor(rw * 2 - 20)));
      cx2.fillRect(ox, y, 2 + p * 4, 1);
    } else if (rdSt === 2 && ((y * 17 + Math.floor(z * 2.5)) % 23) === 0) {
      cx2.fillStyle = "rgba(90,220,255,0.28)";
      const ox = lx + 12 + ((y * 59) % Math.max(12, Math.floor(rw * 2 - 28)));
      cx2.fillRect(ox, y, 8 + p * 26, 1);
    }
  }

  if (rdSt === 2) {
    const carSX = W * 0.5 + carX * 75;
    const lg = cx2.createLinearGradient(0, 305, 0, HZ + 25);
    lg.addColorStop(0, "rgba(210,245,255,0.22)");
    lg.addColorStop(1, "rgba(210,245,255,0)");
    cx2.fillStyle = lg;
    cx2.beginPath();
    cx2.moveTo(carSX - 28, 305);
    cx2.lineTo(carSX - 105 - ang * 40, HZ + 25);
    cx2.lineTo(carSX + 105 - ang * 40, HZ + 25);
    cx2.lineTo(carSX + 28, 305);
    cx2.closePath();
    cx2.fill();
  }

  const step = 18;
  const bz = Math.floor(dst / step) * step;
  for (let wz = bz + 216; wz >= bz + 14; wz -= step) {
    const dz = wz - dst;
    if (dz < 14 || dz > 220) continue;
    const p = 14 / dz - 0.06;
    if (p <= 0.02 || p >= 1.1) continue;
    const inv = 1 - p;
    const y = HZ + p * (H - HZ);
    const rc = W * 0.5 - carX * (p * 185 + 8) + crv * inv * inv * 240;
    const rw = 18 + p * 265;
    const off = rw + 24 + p * 54;
    drawProp(rc - off, y, p, false, wz);
    drawProp(rc + off, y, p, true, wz);
  }
}

function drawSkidsAndSmoke() {
  for (const s of skids) {
    cx2.fillStyle = "rgba(10,12,18," + s.a.toFixed(2) + ")";
    cx2.fillRect(s.x1 - 7, s.y, 14, 10);
    cx2.fillRect(s.x2 - 7, s.y, 14, 10);
  }
  for (const q of puffs) {
    if (q.lf <= 0) continue;
    const a = (q.lf / q.ml) * 0.55;
    cx2.fillStyle = rdSt === 2 ? "rgba(180,220,255," + a.toFixed(2) + ")" : "rgba(238,242,248," + a.toFixed(2) + ")";
    cx2.beginPath();
    cx2.arc(q.x, q.y, q.r, 0, Math.PI * 2);
    cx2.fill();
  }
}

function drawCar() {
  const cx = W * 0.5 + carX * 75;
  const jolt = (offRd && spd > 15 && (frm & 1)) ? -3 : 0;
  const cy = 314 + jolt;
  const tl = ang * 18;
  const braking = ty < -0.15;

  cx2.save();
  cx2.translate(cx, cy);
  cx2.rotate(ang * 0.14);

  cx2.fillStyle = "rgba(0,0,0,0.45)";
  cx2.beginPath();
  cx2.ellipse(0, 14, 52, 10, 0, 0, Math.PI * 2);
  cx2.fill();

  cx2.fillStyle = "#111827";
  cx2.fillRect(-48, -6, 16, 20);
  cx2.fillRect(32, -6, 16, 20);

  const bg = cx2.createLinearGradient(0, -34, 0, 12);
  bg.addColorStop(0, "#ff2a5f");
  bg.addColorStop(0.55, "#d61a4c");
  bg.addColorStop(1, "#7c0a2b");
  cx2.fillStyle = bg;
  cx2.beginPath();
  cx2.moveTo(-44, 10);
  cx2.lineTo(-42, -14);
  cx2.lineTo(-26 + tl * 0.5, -34);
  cx2.lineTo(26 + tl * 0.5, -34);
  cx2.lineTo(42, -14);
  cx2.lineTo(44, 10);
  cx2.closePath();
  cx2.fill();

  cx2.fillStyle = "#0e1726";
  cx2.beginPath();
  cx2.moveTo(-29 + tl * 0.25, -14);
  cx2.lineTo(-22 + tl * 0.5, -31);
  cx2.lineTo(22 + tl * 0.5, -31);
  cx2.lineTo(29 + tl * 0.25, -14);
  cx2.closePath();
  cx2.fill();

  cx2.fillStyle = "rgba(110,210,255,0.28)";
  cx2.fillRect(-16 + tl * 0.4, -29, 12, 12);

  cx2.fillStyle = "#1f2937";
  cx2.fillRect(-46 + tl * 0.3, -22, 92, 5);
  cx2.fillStyle = "#ff4d79";
  cx2.fillRect(-48 + tl * 0.3, -23, 6, 7);
  cx2.fillRect(42 + tl * 0.3, -23, 6, 7);

  cx2.fillStyle = braking ? "#ff9e2c" : "#ff2244";
  const tlH = braking ? 9 : 6;
  if (braking || rdSt === 2) {
    cx2.shadowColor = braking ? "#ff7b00" : "#ff1e42";
    cx2.shadowBlur = 16;
  }
  cx2.fillRect(-40, -10, 20, tlH);
  cx2.fillRect(20, -10, 20, tlH);
  cx2.shadowBlur = 0;

  cx2.fillStyle = "#f8fafc";
  cx2.fillRect(-12, -8, 24, 6);
  cx2.fillStyle = "#0f172a";
  cx2.fillRect(-18, 4, 36, 7);

  cx2.fillStyle = "#94a3b8";
  cx2.fillRect(-26, 6, 8, 5);
  cx2.fillRect(18, 6, 8, 5);
  if (ty > 0.55 && spd > 90 && (frm % 3) === 0) {
    cx2.fillStyle = "#38bdf8";
    cx2.beginPath();
    cx2.arc(-22, 10, 5, 0, Math.PI * 2);
    cx2.arc(22, 10, 5, 0, Math.PI * 2);
    cx2.fill();
  }

  cx2.restore();
}

function drawWeatherAndSpeed() {
  if (rdSt === 2) {
    cx2.strokeStyle = "rgba(180,225,255,0.45)";
    cx2.lineWidth = 1;
    cx2.beginPath();
    for (let i = 0; i < 48; i++) {
      const rx = ((i * 73 + frm * 7) % (W + 40)) - 20;
      const ry = ((i * 41 + frm * 14) % H);
      cx2.moveTo(rx, ry);
      cx2.lineTo(rx - 7, ry + 16);
    }
    cx2.stroke();
  }
  if (spd > 155) {
    const a = ((spd - 155) / 85) * 0.45;
    cx2.strokeStyle = "rgba(255,255,255," + a.toFixed(2) + ")";
    cx2.lineWidth = 1.5;
    cx2.beginPath();
    for (let i = 0; i < 12; i++) {
      const sx = (i < 6) ? (i * 18) : (W - (i - 6) * 18);
      const sy = ((i * 67 + frm * 22) % H);
      cx2.moveTo(sx, sy);
      cx2.lineTo(sx + (i < 6 ? -8 : 8), sy + 28);
    }
    cx2.stroke();
  }
}

function loop(now) {
  const dt = Math.min(0.05, (now - prevT) * 0.001);
  prevT = now;
  update(dt, now);
  drawSky();
  drawRoad();
  drawSkidsAndSmoke();
  drawCar();
  drawWeatherAndSpeed();
  frm++;
  requestAnimationFrame(loop);
}
requestAnimationFrame(loop);
</script>
</body>
</html>
)HTML";

int midX = 2048, midY = 2048;
float smX = 0.0f, smY = 0.0f;
int spd = 0, rpm = 0, btnEv = 0;
char clkStr[10] = "00:00.0";
char rdCh = 'D';
bool drf = false, swP = false, conn = false;
uint8_t cli = 0;
unsigned long swT = 0, prevTx = 0, prevOled = 0;

void calStick() {
  long sx = 0, sy = 0;
  for (int i = 0; i < 24; i++) {
    sx += analogRead(PIN_X);
    sy += analogRead(PIN_Y);
    delay(8);
  }
  midX = (int)(sx / 24);
  midY = (int)(sy / 24);
}

float normAxis(int raw, int mid, bool inv) {
  int d = raw - mid;
  if (abs(d) < DZ) return 0.0f;
  float v = (d > 0) ? (float)(d - DZ) / fmaxf(1.0f, (float)(4095 - mid - DZ))
                    : (float)(d + DZ) / fmaxf(1.0f, (float)(mid - DZ));
  if (v > 1.0f) v = 1.0f;
  if (v < -1.0f) v = -1.0f;
  return inv ? -v : v;
}

void parseTel(char* s) {
  char* a = strtok(s, ",");
  char* b = strtok(NULL, ",");
  char* c = strtok(NULL, ",");
  char* d = strtok(NULL, ",");
  char* e = strtok(NULL, ",");
  if (!a || !b || !c || !d || !e) return;
  spd = atoi(a);
  strncpy(clkStr, b, sizeof(clkStr) - 1);
  clkStr[sizeof(clkStr) - 1] = '\0';
  drf = (atoi(c) != 0);
  rdCh = d[0];
  rpm = constrain(atoi(e), 0, 100);
}

void onWs(uint8_t num, WStype_t type, uint8_t* payload, size_t len) {
  if (type == WStype_CONNECTED) {
    cli = num;
    conn = true;
  } else if (type == WStype_DISCONNECTED) {
    if (num == cli) {
      conn = false;
      spd = 0;
      rpm = 0;
      drf = false;
      rdCh = 'D';
      strcpy(clkStr, "00:00.0");
    }
  } else if (type == WStype_TEXT) {
    size_t n = (len < 47) ? len : 47;
    char buf[48];
    memcpy(buf, payload, n);
    buf[n] = '\0';
    parseTel(buf);
  }
}

void handleRoot() {
  srv.send_P(200, "text/html", PAGE);
}

void drawOled() {
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_5x7_tr);
    u8g2.drawStr(1, 10, clkStr);
    const char* rl = (rdCh == 'W') ? "WET" : (rdCh == 'G' ? "WRN" : "DRY");
    u8g2.drawStr(54, 10, rl);

    if (conn) {
      u8g2.drawBox(100, 1, 27, 11);
      u8g2.setDrawColor(0);
      u8g2.drawStr(104, 10, "LINK");
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawFrame(100, 1, 27, 11);
      u8g2.drawStr(104, 10, "WAIT");
    }

    u8g2.drawHLine(0, 15, 128);

    if (!conn) {
      u8g2.setFont(u8g2_font_6x10_tr);
      u8g2.drawStr(10, 30, "WIFI: DRIFT32");
      u8g2.drawStr(10, 43, "PASS: 12345678");
      u8g2.drawStr(10, 56, "192.168.4.1");
    } else {
      char sb[8];
      snprintf(sb, sizeof(sb), "%d", spd);
      u8g2.setFont(u8g2_font_logisoso24_tn);
      int sw = u8g2.getStrWidth(sb);
      int sx = (sw < 58) ? (58 - sw) : 2;
      u8g2.drawStr(sx, 43, sb);

      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.drawStr(24, 52, "KM/H");

      if (drf) {
        u8g2.drawBox(68, 22, 58, 22);
        u8g2.setDrawColor(0);
        u8g2.setFont(u8g2_font_7x13B_tr);
        u8g2.drawStr(79, 38, "DRIFT");
        u8g2.setDrawColor(1);
      } else {
        u8g2.drawFrame(68, 22, 58, 22);
        u8g2.setFont(u8g2_font_6x10_tr);
        u8g2.drawStr(85, 36, "GRIP");
      }

      u8g2.drawFrame(0, 55, 128, 8);
      int bw = (rpm * 124) / 100;
      if (bw > 0) u8g2.drawBox(2, 57, bw, 4);
    }
  } while (u8g2.nextPage());
}

void setup() {
  pinMode(PIN_SW, INPUT_PULLUP);
  u8g2.setBusClock(400000);
  u8g2.begin();
  calStick();

  WiFi.mode(WIFI_AP);
  WiFi.softAP("DRIFT32", "12345678");

  srv.on("/", handleRoot);
  srv.begin();

  ws.begin();
  ws.onEvent(onWs);

  drawOled();
}

void loop() {
  srv.handleClient();
  ws.loop();

  unsigned long now = millis();
  bool b = (digitalRead(PIN_SW) == LOW);
  if (b && !swP && (now - swT > 180)) {
    swT = now;
    if (conn) btnEv = 1;
  }
  swP = b;

  if (now - prevTx >= 25) {
    prevTx = now;
    float nx = normAxis(analogRead(PIN_X), midX, INV_X);
    float ny = normAxis(analogRead(PIN_Y), midY, !INV_Y);
    smX += (nx - smX) * 0.45f;
    smY += (ny - smY) * 0.45f;
    if (fabsf(smX) < 0.02f) smX = 0.0f;
    if (fabsf(smY) < 0.02f) smY = 0.0f;
    if (conn) {
      char tx[32];
      snprintf(tx, sizeof(tx), "%.2f,%.2f,%d", smX, smY, btnEv);
      ws.sendTXT(cli, tx);
      btnEv = 0;
    }
  }

  if (now - prevOled >= 100) {
    prevOled = now;
    drawOled();
  }
}