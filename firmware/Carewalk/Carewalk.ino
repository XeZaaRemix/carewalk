#include <Arduino.h>
#include <HX711.h>
#include <Preferences.h>
#include <RTClib.h>
#include <SD.h>
#include <SPI.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "DevicePage.h"

// Change this password before using the device with participant data.
constexpr char wifiName[] = "Carewalk";
constexpr char wifiPassword[] = "987654321";
static_assert(sizeof(wifiPassword) >= 9 && sizeof(wifiPassword) <= 64,
              "Use a Wi-Fi password with 8 to 63 characters.");
// PIN for the device settings (clock, tare, calibration, load limit), so that
// someone who only joins the Wi-Fi cannot silently change the calibration.
constexpr char settingsPin[] = "2468";
static_assert(sizeof(settingsPin) >= 5 && sizeof(settingsPin) <= 17,
              "Use a settings PIN with 4 to 16 characters.");
constexpr uint32_t pinRetryMs = 2000;

// The selected Arduino board determines the pin map at compile time.
#if defined(CONFIG_IDF_TARGET_ESP32S3)
// ESP32-S3 SuperMini.
constexpr uint8_t hxData = 4, hxClock = 5;
constexpr uint8_t sdClock = 12, sdMiso = 13, sdMosi = 11, sdCs = 10;
constexpr uint8_t rtcSda = 8, rtcScl = 9;
constexpr bool useRtc = false;
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
// ESP32-C3 SuperMini. Keeps clear of strapping pins 2, 8 and 9 (GPIO8 also
// drives the onboard LED) and of GPIO20/21 (UART0). The SD pins sit in one
// row (5, 6, 7, 10) and the HX711 in the other (3, 4); the C3 routes SPI to
// any pin. No RTC is fitted: the phone sets the clock on every Start. To add
// a DS3231 later, wire SDA to GPIO0 and SCL to GPIO1 and set useRtc to true.
constexpr uint8_t hxData = 3, hxClock = 4;
constexpr uint8_t sdClock = 6, sdMiso = 5, sdMosi = 7, sdCs = 10;
constexpr uint8_t rtcSda = 0, rtcScl = 1;
constexpr bool useRtc = false;
#elif defined(CONFIG_IDF_TARGET_ESP32)
// ESP32-WROOM DevKit.
constexpr uint8_t hxData = 32, hxClock = 33;
constexpr uint8_t sdClock = 18, sdMiso = 19, sdMosi = 23, sdCs = 13;
constexpr uint8_t rtcSda = 21, rtcScl = 22;
constexpr bool useRtc = true;
#else
#error "Select ESP32 Dev Module, ESP32C3 Dev Module or ESP32S3 Dev Module in Arduino IDE."
#endif

constexpr uint32_t sampleTimeoutMs = 750;
constexpr char csvHeader[] =
    "session_id,participant_id,participant_name,foot,started_at,"
    "elapsed_ms,load_kg,body_weight_kg,target_min_kg,target_max_kg,status";

HX711 scale;
RTC_DS3231 rtc;
Preferences settings;
WebServer web(80);
File recording;
String recordingPath, recordingError, rowPrefix, rowSuffix;
uint32_t startedMs, lastReading, lastWritten, lastFlush;
uint32_t phoneEpoch;
int64_t phoneSetUs;
int32_t offset, lastRaw;
int32_t rawWindow[10];
uint8_t rawCount, rawIndex;
double countsPerKg, limitKg;
bool sdReady, rtcReady, timeReady, sensorFresh, saturated;
uint32_t lastPinFailure;
bool pinFailed;

// The last readings, raw like the CSV, for the live chart on the phone.
// Each has a sequence number so the page asks only for readings it lacks.
struct LivePoint {
  uint32_t seq, ms;
  float kg;        // NAN when the reading has no load value
  uint8_t status;  // 0 ok, 1 over_range, 2 sensor_error, 3 uncalibrated
};
constexpr uint16_t liveSize = 200;
LivePoint live[liveSize];
uint32_t liveSeq;

bool filenameChar(char ch) {
  return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') ||
      (ch >= 'A' && ch <= 'Z') || ch == '_' || ch == '-';
}

String filenameId(const String& id) {
  String safe;
  for (char ch : id) {
    if (safe.length() == 48) break;
    if (filenameChar(ch)) safe += ch;
    else if (safe.isEmpty() || !safe.endsWith("_")) safe += '_';
  }
  return safe == "_" ? String("participant") : safe;
}

