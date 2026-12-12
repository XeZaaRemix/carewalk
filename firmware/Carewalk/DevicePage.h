#pragma once

constexpr char devicePage[] = R"CARECW(
<!doctype html>
<html lang="th">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Carewalk | เครื่องวัด</title>
<style>
:root{color-scheme:dark;--bg:#050c0a;--panel:#0b1714;--edge:#1c2f2a;--text:#d3ebe0;--muted:#7fa99a;
  --scr:#030907;--trace:#3dff8f;--dim:#5fae8f;--grid:#123a2e;--amber:#ffb020;--red:#ff5a4f;--btn:#156b49;--stop:#a3352a}
*{box-sizing:border-box}
body{max-width:42rem;margin:auto;padding:1rem;background:var(--bg);color:var(--text);font:1rem system-ui,sans-serif}
h1{margin:.2rem 0 1rem;font:700 1.4rem ui-monospace,"SF Mono",Menlo,monospace;letter-spacing:.06em;color:var(--trace);
  text-shadow:0 0 .5rem rgba(61,255,143,.45)}
h2{margin:0 0 .6rem;font-size:1.05rem;color:var(--text)}
section{background:var(--panel);padding:1rem;margin-bottom:1rem;border:1px solid var(--edge);border-radius:.8rem}
label{display:block;margin:.6rem 0;color:var(--muted);font-size:.95rem}
input,select,button{font:inherit;padding:.55rem;max-width:100%}
input,select{display:block;width:100%;margin-top:.3rem;border:1px solid #2a4a40;border-radius:.4rem;background:#07110e;color:var(--text)}
input:focus,select:focus,button:focus-visible{outline:2px solid var(--trace);outline-offset:1px}
button{background:var(--btn);color:#eafff4;border:0;border-radius:.4rem;padding:.6rem 1rem;margin:.25rem .25rem .25rem 0}
button:disabled{opacity:.35}
#stop{background:var(--stop)}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:0 .8rem}
.danger{margin-top:1rem;border-top:1px solid var(--edge);padding-top:.6rem}
.danger summary{cursor:pointer;color:var(--muted)}
.danger p{color:var(--muted);font-size:.9rem;margin:.5rem 0}
#format{background:var(--stop)}
#files a{display:block;color:#5fe0a0;padding:.35rem 0;font-family:ui-monospace,monospace;font-size:.9rem}
#message{margin:-.3rem 0 1rem;color:var(--muted)}#message:empty{display:none}

/* Monitor panel */
.monitor{background:var(--scr);border:2px solid #1c2b28;color:var(--dim);padding:.8rem;box-shadow:inset 0 0 2.5rem rgba(0,0,0,.8)}
.top{display:flex;justify-content:space-between;align-items:flex-start;gap:.5rem}
.tag{font:600 .8rem/1.2 ui-monospace,monospace;letter-spacing:.08em;color:var(--dim)}
.readout{text-align:right}
output{display:block;font:700 3rem/1 ui-monospace,"SF Mono",Menlo,monospace;color:var(--trace);
  text-shadow:0 0 .6rem rgba(61,255,143,.55);font-variant-numeric:tabular-nums}
output small{font-size:1.1rem;margin-left:.25rem;color:var(--dim);text-shadow:none}
output.alarm{color:var(--amber);text-shadow:0 0 .6rem rgba(255,176,32,.6)}
.rec{visibility:hidden;display:inline-flex;align-items:center;gap:.35rem;margin-top:.35rem;font:600 .85rem ui-monospace,monospace;color:var(--red)}
.rec.on{visibility:visible}
.rec::before{content:"";width:.6rem;height:.6rem;border-radius:50%;background:var(--red);animation:blink 1s steps(2) infinite}
@keyframes blink{50%{opacity:0}}
canvas{display:block;width:100%;height:16rem;margin-top:.5rem}
.chips{display:flex;flex-wrap:wrap;gap:.35rem;margin:.6rem 0 0;padding:0;list-style:none}
.chips li{font:600 .75rem ui-monospace,monospace;padding:.2rem .5rem;border:1px solid #1f4a3c;border-radius:.25rem;color:var(--dim)}
.chips li.bad{border-color:#6b3a12;color:var(--amber)}
.controls{display:flex;flex-wrap:wrap;gap:.4rem;justify-content:space-between;align-items:center;margin-top:.6rem}
.seg{display:inline-flex;border:1px solid #1f4a3c;border-radius:.3rem;overflow:hidden}
.seg button{margin:0;border-radius:0;background:transparent;color:var(--dim);font:600 .8rem ui-monospace,monospace;padding:.35rem .6rem}
.seg button[aria-pressed=true]{background:var(--grid);color:var(--trace)}
.legend{display:flex;gap:.8rem;font:.75rem ui-monospace,monospace}
.legend span::before{content:"";display:inline-block;width:.8rem;height:.15rem;margin-right:.3rem;vertical-align:middle}
.l-line::before{background:var(--trace)}.l-target::before{border-top:2px dashed #2f9a6f;height:0!important}
.l-over::before{background:var(--amber);height:.5rem!important;width:.5rem!important}
</style>
<h1>Carewalk</h1>

<section class="monitor" aria-label="จอแสดงแรงลงเท้าแบบเรียลไทม์">
  <div class="top">
    <div>
      <div class="tag">LOAD · แรงลงเท้า</div>
      <span id="rec" class="rec">REC <span id="elapsed">0:00</span></span>
    </div>
    <div class="readout"><output id="load">--.-<small>kg</small></output></div>
  </div>
  <canvas id="chart" role="img" aria-label="กราฟแรงลงเท้าแบบเรียลไทม์"></canvas>
  <div class="controls">
    <div class="seg" role="group" aria-label="รูปแบบกราฟ">
      <button type="button" data-mode="scroll" aria-pressed="true">เลื่อน</button>
      <button type="button" data-mode="sweep" aria-pressed="false">กวาด</button>
    </div>
    <div class="seg" role="group" aria-label="ความยาวกราฟ">
      <button type="button" data-span="10" aria-pressed="false">10 วิ</button>
      <button type="button" data-span="30" aria-pressed="true">30 วิ</button>
    </div>
  </div>
  <div class="controls">
    <div class="legend"><span class="l-line">แรง</span><span class="l-target">เป้าหมาย</span><span class="l-over">เกินช่วงวัด</span></div>
  </div>
  <ul id="chips" class="chips"></ul>
</section>
<p id="message" role="status"></p>

<section>
  <h2>บันทึกการวัด</h2>
  <form id="session">
    <div class="grid">
      <label>รหัสผู้เข้ารับการบำบัด <input name="id" required maxlength="40"></label>
      <label>ชื่อ <input name="name" required maxlength="60"></label>
      <label>ข้างเท้า <select name="foot" required><option value="" selected disabled>เลือก</option><option value="left">ซ้าย</option><option value="right">ขวา</option></select></label>
      <label>น้ำหนักตัว (kg) <input name="body" required type="number" step="any" min="0.01"></label>
      <label>เป้าหมายต่ำสุด (kg) <input name="min" required type="number" step="any" min="0"></label>
      <label>เป้าหมายสูงสุด (kg) <input name="max" required type="number" step="any" min="0"></label>
    </div>
    <button id="start">เริ่มบันทึก</button>
    <button type="button" id="stop">หยุดบันทึก</button>
  </form>
</section>

<section>
  <h2>ตั้งค่าเครื่อง</h2>
  <label>PIN ตั้งค่าเครื่อง <input id="pin" type="password" inputmode="numeric" autocomplete="off" maxlength="16"></label>
  <button id="clock">ตั้งเวลาจากมือถือ</button>
  <button id="tare">ตั้งศูนย์ขณะแท่นว่าง</button>
  <form id="calibrate">
    <label>ตุ้มน้ำหนักอ้างอิงบนแท่น (kg) <input name="kg" required type="number" min="0.01" step="any"></label>
    <button>สอบเทียบ</button>
  </form>
  <form id="limit">
    <label>พิกัดแท่นที่ผ่านการทดสอบแล้ว (kg) <input name="kg" required type="number" min="0.01" step="any"></label>
    <button>บันทึกพิกัด</button>
  </form>
</section>

<section>
  <h2>ดาวน์โหลด CSV จาก SD</h2>
  <button id="refresh">อัปเดตรายการไฟล์</button>
  <div id="files"></div>
  <details class="danger">
    <summary>ฟอร์แมตการ์ด SD</summary>
    <p>ลบทุกไฟล์บนการ์ด รวมถึงไฟล์ CSV ทั้งหมด และกู้คืนไม่ได้ แล้วเตรียมการ์ดใหม่ให้พร้อมบันทึก ดาวน์โหลดไฟล์ที่ต้องการเก็บก่อน</p>
    <p>ใช้ PIN ในหัวข้อตั้งค่าเครื่อง การฟอร์แมตใช้เวลาประมาณ 1–2 นาที ระหว่างนั้นกราฟจะหยุด ห้ามถอดไฟหรือถอดการ์ด</p>
    <button type="button" id="format">ฟอร์แมตการ์ด</button>
    <p id="format-status" role="status"></p>
  </details>
</section>

<script>
const el = id => document.getElementById(id);
let points = [];           // [deviceMs, kg|null, status]  status: 0 ok, 1 over_range, 2 sensor_error
let lastSeq = 0, mode = "scroll", spanMs = 30000;
let newestT = 0, newestAt = 0;  // device time of the newest sample, and when it arrived (performance.now)
const delayMs = 300;            // draw slightly behind the data so the trace moves smoothly between polls
const zeroBandKg = 0.2;         // the readout shows 0.0 for tare noise within ±0.2 kg

async function send(path, body = new URLSearchParams()) {
  try {
    const response = await fetch(path, {method:"POST", body});
    return el("message").textContent = await response.text();
  } catch {
    return el("message").textContent = "เชื่อมต่อเครื่องไม่ได้";
  }
}
for (const [id,path] of [["session","start"],["calibrate","calibrate"],["limit","limit"]]) {
  el(id).addEventListener("submit", event => {
    event.preventDefault();
    const body = new URLSearchParams(new FormData(event.target));
    if (path === "start") body.set("epoch", Math.floor(Date.now() / 1000));
    else body.set("pin", el("pin").value);
    send("/api/" + path, body);
  });
}
el("stop").onclick = async () => { await send("/api/stop"); refresh(); };
el("tare").onclick = () => send("/api/tare", new URLSearchParams({pin:el("pin").value}));
el("clock").onclick = () => send("/api/clock", new URLSearchParams({epoch:Math.floor(Date.now()/1000), pin:el("pin").value}));

async function refresh() {
  try {
    const response = await fetch("/api/files");
    if (!response.ok) throw Error(await response.text());
    const files = (await response.text()).split("\n").filter(Boolean);
    el("files").replaceChildren(...files.map(name => {
      const link = document.createElement("a");
      link.href = "/download?file=" + encodeURIComponent(name);
      link.textContent = name;
      return link;
    }));
  } catch (error) {
    el("message").textContent = error.message;
  }
}
el("refresh").onclick = refresh;
el("format").onclick = async () => {
  const status = el("format-status"), pin = el("pin").value;
  if (!pin) {
    status.textContent = "ใส่ PIN ในหัวข้อตั้งค่าเครื่องก่อน";
    return;
  }
  const answer = prompt("ไฟล์ทั้งหมดบนการ์ดจะถูกลบและกู้คืนไม่ได้\nพิมพ์คำว่า ฟอร์แมต เพื่อยืนยัน");
  if (answer === null) return;
  if (answer.trim() !== "ฟอร์แมต") {
    status.textContent = "คำยืนยันไม่ตรง ยังไม่ได้ฟอร์แมต";
    return;
  }
  el("format").disabled = true;
  status.textContent = "กำลังฟอร์แมต… ห้ามถอดไฟหรือถอดการ์ด";
  status.textContent = await send("/api/format", new URLSearchParams({pin, confirm:"format"}));
  el("format").disabled = false;
  refresh();
};

for (const button of document.querySelectorAll(".seg button")) {
  button.onclick = () => {
    for (const other of button.parentNode.children) other.setAttribute("aria-pressed", other === button);
    if (button.dataset.mode) mode = button.dataset.mode;
    if (button.dataset.span) spanMs = button.dataset.span * 1000;
  };
}

function chips(data) {
  const sensor = {ok:["SENSOR OK",0], over_range:["เกินพิกัดแท่น",1], uncalibrated:["กรุณาสอบเทียบ",1],
                  sensor_error:["อ่านเซ็นเซอร์ไม่ได้",1]}[data.sensor] || ["—",1];
  const list = [data.sd ? ["SD OK",0] : ["SD ขัดข้อง",1],
                data.clock ? ["CLOCK OK",0] : ["ใช้เวลาจากมือถือ",0], sensor];
  el("chips").replaceChildren(...list.map(([text, bad]) =>
    Object.assign(document.createElement("li"), {textContent:text, className:bad ? "bad" : ""})));
}

const minutes = ms => { const s = Math.floor(ms / 1000); return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, "0")}`; };

function draw() {
  const canvas = el("chart");
  const {width, height} = canvas.getBoundingClientRect();
  const scale = devicePixelRatio || 1;
  if (canvas.width !== Math.round(width * scale)) { canvas.width = Math.round(width * scale); canvas.height = Math.round(height * scale); }
  const ctx = canvas.getContext("2d");
  ctx.setTransform(scale, 0, 0, scale, 0, 0);
  ctx.clearRect(0, 0, width, height);
  const left = 30, right = 4, top = 14, bottom = 18;
  const plotW = width - left - right, plotH = height - top - bottom;
  const form = el("session");
  const minT = Number(form.min.value), maxT = Number(form.max.value);
  const hasTarget = form.min.value !== "" && form.max.value !== "" && maxT >= minT;
  const now = newestT + Math.min(performance.now() - newestAt, 1000) - delayMs;
  let high = Math.max(10, hasTarget ? maxT : 0);
  for (const [t, kg] of points) if (kg !== null && now - t <= spanMs) high = Math.max(high, kg);
  high = Math.ceil(high * 1.15 / 10) * 10;
  const y = kg => top + (1 - Math.max(0, kg) / high) * plotH;
  const xOf = t => mode === "sweep"
    ? left + ((t % spanMs + spanMs) % spanMs) / spanMs * plotW
    : left + (1 - (now - t) / spanMs) * plotW;

  // Monitor grid: minor every 0.2 s / 2 kg, major every 1 s / 10 kg.
  const stepS = spanMs > 10000 ? 1000 : 200;
  for (let ms = 0; ms <= spanMs; ms += stepS) {
    const x = left + ms / spanMs * plotW;
    ctx.strokeStyle = ms % (stepS * 5) === 0 ? "#123a2e" : "#0a1f19";
    ctx.beginPath(); ctx.moveTo(x, top); ctx.lineTo(x, top + plotH); ctx.stroke();
  }
  for (let kg = 0; kg <= high; kg += 2) {
    ctx.strokeStyle = kg % 10 === 0 ? "#123a2e" : "#0a1f19";
    ctx.beginPath(); ctx.moveTo(left, y(kg)); ctx.lineTo(left + plotW, y(kg)); ctx.stroke();
    if (kg % 10 === 0) { ctx.fillStyle = "#4f8f76"; ctx.font = "11px ui-monospace,monospace"; ctx.textAlign = "right"; ctx.fillText(kg, left - 5, y(kg) + 4); }
  }
  ctx.textAlign = "left"; ctx.fillStyle = "#4f8f76";
  ctx.fillText(`${spanMs / 1000} s · ${mode === "sweep" ? "SWEEP" : "SCROLL"}`, left + 4, height - 4);

  if (hasTarget) {
    ctx.setLineDash([6, 5]); ctx.strokeStyle = "#2f9a6f"; ctx.lineWidth = 1.5;
    for (const kg of [minT, maxT]) { ctx.beginPath(); ctx.moveTo(left, y(kg)); ctx.lineTo(left + plotW, y(kg)); ctx.stroke(); }
    ctx.setLineDash([]);
  }

  // In sweep mode the trace from the previous pass stays visible ahead of the
  // pen, with a blank gap right in front of it, like a bedside monitor.
  const gapMs = spanMs * 0.04;
  const visible = t => t <= now && now - t <= spanMs &&
    (mode !== "sweep" || now - t <= spanMs - gapMs);
  ctx.lineWidth = 2; ctx.lineJoin = "round"; ctx.strokeStyle = "#3dff8f";
  ctx.shadowColor = "rgba(61,255,143,.8)"; ctx.shadowBlur = 6;
  ctx.beginPath();
  let pen = null;
  for (const [t, kg] of points) {
    if (!visible(t) || kg === null) { pen = null; continue; }
    const x = xOf(t), yy = y(kg);
    if (pen === null || x < pen) ctx.moveTo(x, yy); else ctx.lineTo(x, yy);
    pen = x;
  }
  ctx.stroke();
  ctx.shadowBlur = 0;

  ctx.fillStyle = "#ffb020";
  for (const [t, , status] of points) {
    if (status !== 1 || !visible(t)) continue;
    const x = xOf(t);
    ctx.beginPath(); ctx.moveTo(x - 4, top - 11); ctx.lineTo(x + 4, top - 11); ctx.lineTo(x, top - 3); ctx.fill();
  }

  if (hasTarget) {
    ctx.font = "10px ui-monospace,monospace"; ctx.textAlign = "left";
    for (const [kg, text] of [[maxT, "MAX " + maxT], [minT, "MIN " + minT]]) {
      const w = ctx.measureText(text).width + 6;
      ctx.fillStyle = "rgba(3,9,7,.85)"; ctx.fillRect(left + 2, y(kg) - 7, w, 13);
      ctx.fillStyle = "#3fbf8a"; ctx.fillText(text, left + 5, y(kg) + 3);
    }
  }

  // Bright pen dot at the newest drawn sample.
  const last = [...points].reverse().find(([t, kg]) => t <= now && kg !== null);
  if (last && now - last[0] < 1000) {
    ctx.fillStyle = "#c8ffe0"; ctx.shadowColor = "#3dff8f"; ctx.shadowBlur = 12;
    ctx.beginPath(); ctx.arc(xOf(last[0]), y(last[1]), 3.5, 0, 7); ctx.fill(); ctx.shadowBlur = 0;
  }
  requestAnimationFrame(draw);
}

async function poll() {
  try {
    const response = await fetch("/api/live?after=" + lastSeq, {cache:"no-store"});
    const data = await response.json();
    if (data.seq < lastSeq) points = [];
    lastSeq = data.seq;
    if (data.samples.length) {
      points.push(...data.samples);
      newestT = points[points.length - 1][0];
      newestAt = performance.now();
      points = points.filter(([t]) => newestT - t <= 31000);
    }
    const out = el("load");
    // Readout only: the chart and the CSV keep the measured values.
    out.firstChild.textContent = data.load === null ? "--.-" : (Math.abs(data.load) < zeroBandKg ? 0 : data.load).toFixed(1);
    out.classList.toggle("alarm", data.sensor === "over_range");
    el("rec").classList.toggle("on", data.recording);
    el("elapsed").textContent = minutes(data.recordingMs || 0);
    el("start").disabled = data.recording;
    el("stop").disabled = !data.recording;
    chips(data);
  } catch {
    el("load").firstChild.textContent = "--.-";
    el("chips").replaceChildren(Object.assign(document.createElement("li"), {className:"bad", textContent:"การเชื่อมต่อขาดหาย"}));
  } finally {
    setTimeout(poll, 250);
  }
}
refresh();
poll();
requestAnimationFrame(draw);
</script>
</html>
)CARECW";
