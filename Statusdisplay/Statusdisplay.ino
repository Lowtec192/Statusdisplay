// Statusdisplay.ino - XIAO ESP32-C6 oder XIAO ESP32-S3 + 3x 4-fach MAX7219 (96x8)
//
// Board (esp32 by Espressif, Version 3.x) - die Pins passen sich selbst an (Board.h):
//   XIAO ESP32-C6: "ESP32C6 Dev Module", USB CDC On Boot: Enabled,
//                  Partition Scheme: Minimal SPIFFS (1.9MB APP with OTA)
//                  (oder "XIAO_ESP32C6", dort passt der Sketch aber nicht mehr in die OTA-Partition)
//   XIAO ESP32-S3: "XIAO_ESP32S3", USB CDC On Boot: Enabled, PSRAM: OPI PSRAM,
//                  Partition Scheme: Default with spiffs (3MB APP) - Antenne (U.FL) anschrauben!
// Bibliotheken (Bibliotheksverwalter):
//   - PubSubClient  (Nick O'Leary)
//   - ArduinoJson   (Benoit Blanchon, Version 7)
// Alle Einstellungen in config.h.
// Web-UI: http://statusdisplay.local/ (bzw. IP aus dem seriellen Monitor)
// Update ueber WLAN: im Browser (.bin hochladen) oder Arduino IDE -> Port -> Netzwerk-Port
// Hinweis: Partition Scheme mit OTA waehlen, siehe README.

#include "config.h"
#include "Display.h"
#include "Net.h"
#include "Rss.h"
#include "Screens.h"
#include "Web.h"
#include "Settings.h"
#include "Schedule.h"
#include "Icons.h"
#include "Link.h"
#include "Hardware.h"
#include "Sensor.h"
#include "Beeper.h"
#include "OpenSenseMap.h"
#include "OnlineUpdate.h"
#include "History.h"
#include "Klipper.h"
#include "Weather.h"
#include "Waste.h"
#include "Buttons.h"
#include "Matrix.h"
#include "Iob.h"
#include <Preferences.h>
#if WDT_SEC
#include <esp_task_wdt.h>
#endif

Display disp(MODULES, PIN_SCK, PIN_MOSI, PIN_CS, SPI_HZ, ROTATE, MIRROR, REVERSE);
Net net;
Rss rss;
Osm osm;                                 // Messwerte einer senseBox (openSenseMap.org)
Weather wx;                              // Wetter von Open-Meteo
Waste waste;                             // Muellabfuhr aus einem ICS-Kalender
Buttons buttons;                         // externe Taster
Matrix mx;                               // digitaler Regen, synchron mit anderen Geraeten
App app(disp, net, rss);
WebUi web(disp, net, rss, app);
EnvSensor env;                           // BME280/BMP280/BME680 am I2C (optional)
Rack rack;                               // Auswertung aller Sensoren (Master/Einzelgeraet)

#if TEST_DISPLAY
// Ausrichtungstest: In JEDEM Modul links oben ein Punkt und darunter die Nummer 1..12
// von links nach rechts lesbar. Sonst ROTATE / MIRROR / REVERSE in config.h anpassen:
//   Ziffern auf dem Kopf / liegen auf der Seite -> ROTATE
//   Ziffern spiegelverkehrt                     -> MIRROR
//   Reihenfolge 12..1                           -> REVERSE
void setup() {
  Serial.begin(115200);
  disp.begin();
  disp.brightness(3);
}

void loop() {
  disp.clear();
  for (int m = 0; m < MODULES; m++) {
    char s[4];
    snprintf(s, sizeof s, "%d", m + 1);
    disp.pixel(m * 8, 0);
    disp.textCenter(s, m * 8, 8, F3, 1);
  }
  disp.show();
  delay(5000);
  const char* txt = "Lauftext-Test ÄÖÜ äöü ß 23°C  ->  ";
  int w = disp.textWidth(txt);
  for (int x = disp.W; x > -w; x--) {
    disp.clear();
    disp.text(txt, x);
    disp.show();
    delay(SCROLL_MS);
  }
}

#else

static void rfSwitch() {
#if XIAO_RF_SWITCH && defined(BOARD_RF_ENABLE)
  pinMode(BOARD_RF_ENABLE, OUTPUT);
  digitalWrite(BOARD_RF_ENABLE, LOW);    // HF-Schalter an
  pinMode(BOARD_RF_SELECT, OUTPUT);
  digitalWrite(BOARD_RF_SELECT, settings.extAnt ? HIGH : LOW);
#endif
}