bool validCsvFilename(const String& name) {
  if (name.length() < 5 || name.length() > 96 || !name.endsWith(".csv")) return false;
  for (unsigned i = 0; i < name.length() - 4; ++i) {
    if (!filenameChar(name[i]) && name[i] != '.') return false;
  }
  return name[0] != '.';
}

bool setPhoneClock(const String& epoch) {
  if (epoch.length() != 10) return false;
  for (char ch : epoch) {
    if (ch < '0' || ch > '9') return false;
  }
  unsigned long seconds = strtoul(epoch.c_str(), nullptr, 10);
  if (seconds < 1704067200UL || seconds > 4102444799UL) return false;
  phoneEpoch = static_cast<uint32_t>(seconds);
  phoneSetUs = esp_timer_get_time();
  timeReady = true;
  return true;
}

DateTime currentUtc() {
  if (phoneEpoch) {
    return DateTime(phoneEpoch + static_cast<uint32_t>((esp_timer_get_time() - phoneSetUs) / 1000000));
  }
  return rtc.now();
}

void reply(int code, const char* message) {
  web.sendHeader("Cache-Control", "no-store");
  web.send(code, "text/plain; charset=utf-8", message);
}

bool idle() {
  if (!recording) return true;
  reply(409, "หยุดการบันทึกก่อนเปลี่ยนการตั้งค่า");
  return false;
}

// Settings routes call this first. After a wrong PIN every attempt is refused
// for pinRetryMs, so guessing a 4-digit PIN takes hours instead of minutes.
bool pinAccepted() {
  if (pinFailed && millis() - lastPinFailure < pinRetryMs) {
    reply(429, "PIN ไม่ถูกต้อง รอ 2 วินาทีแล้วลองใหม่");
    return false;
  }
  const String pin = web.arg("pin");
  const size_t length = strlen(settingsPin);
  uint8_t difference = pin.length() == length ? 0 : 1;
  for (size_t i = 0; i < length; ++i) {
    difference |= static_cast<uint8_t>((i < pin.length() ? pin[i] : 0) ^ settingsPin[i]);
  }
  if (!difference) {
    pinFailed = false;
    return true;
  }
  pinFailed = true;
  lastPinFailure = millis();
  reply(403, "PIN ตั้งค่าเครื่องไม่ถูกต้อง");
  return false;
}

bool numberArg(const String& value, double& parsed) {
  if (value.isEmpty() || value.length() > 24) return false;
  for (char ch : value) {
    if ((ch < '0' || ch > '9') && ch != '.') return false;
  }
  char* end;
  parsed = strtod(value.c_str(), &end);
  return *end == '\0' && isfinite(parsed) && parsed <= 10000;
}

String quoted(String value) {
  value.replace("\"", "\"\"");
  return String("\"") + value + "\"";
}

int32_t meanRaw() {
  int64_t total = 0;
  for (uint8_t i = 0; i < rawCount; ++i) total += rawWindow[i];
  return rawCount ? total / rawCount : 0;
}

// The CSV records each raw reading, unfiltered, so the file shows exactly when
// and how hard the participant loaded the foot. Only the live value on the
// phone uses the 10-reading mean (meanRaw) to stay readable.
double latestKg() {
  return (rawWindow[(rawIndex + 9) % 10] - offset) / countsPerKg;
}

const char* sensorStatus() {
  if (!sensorFresh || millis() - lastReading >= sampleTimeoutMs) return "sensor_error";
  if (!countsPerKg || !limitKg) return "uncalibrated";
  // A full-scale HX711 reading means the load is beyond what the ADC can measure.
  // In the loading direction that is an overload, not a sensor fault.
  if (saturated) return (lastRaw - offset) / countsPerKg > 0 ? "over_range" : "sensor_error";
  if (!rawCount) return "sensor_error";
  if (latestKg() > limitKg) return "over_range";
  return "ok";
}

void pushLive(uint32_t now) {
  const char* status = sensorStatus();
  uint8_t code = strcmp(status, "ok") == 0 ? 0 : strcmp(status, "over_range") == 0 ? 1 :
      strcmp(status, "sensor_error") == 0 ? 2 : 3;
  const uint32_t seq = ++liveSeq;
  live[seq % liveSize] = {seq, now, code == 0 ? static_cast<float>(latestKg()) : NAN, code};
}

void stopWithError(const char* message) {
  recording.close();
  recordingError = message;
  sdReady = false;
}

