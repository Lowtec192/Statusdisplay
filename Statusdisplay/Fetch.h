// Fetch.h - HTTP(S)-Abruf im Hintergrund fuer Wetter und Muellkalender
//
// httpGetStream(): blockierender GET (nur im Hintergrund-Task aufrufen). http:// ohne TLS (spart Speicher),
// https:// ohne Zertifikatspruefung wie bei RSS/openSenseMap (es werden nur oeffentliche Daten gelesen).
// Folgt bis zu 3 Weiterleitungen, auch von http nach https. webcal:// wird zu https://.
//
// BgFetch: startet eine Arbeit in einem eigenen Task und liefert das Ergebnis in loop() ab.
// Die Arbeit schreibt nur in Daten, die das Hauptprogramm erst nach poll() == true liest.
#pragma once
#include <Arduino.h>
#include <functional>
#include <atomic>

// sink bekommt die Antwort stueckweise; false = abbrechen (Fehlertext dann in err des Aufrufers).
// Rueckgabe: Fehlertext, leer = ok.
String httpGetStream(String url, const std::function<bool(const char* data, int len)>& sink, uint32_t timeoutMs = 20000);
// Ganze Antwort als String (bis maxLen Byte)
String httpGetBody(const String& url, String& body, size_t maxLen);

class BgFetch {
public:
  using Work = std::function<String()>;     // laeuft im Task, gibt Fehlertext zurueck
  bool start(const char* name, Work w, uint32_t stack = 8192);
  bool busy() const { return running.load(); }
  bool poll(String& err);                   // true = gerade fertig geworden, err = Fehlertext

private:
  std::atomic<bool> running{false}, ready{false};
  Work work;
  String result;
  static void taskFn(void* arg);
  void taskRun();
};
