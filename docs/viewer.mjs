import { parseSessionCsv } from "./carewalk-csv.mjs";

const byId = (id) => document.getElementById(id);
const clock = new Intl.DateTimeFormat("sv-SE", {
  timeZone: "Asia/Bangkok", dateStyle: "short", timeStyle: "medium",
});
const number = new Intl.NumberFormat("th-TH", { maximumFractionDigits: 2 });
const side = { left: "ซ้าย", right: "ขวา" };
const overColor = "#b5451b";
let sessions = [];
let importVersion = 0;
let chartData;

function fillSelect(select, entries) {
  const previous = select.value;
  select.replaceChildren(...entries.map(([value, label]) => new Option(label, value)));
  if (entries.some(([value]) => value === previous)) select.value = previous;
}

function errorItem(text) {
  const item = document.createElement("li");
  item.textContent = text;
  return item;
}

byId("files").addEventListener("change", async ({ target }) => {
  const files = [...target.files];
  // Some browsers fire "change" with no files when the picker is cancelled:
  // keep what is already loaded instead of clearing it.
  if (!files.length) return;
  const version = ++importVersion;
  byId("status").textContent = "กำลังอ่านไฟล์…";
  const imported = new Map();
  const sourceFiles = new Map();
  const conflicts = new Set();
  const errors = [];
  for (const file of files) {
    try {
      const data = parseSessionCsv(await file.text());
      const previous = imported.get(data.sessionId);
      if (conflicts.has(data.sessionId) ||
          (previous && JSON.stringify(previous) !== JSON.stringify(data))) {
        if (!conflicts.has(data.sessionId)) {
          // The files read earlier with this session were accepted: say they are now left out.
          for (const name of sourceFiles.get(data.sessionId)) {
            errors.push(errorItem(`${name} — รหัสรอบการวัดซ้ำกับไฟล์อื่นที่ข้อมูลต่างกัน จึงไม่ได้นำมาแสดง`));
          }
        }
        conflicts.add(data.sessionId);
        imported.delete(data.sessionId);
        throw new Error("รหัสรอบการวัดซ้ำและข้อมูลต่างกัน");
      }
      imported.set(data.sessionId, data);
      sourceFiles.set(data.sessionId, [...(sourceFiles.get(data.sessionId) ?? []), file.name]);
    } catch (error) {
      errors.push(errorItem(`${file.name} — ${error.message}`));
    }
  }
  if (version !== importVersion) return;
  sessions = [...imported.values()].sort((a, b) => b.startTime - a.startTime);
  const names = new Map();
  for (const session of sessions) {
    if (!names.has(session.participantId)) names.set(session.participantId, new Set());
    if (session.participantName) names.get(session.participantId).add(session.participantName);
  }
  const people = [...names].map(([id, set]) => {
    const list = [...set];
    const label = list.length ? `${list.join(" / ")} (${id})` : id;
    return [id, list.length > 1 ? `${label} ⚠ ชื่อไม่ตรงกัน` : label];
  });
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
      const group = groups.get(time) ?? { time, peak: null, overRange: false, ids: new Set() };
      group.ids.add(session.sessionId);
      if (sample.loadKg !== null) group.peak = Math.max(group.peak ?? -Infinity, sample.loadKg);
      if (sample.status === "over_range") group.overRange = true;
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

// A long session has hundreds of thousands of samples: building every table row
// on each filter change froze the page. Rows are built only while the table is
// open, a page at a time.
const tablePage = 2000;
let table = { count: 0, rowAt: null, shown: 0 };

function setTable(headers, count, rowAt) {
  const head = document.createElement("tr");
  head.append(...headers.map((value) => cell("th", value)));
  byId("table-head").replaceChildren(head);
  byId("table-body").replaceChildren();
  table = { count, rowAt, shown: 0 };
  if (byId("table-details").open) showMoreRows();
  else updateMoreButton();
}

function showMoreRows() {
  const body = document.createDocumentFragment();
  const end = Math.min(table.count, table.shown + tablePage);
  for (let index = table.shown; index < end; index++) {
    const line = document.createElement("tr");
    line.append(...table.rowAt(index).map((value) => cell("td", value)));
    body.append(line);
  }
  byId("table-body").append(body);
  table.shown = end;
  updateMoreButton();
}

function updateMoreButton() {
  const left = table.count - table.shown;
  const more = byId("table-more");
  more.hidden = table.shown === 0 || left <= 0;
  more.textContent = `แสดงเพิ่มอีก ${number.format(Math.min(left, tablePage))} แถว (เหลือ ${number.format(left)} แถว)`;
}

byId("table-details").addEventListener("toggle", () => {
  if (byId("table-details").open && table.shown === 0) showMoreRows();
});
byId("table-more").addEventListener("click", showMoreRows);

const showLoad = (value) => value === null ? "—" : number.format(value);
// An over_range sample carries no load but means the real load was above the sensor's range,
// so a peak taken from the other samples is only a lower bound.
const showPeak = (value, overRange) => overRange
  ? `${value === null ? "" : `≥ ${number.format(value)} · `}เกินช่วงวัด` : showLoad(value);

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
    let overRange = 0;
    for (const { loadKg, status } of samples) {
      if (status === "over_range") overRange++;
      if (loadKg === null) continue;
      peak = Math.max(peak ?? -Infinity, loadKg);
      valid++;
    }
    byId("chart-title").textContent = `แรงลงเท้า${side[session.foot]} · ${session.participantName || session.participantId}`;
    const percent = peak !== null && bodyWeightKg
      ? ` (${overRange ? "≥ " : ""}${number.format(100 * peak / bodyWeightKg)}% ของน้ำหนักตัว)` : "";
    const peakText = overRange
      ? `${peak === null ? "" : `≥ ${number.format(peak)} kg${percent} · `}มี ${number.format(overRange)} ค่าเกินช่วงวัด (แรงจริงสูงกว่าที่เซ็นเซอร์วัดได้)`
      : `${showLoad(peak)} kg${percent}`;
    byId("summary").textContent = `สูงสุด ${peakText} · ข้อมูลใช้ได้ ${valid}/${samples.length}${target ? ` · เป้าหมาย ${showLoad(target.minKg)}–${showLoad(target.maxKg)} kg` : ""}`;
    chartData = {
      points: samples.map((s) => ({ x: s.elapsedMs / 1000, y: s.loadKg, over: s.status === "over_range" })),
      target, bars: false, label: (seconds) => number.format(seconds), xTitle: "เวลาจากเริ่มวัด (วินาที)",
    };
    setTable(["เวลา (วินาที)", "แรงลงเท้า (kg)", "สถานะ"], samples.length, (index) => [
      number.format(samples[index].elapsedMs / 1000), showLoad(samples[index].loadKg),
      { ok: "ปกติ", over_range: "เกินช่วงวัด", sensor_error: "เซ็นเซอร์ขัดข้อง" }[samples[index].status],
    ]);
  } else if (filtered.length) {
    const groups = summarize(filtered, mode);
    const label = (index) => mode === "hour" ? `${groups[index].time}:00` : groups[index].time;
    byId("chart-title").textContent = `ค่าสูงสุด${mode === "day" ? "รายวัน" : "รายชั่วโมง"}`;
    byId("summary").textContent = `${filtered.length} รอบการวัด · เวลาไทย`;
    chartData = {
      points: groups.map((group, index) => ({ x: index, y: group.peak, over: group.overRange })),
      bars: true, label, xTitle: "ช่วงที่มีการวัด",
    };
    setTable(["ช่วงเวลา", "แรงสูงสุด (kg)", "จำนวนรอบ"], groups.length, (index) => [
      label(index), showPeak(groups[index].peak, groups[index].overRange),
      number.format(groups[index].ids.size),
    ]);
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
  for (const { x, y, over } of points) {
    if (y === null) {
      previousValid = false;
      continue;
    }
    if (bars) {
      const barWidth = Math.min(36, step * 0.74);
      ctx.fillStyle = over ? overColor : "#087268";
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
  // Over-range readings have no value to plot: mark where they happened along the top edge.
  if (points.some((point) => point.over)) {
    ctx.fillStyle = overColor;
    for (const { x, over } of points) {
      if (!over) continue;
      const centre = xAt(x);
      ctx.beginPath();
      ctx.moveTo(centre - 4, top - 8);
      ctx.lineTo(centre + 4, top - 8);
      ctx.lineTo(centre, top - 1);
      ctx.fill();
    }
    ctx.textAlign = "right";
    ctx.fillText("▼ เกินช่วงวัด", left + plotWidth, 12);
  }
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