void writeSample(uint32_t now, bool newReading) {
  if (!recording) return;
  const char* status = sensorStatus();
  bool valid = strcmp(status, "ok") == 0;
  if (now == lastWritten || (!newReading &&
      (strcmp(status, "sensor_error") != 0 || now - lastWritten < sampleTimeoutMs))) return;
  String load = valid ? String(latestKg(), 3) : "";
  String row = rowPrefix + String(now - startedMs) + "," + load + rowSuffix + status + "\r\n";
  if (recording.print(row) != row.length() || recording.getWriteError()) {
    stopWithError("เขียน SD ไม่สำเร็จ การบันทึกหยุดแล้ว");
    return;
  }
  lastWritten = now;
  if (now - lastFlush >= 1000) {
    recording.flush();
    if (recording.getWriteError()) stopWithError("บันทึกลง SD ไม่สำเร็จ");
    lastFlush = now;
  }
}

void beginSession() {
  if (!idle()) return;
  if (!rtcReady || !timeReady) setPhoneClock(web.arg("epoch"));
  if (!timeReady || strcmp(sensorStatus(), "ok") != 0) {
    reply(409, "ตั้งเวลา สอบเทียบ และตรวจเซ็นเซอร์กับพิกัดแท่นก่อนเริ่ม");
    return;
  }
  if (!sdReady) {
    SD.end();
    sdReady = SD.begin(sdCs);
  }
  if (!sdReady) {
    reply(503, "เปิดการ์ด SD ไม่ได้");
    return;
  }
  String id = web.arg("id"), name = web.arg("name"), foot = web.arg("foot");
  String body = web.arg("body"), minLoad = web.arg("min"), maxLoad = web.arg("max");
  id.trim();
  name.trim();
  double mass = 0, minimum = 0, maximum = 0;
  if (id.isEmpty() || id.length() > 160 || name.isEmpty() || name.length() > 240 ||
      (foot != "left" && foot != "right") ||
      !numberArg(body, mass) || mass < 0.01 ||
      !numberArg(minLoad, minimum) || !numberArg(maxLoad, maximum) ||
      maximum < minimum || maximum > limitKg) {
    reply(400, "กรอกทุกช่องให้ครบ ช่วงแรงเป้าหมายต้องเรียงจากต่ำไปสูงและอยู่ในพิกัดแท่น");
    return;
  }
  DateTime utc = currentUtc();
  char timestamp[] = "YYYY-MM-DDThh:mm:ss";
  utc.toString(timestamp);
  char sessionId[33];
  snprintf(sessionId, sizeof(sessionId), "%08lx%08lx%08lx%08lx",
      static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()),
      static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()));
  String weightLabel = String(mass, 6);
  while (weightLabel.endsWith("0")) weightLabel.remove(weightLabel.length() - 1);
  if (weightLabel.endsWith(".")) weightLabel.remove(weightLabel.length() - 1);
  weightLabel += "kg";
  const String basename = String("/") + filenameId(id) + "_" + weightLabel + "_" + foot;
  recordingPath = basename + ".csv";
  if (SD.exists(recordingPath.c_str())) recordingPath = basename + "_" + String(sessionId).substring(0, 8) + ".csv";
  if (SD.exists(recordingPath.c_str())) {
    reply(409, "รหัสไฟล์ซ้ำ กรุณากดเริ่มใหม่");
    return;
  }
  recording = SD.open(recordingPath.c_str(), FILE_WRITE);
  if (!recording || recording.println(csvHeader) != strlen(csvHeader) + 2) {
    stopWithError("สร้างไฟล์บน SD ไม่สำเร็จ");
    reply(507, recordingError.c_str());
    return;
  }
  rowPrefix = String(sessionId) + "," + quoted(id) + "," + quoted(name) + "," +
      foot + "," + timestamp + "Z,";
  // Normalize decimals for the browser reader and keep metadata fixed per file.
  rowSuffix = String(",") + String(mass, 6) + "," + String(minimum, 6) + "," +
      String(maximum, 6) + ",";
  recordingError = "";
  startedMs = lastFlush = millis();
  lastWritten = startedMs - 1;
  writeSample(startedMs, true);
  if (recording) reply(200, "เริ่มบันทึกแล้ว");
  else reply(507, recordingError.c_str());
}

// Erases the SD card and makes a fresh FAT file system. The SD library only
// formats a card it finds empty, so a card that mounts has sector 0 (its
// partition table or boot sector) zeroed first; a card that will not mount at
// all, such as an exFAT card, goes straight to the formatter. Cards are never
// formatted anywhere else: SD.begin() elsewhere keeps format_if_empty off.
bool formatCard() {
  if (recording) return false;
  SD.end();
  sdReady = false;
  if (SD.begin(sdCs)) {
    static uint8_t blank[512];  // one zeroed sector
    const bool wiped = SD.writeRAW(blank, 0);
    SD.end();
    if (!wiped) return false;
  }
#ifdef CONFIG_FREERTOS_UNICORE
  // On a single-core chip (C3) formatting blocks the idle task for longer than
  // the task watchdog allows, and the Arduino core resets the chip on that.
  disableCore0WDT();
#endif
  sdReady = SD.begin(sdCs, SPI, 4000000, "/sd", 5, true);
#ifdef CONFIG_FREERTOS_UNICORE
  enableCore0WDT();
#endif
  return sdReady;
}