void setup() {
#if PIN_BOOT >= 0
  pinMode(PIN_BOOT, INPUT_PULLUP);
#endif
  hw.load();                             // Module, Ausrichtung, Pins (Einstellungen -> Hardware)
  disp.configure(hw.modules, hw.sck, hw.mosi, hw.cs, hw.rotate, hw.mirror, hw.reverse);
  disp.trim(hw.trim);                    // Helligkeitsausgleich dieses Geraets
  settings.load();                       // WLAN/MQTT/Antenne aus dem Flash
  schedule.load();                       // Helligkeit/Zeitplan
  icons::load();                         // eigene Icons
  verbund.load();                        // Verbund: Rolle, Slaves
  rfSwitch();
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[main] Status-Display startet");
  // Nach dem naechtlichen Neustart dunkel starten (kein "Hallo!", bis der Zeitplan entscheidet)
  bool quietBoot = false;
  {
    Preferences p;
    if (p.begin("diag", false)) {
      quietBoot = p.getBool("quiet", false);
      if (quietBoot) p.putBool("quiet", false);
      p.end();
    }
  }
  disp.begin();
  disp.brightness(schedule.day);
  disp.clear();
  if (quietBoot) disp.power(false);
  else disp.textCenter("Hallo!", 0, disp.W);
  disp.show();

  app.begin();                           // Dienste aus dem Flash
  app.setLink(&verbund);
  if (quietBoot) {
    app.quietStart();
    verbund.quietStart = true;
  }
  rss.begin(&net);
  osm.begin();
  fwOnline.load();                       // Online-Update (GitHub-Releases)
  klip.begin();                          // 3D-Drucker mit Klipper/Moonraker
  klip.onValue = [](const String& k, const String& v, const String& label) { app.putSensor(k, v, label); };
  klip.onDrop = [](const String& prefix) { app.dropSensors(prefix); };
  klip.onFinished = [](const String& text) {
    JsonDocument d;
    d["text"] = text;
    d["repeat"] = 2;
    String js;
    serializeJson(d, js);
    app.onMessage("text", js);
    if (alerts.on && alerts.sound && (!alerts.quiet || disp.isOn())) alerts.sound(BEEP_OK);
  };
  osm.onValue = [](const String& k, const String& v, const String& label, uint32_t age) { app.putSensor(k, v, label, age); };
  osm.onBoxChange = []() { app.dropSensors("osm_"); };
  wx.begin();
  wx.onValue = [](const String& k, const String& v, const String& label) { app.putSensor(k, v, label); };
  wx.onPlaceChange = []() { app.dropSensors("wx_"); };
  waste.begin();
  waste.onValue = [](const String& k, const String& v, const String& label) { app.putSensor(k, v, label); };
  waste.onDrop = [](const String& prefix) { app.dropSensors(prefix); };
  waste.onRemind = [](const String& text, bool withBeep) {
    JsonDocument d;
    d["text"] = text;
    if (!app.prioActive()) d["prio"] = true;     // sonst nicht ueber einen fremden Prio-Text schreiben
    else d["repeat"] = 3;
    String js;
    serializeJson(d, js);
    app.onMessage("text", js);
    if (withBeep && alerts.sound && (!alerts.quiet || disp.isOn())) alerts.sound(BEEP_INFO);
  };
  waste.onRemindEnd = [](const String& text) {
    if (app.prioTextNow() == text) app.onMessage("cmd/prio_clear", "");
  };
  app.onTimerBeep = []() {
    if (alerts.sound) alerts.sound(BEEP_OK);
    else beeper.play(BEEP_OK);
  };
  mx.begin();
  mx.srcName = []() { return settings.host; };
  mx.canListen = []() { return verbund.role != ROLE_SLAVE; };   // Slaves bekommen den Regen vom Master
  mx.onRun = [](bool started) { net.publish("matrix", started ? "start" : "stop", false); };
  hwExtraPinUser = [](int g) { return buttons.userOf(g); };
  buttons.hwUser = [](int g) { return hwPinUser(g); };
  buttons.begin();
  buttons.onPress = [](int i, bool lng) {
    const String* arg = nullptr;
    const String* id = nullptr;
    const String& act = buttonAction(buttons.cfg[i], lng, &arg, &id);
    net.publish(("button/" + String(i + 1)).c_str(), lng ? "long" : "short", false);
    String e = act == "iob" ? iob.set(*id, *arg) : app.runAction(act, *arg);
    if (e.length()) Serial.printf("[taster] %d: %s\n", i + 1, e.c_str());
  };
  app.onAck = []() {                             // Quittieren (BOOT-Taste, REST, MQTT) beendet auch Timer und Muell-Erinnerung
    app.timerAck();
    waste.ack();
  };
  net.mqttEnabled = verbund.role != ROLE_SLAVE;   // Slave bekommt alles vom Master
  net.begin([](const String& sub, const String& payload) { app.onMessage(sub, payload); });
  verbund.myLed = hw.led;
  verbund.begin(hw.modules);             // ESP-NOW (nach dem WLAN-Start)
  // Sensoren: eigener am I2C, die der Slaves kommen per Funk
  env.begin(hw.sda, hw.scl);
  rack.load();
  rack.nameOf = [](const String& s) -> String {
    if (s == verbund.serial) return verbund.role == ROLE_MASTER ? String("Master") : String("Display");
    int i = verbund.indexOf(s);
    return i >= 0 ? verbund.slaves[i].name : s;
  };
  rack.onValue = [](const String& k, const String& v, const String& label) { app.putSensor(k, v, label); };
  rack.onPublish = [](const String& serial, const String& js) { net.publish(("sensor/" + serial).c_str(), js, true); };
  rack.onAlarm = [](const String& text) { app.setAlarm(text); };
  verbund.onSensor = [](const String& serial, const EnvReading& r) { rack.input(serial, r, millis()); };
  // Beeper: Fehler und Stoerungen
  int8_t buz = hw.buzzer;
#if defined(ARDUINO_USB_CDC_ON_BOOT) && !ARDUINO_USB_CDC_ON_BOOT
  if (boardUartPin(buz)) {                      // ohne USB CDC sendet Serial dort -> Summer nicht nutzen
    Serial.printf("[beep] GPIO %d = serielle Schnittstelle (USB CDC On Boot ist aus) - Summer nicht eingerichtet\n", buz);
    buz = -1;
  }
#endif
  beeper.begin(buz, hw.volume, hw.buzType);
  beeper.loadMelodies();
  alerts.load();
  verbund.onBeep = [](uint8_t p, const String& m) {
    if (!m.length() || !beeper.playRtttl(m)) beeper.play(p);
  };
  alerts.sound = [](uint8_t p) {
    beeper.play(p);
    if (alerts.slaves) verbund.beepSlaves(p, p <= BEEP_ALARM ? beeper.melody[p] : String(""));
  };
  alerts.displayOn = []() { return disp.isOn(); };
  alerts.onChange = [](const String& js) { net.publish("faults", js, true); };
  alerts.collect = [](std::vector<Fault>& out, uint32_t now) {
    if (alerts.evSvcErr || alerts.evStale) {
      std::vector<Fault> sv;
      app.serviceFaults(sv, alerts.evStale, now);
      for (auto& f : sv)
        if (f.key.startsWith("svc:") ? alerts.evSvcErr : alerts.evStale) out.push_back(f);
    }
    if (alerts.evSmell)
      for (auto& d : rack.devs)
        if (d.alarm) out.push_back({"smell:" + d.serial, "Geruch: " + rack.nameOf(d.serial), BEEP_ALARM});
    if (alerts.evSlave && verbund.role == ROLE_MASTER)
      for (auto& s : verbund.slaves)
        if ((s.everSeen && now - s.seen > 30000) || (!s.everSeen && now > 60000))
          out.push_back({"slave:" + s.serial, s.name + " nicht erreichbar", BEEP_STOERUNG});
    static uint32_t mqttLost = 0;
    if (net.mqttOk()) mqttLost = 0;
    else if (!mqttLost) mqttLost = now ? now : 1;
    if (alerts.evMqtt && mqttLost && now - mqttLost > 120000) out.push_back({"mqtt", "MQTT getrennt", BEEP_STOERUNG});
    if (alerts.evPrinter && verbund.role != ROLE_SLAVE) klip.faults(out);   // 3D-Drucker: Fehler/pausiert
  };
  app.onPrio = []() { alerts.prioStarted(); };
  // ioBroker-Adapter (WebSocket, startet mit dem Webserver): Dienste und Taster mit Datenpunkten
  iob.serial = verbund.serial;
  iob.collectIds = [](std::vector<String>& out) { app.iobIds(out); buttons.iobIds(out); };
  iob.onValue = [](const String& id, const String& val) { app.putIob(id, val); };
  iob.sig = []() {
    return app.pokeSig() + "|" + String((int)alerts.list().size()) + String((int)alerts.pending()) + "|" +
           String(buttons.pressCount()) + "|" + String((int)mx.run.active) + "|" + String((int)waste.reminding());
  };
  iob.adapterAuth = [](const String& key, const String& user, const String& pass) {
    if (!settings.webAuth || !settings.webPass.length()) return true;        // Anmeldung aus
    if (settings.apiKey.length() && key == settings.apiKey) return true;
    return user.length() && user == settings.webUser && pass == settings.webPass;
  };
  iob.uiOpen = []() { return !settings.webAuth || !settings.webPass.length(); };
  web.begin();

#if WDT_SEC
  esp_task_wdt_config_t wdt = { .timeout_ms = WDT_SEC * 1000, .idle_core_mask = 0, .trigger_panic = true };
  esp_task_wdt_reconfigure(&wdt);
  esp_task_wdt_add(nullptr);
#endif
}

