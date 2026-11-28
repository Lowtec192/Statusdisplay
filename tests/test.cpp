#include "../Statusdisplay/Statusdisplay.ino"
#include <cassert>
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
std::string screenAscii();
extern int g_int;
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static void shot(const char* t) { std::cout << "== " << t << "\n" << screenAscii(); }
// MQTT-PUBLISH-Paket bauen (QoS0), als kaeme es vom Broker
static void brokerSend(const std::string& topic, const std::string& payload) {
  std::string body; body += (char)(topic.size() >> 8); body += (char)(topic.size() & 0xff); body += topic; body += payload;
  std::string pk; pk += (char)0x30; size_t len = body.size();
  do { uint8_t b = len % 128; len /= 128; if (len) b |= 0x80; pk += (char)b; } while (len);
  WiFiClient::inbox += pk + body;
}
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);   // CONNACK ok
  setup();
  step(100);
  std::cout << "MQTT verbunden: " << net.mqttOk() << "\n";
  for (int i = 0; i < 3; i++) WiFiClient::inbox += std::string("\x90\x03\x00\x00\x00", 5).substr(0, 0); // SUBACKs nicht noetig
  brokerSend("statusdisplay/svc/pv", "6200");
  brokerSend("statusdisplay/svc/akku", "{\"v\":35}");
  brokerSend("statusdisplay/svc/temp", "21.5\xc2\xb0");
  brokerSend("statusdisplay/svc/server", "true");
  brokerSend("statusdisplay/cmd/mode", "overview");
  step(300); shot("Uebersicht");
  brokerSend("statusdisplay/svc/server", "{\"s\":\"warn\"}");
  brokerSend("statusdisplay/svc/temp", "{\"v\":-3.25}");
  step(300); shot("warn + Temp numerisch");
  brokerSend("statusdisplay/cmd/mode", "clock"); step(300); shot("Uhr");
  brokerSend("statusdisplay/text", "Waschmaschine fertig! Äpfel ß €");
  step(1500); shot("Lauftext nach 1.5 s");
  brokerSend("statusdisplay/text", "{\"text\":\"ALARM\",\"prio\":true}");
  step(200); shot("Prio-Text");
  brokerSend("statusdisplay/cmd/brightness", "9"); step(100);
  std::cout << "Intensitaet: " << g_int << "\n";

  // RSS
  g_http["http://feed.test/umzug"] = {301, "https://feed.test/rss.xml", ""};
  std::string items;
  for (int i = 0; i < 200; i++) items += "<item><title>Meldung " + std::to_string(i) + ": Bahn &amp; Bus &#8211; „Streik“ in Köln</title><description>" + std::string(3000, 'x') + "</description></item>\n";
  g_http["https://feed.test/rss.xml"] = {200, "", "<rss><channel><title>Kanal</title><item><title><![CDATA[Erste mit Ümlaut & CDATA]]></title></item><item><title>Zweite &amp;quot;doppelt&amp;quot; &#x2026;</title></item>" + items + "</channel></rss>"};
  brokerSend("statusdisplay/cmd/clear", "1"); step(100);
  brokerSend("statusdisplay/cmd/rss", "{\"url\":\"http://feed.test/umzug\",\"name\":\"News\",\"items\":4,\"per_cycle\":2}");
  brokerSend("statusdisplay/cmd/mode", "auto");
  step(400);
  std::cout << "NVS: " << g_nvs["rss/cfg"] << "\n";
  std::cout << "MQTT raus enthaelt rss/state: " << (WiFiClient::outbox.find("rss/state") != std::string::npos) << "\n";
  auto pos = WiFiClient::outbox.rfind("{\"ok\""); std::cout << WiFiClient::outbox.substr(pos, 40) << "\n";
  for (int i = 0; i < 4; i++) std::cout << "  " << rss.nextText().c_str() << "\n";
  // Atom + Fehler
  g_http["http://feed.test/atom"] = {200, "", "<feed><title>F</title><entry><title type=\"html\">&lt;b&gt;Fett&lt;/b&gt; – Atom</title></entry></feed>"};
  brokerSend("statusdisplay/cmd/rss", "{\"url\":\"http://feed.test/atom\",\"name\":\"\"}"); step(200);
  std::cout << "Atom: " << rss.nextText().c_str() << "\n";
  g_http["http://feed.test/404"] = {404, "", ""};
  brokerSend("statusdisplay/cmd/rss", "{\"url\":\"http://feed.test/404\"}"); step(200);
  pos = WiFiClient::outbox.rfind("{\"ok\""); std::cout << WiFiClient::outbox.substr(pos, 45) << "\n";
  // Auto-Zyklus mit News
  brokerSend("statusdisplay/cmd/rss", "{\"url\":\"https://feed.test/rss.xml\",\"name\":\"News\"}"); step(200);
  std::string last;
  for (int i = 0; i < 4000; i++) { loop(); delay(5);
    std::string s = app.tickerRunning() ? "TEXT" : "screen";
    if (s != last) { std::cout << "t=" << millis()/1000 << "s " << s << "\n"; last = s; } }
  return 0;
}