void setupRoutes() {
  web.on("/", HTTP_GET, [] { web.send(200, "text/html; charset=utf-8", devicePage); });
  web.on("/api/status", HTTP_GET, [] {
    const char* status = sensorStatus();
    String load = strcmp(status, "ok") == 0 ? String((meanRaw() - offset) / countsPerKg, 3) : "null";
    String result = String("{\"load\":") + load + ",\"recording\":" +
        (recording ? "true" : "false") + ",\"sd\":" + (sdReady ? "true" : "false") +
        ",\"clock\":" + (timeReady ? "true" : "false") + ",\"sensor\":\"" + status + "\"}";
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "application/json", result);
  });
  // Live chart data: readings newer than ?after=<seq>, plus the device state.
  web.on("/api/live", HTTP_GET, [] {
    const uint32_t oldest = liveSeq > liveSize ? liveSeq - liveSize + 1 : 1;
    uint32_t after = strtoul(web.arg("after").c_str(), nullptr, 10);
    if (after > liveSeq) after = 0;  // the page is ahead: this device restarted
    const uint32_t first = after + 1 > oldest ? after + 1 : oldest;
    const char* status = sensorStatus();
    String result;
    result.reserve(256 + 24 * (liveSeq + 1 - first));
    result += String("{\"seq\":") + liveSeq + ",\"load\":" +
        (strcmp(status, "ok") == 0 ? String((meanRaw() - offset) / countsPerKg, 3) : String("null")) +
        ",\"recording\":" + (recording ? "true" : "false") +
        ",\"recordingMs\":" + (recording ? millis() - startedMs : 0) +
        ",\"sd\":" + (sdReady ? "true" : "false") + ",\"clock\":" + (timeReady ? "true" : "false") +
        ",\"sensor\":\"" + status + "\",\"samples\":[";
    for (uint32_t seq = first; seq <= liveSeq; ++seq) {
      const LivePoint& point = live[seq % liveSize];
      if (seq != first) result += ',';
      result += String("[") + point.ms + "," + (isnan(point.kg) ? String("null") : String(point.kg, 3)) +
          "," + point.status + "]";
    }
    result += "]}";
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "application/json", result);
  });
  web.on("/api/clock", HTTP_POST, [] {
    if (!idle() || !pinAccepted()) return;
    if (!setPhoneClock(web.arg("epoch"))) {
      reply(400, "ตรวจเวลาบนมือถือ");
      return;
    }
    if (rtcReady) rtc.adjust(DateTime(phoneEpoch));
    reply(200, "ตั้งเวลาจากมือถือแล้ว");
  });
  web.on("/api/tare", HTTP_POST, [] {
    if (!idle() || !pinAccepted()) return;
    if (rawCount < 10 || saturated || strcmp(sensorStatus(), "sensor_error") == 0) {
      reply(409, "รอให้เซ็นเซอร์อ่านค่าได้ก่อน");
      return;
    }
    int32_t next = meanRaw();
    if (settings.putInt("offset", next) != sizeof(next)) {
      reply(507, "บันทึกค่าศูนย์ไม่สำเร็จ");
      return;
    }
    offset = next;
    reply(200, "ตั้งศูนย์แล้ว");
  });
  web.on("/api/calibrate", HTTP_POST, [] {
    if (!idle() || !pinAccepted()) return;
    double kg;
    if (!settings.isKey("offset") || rawCount < 10 || saturated ||
        strcmp(sensorStatus(), "sensor_error") == 0 ||
        !numberArg(web.arg("kg"), kg) || kg <= 0 || abs(meanRaw() - offset) < 100) {
      reply(400, "ตั้งศูนย์ก่อน แล้ววางตุ้มน้ำหนักให้นิ่งเพื่อสอบเทียบ");
      return;
    }
    double next = (meanRaw() - offset) / kg;
    if (settings.putDouble("scale", next) != sizeof(next)) {
      reply(507, "บันทึกค่าสอบเทียบไม่สำเร็จ");
      return;
    }
    countsPerKg = next;
    reply(200, "สอบเทียบแล้ว");
  });
  web.on("/api/limit", HTTP_POST, [] {
    if (!idle() || !pinAccepted()) return;
    double next;
    if (!numberArg(web.arg("kg"), next) || next <= 0 || next > 200) {
      reply(400, "ระบุพิกัดที่ทดสอบแล้วระหว่าง 0 ถึง 200 kg");
      return;
    }
    if (settings.putDouble("limitKg", next) != sizeof(next)) {
      reply(507, "บันทึกพิกัดไม่สำเร็จ");
      return;
    }
    limitKg = next;
    reply(200, "บันทึกพิกัดแล้ว");
  });
  web.on("/api/format", HTTP_POST, [] {
    if (!idle() || !pinAccepted()) return;
    // The page sends this only after the user types the confirmation word.
    if (web.arg("confirm") != "format") {
      reply(400, "ยืนยันการฟอร์แมตก่อน");
      return;
    }
    if (formatCard()) reply(200, "ฟอร์แมตการ์ดแล้ว พร้อมบันทึก");
    else reply(503, "ฟอร์แมตไม่สำเร็จ ตรวจว่าเสียบการ์ดแน่นและต่อสายถูกต้อง แล้วลองใหม่");
  });
  web.on("/api/start", HTTP_POST, beginSession);
  web.on("/api/stop", HTTP_POST, [] {
    if (recording) {
      recording.flush();
      if (recording.getWriteError()) stopWithError("บันทึกลง SD ไม่สำเร็จ");
      else recording.close();
    }
    // Report an SD error once, then clear it so later presses do not repeat it.
    const String error = recordingError;
    recordingError = "";
    reply(error.isEmpty() ? 200 : 507, error.isEmpty() ? "หยุดบันทึกแล้ว" : error.c_str());
  });
  web.on("/api/files", HTTP_GET, [] {
    if (!idle()) return;
    File root = SD.open("/");
    if (!root) {
      reply(503, "อ่านการ์ด SD ไม่ได้");
      return;
    }
    web.setContentLength(CONTENT_LENGTH_UNKNOWN);
    web.send(200, "text/plain; charset=utf-8", "");
    for (File file = root.openNextFile(); file; file = root.openNextFile()) {
      String name = file.name();
      if (!file.isDirectory() && validCsvFilename(name)) web.sendContent(name + "\n");
      file.close();
    }
    web.sendContent("");
  });
  web.on("/download", HTTP_GET, [] {
    if (!idle()) return;
    const String name = web.arg("file");
    if (!validCsvFilename(name)) {
      reply(400, "ชื่อไฟล์ไม่ถูกต้อง");
      return;
    }
    File file = SD.open((String("/") + name).c_str());
    if (!file) {
      reply(404, "ไม่พบไฟล์");
      return;
    }
    web.sendHeader("Content-Disposition", String("attachment; filename=\"") + name + "\"");
    web.sendHeader("Cache-Control", "no-store");
    web.streamFile(file, "text/csv; charset=utf-8");
    file.close();
  });
}