// CPU-Last der Hauptschleife: Arbeitszeit / Gesamtzeit, gemittelt ueber 2 s, dazu die Anteile der
// einzelnen Teile (LOAD_*) und der laengste Durchlauf. Gemessen wird Wandzeit: unterbricht der
// WLAN-Stack die Schleife, zaehlt das beim gerade laufenden Teil mit.
static uint32_t busyUs = 0, winStartUs = 0, partUs[LOAD_PARTS], lapUs = 0, maxUs = 0, frames = 0;
static inline void lap(int part) {
  uint32_t t = micros();
  partUs[part] += t - lapUs;
  lapUs = t;
}
static void loadMeasure(uint32_t workStartUs) {
  uint32_t t = micros();
  partUs[LOAD_OTHER] += t - lapUs;
  busyUs += t - workStartUs;
  if (t - workStartUs > maxUs) maxUs = t - workStartUs;
  if (winStartUs == 0) winStartUs = t;
  if (t - winStartUs >= 2000000UL) {
    float win = t - winStartUs;
    g_loopLoad = busyUs * 100.0f / win;
    for (int i = 0; i < LOAD_PARTS; i++) { g_loadPart[i] = partUs[i] * 100.0f / win; partUs[i] = 0; }
    g_loopMaxMs = maxUs / 1000.0f;
    g_fps = frames * 1000000.0f / win;
    frames = 0;
    busyUs = 0;
    maxUs = 0;
    winStartUs = t;
  }
}

