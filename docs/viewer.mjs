import { parseSessionCsv } from "./carewalk-csv.mjs";

const byId = (id) => document.getElementById(id);
const clock = new Intl.DateTimeFormat("sv-SE", {
  timeZone: "Asia/Bangkok", dateStyle: "short", timeStyle: "medium",
});
const number = new Intl.NumberFormat("th-TH", { maximumFractionDigits: 2 });
const side = { left: "ซ้าย", right: "ขวา" };
let sessions = [];
let importVersion = 0;
let chartData;

function fillSelect(select, entries) {
  const previous = select.value;
  select.replaceChildren(...entries.map(([value, label]) => new Option(label, value)));
  if (entries.some(([value]) => value === previous)) select.value = previous;
}

byId("files").addEventListener("change", async ({ target }) => {
  const version = ++importVersion;
  const files = [...target.files];
  byId("status").textContent = "กำลังอ่านไฟล์…";
  const imported = new Map();
  const conflicts = new Set();
  const errors = [];
  for (const file of files) {
    try {
      const data = parseSessionCsv(await file.text());
      const previous = imported.get(data.sessionId);
      if (conflicts.has(data.sessionId) ||
          (previous && JSON.stringify(previous) !== JSON.stringify(data))) {
        conflicts.add(data.sessionId);
        imported.delete(data.sessionId);
        throw new Error("รหัสรอบการวัดซ้ำและข้อมูลต่างกัน");
      }
      imported.set(data.sessionId, data);
    } catch (error) {
      const item = document.createElement("li");
      item.textContent = `${file.name} — ${error.message}`;
      errors.push(item);
    }
  }
  if (version !== importVersion) return;
  sessions = [...imported.values()].sort((a, b) => b.startTime - a.startTime);
  const people = new Map();
  for (const session of sessions) {
    if (!people.has(session.participantId)) {
      people.set(session.participantId, session.participantName
        ? `${session.participantName} (${session.participantId})` : session.participantId);
    }
  }
  fillSelect(byId("person"), [["", "ทั้งหมด"], ...people]);
  byId("errors").replaceChildren(...errors);
  byId("status").textContent = `อ่านได้ ${sessions.length} รอบ จาก ${files.length} ไฟล์`;
  byId("results").hidden = sessions.length === 0;
  render();
});

function summarize(filtered, mode) {
  const groups = new Map();
  const length = mode === "day" ? 10 : 13;
  for (const session of filtered) {
    for (const sample of session.samples) {
      const time = clock.format(session.startTime + sample.elapsedMs).slice(0, length);
      const group = groups.get(time) ?? { time, peak: null, ids: new Set() };
      group.ids.add(session.sessionId);
      if (sample.loadKg !== null) group.peak = Math.max(group.peak ?? -Infinity, sample.loadKg);
      groups.set(time, group);
    }
  }
  return [...groups.values()].sort((a, b) => a.time.localeCompare(b.time));
}

function cell(tag, text) {
  const node = document.createElement(tag);
  node.textContent = text;
  return node;
}

function setTable(headers, rows) {
  const head = document.createElement("tr");
  head.append(...headers.map((value) => cell("th", value)));
  byId("table-head").replaceChildren(head);
  const body = document.createDocumentFragment();
  for (const row of rows) {
    const line = document.createElement("tr");
    line.append(...row.map((value) => cell("td", value)));
    body.append(line);
  }
  byId("table-body").replaceChildren(body);
}

const showLoad = (value) => value === null ? "—" : number.format(value);

function render() {
  const person = byId("person").value;
  const foot = byId("foot").value;
  const mode = byId("mode").value;
  const from = byId("from").value;
  const through = byId("through").value;
  const firstMs = from ? Date.parse(from + "T00:00:00+07:00") : -Infinity;
  const lastMs = through ? Date.parse(through + "T00:00:00+07:00") + 86400000 : Infinity;
  const filtered = [];
  if (firstMs < lastMs) {
    for (const session of sessions) {
      if ((person && session.participantId !== person) || (foot && session.foot !== foot)) continue;
      const samples = from || through ? session.samples.filter(({ elapsedMs }) => {
        const time = session.startTime + elapsedMs;
        return time >= firstMs && time < lastMs;
      }) : session.samples;
      if (samples.length) filtered.push({ ...session, samples });
    }
  }
  fillSelect(byId("session"), filtered.map((s) => [
    s.sessionId, `${clock.format(s.startTime)} · ${s.participantName || s.participantId} · ${side[s.foot]}`,
  ]));
  byId("session-label").hidden = mode !== "session";
  chartData = null;
  byId("chart-title").textContent = firstMs >= lastMs
    ? "วันที่เริ่มต้นต้องไม่เกินวันที่สิ้นสุด" : "ไม่มีข้อมูลสำหรับตัวกรองนี้";
  byId("summary").textContent = "";
  byId("table-details").hidden = !filtered.length;
  if (filtered.length && mode === "session") {
    const session = filtered.find((s) => s.sessionId === byId("session").value);
    const { samples, target, bodyWeightKg } = session;
    let peak = null;
    let valid = 0;
    for (const { loadKg } of samples) {
      if (loadKg === null) continue;
      peak = Math.max(peak ?? -Infinity, loadKg);
      valid++;
    }
    byId("chart-title").textContent = `แรงลงเท้า${side[session.foot]} · ${session.participantName || session.participantId}`;
    const percent = peak !== null && bodyWeightKg ? ` (${number.format(100 * peak / bodyWeightKg)}% ของน้ำหนักตัว)` : "";
    byId("summary").textContent = `สูงสุด ${showLoad(peak)} kg${percent} · ข้อมูลใช้ได้ ${valid}/${samples.length}${target ? ` · เป้าหมาย ${showLoad(target.minKg)}–${showLoad(target.maxKg)} kg` : ""}`;
    chartData = {
      points: samples.map((s) => ({ x: s.elapsedMs / 1000, y: s.loadKg })),
      target, bars: false, label: (seconds) => number.format(seconds), xTitle: "เวลาจากเริ่มวัด (วินาที)",
    };
    setTable(["เวลา (วินาที)", "แรงลงเท้า (kg)", "สถานะ"], samples.map((s) => [
      number.format(s.elapsedMs / 1000), showLoad(s.loadKg),
      { ok: "ปกติ", over_range: "เกินช่วงวัด", sensor_error: "เซ็นเซอร์ขัดข้อง" }[s.status],
    ]));
  } else if (filtered.length) {
    const groups = summarize(filtered, mode);
    const label = (index) => mode === "hour" ? `${groups[index].time}:00` : groups[index].time;
    byId("chart-title").textContent = `ค่าสูงสุด${mode === "day" ? "รายวัน" : "รายชั่วโมง"}`;
    byId("summary").textContent = `${filtered.length} รอบการวัด · เวลาไทย`;
    chartData = {
      points: groups.map((group, index) => ({ x: index, y: group.peak })),
      bars: true, label, xTitle: "ช่วงที่มีการวัด",
    };
    setTable(["ช่วงเวลา", "แรงสูงสุด (kg)", "จำนวนรอบ"], groups.map((group, index) => [
      label(index), showLoad(group.peak), number.format(group.ids.size),
    ]));
  }
  byId("chart").hidden = !chartData;
  drawChart();
}