void setup() {
  Serial.begin(115200);
  settings.begin("carewalk");
  offset = settings.getInt("offset", 0);
  countsPerKg = settings.getDouble("scale", 0);
  limitKg = settings.getDouble("limitKg", 0);
  scale.begin(hxData, hxClock);
  if (useRtc) {
    Wire.begin(rtcSda, rtcScl);
    rtcReady = rtc.begin();
    timeReady = rtcReady && !rtc.lostPower() && rtc.now().year() >= 2024;
  }
  SPI.begin(sdClock, sdMiso, sdMosi, sdCs);
  sdReady = SD.begin(sdCs);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(wifiName, wifiPassword);
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  // Many C3 SuperMini boards have a weak antenna layout and drop Wi-Fi at full
  // power; a lower transmit power is the common fix and still covers a room.
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
  Serial.println(WiFi.softAPIP());
  setupRoutes();
  web.begin();
}

void loop() {
  uint32_t now = millis();
  bool read = scale.is_ready();
  if (read) {
    int32_t raw = scale.read();
    if (now - lastReading >= sampleTimeoutMs) rawCount = rawIndex = 0;
    sensorFresh = true;
    lastReading = now;
    lastRaw = raw;
    // Full-scale readings say only that the load is out of range: keep them out
    // of the averaging window and let sensorStatus() report them.
    saturated = raw <= -8388608 || raw >= 8388607;
    if (!saturated) {
      if (rawCount < 10) ++rawCount;
      rawWindow[rawIndex] = raw;
      rawIndex = (rawIndex + 1) % 10;
    }
    pushLive(now);
  }
  writeSample(now, read);
  web.handleClient();
  delay(1);
}
