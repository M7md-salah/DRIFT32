<!DOCTYPE html>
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
<div id="ctrls">
  <button id="sndBtn">ENABLE SOUND</button>
  <button id="rstBtn">RESET</button>
</div>
</div>
<script src="./game.js"></script>
</body>
</html>