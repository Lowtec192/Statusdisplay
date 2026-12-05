// AppActions.cpp - App: Aktionen fuer Taster (und spaeter andere Ausloeser)
// Teil der Klasse App (Screens.h).
#include "Screens.h"
#include "Beeper.h"

void App::stepPage() {
  uint32_t now = millis();
  if (!nextPage(0)) return;
  if (mode == "clock" || mode == "news") mode = "overview";
  for (size_t i = 0; i < zones.size(); i++) {
    Zone& z = zones[i];
    if (i == 0 && mode == "auto" && screen != "overview") {   // Auto-Wechsel: gleich zur Uebersicht
      screen = "overview";
      z.page = nextPage(0);
    } else {
      int n = nextPage(z.page);
      z.page = n ? n : nextPage(0);
    }
    if (i == 0) screenT = now;
    z.pageT0 = now;
    z.force = true;
  }
}

String App::runAction(const String& act, const String& arg) {
  if (act == "none" || !act.length()) return "";
  if (act == "ack") {
    alerts.ack();
    beeper.stop();
    if (onAck) onAck();
  } else if (act == "display") {
    if (mode != "off") { modeBefore = mode; mode = "off"; }
    else mode = modeBefore.length() && modeBefore != "off" ? modeBefore : String("auto");
  } else if (act == "mode") {
    static const char* const M[] = {"auto", "clock", "overview", "news"};
    int k = 0;
    for (int i = 0; i < 4; i++) if (mode == M[i]) k = i + 1;
    mode = M[k % 4];
    forceAll();
  } else if (act == "page") {
    stepPage();
  } else if (act == "bright") {                    // Automatik -> hell -> mittel -> dunkel -> Automatik
    brightOverride = brightOverride < 0 ? 15 : brightOverride > 8 ? 8 : brightOverride > 2 ? 2 : -1;
  } else if (act == "timer") {
    if (timerRinging()) timerAck();
    else if (timerRunning()) timerStop();
    else return timerCommand(arg.length() ? arg : String("5"));
  } else if (act == "prio_clear") {
    onMessage("cmd/prio_clear", "");
  } else if (act == "beep") {
    uint8_t p = beepFromName(arg.length() ? arg : String("info"));
    if (!p) return "unbekannter Ton";
    if (alerts.sound) alerts.sound(p);
    else beeper.play(p);
  } else {
    return "unbekannte Aktion";
  }
  Serial.printf("[aktion] %s %s -> Modus %s\n", act.c_str(), arg.c_str(), mode.c_str());
  return "";
}
