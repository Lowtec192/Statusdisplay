// AppTimer.cpp - App: Kurzzeit-Timer (Kuechenwecker)
// Teil der Klasse App (Screens.h). Laeuft auf denselben Displays wie der Prio-Text (prioZones) und hat dort
// Vorrang vor Prio-Texten (nur der Geruchsalarm steht darueber). Am Ende: "Zeit um!" blinkt und der Summer
// meldet sich alle 10 s, bis quittiert wird (Web, REST, MQTT, BOOT-Taste) - hoechstens 1 Minute lang.
#include "Screens.h"
#include "Display.h"
#include <ctype.h>

static const uint32_t TIMER_MAX_SEC = 24UL * 3600;
static const uint32_t TIMER_RING_MS = 60000;
static const uint32_t TIMER_BEEP_MS = 10000;

int32_t App::parseDuration(const String& in) {
  String s = in;
  s.trim();
  s.toLowerCase();
  if (!s.length()) return -1;
  if (s.indexOf(':') >= 0) {                       // m:ss oder h:mm:ss
    int a = -1, b = -1, c = -1;
    int n = sscanf(s.c_str(), "%d:%d:%d", &a, &b, &c);
    if (n == 2 && a >= 0 && b >= 0 && b < 60) return a * 60 + b;
    if (n == 3 && a >= 0 && b >= 0 && b < 60 && c >= 0 && c < 60) return a * 3600 + b * 60 + c;
    return -1;
  }
  // Zahl mit Einheit: 90s, 5m, 5min, 1h, 1h30m; ohne Einheit = Minuten
  int32_t total = 0;
  size_t i = 0;
  bool any = false;
  while (i < s.length()) {
    while (i < s.length() && s[i] == ' ') i++;
    if (i >= s.length()) break;
    if (!isdigit((unsigned char)s[i])) return -1;
    float v = 0;
    int dec = 0;
    bool frac = false;
    while (i < s.length() && (isdigit((unsigned char)s[i]) || s[i] == '.' || s[i] == ',')) {
      if (s[i] == '.' || s[i] == ',') { if (frac) return -1; frac = true; }
      else if (frac) { dec++; v += (s[i] - '0') / powf(10, dec); }
      else v = v * 10 + (s[i] - '0');
      i++;
    }
    while (i < s.length() && s[i] == ' ') i++;
    String unit;
    while (i < s.length() && isalpha((unsigned char)s[i])) unit += s[i++];
    float mul;
    if (unit == "" || unit == "m" || unit == "min") mul = 60;
    else if (unit == "s" || unit == "sek" || unit == "sec") mul = 1;
    else if (unit == "h" || unit == "std") mul = 3600;
    else return -1;
    total += (int32_t)lroundf(v * mul);
    any = true;
  }
  return any ? total : -1;
}

String App::timerStart(int32_t sec, const String& name) {
  if (sec < 1 || (uint32_t)sec > TIMER_MAX_SEC) return "Timer: 1 s bis 24 h";
  uint32_t now = millis();
  timerDur = sec;
  timerEndT = now + sec * 1000UL;
  if (!timerEndT) timerEndT = 1;
  timerRingT = 0;
  timerName = name;
  timerName.trim();
  if (timerName.length() > 20) timerName = timerName.substring(0, 20);
  Serial.printf("[timer] %s %d s\n", timerName.length() ? timerName.c_str() : "Timer", (int)sec);
  forceAll();
  return "";
}

void App::timerStop() {
  if (timerActive()) Serial.println("[timer] beendet");
  timerEndT = timerRingT = 0;
  forceAll();
}

bool App::timerAck() {
  if (!timerRingT) return false;
  timerRingT = 0;
  forceAll();
  Serial.println("[timer] quittiert");
  return true;
}

int32_t App::timerLeft(uint32_t now) const {
  if (!timerEndT) return 0;
  int32_t ms = (int32_t)(timerEndT - now);
  return ms <= 0 ? 0 : (ms + 999) / 1000;
}