function drawChart() {
  if (!chartData) return;
  const { points, target, bars, label, xTitle } = chartData;
  const canvas = byId("chart");
  const { width, height } = canvas.getBoundingClientRect();
  if (width < 110 || height < 110) return;
  const scale = window.devicePixelRatio || 1;
  canvas.width = Math.round(width * scale);
  canvas.height = Math.round(height * scale);
  const ctx = canvas.getContext("2d");
  ctx.scale(scale, scale);
  const left = 54;
  const top = 22;
  const plotWidth = width - left - 12;
  const plotHeight = height - top - 60;
  let low = 0;
  let high = Math.max(1, target?.maxKg ?? 0);
  for (const { y } of points) {
    if (y === null) continue;
    low = Math.min(low, y);
    high = Math.max(high, y);
  }
  const yAt = (value) => top + (high - value) * plotHeight / (high - low);
  const duration = points.at(-1).x || 1;
  const step = plotWidth / points.length;
  const xAt = (value) => bars ? left + (value + 0.5) * step : left + value * plotWidth / duration;
  if (target) {
    ctx.fillStyle = "#cdece1";
    ctx.fillRect(left, yAt(target.maxKg), plotWidth, Math.max(1, yAt(target.minKg) - yAt(target.maxKg)));
  }
  ctx.font = "12px system-ui";
  ctx.fillStyle = "#284651";
  ctx.fillText("kg", 7, 12);
  for (let i = 0; i <= 4; i++) {
    const value = low + i * (high - low) / 4;
    const y = yAt(value);
    ctx.fillText(number.format(value), 4, y + 4, left - 8);
    ctx.strokeStyle = "#d2e0e0";
    ctx.beginPath();
    ctx.moveTo(left, y);
    ctx.lineTo(left + plotWidth, y);
    ctx.stroke();
  }
  ctx.fillStyle = ctx.strokeStyle = "#087268";
  ctx.lineWidth = 2;
  ctx.beginPath();
  let previousValid = false;
  for (const { x, y } of points) {
    if (y === null) {
      previousValid = false;
      continue;
    }
    if (bars) {
      const barWidth = Math.min(36, step * 0.74);
      ctx.fillRect(xAt(x) - barWidth / 2, Math.min(yAt(y), yAt(0)), barWidth, Math.max(1, Math.abs(yAt(y) - yAt(0))));
    } else if (previousValid) {
      ctx.lineTo(xAt(x), yAt(y));
    } else {
      ctx.moveTo(xAt(x) - 1, yAt(y));
      ctx.lineTo(xAt(x) + 1, yAt(y));
      ctx.moveTo(xAt(x), yAt(y));
    }
    previousValid = true;
  }
  ctx.stroke();
  ctx.fillStyle = "#284651";
  ctx.textAlign = "center";
  const ticks = Math.max(1, Math.min(5, Math.floor(plotWidth / (bars ? 115 : 48))));
  const count = bars ? Math.min(ticks, points.length) : ticks;
  for (let i = 0; i < count; i++) {
    const ratio = count === 1 ? 0 : i / (count - 1);
    const value = bars ? Math.round(ratio * (points.length - 1)) : ratio * duration;
    const x = Math.max(51, Math.min(width - 53, xAt(value)));
    ctx.fillText(label(value), x, top + plotHeight + 22, width - 10);
  }
  ctx.fillText(xTitle, left + plotWidth / 2, height - 5);
}

for (const id of ["person", "foot", "mode", "session", "from", "through"]) {
  byId(id).addEventListener("change", render);
}
new ResizeObserver(drawChart).observe(byId("chart"));
