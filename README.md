# Status-Display (Arduino) – XIAO ESP32-C6 / ESP32-S3 + 3× 4-fach MAX7219 (96×8)


Für ioBroker gibt es einen eigenen Adapter: [**esp32-4848s040**](https://github.com/Lowtec192/ioBroker.esp32-4848s040)
ab 0.4.0 – derselbe wie für das Wandpanel, mehrere Geräte je Instanz, jedes unter seiner Seriennummer. Er braucht
kein MQTT und kein Skript, holt Anzeige, Störungen, Dienste, Sensoren und Slaves als Datenpunkte, und ab Firmware 3.35
wählst du **direkt am Display** (Dienste, Taster), welche ioBroker-Datenpunkte angezeigt bzw. geschaltet werden – mit
Suche im Objektbaum (siehe [ioBroker](#iobroker)). Der frühere Adapter `iobroker.statusdisplay` wird nicht mehr
weiterentwickelt; wie man umzieht, steht in der README des neuen Adapters.

## Schnellstart ohne Arduino IDE

Fertige Firmware für beide Boards gibt es unter **Releases**. Am einfachsten geht das erste Aufspielen über die
**Flash-Seite**: https://lowtec192.github.io/Statusdisplay/ – XIAO per USB-C anstecken, in Chrome oder Edge auf
„Installieren“ klicken. Die Seite erkennt selbst, ob ein C6 oder S3 dran ist. Danach weiter mit dem Setup-Hotspot
(siehe „Ersteinrichtung (WLAN)“). Spätere Updates: die `.bin` für dein Board im Browser unter Einstellungen → Firmware
hochladen, der Master verteilt sie an seine Slaves.

### Online-Update

Unter **Einstellungen → System → Firmware → Online (GitHub)** zeigt das Gerät, ob es auf GitHub eine neuere Version
gibt (einmal am Tag automatisch, abschaltbar, oder „Jetzt prüfen“). Auf der Anzeige-Seite steht dann oben
„Update 3.x“. **„Auf 3.x aktualisieren“** lädt die Datei für das eigene Board aus dem Release, prüft sie
(HTTPS mit Zertifikatsprüfung, Größe und SHA-256 aus `release.json`) und aktiviert sie erst dann – sonst läuft die
alte Firmware weiter. Am Master danach „Alle veralteten Slaves aktualisieren“. REST: `GET /api/online`,
`POST /api/online {"action":"check"}` / `{"action":"install","version":"3.24"}` / `{"daily":false}`.
Ausschalten (z. B. für einen eigenen Fork ohne Releases): `FW_REPO ""` in `config.h`.

## Einrichten (mit Arduino IDE)

1. **Board-Paket:** Boardverwalter → „esp32 by Espressif Systems“ **Version 3.3.x** oder 4.0 (3.3 getestet; mit 4.0 kompiliert es, der Langzeittest steht noch aus). Als Board
   **„ESP32C6 Dev Module“** wählen, nicht „XIAO_ESP32C6“, denn nur dort gibt es eine OTA-Partition, in die der Sketch passt. Einstellungen:
   - **USB CDC On Boot: Enabled**, sonst bleibt der serielle Monitor leer
   - **Partition Scheme: Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)**
   - Flash Size 4MB, der Rest bleibt auf Standard
   - **Nach einem Update des Boardpakets** stehen diese Einstellungen oft wieder auf Standard. Meldet das Kompilieren
     „Textbereich überschreitet den verfügbaren Platz“ (Maximum 1310720 Bytes), ist das Partition Scheme zurückgesprungen.
   Den Antennenschalter des XIAO schaltet der Sketch selbst ein (`XIAO_RF_SWITCH` in `config.h`).

   **XIAO ESP32-S3** (8 MB Flash, 8 MB PSRAM): Board **„XIAO_ESP32S3“**, USB CDC On Boot: Enabled,
   **PSRAM: OPI PSRAM**, Partition Scheme: **Default with spiffs (3MB APP/1.5MB SPIFFS)** – dort ist reichlich Platz.
   Der S3 hat nur einen U.FL-Anschluss: **die beiliegende Antenne muss dran sein**, die Antennenwahl entfällt.
   Die Verkabelung bleibt dieselbe wie beim C6 (gleiche Beschriftung D0…D10); Pins, BOOT-Taste und Antenne stellt
   die Firmware anhand des gewählten Boards selbst ein (`Board.h`), in `config.h` ist nichts umzustellen.
2. **Bibliotheken** (Bibliotheksverwalter):
   - **PubSubClient** von Nick O'Leary
   - **ArduinoJson** von Benoit Blanchon (**Version 7.x**; mit 6.x bricht das Kompilieren mit einem klaren Hinweis ab)
   - **WebSockets** von Markus Sattler (ab Firmware 3.35, für den ioBroker-Adapter)
3. Ordner `Statusdisplay` öffnen (`Statusdisplay.ino`). In `config.h` musst du nichts ändern: WLAN, MQTT, Dienste,
   **Hardware** (Anzahl Module, Ausrichtung, LED-Farbe für die Vorschau, Pins) und **Zugang** (Benutzer/Passwort) stellst du in der Web-UI ein.
   Die Werte in `config.h` sind nur noch die Werkseinstellung, so passt **eine Firmware für alle Geräte**.
4. **Ausrichtung prüfen:** Einstellungen → Hardware → **„Testbild 20 s“**. Jedes Modul zeigt links oben einen Punkt und
   darunter seine Nummer, von links nach rechts 1, 2, 3 … Passt das nicht, Drehung / spiegeln / Modulreihenfolge
   umstellen (wird sofort gespeichert) und nochmal „Testbild“. Die Werte aus der
   MicroPython-`config.py` gelten 1:1. (`TEST_DISPLAY 1` in `config.h` gibt es weiterhin.)
5. **Das erste Mal per USB** hochladen, danach geht es über WLAN (siehe unten).
   Mit dem seriellen Monitor auf 115200 Baud siehst du WLAN, MQTT, RSS und die Adresse der Web-UI.

## Ersteinrichtung (WLAN)

Ist noch kein WLAN eingerichtet oder ist es nicht erreichbar, öffnet das Display einen eigenen Hotspot
**„Statusdisplay-Setup-XXXX“** (Passwort = Web-Passwort, ab Werk `statusdisplay`; bei weniger als 8 Zeichen offen) und zeigt die
Zugangsdaten als Lauftext. Mit dem Handy verbinden: Die Einstellungsseite öffnet sich meist von selbst,
sonst `http://192.168.4.1` aufrufen. WLAN eintragen (mit „Suchen“) und auf **„Jetzt neu starten“** tippen. Das Display startet neu und verbindet sich.

Fällt das WLAN später einmal länger als 30 s aus, geht der Hotspot als Rettungsweg wieder an. Die Anzeige läuft
dabei normal weiter. Ist das WLAN wieder da, geht der Hotspot nach 30 s aus.

## Web-UI

`http://statusdisplay.local/` oder die IP aus dem seriellen Monitor, Login ab Werk `admin` / `statusdisplay`.

**Zugang** (Einstellungen → Sicherheit): Anmeldung an/aus, Benutzer und Passwort. Wirkt sofort (der Browser fragt dann
nach den neuen Daten). OTA (Upload aus der Arduino IDE) an/aus und sein Passwort stehen unter System → **Firmware**.
Ohne Anmeldung sind Web-UI und REST-API für jeden im Netz offen. **Zugang vergessen:** BOOT-Taste am XIAO im laufenden
Betrieb 5 s halten, dann gelten wieder Benutzer/Passwort aus `config.h` (das Display zeigt „Login zurück“).
Nicht beim Einschalten drücken, sonst startet der Bootloader.
Oben rechts wechseln drei Symbole zwischen den Seiten: **Anzeige** (Bildschirm), **Werte** (Diagramm) und **Einstellungen** (Zahnrad). Die Kopfzeile bleibt beim Scrollen stehen.

**Anzeige** (Hauptseite):
- **Live-Vorschau** des Displays oben (im Verbund alle Displays untereinander), scrollt mit der Seite weg (ca. 6 Bilder/s, Helligkeit wird nachgebildet; pausiert, wenn der Tab im Hintergrund ist)
- Status: MQTT, WLAN-Pegel, IP, Laufzeit, freier Speicher
- Anzeigemodus umschalten, Helligkeit (Regler oder automatisch)
- **Schalter „aktiv“** im Kopf von Text, Dienste und RSS: Übersicht bzw. News fallen aus dem Auto-Wechsel,
  normale Lauftexte werden verworfen. Gespeichert im Flash.
- Text senden, Warteschlange leeren
- **Prio-Text** (optional blinkend): steht dauerhaft, bis er beendet wird. Uhr, Dienste und News werden solange
  nicht gezeigt, normale Texte warten. Er übersteht einen Neustart und läuft auch bei „Text aus“.
- Dienste mit aktuellem Wert, Zustand und Alter, **im Bearbeiten-Modus anlegen, löschen, sortieren**
  (Name, Icon mit Vorschau, Typ, min/max, Timeout). Gespeichert wird im Flash.
- RSS-Feeds (bis zu 6) anlegen, sortieren, einzeln an/aus, sofort neu laden, Schlagzeilen je Feed ansehen (abgerufen wird nur, solange ein Display im Verbund leuchtet; „sofort neu laden“ geht immer)
- im Verbund: Szenen-Tabelle

**Werte** (nur anschauen): Systeminfo, die sich alle 2 s aktualisiert (CPU-Temperatur, Last der Hauptschleife, freier
Heap, WLAN usw.), Rack-Sensoren, Feinstaubsensor, openSenseMap und Empfangene Werte (MQTT/REST, mit 📌 und „+ als Dienst“).

**Einstellungen** in Reitern: **Netzwerk** (WLAN mit Netzsuche, MQTT), **Hardware** (gegliedert in Anzeige, Helligkeit & Farbe, Summer und Pins –
Hilfetexte hinter dem ⓘ, ↻ = wirkt nach Neustart; in den Pin-Listen steht bei belegten Pins, wofür sie benutzt
werden, und sie sind gesperrt; dazu Rack-Sensor/Geruchsalarm, Beeper), **Verbund**, **Slaves** (nur am Master), **Zeitplan** (Helligkeit; die gerade greifende Regel ist farbig markiert), **Icons**,
**Sicherheit** (Web-Login, REST-API-Schlüssel) und **System** (Firmware mit OTA an/aus und OTA-Passwort, täglicher Neustart, Neustart,
zurücksetzen, Sichern & Wiederherstellen, Oberfläche). Der Reiter steht in der Adresse (z. B. `/settings#sicherheit`), so landest du nach dem Neuladen wieder dort.
**Hintergrundbild** (System → Oberfläche, ab Werk aus): zufällige Fotos von [picsum.photos](https://picsum.photos/) hinter
allen Seiten, abgedunkelt, damit alles lesbar bleibt. Einstellbar: neues Bild bei jedem Seitenaufruf, stündlich oder
täglich (dann auf allen Seiten und Geräten dasselbe), Unschärfe, schwarz-weiß, **Transparenz** (0 % = Bild nur zu ahnen,
100 % = Bild kräftig und Karten durchscheinend; wirkt schon beim Ziehen) und „Anderes Bild“ zum Durchblättern.
Gefällt dir ein Bild, hält **„dieses Bild dauerhaft verwenden“** es fest (auf allen Geräten); „Anderes Bild“ gibt es wieder frei.
Das Bild lädt der **Browser** direkt aus dem Internet (picsum sieht dabei dessen IP-Adresse), das Display lädt nichts und
braucht dafür keinen Internetzugang. Ohne Internet bleibt einfach der normale dunkle Hintergrund.

Es gibt **keine Speichern-Knöpfe**: Jede Änderung wird kurz danach automatisch gespeichert – Textfelder, sobald du
das Feld verlässt oder Enter drückst, Haken und Auswahlfelder sofort. Unten in der Karte steht „✓ gespeichert“ bzw. in Rot,
warum etwas nicht gespeichert wurde (z. B. zu kurzes WLAN-Passwort); erst wenn das passt, wird gespeichert. Ein neues
Web-Passwort wird erst gespeichert, wenn es zweimal gleich eingetragen ist. Beim Verlassen der Seite mit noch
ungespeicherten Änderungen kommt eine Warnung. Das gilt genauso für Dienste, RSS-Feeds, Szenen und Icons auf der
Anzeige-Seite („Fertig“ schließt den Dienste-Editor).
MQTT verbindet sich nach einer Änderung sofort neu, OTA an/aus und ein neues OTA-Passwort wirken auch sofort. **WLAN**, **Modulzahl/Pins** und „OTA **ohne** Passwort“ wirken
erst nach einem Neustart: Dann erscheint oben ein Hinweis mit **„Jetzt neu starten“** (und der Knopf in der Karte) –
so kannst du erst alles eintragen und dann einmal neu starten. Ein Rollenwechsel im Verbund startet nach Rückfrage
sofort neu. Leere Passwortfelder bleiben unverändert, Passwörter werden nie angezeigt.
„WLAN & MQTT zurücksetzen“ setzt diese Werte auf `config.h` zurück.

Dieselben Funktionen gibt es als REST-API: `GET /api/state`, `GET /api/frame`, `POST /api/text`, `/api/cmd`, `/api/rss`,
`/api/rss_refresh`, `/api/settings` (ohne `"restart":false` startet das Gerät danach neu), `/api/scan`, alle mit JSON wie bei MQTT. Die Endpunkte stehen oben in `Web.h`.

## Verbund: mehrere Displays (Master/Slave per Funk)

Ab v3.0 können mehrere Displays zusammenarbeiten, z. B. mehrere 1HE-Blenden untereinander im Rack. Jedes Gerät hat
seinen eigenen XIAO, **es gibt kein Kabel dazwischen**: Die Geräte sprechen per **ESP-NOW** (direkter Funk zwischen den
ESP32, ohne Router). Jedes Gerät läuft wahlweise als

| Rolle | Verhalten |
|---|---|
| **Einzelgerät** | wie bisher (Werkseinstellung) |
| **Master** | zeigt selbst an und schickt jedem Slave sein Bild. Dienste, RSS, MQTT, REST, Zeitplan und Szenen gibt es nur hier. |
| **Slave** | zeigt nur, was der Master schickt. MQTT und RSS sind aus, die Web-UI hat nur WLAN, Verbund, Firmware und System. |

Jedes Display behält seinen eigenen Inhalt (**Zonen**), es gibt keine gemeinsame Riesen-Fläche (wegen der Lücken
zwischen den Blenden). Was welches Display zeigt, legst du am Master in der **Szenen-Tabelle** fest. Alle Displays
schalten **gleichzeitig** von Schritt zu Schritt.

**Voraussetzung:** Alle Geräte hängen im **selben WLAN** (ESP-NOW braucht denselben Funkkanal, und den gibt der Router vor).
Bei Mesh/Repeatern mit unterschiedlichen Kanälen kann das schiefgehen. Dann die Geräte an denselben Zugangspunkt binden.
Alle Geräte sollten dieselbe Firmware-Version haben (im Funkprotokoll steht eine Versionsnummer; abweichende Geräte
werden in der Suche als „andere Version“ markiert).

### Einrichten

1. Firmware v3.0 auf alle Geräte, alle ins WLAN bringen (wie bisher, Setup-Hotspot).
2. **Slave:** Einstellungen → Verbund → Rolle **Slave** → Übernehmen. Das Gerät startet neu und zeigt
   **`SLAVE A1B2C3 - warte`**. Die Nummer sind die letzten 3 Byte der MAC und stehen auch in den Einstellungen.
3. **Master:** Einstellungen → Verbund → Rolle **Master** → Übernehmen (Neustart).
4. Am Master **„Slaves suchen“**: Alle wartenden Slaves erscheinen mit Nummer, Breite und Empfangspegel.
   Mit **„Blinken“** blinkt das jeweilige Display (Rahmen + Nummer), so findest du es im Rack. **„Hinzufügen“** koppelt es.
   Danach zeigt der Slave sofort sein Bild (ohne Szenen: die Uhr).
5. In der Slave-Liste: Namen vergeben (z. B. „Oben“), Reihenfolge mit ↑/↓ (so stehen sie auch in der Vorschau und der
   Szenen-Tabelle), ✕ entfernt und entkoppelt. Die Spalte **LED** zeigt die Farbe der Module, die der Slave meldet.
   Einstellen tust du sie an jedem Gerät selbst unter Einstellungen → **Hardware** → LED-Farbe (rot / grün / blau /
   gelb / weiß, nur für die Vorschau); der Master übernimmt sie innerhalb von 2 s. Slaves vor v3.7 zeigen „–“.

Ein gekoppelter Slave hört nur noch auf **seinen** Master. Gehört er schon zu einem anderen, steht das in der Liste
(„gehört zu …“), und du kannst ihn bewusst **übernehmen**. Am Slave selbst gibt es „Kopplung lösen“.

**Netzschlüssel (optional):** Laufen mehrere Verbünde nebeneinander, bekommt jeder einen eigenen Schlüssel (bei allen
Geräten eines Verbunds gleich). Geräte mit anderem Schlüssel werden ignoriert und in der Suche markiert. Der Schlüssel
**trennt** nur, er **verschlüsselt nicht**.

### Szenen (Hauptseite des Masters)

Jede Zeile ist ein Schritt, jede Spalte ein Display. Pro Display wählbar:

| Inhalt | |
|---|---|
| Auto (wie einzeln) | nur Master: der bisherige Auto-Wechsel Uhr → Übersicht → News |
| Uhr | Uhrzeit und Datum |
| Seiten nacheinander | Übersichtsseiten der Reihe nach; kommt der Schritt wieder, geht es mit der nächsten Seite weiter |
| Seite 1 … 6 | genau diese Übersichtsseite |
| News | RSS-Schlagzeilen (jedes Display bekommt eine andere) |
| dunkel | nichts |

Pro Schritt **Dauer**, wahlweise:
- **fest:** Der Schritt dauert genau so lange. News laufen bis dahin weiter und werden am Ende abgeschnitten.
- **bis Text durch:** Jedes News-Display zeigt **eine** Schlagzeile. Der Schritt endet, wenn alle durch sind.
  Wer früher fertig ist, bleibt bis dahin dunkel. Läuft im Schritt gar kein Text, gilt die eingestellte Dauer.
  Sicherheitsgrenze 5 min.

Darunter:
- **Prio-Text auf:** welche Displays den Prio-Text zeigen (Standard: alle).
- **Eigener Prio-Text je Display:** Auf der Hauptseite unter „Text senden“ bei „Prio“ statt „alle Displays“ ein
  einzelnes Display wählen. Der Text steht dann nur dort, unabhängig von „Prio-Text auf“, und hat dort Vorrang vor
  dem gemeinsamen Prio-Text (nur der Geruchsalarm geht noch vor). Jedes Display kann einen eigenen haben; alle
  laufenden stehen im Kasten „Prio-Text aktiv“ mit je einem „beenden“. Sie bleiben über einen Neustart erhalten.
  Nachts (Zeitplan „aus“) weckt ein Prio-Text nur die Displays, auf denen er steht.
- **Lauftexte auf:** wo normale Texte (MQTT `text`, REST, Web-UI) laufen (Standard: nur Master). Ein Text startet auf allen
  gewählten Displays gleichzeitig. Er hat Vorrang vor dem Szeneninhalt und läuft über Schrittwechsel hinweg weiter.

Die Modus-Knöpfe gelten für **alle** Displays: Uhr/Übersicht/News zeigen überall dasselbe, **Aus** schaltet alle aus,
**Auto** spielt die Szenen. Helligkeit und Zeitplan des Masters gelten ebenfalls für alle.
Ohne Szenen läuft der Master im Auto-Wechsel und die Slaves zeigen die Uhr.

Die **Live-Vorschau** zeigt beim Master alle Displays untereinander wie im Rack (mit Online-Punkt je Slave).

### Verhalten bei Funkproblemen

- Lauftexte rendert der Slave selbst (der Master schickt Text + Startzeit), dadurch läuft Schrift ruckelfrei und synchron.
  Statische Bilder (Uhr, Übersicht) gehen als fertiges Bild, nur bei Änderung und spätestens jede Sekunde neu.
  Das sind nur wenige Pakete pro Sekunde, das WLAN merkt davon nichts.
- Vor dem ersten Kontakt: `SLAVE A1B2C3 - warte`.
- Hört ein Slave **8 s** nichts vom Master, **schaltet er das Display aus**. Kommt der Master wieder, geht es sofort weiter.
  Das passiert auch, während der Master ein Firmware-Update bekommt.
- Ein Master-Ausfall wird nicht von einem Slave übernommen.

### Firmware an die Slaves übertragen

**Versionen:** Jede ausgelieferte Firmware bekommt eine eigene Nummer (`FW_VERSION` in `config.h`, aktuell 3.28). Dazu
kommt automatisch eine **Build-Kennung** (8 Hex-Zeichen aus der SHA-256 der Firmware, steht unter Werte → System). Damit
erkennt der Master auch einen Slave als veraltet, der dieselbe Nummer, aber einen anderen Stand hat, z. B. wenn du selbst
etwas änderst und neu kompilierst, ohne die Nummer zu erhöhen.

Die Slaves brauchst du nicht einzeln zu flashen: Spiel die neue Firmware nur auf den Master. In der Slave-Liste steht
dann bei jedem veralteten Slave **„auf 3.x“** bzw. oben **„Alle aktualisieren“**. Der Master schickt dem Slave per Funk
seine Adresse und einen Einmal-Code, der Slave lädt die Firmware per WLAN direkt vom Master (gelesen aus dessen
Flash, du musst keine `.bin` ablegen), prüft sie und startet neu. Auf dem Slave-Display läuft dabei ein Fortschrittsbalken.
Es wird immer nur ein Slave gleichzeitig aktualisiert. Geht etwas schief, läuft die alte Firmware weiter, und die Liste zeigt den Grund.

Mit dem Haken **„veraltete Slaves automatisch auf die Firmware des Masters bringen“** passiert das nach jedem
Master-Update von selbst (nach einem Fehler frühestens 10 min später wieder).

Voraussetzungen: Module/Ausrichtung/Pins stehen in den Einstellungen jedes Geräts (nicht in der Firmware). Die
Firmware passt nur auf den gleichen Chip. Ein **gemischter Verbund** (z. B. C6-Master mit S3-Slave) funktioniert
trotzdem: Slaves mit anderem Chip bekommen statt der Master-Firmware nur die Ansage „hol dir Version X“ und laden
ihre passende Datei selbst aus den GitHub-Releases (siehe „Online-Update“; ab 3.23, der Slave braucht also Internet).
Ältere Slaves mit anderem Chip zeigen „anderer Chip – per Browser“ und müssen einmal von Hand auf 3.23. Slaves mit **v3.0** können das noch nicht: die einmal per Browser
auf v3.1 bringen, danach geht es per Funk.

Während der Master die Firmware ausliefert (wenige Sekunden), können die anderen Slaves kurz dunkel werden.

### API / MQTT

| | |
|---|---|
| `GET /api/link` | Rolle, Seriennummer, Slaves mit Status/Empfang, gefundene Geräte (`found`) |
| `POST /api/link` | `{"action":"add","serial":"A1B2C3","name":"Oben"}` · `remove` · `rename` · `move` (`"dir":-1/1`) · `identify` · `update` · `update_all` · `{"action":"autoupd","on":true}` · `{"action":"role","role":"master","key":"…"}` · `unpair` (Slave) |
| `GET/POST /api/scenes` | `{"steps":[{"until":"time","sec":10,"c":{"M":"auto","A1B2C3":"clock"}},{"until":"text","sec":5,"c":{"M":"news","A1B2C3":"p2"}}],"prio":["*"],"text":["M"]}` – `M` = Master, sonst Seriennummer |
| `GET /api/frame?zone=all` | Vorschau aller Displays, eine Zeile je Display: `Breite,Helligkeit,an,Hex,LED-Farbe` |
| `GET/POST /api/hw` | Hardware: `{"action":"test","sec":20,"rotate":180}` (Testbild), `{"action":"save","modules":12,…}`; mit `"restart":false` kein automatischer Neustart (Antwort `"restart":true` = wirkt nach Neustart) |
| `GET/POST /api/sys` | täglicher Neustart: `{"daily_on":true,"daily_at":"04:00","daily_dark":true}` |
| `GET/POST /api/beep` | Störungen und Beeper-Einstellungen; `{"ack":true}`, `{"play":"alarm"}` (auch als `?ack=1` / `?play=alarm`) |
| `GET/POST /api/ui` | Oberfläche: `{"bg":true,"blur":2,"gray":false,"change":60,"trans":30}` (`change` in Minuten, 0 = bei jedem Aufruf; `trans` 0..100 %; `pin` = Kennung eines festen Bildes, leer = wechselt) |
| `GET/POST /api/auth` | Zugang und OTA: `{"enabled":true,"user":"admin","pass":"…","ota_on":true,"ota_pass":"…"}` (`ota_clear` = ohne Passwort), `"restart":false` wie bei `/api/hw` |
| `GET/POST /api/rack` | Rack-Sensoren und Geruchsalarm: `{"alarm_on":true,"drop":40}`, `{"reset":true}` |
| MQTT `cmd/scenes` | wie `POST /api/scenes` |

## Rack-Sensoren (BME280 / BMP280 / BME680 / BME688)

An jedes Gerät (Master, Slave oder Einzelgerät) kann ein Umweltsensor. Er wird **automatisch erkannt**, auch wenn er
erst später angesteckt wird.

| Sensor | Pin am XIAO |
|---|---|
| VCC / VIN | 3V3 |
| GND | GND |
| SDA | D4 (GPIO 22) |
| SCL | D5 (GPIO 23) |

Adresse 0x76 oder 0x77, beides geht. Die Pins kannst du unter Einstellungen → Hardware → Pins ändern.

- **BME280:** Temperatur, Feuchte, Luftdruck. **BMP280** (oft als „BME280“ verkauft): ohne Feuchte, wird als BMP280 angezeigt.
- **BME680 / BME688:** zusätzlich der Gassensor (Widerstand in kΩ, für den Geruchsalarm).

Gemessen wird alle 10 s. Slaves schicken ihre Werte per Funk an den Master. Die Werte heißen `<Seriennummer>_temp`,
`_hum`, `_press`, `_gas` und stehen beim Bearbeiten der Dienste als **Quelle** in der Gruppe „Rack-Sensoren“ (mit dem Namen
des Geräts, z. B. „Oben – Temperatur °C“). Per MQTT gehen sie (retained) an `statusdisplay/sensor/<Seriennummer>`:
`{"chip":"BME680","temp":29.7,"hum":38,"press":991.2,"gas":143,"name":"Oben","alarm":false}`.

### Geruchsalarm (BME680/688)

Der Gassensor ist keine absolute Messung, aber er merkt sehr zuverlässig, wenn sich die Luft **schnell** verändert, z. B.
wenn ein Netzteil, Kondensator oder Kabel verschmort. Der Master lernt pro Sensor einen Normalwert (er steigt schnell mit,
fällt nur langsam, damit Feuchte und Drift keinen Alarm auslösen). Fällt der Widerstand zweimal hintereinander um mehr als
die eingestellte Schwelle (Standard 40 %) darunter, blinkt **„Geruch im Rack: Oben!“** auf den Displays mit Prio-Text
(auch bei abgeschaltetem Display, wenn im Zeitplan „Prio-Text schaltet das Display trotzdem ein“ an ist) und geht an MQTT `statusdisplay/alarm` (retained, leer = vorbei).
Ist die Luft wieder sauber, verschwindet die Meldung von selbst.

Nach dem Start lernt der Sensor 10 min, solange gibt es keinen Alarm. Einstellbar unter Einstellungen → Rack-Sensor
(an/aus, Schwelle, „Neu lernen“). **Ersetzt keinen Rauchmelder.**

## Beeper bei Störungen (Summer)

**Summer-Typ** (Einstellungen → Hardware → Typ):
- **passiv** (Piezo ohne eigene Elektronik): Töne mit Tonhöhe, Lautstärke einstellbar, eigene Melodien möglich.
- **aktiv, HIGH = an**: Summer mit eingebautem Oszillator direkt bzw. über Transistor; piept nur an/aus.
- **aktiv, LOW = an**: die üblichen 3-Pin-Summer-**Module** (Transistor auf der Platine schaltet bei LOW).

Ein aktiver Summer piept nur Rhythmen: kurz (Info, OK), doppelt (Fehler, Störung), im Takt (Alarm); eine Melodie
wird zu ihrem Rhythmus. Die Lautstärke-Auswahl verschwindet dann.

**Eigene Melodien (RTTTL):** Unter Beeper bei Störungen → „Eigene Melodien“ kann jedes Tonmuster durch eine
RTTTL-Zeile ersetzt werden – das Format der alten Nokia-Klingeltöne, z. B.
`Tetris:d=4,o=5,b=160:e6,8b,8c6,8d6,16e6,16d6,8c6,8b,a`. Mit ▶ anhören. Direkt abspielen:
REST `POST /api/beep {"rtttl":"…"}`, MQTT `cmd/beep` mit der RTTTL-Zeile. Slaves spielen die Melodie mit
(bis 220 Zeichen, längere: das eingebaute Muster).

Ein passiver Summer (Piezo) an einem freien Pin, z. B. **D2 (GPIO 2)** und GND. Ein kleiner Piezo geht direkt, ein
magnetischer Summer oder ein lauterer Piezo besser über einen Transistor (BC547 / kleiner MOSFET, Basis über 1 kΩ) an 5 V.
Pin und Lautstärke (leise / mittel / laut, über das Tastverhältnis) stellst du unter Einstellungen → **Hardware** ein,
dort gibt es auch „Ton testen“ (die Meldung nennt den GPIO, an dem gerade getestet wird). Der Summer wechselt ohne Neustart.

**D6 (GPIO 16) und D7 (GPIO 17)** sind auch die serielle Schnittstelle (UART0). Das geht nur, wenn in der Arduino IDE
unter Werkzeuge **„USB CDC On Boot: Enabled“** eingestellt ist – sonst schreibt der serielle Monitor auf genau diesen Pin.
Ist es aus, lehnt die Web-UI diese Pins ab und zeigt einen Hinweis. Beim Einschalten gibt der Bootloader auf GPIO 16
immer kurz Text aus; ein Summer dort kann dabei leise knacken.

Unter Einstellungen → **Beeper bei Störungen** wählst du, wobei es piept:

| Anlass | Ton |
|---|---|
| Dienst meldet Fehler (`"s":"err"`) | Störung (zwei Töne fallend) |
| Dienst liefert keine Daten mehr (Timeout, aus) | Störung |
| Geruchsalarm (BME680/688) | Alarm, alle 30 s |
| Slave nicht erreichbar (> 30 s) | Störung |
| MQTT länger als 2 min getrennt (aus) | Störung |
| Prio-Text beginnt (aus) | kurzer Ton, ohne Quittieren |

Eine offene Störung piept nach der eingestellten Zeit erneut (Standard alle 15 min), **bis sie quittiert** ist:
Knopf im roten Störungs-Banner auf der Anzeige-Seite bzw. unter **Werte**, **BOOT-Taste kurz drücken**,
MQTT `cmd/beep` = `ack` oder REST `/api/beep?ack=1`. Eine neue Störung piept immer sofort. Solange das Display aus ist
(Zeitplan oder „Aus“), bleibt der Beeper stumm, außer beim Geruchsalarm (abschaltbar).

Im Verbund piepen auf Wunsch die Slaves mit, sofern dort ein Summer eingestellt ist. Offene Störungen gehen als
JSON-Liste (retained) an `statusdisplay/faults`.

Selbst piepen lassen, z. B. aus ioBroker: MQTT `cmd/beep` = `info`, `ok`, `fehler`, `stoerung` oder `alarm`,
bzw. `/api/beep?play=alarm`. Das geht auch, wenn der automatische Beeper ausgeschaltet ist.

## Selbstüberwachung

Alle 10 s prüft das Gerät, ob noch Netzwerk-Sockets frei sind und ob der Speicher noch große Antworten zulässt:

- **Keine Sockets mehr frei** (der Webserver nimmt dann keine Verbindungen mehr an): nach 30 s wird der Webserver neu
  gestartet, hilft das nicht, nach weiteren 60 s das ganze Gerät.
- **Speicherwächter**: Sind 1 min lang weniger als 24 kB frei oder ist der größte freie Block kleiner als 10 kB,
  startet das Gerät neu. Der Grund mit den Zahlen („Speicherwaechter: frei 18 kB, groesster Block 7 kB“) steht danach
  unter Werte. Kurze Spitzen (z. B. beim HTTPS-Abruf) lösen nichts aus. Die Grenzen stehen in `config.h`
  (`MEM_GUARD_FREE`, `MEM_GUARD_BLOCK`).

Ein **täglicher Neustart** lässt sich zusätzlich einschalten (Einstellungen → **System**: an/aus, Uhrzeit, „nur wenn
das Display aus ist“). Seit 3.29 ist er ab Werk aus – der Speicherwächter startet nur dann neu, wenn es wirklich
nötig ist. Wer ihn trotzdem nutzt: eine Zeit wählen, in der das Display laut Zeitplan dunkel ist. Nach so einem
nächtlichen Neustart bleibt das Display dunkel (kein „Hallo!“), bis die Uhrzeit wieder bekannt ist und der Zeitplan
entscheidet.

**Im Verbund** hat jedes Gerät seine eigene Einstellung. Slaves sind
„dunkel“, wenn der Master sie ausgeschaltet hat, also starten nachts alle gleichzeitig neu. Ein Slave bleibt danach
dunkel (statt „SLAVE … - warte“), bis der Master sich meldet, höchstens 60 s. Startet nur der Master neu, gehen die
Slaves nach 8 s ohne Funk aus (nachts sind sie es ohnehin) und machen weiter, sobald er wieder da ist. Kopplung,
Szenen und Namen stehen im Flash und überstehen jeden Neustart. Die Störung „Slave nicht erreichbar“ kommt erst nach
30 s ohne Meldung (nach dem Start des Masters nach 60 s), ein kurzer Neustart löst also keinen Beeper aus.

Der Grund steht danach unter **Werte → System → „Letzter Start“**. Dort siehst du auch belegte Sockets, den größten
freien Speicherblock und die Zahl der HTTP-Anfragen seit dem Start. Dieselben Werte gehen jede Minute per MQTT an
`statusdisplay/diag` (retained). Wer sie in ioBroker mitschreibt, sieht ein schleichendes Leck über Tage.

## Sichern & Wiederherstellen

Einstellungen → **System → Sichern & Wiederherstellen** lädt alle Einstellungen als eine JSON-Datei herunter
(`GET /api/backup`): Dienste, Icons, Szenen, Zeitplan, Hardware, MQTT, RSS, Klipper, Melodien, Zugang … – also auch
**Passwörter im Klartext**. Die Datei gut aufheben und nicht weitergeben.

Beim Wiederherstellen (`POST /api/restore`) wird jeder Bereich aus der Datei erst geleert und dann genau so
beschrieben, danach startet das Gerät neu. WLAN und die Verbund-Kopplung werden nur übernommen, wenn der Haken
gesetzt ist – so lässt sich ein zweites Display mit denselben Diensten einrichten, ohne dass es dem ersten seine
Rolle wegnimmt. Kommt die Sicherung von einem anderen Board (XIAO ESP32-C6 ↔ ESP32-S3), werden die Pins über die
Beschriftung D0…D10 umgerechnet; ein Pin ohne Gegenstück fällt auf die Standardbelegung zurück (steht in der Meldung).
Das Fehlerprotokoll (letzter Neustart-Grund) gehört zum Gerät und wird nicht gesichert.

## Icons

Einstellungen → **Icons**: Galerie aller Icons, Klick zum Bearbeiten, 8×8-Raster zum Malen (Klicken/Ziehen malt,
Rechtsklick löscht), dazu Leeren, Invertieren, Verschieben und Spiegeln.

- Eigene Icons (bis zu 32) werden im Flash gespeichert, je 8 Byte (eine Zeile pro Byte, Bit 7 = links), und sind sofort
  im Dienste-Editor wählbar, ohne Neustart.
- Speicherst du unter dem Namen eines eingebauten Icons (z. B. `sun`), gilt deine Version.
  „Original wiederherstellen“ holt das eingebaute zurück.
- Linksbündig zeichnen: Die Breite (wichtig für den Platz neben dem Wert) zählt bis zur rechtesten LED.
- Die eingebauten Icons stehen als ASCII-Art in `Icons.h` und lassen sich dort weiter von Hand pflegen.
- API: `GET /api/icons`, `POST /api/icons` mit `{"name":"…","rows":["#..#....", … 8 Zeilen]}` bzw. `{"name":"…","delete":true}`.

## Feinstaubsensor (Sensor.Community / airRohr)

Der Sensor kann seine Messwerte direkt ans Display schicken, ohne ioBroker dazwischen.
In der Sensor-Konfiguration unter **APIs → „An eigene API senden“** eintragen:

| Feld | Wert |
|---|---|
| HTTPS | **aus** |
| Server | IP des Displays (steht auf der Einstellungsseite; `.local`-Namen kennt der Sensor nicht) |
| Pfad | `/api/airrohr` |
| Port | `80` |
| Benutzer / Passwort | wie beim Login der Web-UI (Einstellungen → Zugang) |

Danach erscheinen die Werte unter **Werte** → **Feinstaubsensor** (nach dem nächsten Sendeintervall, meist 2–3 min).
Im Dienste-Editor bei **Quelle** den Messwert wählen, z. B. `SDS_P2` (PM2,5), `SDS_P1` (PM10) oder `BME280_temperature`.
Ein Dienst mit Quelle wird automatisch vom Sensor gefüttert. Luftdruck kommt in Pa und wird in hPa umgerechnet.
Als Timeout passt etwa das Vierfache des Sendeintervalls (z. B. 600 s), dann zeigt die Übersicht einen Sensorausfall an.

## 3D-Drucker (Klipper / Moonraker)

Unter **Werte → 3D-Drucker** bis zu drei Drucker mit Klipper eintragen: Name, Adresse (IP oder Name, ohne Port gilt
Moonrakers 7125, z. B. `192.168.1.20` oder `drucker.local:80`) und optional einen **API-Key** (leer = ohne Anmeldung,
z. B. über `trusted_clients`). Das Display fragt Moonraker direkt ab (nur Master/Einzelgerät): alle 10 s während
des Drucks, sonst alle 30 s, ausgeschaltet/nicht erreichbar alle 60 s.

Daraus entstehen Messwerte, die im Dienste-Editor als **Quelle** auswählbar sind (Gruppe „3D-Drucker“):

| Quelle | Inhalt |
|---|---|
| `kl_<name>` | Fortschritt in % mit Zustand: „42% 1:20 h“ (grün), „Pause 42%“ (gelb), „Fehler“ (rot), sonst „bereit“ / „fertig“ |
| `kl_<name>_duese`, `kl_<name>_bett` | Temperatur in °C |
| `kl_<name>_rest` | Restzeit in Minuten (nur während des Drucks) |

Als Dienst vom Typ **Balken** zeigt `kl_<name>` den Fortschritt als Balken. **Druck fertig** kommt als Lauftext
(„AM8: Druck fertig - benchy.gcode (1:20 h)“) mit Ton „ok“; **Fehler** oder **Pause** sind eine Störung, die piept, bis
sie quittiert ist (abschaltbar: Beeper → „3D-Drucker: Fehler oder pausiert“). Bambu-Drucker: über ioBroker anbinden.

## openSenseMap (Außenwerte)

Statt eines eigenen Außensensors kann das Display die Messwerte einer beliebigen senseBox von
[opensensemap.org](https://opensensemap.org) holen – ohne Konto und ohne Schlüssel (nur am Master bzw. Einzelgerät).

1. Auf der Karte eine Box in der Nähe anklicken (am besten eine mit „draußen“ und frischen Werten) und den Link aus
   der Adresszeile kopieren, z. B. `https://opensensemap.org/explore/5e60f87357703e001be9fbaa`.
2. **Werte** → **openSenseMap – Außenwerte**: Link (oder nur die 24-stellige ID) einfügen. Beim ersten Mal schaltet
   sich der Abruf von selbst ein. Abruf alle 2–60 min (Standard 5), dazu ein **max. Alter**.
3. Im Dienste-Editor bei **Quelle** unter „openSenseMap“ den Messwert wählen, z. B. `osm_temperatur`.

Jeder Sensor der Box wird zu einem Messwert `osm_<Titel>` (Kleinbuchstaben, Umlaute ausgeschrieben, z. B.
`osm_rel_luftfeuchte`, `osm_pm2_5`; doppelte Titel bekommen `_2`). Wechselst du auf eine andere Box mit gleichen
Sensornamen, bleiben die Dienste also zugeordnet. Übernommen wird nur eine **neue** Messung, die jünger als das
max. Alter ist. Sendet die Box nicht mehr, kommt nichts nach, und ein Dienst mit Timeout (z. B. 3600 s) zeigt
„veraltet“ wie bei jedem anderen Ausfall. Der Abruf läuft im Hintergrund per HTTPS und nie gleichzeitig mit den RSS-Feeds.

## Wetter (Open-Meteo)

Aktuelles Wetter und die Werte für heute von [open-meteo.com](https://open-meteo.com) – ohne Konto und Schlüssel
(nur am Master bzw. Einzelgerät). **Werte** → **Wetter**: Ort suchen und anklicken (die Suche macht dein Browser bei
Open-Meteo) oder Breite/Länge eintragen. Abruf alle 10–60 min (Standard 15) per HTTP ohne TLS, die Antwort ist ~1 kB.

Daraus werden Quellen für Dienste:

| Quelle | Inhalt |
|---|---|
| `wx_jetzt` | „3° leichter Regen“ – Text mit **wechselndem Icon** (Sonne, Mond, Wolke, Sonne+Wolke, Regen, Schnee, Nebel, Gewitter) |
| `wx_heute` | „-1..5° 80%“ – min..max und Regenwahrscheinlichkeit, Icon nach dem Tageswetter |
| `wx_lage` | nur die Wetterlage als Text mit Icon |
| `wx_temp`, `wx_gefuehlt`, `wx_feuchte`, `wx_wind`, `wx_boeen` | Zahlen (°C, %, km/h) – auch für Balken |
| `wx_max`, `wx_min`, `wx_regen` (%), `wx_regen_mm` | heute |
| `wx_sonnenaufgang`, `wx_sonnenuntergang` | „07:51“ |

Am besten einen Dienst vom Typ **Text** mit Quelle `wx_jetzt` anlegen – das Icon des Dienstes wird dann durch das
Wetter-Icon ersetzt. Das geht allgemein: Ein Wert `{"t":"…","i":"rain"}` (MQTT/REST) wechselt das Icon eines Dienstes.

## Müllabfuhr (Kalender)

Ab Werk aus. Die meisten Entsorger bieten ihren Abfuhrkalender als Link an („Kalender abonnieren“, ICS/iCal,
oft `webcal://…`). **Werte** → **Müllabfuhr**: Link einfügen – beim ersten Mal schaltet es sich ein. Der Kalender wird
nach dem Start und dann einmal am Tag (nach 3 Uhr) geladen und zeilenweise gelesen; gemerkt werden nur die Termine der
nächsten 60 Tage. Wiederholungen im Kalender (täglich/wöchentlich/monatlich, mit Intervall, Anzahl, Enddatum und
Ausnahmen) werden verstanden. Mit **„nur diese Arten“** (z. B. `Gelb, Bio`) lässt du Schadstoffmobil & Co. weg.

- **Erinnerung am Vorabend**: ab der eingestellten Uhrzeit (Standard 18:00) erscheint ein Prio-Text
  „Morgen: Gelbe Tonne“ und der Summer spielt einmal „info“ (abschaltbar). Er bleibt stehen, bis quittiert wird –
  wie eine Störung: Anzeige-Seite, **BOOT-Taste** kurz drücken, MQTT `cmd/beep` = `ack`, REST `/api/beep?ack=1`
  oder `/api/waste {"action":"ack"}` – spätestens um Mitternacht ist er weg. Läuft gerade schon ein anderer
  Prio-Text, wird er nicht überschrieben; die Erinnerung kommt dann dreimal als Lauftext.
- **Quellen**: `muell_naechste` („Gelbe Tonne morgen“ mit Tonnen-Icon), `muell_tage` (Zahl) und je Art
  `muell_<art>` („morgen“, „Di“, „18.12.“), z. B. `muell_gelbe_tonne`.

## Kurzzeit-Timer

Ein Küchenwecker auf der Anzeige-Seite (**Timer**: 1/3/5/10/15/30 min oder eine eigene Dauer wie `4:30`, `90s`,
`1h`, dazu ein Name). Der Timer läuft auf denselben Displays wie der Prio-Text – mit Sanduhr, Name und Restzeit – und
hat dort Vorrang vor Prio-Texten (nur der Geruchsalarm steht darüber). Am Ende blinkt „Zeit um!“ (bzw. „Tee!“) und der
Summer spielt alle 10 s „ok“, bis quittiert wird (Anzeige-Seite, BOOT-Taste, MQTT/REST wie bei Störungen), höchstens
eine Minute lang. Auch nachts, wenn sonst „stumm bei dunklem Display“ gilt – den Timer hast du ja selbst gestellt.

MQTT `cmd/timer`: `10` (Zahl = Minuten), `90s`, `5m`, `1h30m`, `4:30`, `stop`, `ack` oder JSON wie bei REST.
REST `POST /api/timer`: `{"min":10,"name":"Tee"}`, `{"sec":90}`, `{"time":"4:30"}`, `{"add":60}` (verlängern),
`{"action":"stop"}`, `{"action":"ack"}`; für einfache Skripte auch `GET /api/timer?start=10m&name=Tee`.

## Taster

Bis zu 4 Taster an freien Pins (Einstellungen → Hardware → **Taster**). Ein Taster zwischen Pin und **GND** reicht
(interner Pull-up); wahlweise „nach 3,3 V“ mit internem Pull-down. Belegte Pins (MAX7219, Sensor, Summer, andere
Taster, serielle Schnittstelle) sind in den Pin-Listen markiert und gesperrt – auch umgekehrt in der Hardware-Karte.

Je Taster eine Aktion für **kurz** und für **lang** (ab 0,7 s gehalten, löst schon beim Halten aus). Ist für lang
nichts gewählt, zählt auch ein langer Druck als kurz.

| Aktion | was passiert |
|---|---|
| nur melden | nichts am Display – nur MQTT/ioBroker (siehe unten) |
| Quittieren | Störung, Timer-Klingeln und Müll-Erinnerung quittieren (wie die BOOT-Taste) |
| Display an/aus | Modus „aus“ und zurück zum vorherigen Modus |
| Modus weiter | Auto → Uhr → Übersicht → News → Auto |
| nächste Seite | nächste Seite der Übersicht (aus Uhr/News: zur Übersicht) |
| Helligkeit weiter | Automatik → hell → mittel → dunkel → Automatik |
| Timer starten/stoppen | Kurzzeit-Timer mit der eingetragenen Dauer (z. B. `5`, `4:30`); läuft er, wird er gestoppt bzw. quittiert |
| Prio-Text löschen | wie `cmd/prio_clear` |
| Ton spielen | `info` / `ok` / `fehler` / `stoerung` / `alarm` |
| ioBroker-Datenpunkt setzen | setzt einen Datenpunkt in ioBroker (z. B. Licht an/aus) – Datenpunkt mit „Auswählen“ im Objektbaum suchen, Wert leer = umschalten (`true`/`false`), sonst z. B. `1`, `21.5` oder Text. Braucht den Adapter esp32-4848s040 ab 0.4.0 |

Jeder Druck wird zusätzlich gemeldet: MQTT `<base>/button/<n>` = `short` / `long` (nicht retained) und in
`/api/status` unter `buttons` (Zähler, für den ioBroker-Adapter). Ohne Taster testen: `POST /api/buttons {"press":1}`.
Taster gehen am Master bzw. Einzelgerät; die Pins werden mitgesichert und zwischen C6 und S3 umgerechnet.

## Digitaler Regen (Matrix-Sync)

„Matrix“-Regen aus fallenden Punkten, **gleichzeitig auf allen Geräten** – Statusdisplays, Bedienteil
(DSPI-Display), Wandpanel (ESP32-4848S040) und aus ioBroker. Protokoll: [docs/matrix-sync.md](docs/matrix-sync.md)
(maßgeblich ist die Fassung im Repo DSPI-Display).

- **Starten/stoppen**: Anzeige-Seite → **Digitaler Regen** (Dauer, Tempo, Dichte, für alle Geräte oder nur die
  Gruppe), REST `POST /api/matrix {"action":"start","dur":60}`, MQTT `cmd/matrix` (`start`, `stop`, Zahl = Dauer in s)
  oder von einem anderen Gerät. Jeder Start/Stopp wird per MQTT `matrix` = `start`/`stop` gemeldet.
- **Netz**: Übers Netz gehen nur Start und Stopp (je dreimal), UDP-Multicast `239.255.77.1:7701`; den Regen rechnet
  jedes Gerät selbst aus Startzeit, Zufallszahl und Uhrzeit (NTP). Ein Gerät, das später dazukommt, steigt an der
  richtigen Stelle ein. Einstellungen → **Verbund** → Matrix-Sync: an/aus, Netzname (trennt z. B. Testgeräte),
  Broadcast statt Multicast (wenn Router/Repeater Multicast filtern), Gruppe (Standard `rack`), Lücke, hello.
- **Rack**: Master und Slaves bilden eine gemeinsame Fläche – Master oben, letzter Slave unten, Breite = breitestes
  Display, schmalere sitzen mittig, dazwischen 2 Zeilen Lücke (einstellbar). Ein Tropfen fällt also vom Master durch
  die Lücke in den Slave darunter. Nur der Master hört auf UDP; er schickt jedem Slave per Funk den Lauf und seine
  Lage, gezeichnet wird auf jedem Display selbst (flüssig, ohne Bilder per Funk).
- **Vorrang**: Geruchsalarm, Kurzzeit-Timer (auf den Prio-Displays) und offene Störungen liegen über dem Regen; der
  läuft darunter weiter, danach steigt das Display wieder synchron ein. Der Regen selbst liegt über allem anderen
  (auch Prio-Texten) und weckt ein laut Zeitplan dunkles Display wie ein Prio-Text.
- **Takt** (`beat` vom Bedienteil): Pegel und Taktschlag lassen die Helligkeit pulsieren, die Tropfen bleiben gleich.
  Text im Regen (`txt`) zeigen die Statusdisplays nicht.

## Empfangene Werte

**Werte** → **Empfangene Werte (MQTT / REST)** listet alles, was an `…/svc/<Name>` bzw. `/api/svc/<Name>` ankommt,
mit Weg, letztem Rohwert, Anzahl und Alter, **auch Namen ohne passenden Dienst**. So siehst du sofort, ob ioBroker
oder ein Skript überhaupt sendet und unter welchem Namen. Mit **„+ als Dienst“** wird ein Dienst direkt angelegt
(Typ geraten: Zahl → Wert, ok/err/true/false → Zustand; letzte Seite). Die Liste hält bis zu 32 Namen im RAM
und ist nach einem Neustart leer. Per REST werden unbekannte Namen angenommen (200 mit Hinweis statt 404).

**📌 Merken** (in beiden Listen, auch beim Feinstaubsensor): Ein gemerkter Name wird nie verdrängt und steht nach einem
Neustart sofort wieder in der Liste („seit Start noch nicht empfangen“, bis der erste Wert kommt). Im Quellen-Dropdown ist er
damit auch ohne Sensor verfügbar. Gespeichert wird nur der Name, nicht jeder Wert, damit der Flash nicht verschleißt.
Namen mit passendem Dienst bzw. Sensorwerte, die als Quelle genutzt werden, sind automatisch vor dem Verdrängen geschützt.
„Liste leeren“ lässt gemerkte Einträge stehen. API: `POST /api/pin` mit `{"list":"inbox"|"sensor","key":"…","pin":true|false}`.

## ioBroker

Ab Firmware 3.35 hält der Adapter [esp32-4848s040](https://github.com/Lowtec192/ioBroker.esp32-4848s040) (ab 0.4.0)
eine WebSocket-Verbindung auf **Port 81** – dasselbe Protokoll wie beim Wandpanel. Display im Adapter eintragen
(oder „Im Netz suchen“), fertig. Dann:

- **Dienste mit ioBroker-Datenpunkt** (Quelle „ioBroker-Datenpunkt …“): Das Display meldet dem Adapter, welche
  Datenpunkte es braucht, der Adapter schickt jede Änderung sofort. Mit „…“ öffnet sich die Suche im Objektbaum
  (ID, Name, Raum, Adapter; „nur passende“ zeigt beim Balken/Verlauf nur Zahlen). Einheit und Grenzen werden
  übernommen. Solange der Adapter verbunden ist, gilt der Wert als aktuell – das Timeout greift erst, wenn er weg ist.
- **Taster** mit der Aktion „ioBroker-Datenpunkt setzen“ schalten direkt etwas in ioBroker.
- **Änderungen** am Display (Modus, Seite, Prio-Text, Störung, Timer, Tasterdruck, Regen …) meldet es dem Adapter
  sofort („poke“), der holt sich dann `/api/status`. Sonst fragt er alle 10 s.

Die Suche und die Anmeldung laufen nur auf dem Master bzw. Einzelgerät; Slaves bekommen ihre Werte vom Master.
Der WebSocket nimmt den API-Schlüssel oder Benutzer/Passwort der Web-Oberfläche; ist die Anmeldung aus, darf jeder.

| Nachricht | Richtung | Bedeutung |
|---|---|---|
| `{"t":"hello","role":"adapter","key":"…","user":"…","pass":"…"}` | Adapter → Display | Anmeldung (Web-UI: `role:"ui"`, `key` aus `/api/wstoken`) |
| `{"t":"info","device":"statusdisplay","version":"3.35","name":"…","serial":"A1B2C3","ids":[…]}` | Display → Client | Antwort auf hello |
| `{"t":"ids","ids":[…]}` | Display → Adapter | Dienste/Taster geändert: neu abonnieren |
| `{"t":"vals","v":{…}}`, `{"t":"val","id":"…","val":"…"}` | Adapter → Display | Werte (immer als Text) |
| `{"t":"set","id":"…","val":"…"}` | Display → Adapter | Taster setzt einen Datenpunkt |
| `{"t":"poke"}` | Display → Adapter | Zustand geändert, bitte `/api/status` holen (höchstens 1× je Sekunde) |
| `{"t":"objq","to":2,"max":6000,…}` / `{"t":"objr","to":2,…}` | Web-UI ↔ Adapter (über das Display) | Datenpunkt-Suche |

## REST-API

Alles, was per MQTT geht, geht auch per HTTP. `GET /api` liefert die Liste aller Endpunkte.

**Zugang:** Benutzer und Passwort der Web-UI (Basic-Auth) **oder** ein API-Schlüssel, den du unter
Einstellungen → REST-API erzeugst. Der Schlüssel geht als Header `X-API-Key: …` oder als Parameter `?apikey=…`.
Er wirkt sofort, ohne Neustart, und „Entfernen“ macht ihn ungültig.

**Eingabe:** JSON im Body **oder** einfache Parameter, auch per GET. So geht es mit curl, dem Browser,
ioBroker oder Shortcuts gleichermaßen. `1/0`, `true/false`, `on/off` werden als Schalter verstanden.

| Aufruf | Wirkung |
|---|---|
| `GET /api/text?text=Hallo` | Lauftext |
| `GET /api/text?text=Es%20klingelt&prio=1&blink=1` | Prio-Text, blinkend |
| `GET /api/cmd?prio_clear=1` | Prio-Text beenden |
| `GET /api/text?text=Paket%20da&prio=1&zone=Flur` | eigener Prio-Text nur für ein Display des Verbunds (Name, Seriennummer oder `M` = Master) |
| `GET /api/cmd?prio_clear=Flur` / `prio_clear=alle` | eigenen Prio-Text dieses Displays beenden / alle Prio-Texte beenden |
| `POST /api/svc/pv` mit Body `6200` | Dienst-Wert (Body wie bei MQTT: Zahl, `ok/warn/err`, Text oder JSON) |
| `GET /api/svc/server?s=err` · `?v=42` · `?t=21°` | Dienst-Wert per Parameter |
| `GET /api/svc` | alle Dienste mit aktuellen Werten |
| `GET /api/cmd?mode=clock&brightness=5` | Modus/Helligkeit (`brightness=-1` = automatisch) |
| `GET /api/state` | gesamter Zustand |
| `GET /api/status` | kompakter Zustand für Programme (ioBroker-Adapter): Gerät, Anzeige, Dienste, Störungen, Sensoren, Slaves – etwa 1 kB |
| `POST /api/airrohr` | Messwerte vom Feinstaubsensor (siehe oben) |
| `GET /api/sensor` | zuletzt empfangene Sensorwerte |
| `GET/POST /api/osm` | openSenseMap: `{"enabled":true,"box":"<ID oder Link>","interval":5,"max_age":60}`, `{"action":"refresh"}` holt sofort |
| `GET/POST /api/weather` | Wetter: `{"enabled":true,"lat":50.83,"lon":12.92,"place":"Chemnitz","interval":15}`, `{"action":"refresh"}` |
| `GET/POST /api/waste` | Müllabfuhr: `{"enabled":true,"url":"https://…","remind":"18:00","beep":true,"filter":"Gelb, Bio"}`, `{"action":"refresh"}`, `{"action":"ack"}` |
| `GET/POST /api/matrix` | Digitaler Regen: `{"action":"start","dur":60,"spd":100,"dens":60,"grp":"*"}`, `{"action":"stop","fade":1000}`; Einstellungen `enabled`, `net`, `broadcast`, `gap`, `hello`, `group`; GET mit Lauf, Lage im Rack und Teilnehmern (hello) |
| `GET/POST /api/buttons` | Taster: `{"buttons":[{"pin":0,"high":false,"name":"Flur","short":"ack","long":"timer","long_arg":"10"}]}`, `{"press":1,"long":false}` löst einen Druck aus |
| `GET/POST /api/timer` | Kurzzeit-Timer: `{"min":10,"name":"Tee"}`, `{"time":"4:30"}`, `{"add":60}`, `{"action":"stop"\|"ack"}`; `GET ?start=10m` |
| `GET /api/inbox` | zuletzt per MQTT/REST empfangene svc-Werte (`POST` leert) |
| `GET /api/wstoken` | Anmeldung der Web-Oberfläche am WebSocket (Port 81) für die Datenpunkt-Auswahl |

Fertige Beispiele mit deinem Gerätenamen und Schlüssel stehen auf der Einstellungsseite.
Im Netz meldet sich das Display per mDNS als `_http._tcp` mit den TXT-Einträgen `device=statusdisplay`,
`version=<Firmware>` und (Master/Einzelgerät) `ws=81` – darüber findet der ioBroker-Adapter es mit „Suchen“.
CORS ist offen (`Access-Control-Allow-Origin: *`), damit ein Browser-Dashboard auf einem anderen Server
das Display direkt abfragen kann. Antworten: `200 {"ok":true}`, Fehler `400`/`404` mit `msg`, ohne Zugang `401`.

## Update über WLAN

- **Aus der Arduino IDE:** Werkzeuge → Port → unter „Netzwerk-Ports“ `statusdisplay` wählen und normal hochladen.
  Passwort ab Werk `OTA_PASS`, änderbar unter Einstellungen → System → Firmware. Dort lässt sich OTA auch ganz
  abschalten (der Upload im Browser geht dann weiter). Taucht der Port nicht auf, die IDE einmal neu starten. mDNS braucht das gleiche Netz.
- **Im Browser** (Einstellungen → Firmware): Sketch → „Kompilierte Binärdatei exportieren“. Danach liegt im Sketch-Ordner unter `build/…`
  die Datei `Statusdisplay.ino.bin`. Die in der Web-UI unter „Firmware“ hochladen
  (**nicht** die `…merged.bin` oder `…bootloader.bin`).

Während eines Updates zeigt das Display einen Fortschrittsbalken. Schlägt das Update fehl, läuft die alte Firmware weiter.

## Dateien im Sketch

| Datei | Inhalt |
|---|---|
| `config.h` | **alle Einstellungen**, Dienste nur als Werkseinstellung |
| `Backup.h/.cpp` | Einstellungen sichern/wiederherstellen (alle NVS-Bereiche, Pins zwischen Boards umrechnen) |
| `Board.h` | Board-Profile XIAO ESP32-C6/-S3 (Auswahl nach Chip): Pins mit Beschriftung D0…D10, Standardbelegung, UART, Antenne |
| `Statusdisplay.ino` | setup/loop, Testbild |
| `Display.h/.cpp` | MAX7219-Treiber, Pixelpuffer, Text (UTF-8) und Icons |
| `Fonts.h` | 5×7 proportional (ÄÖÜäöüß°) und 3×5-Minifont |
| `Icons.h/.cpp` | eingebaute Icons (ASCII-Art) + eigene Icons aus der Web-UI (Flash) |
| `Net.h/.cpp` | WLAN mit Setup-Hotspot/Captive Portal, MQTT (Reconnect mit Backoff), NTP inkl. Sommerzeit |
| `Settings.h/.cpp` | WLAN, MQTT, Antenne, Zugang, OTA, täglicher Neustart, Oberfläche im Flash |
| `Schedule.h/.cpp` | Helligkeit und Zeitplan (Regeln) im Flash |
| `Screens.h/.cpp` | die Anzeige-Logik (Klasse `App`): Kern – Start, Eingang MQTT/REST, Lauf- und Prio-Text, Ablauf, Zeitplan |
| `AppServices.cpp` | … Dienste, Seiten, Empfangsliste, Merken, Sensorwerte |
| `AppZones.cpp` | … Zonen im Verbund, Prio-Text je Display, Szenen |
| `AppDraw.cpp` | … Zeichnen: Uhr, Übersicht, News, Lauftext |
| `Link.h/.cpp` | Verbund per ESP-NOW: Rollen, Kopplung, Bild/Text an die Slaves, Firmware-Verteilung |
| `Hardware.h/.cpp` | Module, Ausrichtung, Pins im Flash (Einstellungen → Hardware) |
| `Sensor.h/.cpp` | BME280/BMP280/BME680/BME688 (eigener Treiber), Rack-Werte, Geruchsalarm |
| `Beeper.h/.cpp` | passiver Summer: Tonfolgen, Störungen sammeln, Wiederholen, Quittieren |
| `Rss.h/.cpp` | mehrere RSS/Atom-Feeds, Abruf im Hintergrund-Task |
| `Klipper.h/.cpp` | 3D-Drucker mit Klipper/Moonraker: Status abfragen, Messwerte `kl_*`, Druck fertig/Fehler |
| `History.h/.cpp` | Verlauf CPU-Last, Temperatur, WLAN-Signal, freier Speicher (2 h je Minute, 24 h je 5 min, nur RAM) für Werte → Verlauf |
| `OnlineUpdate.h/.cpp` | Online-Update aus den GitHub-Releases (prüfen, laden, SHA-256), auch für Slaves mit anderem Chip |
| `GithubCerts.h` | Root-Zertifikate für github.com / release-assets.githubusercontent.com |
| `Matrix.h/.cpp` | Matrix-Sync: UDP start/stop/beat/hello, Rechenvorschrift, Rack-Fläche, Zeichnen |
| `Buttons.h/.cpp` | externe Taster: Entprellen, kurz/lang, Pins im Flash (`btn`) |
| `AppActions.cpp` | … Aktionen der Taster (Quittieren, Display an/aus, Modus, Seite, Helligkeit, Timer …) |
| `Weather.h/.cpp` | Wetter von Open-Meteo, Quellen `wx_*` mit wechselndem Icon |
| `Waste.h/.cpp` | Müllabfuhr: ICS-Kalender zeilenweise lesen (RRULE, EXDATE), Quellen `muell_*`, Erinnerung am Vorabend |
| `Fetch.h/.cpp` | HTTP(S)-Abruf im Hintergrund-Task (Weiterleitungen, webcal://) für Wetter und Müllkalender |
| `AppTimer.cpp` | … Kurzzeit-Timer: Dauer lesen, Anzeige, Klingeln |
| `OpenSenseMap.h/.cpp` | Messwerte einer senseBox von openSenseMap.org, Abruf im Hintergrund-Task |
| `Web.h/.cpp` | Web-Server, REST-API (mit API-Schlüssel, CORS), Browser-Update, ArduinoOTA |
| `WebAssets.h` | Bedienoberfläche gzip-gepackt, **erzeugt** aus `web/` (siehe unten) |
| `Json.h` | bindet ArduinoJson ein und prüft die Versionen (ArduinoJson 7, Boardpaket 3+) |
| `Iob.h/.cpp` | Verbindung zum ioBroker-Adapter per WebSocket (Port 81): Datenpunkte der Dienste/Taster, Werte, Suche, poke |

## Für Entwickler: Host-Tests

Der Ordner `tests/` baut die Firmware für den PC (g++ mit AddressSanitizer/UndefinedBehaviorSanitizer) gegen
Attrappen für Arduino, WLAN, ESP-NOW, Flash usw. und lässt 29 Testreihen laufen – vom RSS-Parser bis zum
kompletten Verbund aus Master und zwei Slaves. Voraussetzung: Linux oder WSL mit g++, git und `timeout`.

```
bash tests/run_tests.sh           # alle Testreihen (rund 15 min)
bash tests/run_tests.sh test18    # nur den Verbund-Test
```

Beim ersten Lauf werden ArduinoJson 7.4.2 und PubSubClient 2.8 nach `tests/libs/` geholt. Bei jedem Push
laufen die Host-Tests und je ein Build für den XIAO ESP32-C6 und den XIAO ESP32-S3 auf GitHub (`.github/workflows/tests.yml`). Den Aufbau der
Firmware auf Code-Ebene (Module, Programmablauf, Funkprotokoll, NVS, Autosave, Rezepte zum Erweitern) beschreibt
das Entwicklerhandbuch.

## Für Entwickler: Releases

Bei jedem Push auf `main` baut GitHub die Firmware für beide Boards (`arduino-cli`, Boardpaket esp32 im neuesten 3.3.x, wie getestet; nicht die
4.x). Gibt es zur `FW_VERSION` aus `config.h` noch kein Release, legt der Workflow eines an
(`v3.22` usw.) – mit `statusdisplay-<ver>-xiao-c6.bin` / `-s3.bin` (Browser-Update), `…-full.bin` (Vollbild ab
0x0, ohne die Einstellungen zu überschreiben), `SHA256SUMS.txt` und `release.json` (Dateien, Größen, Prüfsummen).
Ein neues Release gibt es also einfach durch Hochzählen von `FW_VERSION`. Anschließend wird die Flash-Seite
(`flash/index.html`, ESP Web Tools) mit dem neuesten Release auf GitHub Pages ausgerollt.

## Für Entwickler: anderes Board

Welche Pins es gibt und wie sie auf der Platine heißen, steht nur in `Statusdisplay/Board.h` (Profile: XIAO
ESP32-C6 und XIAO ESP32-S3). Das Profil wählt sich beim Kompilieren selbst nach dem Chip des in der IDE gewählten
Boards (`CONFIG_IDF_TARGET_ESP32C6` / `…S3`). Die Web-UI baut die Pin-Auswahl unter Einstellungen → Hardware aus
dieser Tabelle und zeigt „D8 (GPIO 19)“; gespeichert wird weiter die GPIO-Nummer. Für ein anderes Board einen
neuen Block mit Pin-Tabelle, Standardbelegung und ggf. UART-/Antennen-Pins in `Board.h` anlegen und in `config.h`
mit `#define BOARD_xxx` auswählen; ein Profil für den falschen Chip bricht den Build mit Meldung ab.

## Für Entwickler: Bedienoberfläche ändern

Die Web-Seiten liegen im Klartext in `web/` (`index.html`, `settings.html`, `values.html`, `app.css`, `app.js`).
Die Firmware enthält sie gzip-gepackt in `Statusdisplay/WebAssets.h` (119 kB → 40 kB), der Browser entpackt
sie selbst. Nach jeder Änderung in `web/`:

```
python3 tools/build_web.py           # WebAssets.h neu erzeugen und mit einchecken
```

Die Arduino-IDE braucht nur den Ordner `Statusdisplay/`; `web/` und `tools/` liegen bewusst daneben. Auf GitHub
prüft `python3 tools/build_web.py --check`, dass `WebAssets.h` zum Stand in `web/` passt.

## Helligkeit & Zeitplan

Einstellungen → „Helligkeit & Zeitplan“, wirkt sofort, ohne Neustart:

- **Grundhelligkeit** gilt, wenn keine Regel greift.
- **Regeln** (bis zu 8): Wochentage, von–bis und die Aktion **Helligkeit X** oder **Display aus**.
  Über Mitternacht geht auch („Fr 22:00–06:00“ gilt bis Samstag 06:00, der Starttag zählt).
  Gleiche Zeit bei von und bis = ganzer Tag. Überschneiden sich Regeln, gewinnt „aus“, sonst die unterste.
- **Prio-Text schaltet das Display trotzdem ein**: z. B. für die Türklingel nachts.
- Der Helligkeitsregler auf der Hauptseite überschreibt den Zeitplan, bis du „automatisch“ wieder anhakst.
  Ein „aus“ aus dem Zeitplan gilt trotzdem.
- Ohne gültige Uhrzeit (noch kein NTP) läuft das Display mit der Grundhelligkeit.
- Per MQTT: `cmd/schedule` mit demselben JSON wie `POST /api/schedule` (Format oben in `Schedule.h`).

`BRIGHT_DAY`, `BRIGHT_NIGHT`, `NIGHT_FROM` und `NIGHT_TO` in `config.h` sind nur noch die Werkseinstellung
(Grundhelligkeit und eine Nachtregel).

**Helligkeitsausgleich je Gerät** (Einstellungen → Hardware): Rote, grüne und blaue Module sind bei gleicher
Stufe unterschiedlich hell. Der Schieberegler (−8 … +8 Stufen) kommt auf jede Helligkeit dieses Geräts drauf –
Zeitplan, Automatik und Regler auf der Hauptseite. Er wirkt schon beim Ziehen und wird beim Loslassen gespeichert,
ohne Neustart. Im Verbund stellst du ihn an jedem Gerät selbst ein: Der Master schickt allen dieselbe Stufe, jeder
rechnet seinen eigenen Ausgleich dazu. Angezeigt (Hauptseite, MQTT, `/api/state`, ioBroker) wird weiter die Stufe
ohne Ausgleich; unter 0 und über 15 geht es nicht.

## Dienste

Die Dienste stellst du in der Web-UI ein, bis zu 24 (`MAX_SERVICES`) auf bis zu 6 Seiten. Die `SERVICES`-Tabelle in `config.h`
ist nur noch die Werkseinstellung für den ersten Start und den Knopf „Werkseinstellung“.

- **Name** = MQTT-Topic `statusdisplay/svc/<Name>` (nur a–z, 0–9, `_`, `-`)
- **Typ**: Balken (Wert zwischen min und max), Wert/Text (Minischrift), Zustand (ok/warn/err),
  **Verlauf** (Mini-Graph: die Werte der letzten 15 min … 24 h als Säulen, neuester rechts; min = max, z. B. 0 / 0,
  passt die Skala an die Daten an). Der Verlauf sammelt auch bei dunklem Display, liegt aber nur im RAM und beginnt
  nach einem Neustart neu; in der Web-UI steht er als kleine Kurve neben dem Wert
- **Timeout**: so viele Sekunden ohne Update, dann gilt der Wert als veraltet; 0 = nie
- **Einheit / Stellen** (nur Typ Wert/Text): z. B. `°`, `%`, `µg` und 0–2 Nachkommastellen, „auto“ wählt selbst
- **Quelle** (Auswahlliste): „MQTT / REST“, ein **ioBroker-Datenpunkt** (ab 3.35, mit „…“ im Objektbaum suchen,
  dazu wie der Wert gilt: automatisch, als Zahl, als Text, Zustand oder Zustand umgekehrt) oder ein Messwert von
  Rack-Sensor, Feinstaubsensor, openSenseMap, Wetter, Müllkalender oder 3D-Drucker

Werte stehen in der großen 5×7-Schrift, wenn sie neben das Icon passen, sonst groß ohne Icon. Die 3×5-Minischrift
gibt es nur als Notlösung. Am besten lesbar sind 3 Dienste (32 px je Feld), 4 gehen gut, 5–6 nur noch mit kurzen Werten. Werte bleiben erhalten, wenn du die Liste umbaust.
Per MQTT geht das auch: `statusdisplay/cmd/services` mit demselben JSON wie `POST /api/services`.

### Seiten

Dienste lassen sich auf **bis zu 6 Seiten** verteilen (Spalte „Seite“ im Editor), höchstens 8 pro Seite und 24 insgesamt.
Jede Seite teilt sich die 96 px selbst auf. Mit 2–3 Diensten pro Seite passen die Werte groß neben das Icon.

**Status** in der Dienste-Tabelle der Hauptseite: Schickt eine Quelle selbst einen Zustand mit (`ok`, `warn`, `err`,
`true`/`false` oder JSON `"s"`), steht dieser dort. Bei reinen Messwerten zeigt die Spalte, ob der Wert noch ankommt:
„aktuell“, „veraltet“ (Timeout überschritten) oder „kein Wert“.

- Unter „Seiten der Übersicht“ im Editor: **Name** (wird beim Wechsel kurz eingeblendet, z. B. „UMWELT“),
  **an/aus** für den Auto-Wechsel, dazu Anzeige- und Feldbreite pro Seite.
- **Sekunden je Seite**, **Seitennamen einblenden**, **Ausrichtung der Werte** (rechts / mittig / am Icon) und
  **Trenner** zwischen den Feldern (aus / Punkte / Linie) gelten für alle Seiten.
- Auto-Wechsel: Uhr → Seite 1 → Seite 2 → … → News. Im festen Modus „Übersicht“ wird nur durch die Seiten geblättert.
- Der Schalter „aktiv“ im Kopf der Dienste-Karte nimmt alle Seiten aus dem Auto-Wechsel.
- Per MQTT/REST ändert sich nichts, Dienste werden weiter über ihren Namen angesprochen.
  `cmd/services` bzw. `POST /api/services` nehmen zusätzlich `pages`, `page_sec`, `page_titles` (siehe `GET /api/services`).

## MQTT-Topics (Präfix `statusdisplay/`)

| Topic | Payload | Wirkung |
|---|---|---|
| `svc/<key>` | `42` · `ok`/`warn`/`err` · `true`/`false` · Text · JSON `{"v":42,"t":"21°","s":"warn"}` | Wert für einen Dienst (am besten retained) |
| `text` | Text oder JSON `{"text":"…","repeat":2}` | Lauftext (einmal bzw. `repeat`-mal) |
| `text` | JSON `{"text":"…","prio":true,"blink":true}` | **Prio-Text**: steht dauerhaft, kein Umschalten mehr; `{"text":"","prio":true}` beendet ihn. Mit `"zone":"Flur"` (Name, Seriennummer oder `M`) nur für dieses Display. Mit `"speed":20` (ms pro Pixel, 10..120) läuft dieser Text schneller/langsamer als eingestellt |
| `cmd/scroll_ms` | `30` | **Lauftext-Tempo** für alle Texte und Displays (ms pro Pixel, 10..120, kleiner = schneller; Anzeige-Seite → Text senden → Tempo) |
| `cmd/brightness` | `0`–`15`, `-1` = automatisch | Helligkeit |
| `cmd/mode` | `auto` · `clock` · `overview` · `news` · `off` | Anzeigemodus |
| `cmd/rss` | JSON, siehe unten | RSS-Feed einstellen (im Flash gespeichert) |
| `cmd/rss_refresh` | beliebig | Feed sofort neu laden |
| `cmd/clear` | beliebig | Lauftexte verwerfen (nicht den Prio-Text) |
| `cmd/prio_clear` | leer / Name / `alle` | gemeinsamen Prio-Text beenden / eigenen Prio-Text dieses Displays / alle |
| `cmd/schedule` | JSON, siehe `Schedule.h` | Helligkeit/Zeitplan setzen (gespeichert) |
| `cmd/enable` | `{"services":true,"text":false,"rss":true}` | Schalter „aktiv“ (gespeichert) |
| `cmd/services` | JSON-Liste der Dienste | Dienste ersetzen (im Flash gespeichert) |
| `cmd/scenes` | JSON wie `POST /api/scenes` | Verbund: Szenen-Tabelle setzen (Master, gespeichert) |
| `cmd/beep` | `ack` / `info` / `ok` / `fehler` / `stoerung` / `alarm` | Störung quittieren (auch Timer und Müll-Erinnerung) bzw. Ton ausgeben |
| `cmd/matrix` | `start` / `stop` / Zahl (Dauer in s) / JSON | **digitaler Regen** auf allen Geräten starten bzw. stoppen |
| `cmd/timer` | `10` / `90s` / `4:30` / `stop` / `ack` | **Kurzzeit-Timer** starten (Zahl = Minuten), anhalten, Klingeln beenden |
| `status` | `online`/`offline` (LWT, retained) | vom Display |
| `info` | JSON mit IP und Hostname | vom Display |
| `rss/state` | `{"ok":true,"count":8,"error":"","feeds":[…]}` (retained) | vom Display |
| `sensor/<Seriennr.>` | `{"chip":"BME280","temp":24.1,"hum":38,"press":991.2,"name":"Master"}` (retained) | Rack-Sensor, alle 10 s |
| `alarm` | Text, leer = kein Alarm (retained) | Geruchsalarm |
| `faults` | `["server: Fehler","Oben nicht erreichbar"]` (retained) | offene Störungen |
| `diag` | `{"heap":…,"heap_min":…,"heap_block":…,"sockets":5,"requests":…,"uptime":…,"reset":"Einschalten"}` (retained, jede Minute) | Selbstüberwachung; zusätzlich einzeln `diag/heap`, `diag/heap_block`, `diag/sockets`, `diag/requests` |

### RSS-Feeds

Bis zu 6 Feeds (RSS oder Atom), am einfachsten in der Web-UI einzurichten: Name (Präfix), URL, Schalter pro Feed,
dazu gemeinsam Abrufintervall, Titel je Feed und Titel pro Durchlauf. Im News-Bildschirm kommen die Feeds
**reihum** dran („Tagesschau: … +++ …“, beim nächsten Mal „heise: …“). Ein Feed mit Fehler zeigt den Fehler
in der Statusspalte, die anderen laufen weiter.

Per MQTT (`cmd/rss`) oder `POST /api/rss`, alle Felder optional:

```json
{"enabled": true, "interval": 15, "items": 8, "per_cycle": 2,
 "feeds": [{"name": "Tagesschau", "url": "https://www.tagesschau.de/xml/rss2/"},
           {"name": "heise", "url": "https://www.heise.de/rss/heise-top-atom.xml", "enabled": false}]}
```

`feeds` ersetzt immer die ganze Liste. Das alte Format `{"url":"…","name":"…"}` ändert nur den ersten Feed.
Die Einstellung liegt im NVS. Ein Feed aus einer älteren Version wird automatisch als erster Feed übernommen.

## Unterschiede zur MicroPython-Version

- Der Feed wird in einem eigenen FreeRTOS-Task geladen. Die Anzeige läuft dabei weiter, statt 1–3 s
  stehen zu bleiben. Neue Abrufe starten trotzdem nur, wenn gerade kein Text läuft, damit der
  TLS-Aufbau auf dem Single-Core-C6 das Scrollen nicht ruckeln lässt.
- Die Zeitzone kommt über `configTzTime` (`TIMEZONE` in `config.h`), die Sommerzeit-Umstellung erledigt das System.
- Den Watchdog stellst du mit `WDT_SEC` in `config.h` ein. Da der Feed im eigenen Task läuft, kann der
  Watchdog hier nicht durch einen langsamen Abruf auslösen.
- Das TLS-Zertifikat wird nicht geprüft (`setInsecure`), wie vorher.
- **Sicherheit:** Die Web-UI läuft über http, nicht https, mit Basic-Auth. Das ist fürs Heimnetz okay,
  das Gerät aber nicht ins Internet freigeben. Das Passwort ab Werk bitte unter Einstellungen → Zugang ändern.

---

Entwickelt von Lowtec zusammen mit Claude (Anthropic).
