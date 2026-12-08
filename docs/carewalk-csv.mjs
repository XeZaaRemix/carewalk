// Shared export format for the ESP32 and the GitHub Pages viewer.
export const columns = [
  "session_id", "participant_id", "participant_name", "foot", "started_at",
  "elapsed_ms", "load_kg", "body_weight_kg", "target_min_kg", "target_max_kg",
  "status",
];
export const csvHeader = columns.join(",");

function readRecords(csv) {
  const records = [];
  const field = /(?:"((?:""|[^"])*)"|([^",\r\n]*))(,|\r\n|\r|\n|$)/y;
  const input = csv.replace(/^\uFEFF/, "");
  let record = [];
  while (field.lastIndex < input.length) {
    const offset = field.lastIndex;
    const match = field.exec(input);
    if (!match || field.lastIndex === offset) {
      throw new Error(`รูปแบบ CSV ไม่ถูกต้องที่ตำแหน่ง ${offset + 1}`);
    }
    const [, quoted, unquoted, delimiter] = match;
    record.push(quoted === undefined ? unquoted : quoted.replaceAll('""', '"'));
    if (delimiter !== "," || field.lastIndex === input.length) {
      if (delimiter === ",") record.push("");
      if (record.length !== 1 || record[0] !== "") records.push(record);
      record = [];
    }
  }
  return records;
}

function decimal(value) {
  return /^-?\d+(\.\d+)?$/.test(value) ? Number(value) : NaN;
}

// Date.parse rolls impossible dates over (2026-02-30 becomes 2 March), so
// check every field and return NaN unless the timestamp names a real instant.
function parseTimestamp(value) {
  const match = /^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2}):(\d{2})(?:Z|([+-])(\d{2}):(\d{2}))$/
    .exec(value);
  if (!match) return NaN;
  const [year, month, day, hour, minute, second] = match.slice(1, 7).map(Number);
  const [, , , , , , , sign, offsetHour = "0", offsetMinute = "0"] = match;
  const local = new Date(Date.UTC(year, month - 1, day, hour, minute, second));
  if (local.getUTCFullYear() !== year || local.getUTCMonth() !== month - 1 ||
      local.getUTCDate() !== day || local.getUTCHours() !== hour ||
      local.getUTCMinutes() !== minute || local.getUTCSeconds() !== second ||
      Number(offsetHour) > 14 || Number(offsetMinute) > 59) {
    return NaN;
  }
  const offsetMs = (Number(offsetHour) * 60 + Number(offsetMinute)) * 60000;
  return local.getTime() - (sign === "-" ? -offsetMs : offsetMs);
}

export function parseSessionCsv(csv) {
  const [header, ...records] = readRecords(csv);
  if (!header || header.length !== columns.length ||
      header.some((value, index) => value !== columns[index])) {
    throw new Error("หัวตารางไม่ตรงกับรูปแบบ Carewalk");
  }
  if (!records.length) throw new Error("ไฟล์นี้ไม่มีข้อมูลการวัด");

  const [sessionId, participantId, participantName, foot, startedAt, , ,
    bodyWeight, targetMin, targetMax] = records[0];
  const startTime = parseTimestamp(startedAt);
  if (!sessionId || !participantId || !["left", "right"].includes(foot) ||
      !Number.isFinite(startTime)) {
    throw new Error("ข้อมูลรอบการวัดหรือเวลาเริ่มไม่ถูกต้อง");
  }
  const bodyWeightKg = bodyWeight === "" ? null : decimal(bodyWeight);
  const target = targetMin === "" && targetMax === "" ? null :
    { minKg: decimal(targetMin), maxKg: decimal(targetMax) };
  if (bodyWeightKg !== null && (!Number.isFinite(bodyWeightKg) || bodyWeightKg <= 0)) {
    throw new Error("น้ำหนักตัวต้องมากกว่าศูนย์");
  }
  if (target && (!Number.isFinite(target.minKg) || !Number.isFinite(target.maxKg) ||
      target.minKg < 0 || target.maxKg < target.minKg)) {
    throw new Error("ช่วงแรงเป้าหมายไม่ถูกต้อง");
  }

  let previousElapsed = -1;
  const samples = records.map((record, index) => {
    const elapsedMs = /^\d+$/.test(record[5] ?? "") ? Number(record[5]) : NaN;
    const status = record[10];
    const loadKg = status === "ok" ? decimal(record[6]) : null;
    const metadataMatches = [0, 1, 2, 3, 4, 7, 8, 9]
      .every((column) => record[column] === records[0][column]);
    if (record.length !== columns.length || !metadataMatches ||
        !Number.isSafeInteger(elapsedMs) || elapsedMs <= previousElapsed ||
        !["ok", "over_range", "sensor_error"].includes(status) ||
        // The firmware writes small negative loads (tare drift while the foot is lifted),
        // so negative values are valid readings and must not reject the file.
        (status === "ok" ? !Number.isFinite(loadKg) : record[6] !== "")) {
      throw new Error(`ข้อมูลตัวอย่างลำดับที่ ${index + 1} ไม่ถูกต้อง`);
    }
    previousElapsed = elapsedMs;
    return { elapsedMs, loadKg, status };
  });
  return { sessionId, participantId, participantName, foot, startedAt, startTime,
    bodyWeightKg, target, samples };
}
