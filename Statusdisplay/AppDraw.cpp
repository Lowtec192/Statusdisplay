// AppDraw.cpp - App: Zeichnen (Uhr, Uebersicht, News und Lauftext)
// Teil der Klasse App (Screens.h); Aufteilung siehe Kopf von Screens.cpp
#include "Screens.h"
#include "Display.h"
#include "Net.h"
#include "Rss.h"
#include "Json.h"
#include <Preferences.h>
#include "Schedule.h"
#include <time.h>
#include <algorithm>

static const char* WOCHENTAG[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};   // tm_wday: 0 = Sonntag

// ------------------------------------------------------------ Uhr
void App::drawClock(Display& d) {
  struct tm t;
  if (!localNow(t)) {
    d.textCenter("--:--", 0, d.W);
    return;
  }
  char hh[3], mm[3], date[16], full[8];
  snprintf(hh, sizeof hh, "%02d", t.tm_hour);
  snprintf(mm, sizeof mm, "%02d", t.tm_min);
  snprintf(full, sizeof full, "%s:%s", hh, mm);
  snprintf(date, sizeof date, "%s %d.%d.", WOCHENTAG[t.tm_wday], t.tm_mday, t.tm_mon + 1);
  int w1 = d.textWidth(full);
  int x = (d.W - (w1 + 8 + d.textWidth(date))) / 2;
  int xh = d.text(hh, x);
  if (t.tm_sec % 2 == 0) d.text(":", xh);
  d.text(mm, xh + d.textWidth(":") + 1);    // Minuten stehen immer an derselben Stelle
  d.text(date, x + w1 + 8);
}

// ------------------------------------------------------------ Uebersicht
void App::drawOverview(Display& d, int page, uint32_t pageT0, uint32_t now) {
  if (!page) page = nextPage(0);
  if (!page) {                                         // alle Seiten aus/leer: erste mit Diensten
    for (int p = 1; p <= MAX_PAGES && !page; p++) if (pageCount(p)) page = p;
    if (!page) return;
  }
  const PageCfg& pc = pages[page - 1];
  if (pageTitles && pc.name.length() && now - pageT0 < 700) {   // Seitenname kurz einblenden
    d.textCenter(pc.name.c_str(), 0, d.W);
    return;
  }
  std::vector<ServiceState*> list;
  for (auto& s : svc) if (s.cfg.page == page) list.push_back(&s);
  int n = list.size();
  if (!n) return;
  int sw = d.W / n;
  frameIn(250 - now % 250);                                  // Blinken (Stoerung/Warnung)
  bool blinkFast = (now / 250) % 2;
  bool blinkSlow = (now / 500) % 2;
  for (int i = 0; i < n; i++) {
    ServiceState& s = *list[i];
    int slotEnd = (i + 1) * sw - 1;                           // letzte Spalte des Feldes
    int x0 = i * sw + ((sepStyle && i) ? 1 : 0);              // mit Trenner: 1 px Abstand zum Strich
    bool stale = s.stale(now);
    if (s.s == "err" && !stale && !blinkFast) continue;        // ganzes Feld blinkt
    bool showIcon = !(s.s == "warn" && !stale && !blinkSlow);
    int iw = Display::iconWidth(s.iconName().c_str());
    int cx = x0 + iw + 2;
    int cr = slotEnd - 2;                                     // letzte nutzbare Spalte
    int cw = cr - cx + 1;
    if (s.cfg.type == SVC_TEXT && !stale) {
      // Lesbarkeit zuerst: grosse Schrift mit Icon > grosse Schrift ohne Icon > Minischrift mit Icon > Minischrift
      String l = s.label();
      const char* lc = l.c_str();
      int w5 = d.textWidth(lc, F5), w3 = d.textWidth(lc, F3);
      int full = cr - x0 + 1;                                 // ganzes Feld
      // Ausrichtung im verfuegbaren Bereich [left..cr]: 0 rechts, 1 mittig, 2 links (direkt am Icon)
      auto place = [&](int w, int left) { return align == 0 ? cr - w + 1 : align == 1 ? left + (cr - left + 1 - w) / 2 : left; };
      if (w5 <= cw) {
        if (showIcon) d.icon(s.iconName().c_str(), x0);
        d.text(lc, place(w5, cx), F5);
      } else if (w5 <= full) {
        d.text(lc, place(w5, x0), F5);
      } else if (w3 <= cw) {
        if (showIcon) d.icon(s.iconName().c_str(), x0);
        d.text(lc, place(w3, cx), F3);
      } else {
        d.text(lc, x0, F3);                                   // notfalls abgeschnitten
        d.fillRect(cr + 1, 0, slotEnd - cr, 8, false);
      }
      continue;
    }
    if (showIcon) d.icon(s.iconName().c_str(), x0);
    if (cw < 3) continue;
    if (stale && s.cfg.type != SVC_GRAPH) {                   // veraltet: gepunktete Linie (Verlauf zeigt die Vergangenheit weiter)
      for (int x = cx; x <= cr; x += 2) d.pixel(x, 4);
      continue;
    }
    switch (s.cfg.type) {
      case SVC_BAR: {
        float p = 0;
        if (s.hasV && s.cfg.max != s.cfg.min) p = (s.v - s.cfg.min) / (s.cfg.max - s.cfg.min);
        p = constrain(p, 0.0f, 1.0f);
        d.rect(cx, 1, cw, 6);
        int fw = (int)((cw - 2) * p + 0.5f);
        if (fw) d.fillRect(cx + 1, 2, fw, 4);
        break;
      }
      case SVC_TEXT:
        d.textRight(s.label().c_str(), cr, F3);
        break;
      case SVC_STATE: {
        const char* name = s.s == "ok" ? "check" : s.s == "warn" ? "warn" : s.s == "err" ? "cross" : "unknown";
        d.icon(name, cx + (cw - Display::iconWidth(name)) / 2);
        break;
      }
      case SVC_GRAPH: drawGraph(d, s, cx, cr); break;
    }
  }
  // Trenner zwischen den Feldern: in der letzten Spalte jedes Feldes (dort ist sonst immer frei)
  if (sepStyle)
    for (int i = 1; i < n; i++) {
      int x = i * sw - 1;
      for (int y = 0; y < 8; y++)
        if (sepStyle == 2 || (y % 2 == 1)) d.pixel(x, y, true);
    }
}