void App::timerLoop(uint32_t now) {
  if (timerEndT && (int32_t)(now - timerEndT) >= 0) {
    timerEndT = 0;
    timerRingT = now ? now : 1;
    timerBeepT = 0;
    forceAll();
    Serial.printf("[timer] %s: Zeit um\n", timerName.length() ? timerName.c_str() : "Timer");
  }
  if (timerRingT) {
    if (now - timerRingT >= TIMER_RING_MS) {
      timerRingT = 0;
      forceAll();
    } else if (!timerBeepT || now - timerBeepT >= TIMER_BEEP_MS) {
      timerBeepT = now ? now : 1;
      if (onTimerBeep) onTimerBeep();
    }
  }
}

static String fmtLeft(int32_t s) {
  char b[16];
  if (s >= 3600) snprintf(b, sizeof b, "%d:%02d:%02d", (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
  else snprintf(b, sizeof b, "%d:%02d", (int)(s / 60), (int)(s % 60));
  return b;
}

void App::drawTimer(Display& d, uint32_t now) {
  if (timerRingT) {                                // blinkt: 600 ms an, 300 ms aus
    if ((now - timerRingT) % 900 >= 600) return;
    String t = timerName.length() ? timerName + "!" : String("Zeit um!");
    if (d.textWidth(t.c_str()) > d.W) t = "Zeit um!";
    d.textCenter(t.c_str(), 0, d.W);
    return;
  }
  String t = fmtLeft(timerLeft(now));
  String full = timerName.length() ? timerName + " " + t : t;
  int iw = Display::iconWidth("timer");
  if (d.textWidth(full.c_str()) + iw + 2 > d.W) full = t;     // Name passt nicht: nur die Zeit
  int w = d.textWidth(full.c_str());
  bool icon = w + iw + 2 <= d.W;
  int x = (d.W - (w + (icon ? iw + 2 : 0))) / 2;
  if (icon) {
    d.icon("timer", x);
    x += iw + 2;
  }
  d.text(full.c_str(), x);
}

void App::timerJson(JsonObject o, uint32_t now) const {
  o["running"] = timerEndT != 0;
  o["ringing"] = timerRingT != 0;
  o["left"] = timerLeft(now);
  o["duration"] = timerDur;
  o["name"] = timerName;
}

String App::timerCommand(const String& payload) {
  String p = payload;
  p.trim();
  String l = p;
  l.toLowerCase();
  if (l == "stop" || l == "0") { timerStop(); return ""; }
  if (l == "ack" || l == "quit") { timerAck(); return ""; }
  if (p.startsWith("{")) {
    JsonDocument d;
    if (deserializeJson(d, p) != DeserializationError::Ok) return "kein JSON";
    String act = d["action"] | "";
    if (act == "stop" || (d["stop"] | false)) { timerStop(); return ""; }
    if (act == "ack" || (d["ack"] | false)) { timerAck(); return ""; }
    if (!d["add"].isNull()) {                       // laufenden Timer verlaengern/kuerzen (s)
      if (!timerEndT) return "kein Timer laeuft";
      int32_t left = timerLeft(millis()) + (d["add"] | 0);
      return timerStart(max<int32_t>(1, left), timerName);
    }
    int32_t sec = -1;
    if (!d["sec"].isNull()) sec = d["sec"] | -1;
    else if (!d["min"].isNull()) sec = (int32_t)lroundf((d["min"] | 0.0f) * 60);
    else if (!d["time"].isNull()) sec = parseDuration(d["time"].as<String>());
    if (sec < 0) return "Dauer fehlt: sec, min oder time (\"5:00\", \"90s\", \"10m\")";
    return timerStart(sec, d["name"] | "");
  }
  int32_t sec = parseDuration(p);
  if (sec < 0) return "Dauer unlesbar (Beispiele: 10, 90s, 5m, 1h, 4:30)";
  return timerStart(sec, "");
}