// Slave: zeigt nur, was der Master schickt (bzw. die Zugangsdaten, solange noch kein WLAN eingerichtet ist)
static void slaveUpdate(uint32_t now) {
  if (net.apActive() && !net.everConnected()) {
    static String msg;
    static int w = 0;
    String m = net.setupText();
    if (m != msg) { msg = m; w = disp.textWidth(m.c_str()); }
    disp.loopText(msg.c_str(), w, now, false, SCROLL_MS);
    return;
  }
  verbund.slaveDraw(disp, now);
}

void loop() {
  static uint32_t tNet = 0;
  uint32_t workStart = micros();
  uint32_t now = millis();
  lapUs = workStart;
  web.loop();
  iob.loop(now);                         // ioBroker-Adapter (WebSocket)
  {
    static uint32_t tFresh = 0;
    if (now - tFresh >= 2000) {
      tFresh = now;
      if (iob.adapterConnected()) app.iobFresh(now);   // Werte aus ioBroker gelten, solange der Adapter da ist
    }
  }
  lap(LOAD_WEB);
  if (web.updating()) {                  // Update laeuft: Anzeige gehoert dem Fortschrittsbalken
#if WDT_SEC
    esp_task_wdt_reset();
#endif
    loadMeasure(workStart);
    delay(1);
    return;
  }
  if (now - tNet >= 20) {
    tNet = now;
    net.loop();
    // HTTPS-Abrufe nie gleichzeitig: TLS braucht viel Speicher
    if (verbund.role != ROLE_SLAVE)
      // nur wenn gerade kein Text laeuft und ein Display leuchtet (aus: niemand liest die Schlagzeilen);
      // "jetzt abrufen" und der erste Abruf nach dem Start gehen immer
      rss.loop(!app.tickerRunning() && !fwOnline.fetching() && !waste.fetching() && (app.anyLit() || rss.refreshPending()));
    if (verbund.role != ROLE_SLAVE)
      osm.loop(!rss.fetching() && !fwOnline.fetching() && !waste.fetching());
    fwOnline.loop(now, !rss.fetching() && !osm.fetching() && !waste.fetching());    // neue Firmware auf GitHub?
    if (verbund.role != ROLE_SLAVE) {
      wx.loop(now, !fwOnline.fetching());                       // Wetter (HTTP, kein TLS)
      waste.loop(now, !rss.fetching() && !osm.fetching() && !fwOnline.fetching());   // Muellkalender (meist HTTPS)
    }
    if (verbund.role != ROLE_SLAVE)
      klip.loop(now, !fwOnline.fetching());                     // 3D-Drucker (HTTP, kein TLS)
    lap(LOAD_NET);
  }
  verbund.loop(now);
  mx.loop(now);                          // Matrix-Sync: UDP, start/stop/beat/hello
  lap(LOAD_LINK);
  env.loop(now);
  hist.loop(now);                        // Verlauf fuer die Diagramme (Werte -> Verlauf)
  lap(LOAD_SENSOR);
  beeper.loop(now);
  if (verbund.role != ROLE_SLAVE) alerts.loop(now);
  buttons.loop(now);
#if PIN_BOOT >= 0
  // Zugang vergessen: BOOT-Taste 5 s halten -> Login wie in config.h
  static uint32_t bootDown = 0;
  if (digitalRead(PIN_BOOT) == LOW) {
    if (!bootDown) bootDown = now ? now : 1;
    else if (bootDown != 0xFFFFFFFF && now - bootDown > 5000) {
      bootDown = 0xFFFFFFFF;                     // nur einmal je Druck
      settings.resetAuth();
      settings.saveAuth();
      Serial.println("[web] Zugang auf config.h zurueckgesetzt (BOOT-Taste)");
      disp.clear();
      disp.textCenter("Login zurück", 0, disp.W);
      disp.show();
      delay(2500);
    }
  } else {
    if (bootDown && bootDown != 0xFFFFFFFF && now - bootDown > 40 && now - bootDown < 1500) {
      alerts.ack();                              // kurz gedrueckt: Stoerung quittieren
      beeper.stop();
      if (app.onAck) app.onAck();
    }
    bootDown = 0;
  }
#endif
  if (env.fresh()) {
    if (verbund.role == ROLE_SLAVE) verbund.sendSensor(env.last());
    else rack.input(verbund.serial, env.last(), now);
  }
  if (verbund.updatePending()) verbund.runUpdate(disp);   // Slave: Firmware vom Master (Neustart bei Erfolg)
  {
    String v = verbund.takeNetUpdate();                   // Slave: Master sagt "hol dir Version X von GitHub"
    if (v.length()) verbund.netUpdateFailed(fwOnline.install(disp, v));   // kehrt nur bei Fehler zurueck
  }
  if (!rss.fetching() && !osm.fetching() && !fwOnline.fetching() && !waste.fetching()) {
    String v = fwOnline.takeRequest();                    // Web-UI/REST: Online-Update dieses Geraets
    if (v.length()) fwOnline.install(disp, v);
  }
  lap(LOAD_OTHER);
  // Zeichnen nur, wenn sich das Bild aendern kann: naechster Lauftext-/Blinkschritt (frameIn) oder
  // spaetestens nach FRAME_MAX_MS. Vorher wurde bei jedem Durchlauf (alle ~2 ms) alles neu gezeichnet.
  static uint32_t nextFrame = 0;
  if ((int32_t)(now - nextFrame) >= 0 || g_testUntil) {
    g_frameNext = now + FRAME_MAX_MS;
    if (verbund.role == ROLE_SLAVE) slaveUpdate(now);
    else app.update();
    if (g_testUntil) {                     // Testbild aus der Web-UI (Einstellungen -> Hardware)
      if ((int32_t)(g_testUntil - now) > 0) disp.testPattern();
      else {
        g_testUntil = 0;
        disp.orientation(hw.rotate, hw.mirror, hw.reverse);   // probeweise Ausrichtung zuruecknehmen
        disp.clear();
      }
    }
    nextFrame = g_frameNext;
    frames++;
  }
  lap(LOAD_DRAW);
  disp.show();
  lap(LOAD_SHOW);
#if WDT_SEC
  esp_task_wdt_reset();
#endif
  loadMeasure(workStart);
  delay(2);
}

#endif