// Mini-Verlauf: je Spalte ein Punkt (neuester rechts) als Saeule von unten; min = max -> Skala aus den Daten
void App::drawGraph(Display& d, const ServiceState& s, int x0, int x1) {
  int cw = x1 - x0 + 1;
  if (cw < 2) return;
  int n = min(cw, GRAPH_POINTS);
  bool any = false;
  for (int i = GRAPH_POINTS - n; i < (int)s.hist.size(); i++) if (s.hist[i] == s.hist[i]) any = true;
  if (!any) {                                            // noch keine Daten: gepunktete Linie wie "veraltet"
    for (int x = x0; x <= x1; x += 2) d.pixel(x, 4);
    return;
  }
  const float* p = s.hist.data() + GRAPH_POINTS - n;
  float lo = s.cfg.min, hi = s.cfg.max;
  if (lo == hi) {
    lo = INFINITY; hi = -INFINITY;
    for (int i = 0; i < n; i++) if (p[i] == p[i]) { lo = min(lo, p[i]); hi = max(hi, p[i]); }
    if (lo > hi) return;
    if (hi - lo < 1e-6f) { lo -= 1; hi += 1; }           // gleichbleibend: halbe Hoehe
  }
  for (int i = 0; i < n; i++) {
    float v = p[i];
    if (v != v) continue;
    int h = 1 + (int)lroundf(constrain((v - lo) / (hi - lo), 0.0f, 1.0f) * 7);
    d.fillRect(x1 - n + 1 + i, 8 - h, 1, h);
  }
}

void App::drawConn(Display& d, uint32_t now) {
  // rechts unten blinkt ein Punkt, solange MQTT nicht verbunden ist
  if (!net.mqttOk() && (now / 500) % 2) d.pixel(d.W - 1, 7);
}

// ------------------------------------------------------------ News / Lauftext
bool App::startNews(Zone& z, uint32_t now) {
  String t = rss.nextText();
  if (!t.length()) return false;
  TextItem it{t, 1, false};
  it.news = true;
  startTick(z, it, now);
  return true;
}

void App::startTick(Zone& z, const TextItem& it, uint32_t now) {
  z.tk.it = it;
  z.tk.w = z.d->textWidth(it.s.c_str());
  z.tk.t0 = now;
  z.tk.on = true;
}

void App::drawTick(Zone& z, uint32_t now) {
  Display& d = *z.d;
  Ticker& t = z.tk;
  int W = d.W;
  uint32_t el = now - t.t0;
  uint16_t sp = speedOf(t.it.speed);
  if (!z.out.text || z.out.t0 != t.t0 || z.out.blink || !z.out.rep || z.out.speed != sp) {   // Funk: Slave laesst den Text selbst laufen
    z.out.speed = sp;
    z.out.text = true;
    z.out.s = t.it.s;
    z.out.w = t.w;
    z.out.t0 = t.t0;
    z.out.blink = false;
    z.out.rep = constrain(t.it.rep, 1, 255);
  }
  d.clear();
  if (t.w <= W) {
    // passt komplett aufs Display: zentriert stehen lassen, 3 s je Wiederholung
    d.text(t.it.s.c_str(), (W - t.w) / 2);
    if (el > 3000UL * t.it.rep) endTick(z);
    return;
  }
  uint32_t steps = el / sp;
  frameIn(sp - el % sp);                                      // naechster Pixelschritt
  uint32_t span = W + t.w;
  if (steps >= span * t.it.rep) {
    endTick(z);
    return;
  }
  d.text(t.it.s.c_str(), W - (int)(steps % span));
}

void App::endTick(Zone& z) {
  z.tk.on = false;
  z.force = true;
  z.out.text = false;
  z.d->clear();
}
