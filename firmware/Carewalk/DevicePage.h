#pragma once

constexpr char devicePage[] = R"CARECW(
<!doctype html>
<html lang="th">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Carewalk | เครื่องวัด</title>
<style>
body{max-width:42rem;margin:auto;padding:1rem;background:#eef4f4;color:#172d37;font:1rem system-ui}
section{background:white;padding:1rem;margin-bottom:1rem;border:1px solid #cddddd;border-radius:.8rem}
label{display:block;margin:.6rem 0}input,select,button{font:inherit;padding:.45rem;max-width:100%}
button{background:#07665d;color:white;border:0;border-radius:.35rem;margin:.25rem}
output{display:block;font-size:2.5rem;font-weight:700}a{color:#07665d;display:block}
</style>
<h1>Carewalk</h1>
<section>
  <h2>แรงลงเท้าปัจจุบัน</h2>
  <output id="load">—</output>
  <p id="state"></p>
  <p id="message" role="status"></p>
</section>
<section>
  <h2>บันทึกการวัด</h2>
  <p>กรอกทุกช่องก่อนเริ่มบันทึก</p>
  <form id="session">
    <label>รหัสผู้เข้ารับการบำบัด <input name="id" required maxlength="40"></label>
    <label>ชื่อ <input name="name" required maxlength="60"></label>
    <label>ข้างเท้า <select name="foot" required><option value="" selected disabled>เลือกข้างเท้า</option><option value="left">ซ้าย</option><option value="right">ขวา</option></select></label>
    <label>น้ำหนักตัว (kg) <input name="body" required type="number" step="any" min="0.01"></label>
    <label>แรงเป้าหมายต่ำสุด (kg) <input name="min" required type="number" step="any" min="0"></label>
    <label>แรงเป้าหมายสูงสุด (kg) <input name="max" required type="number" step="any" min="0"></label>
    <button>เริ่มบันทึก</button>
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
</section>
<script>
const el = id => document.getElementById(id);
async function send(path, body = new URLSearchParams()) {
  try {
    const response = await fetch(path, {method:"POST", body});
    el("message").textContent = await response.text();
  } catch {
    el("message").textContent = "เชื่อมต่อเครื่องไม่ได้";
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
async function poll() {
  try {
    const response = await fetch("/api/status", {cache:"no-store"});
    const data = await response.json();
    el("load").textContent = data.load === null ? "—" : data.load.toFixed(2) + " kg";
    el("state").textContent = [
      data.recording ? "กำลังบันทึก" : "รอเริ่มบันทึก",
      data.sd ? "SD พร้อม" : "SD ขัดข้อง",
      data.clock ? "เวลาพร้อม" : "ใช้เวลาจากมือถือเมื่อเริ่มบันทึก",
      {ok:"เซ็นเซอร์พร้อม", over_range:"เกินพิกัดแท่น", uncalibrated:"กรุณาสอบเทียบ",
       sensor_error:"อ่านเซ็นเซอร์ไม่ได้"}[data.sensor]
    ].join(" · ");
  } catch {
    el("load").textContent = "—";
    el("state").textContent = "การเชื่อมต่อขาดหาย";
  } finally {
    setTimeout(poll, 400);
  }
}
refresh();
poll();
</script>
</html>
)CARECW";
