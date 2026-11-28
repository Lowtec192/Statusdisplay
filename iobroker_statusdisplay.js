// ioBroker JavaScript-Adapter: Status-Display per MQTT fuettern
// Voraussetzung: MQTT-Adapter (mqtt.0) im Client-Modus mit deinem Mosquitto verbunden.
// Die Datenpunkt-IDs unten an deine Installation anpassen.

const BASE = 'statusdisplay';

function pub(topic, msg, retain = true) {
    sendTo('mqtt.0', 'sendMessage2Client', { topic: BASE + '/' + topic, message: String(msg), retain: retain });
}

// key aus config.SERVICES  ->  ioBroker-Datenpunkt
const DIENSTE = {
    pv:     '0_userdata.0.PV.Leistung',          // Zahl (W)   -> Balken
    akku:   '0_userdata.0.Akku.SOC',             // Zahl (%)   -> Balken
    temp:   '0_userdata.0.Aussen.Temperatur',    // Zahl       -> Text
    server: 'ping.0.homeserver.alive',           // true/false -> ok/err
};

for (const [key, id] of Object.entries(DIENSTE)) {
    on({ id: id, change: 'ne' }, (obj) => sende(key, obj.state.val));
    getState(id, (err, s) => { if (!err && s) sende(key, s.val); });   // beim Skriptstart
}

function sende(key, val) {
    if (key === 'temp') {
        pub('svc/temp', JSON.stringify({ t: Number(val).toFixed(0) + '°' }));
    } else {
        pub('svc/' + key, val);
    }
}

// Lauftext, z.B. aus anderen Skripten:  anzeigen('Waschmaschine fertig');
function anzeigen(text) {
    pub('text', JSON.stringify({ text: text }), false);
}

// Prio-Text: steht dauerhaft (optional blinkend), bis prioAus() kommt
function prio(text, blinken = false) {
    pub('text', JSON.stringify({ text: text, prio: true, blink: blinken }), false);
}
function prioAus() {
    pub('cmd/prio_clear', '1', false);
}

// Beispiel: Tuerklingel als Prio-Meldung
// on({ id: 'knx.0.Klingel', val: true }, () => { prio('Es klingelt!', true); setTimeout(prioAus, 30000); });

// RSS-Feeds einstellen (einmalig, wird auf dem Display gespeichert; einfacher geht's in der Web-UI):
// pub('cmd/rss', JSON.stringify({ interval: 15, items: 8, per_cycle: 2, feeds: [
//     { name: 'Tagesschau', url: 'https://www.tagesschau.de/xml/rss2/' },
//     { name: 'heise', url: 'https://www.heise.de/rss/heise-top-atom.xml' } ] }), false);
// Alle Feeds aus:  pub('cmd/rss', JSON.stringify({ enabled: false }), false);

// Alternative ohne MQTT: REST-API (Schluessel unter Einstellungen -> REST-API erzeugen)
// const DISPLAY = 'http://statusdisplay.local', KEY = '...';
// httpPost(DISPLAY + '/api/svc/pv', String(6200), { headers: { 'X-API-Key': KEY } }, (err) => { if (err) log(err, 'warn'); });
// httpGet(DISPLAY + '/api/text?apikey=' + KEY + '&text=' + encodeURIComponent('Hallo'), () => {});

// Verbund (v3.0): Szenen-Tabelle am Master per MQTT setzen ("M" = Master, sonst Seriennummer des Slaves).
// Einfacher geht's in der Web-UI des Masters; per Skript z.B. nachts eine ruhigere Abfolge:
// pub('cmd/scenes', JSON.stringify({
//     steps: [
//         { until: 'time', sec: 10, c: { M: 'clock', A1B2C3: 'p1' } },
//         { until: 'text', sec: 8,  c: { M: 'news',  A1B2C3: 'news' } },   // bis die Schlagzeilen durch sind
//     ],
//     prio: ['*'],          // Prio-Text auf allen Displays
//     text: ['M'],          // normale Lauftexte nur auf dem Master
// }), false);

// Rack-Sensoren (v3.1): jedes Geraet mit BME280/680 meldet sich alle 10 s (retained) unter
//   statusdisplay/sensor/<Seriennummer>  {"chip":"BME680","temp":29.7,"hum":38,"press":991.2,"gas":143,"name":"Oben","alarm":false}
// Geruchsalarm: statusdisplay/alarm  (Text, leer = vorbei), z.B. aufs Handy weiterleiten:
// on({ id: 'mqtt.0.statusdisplay.alarm', change: 'ne' }, (o) => { if (o.state.val) sendTo('telegram.0', o.state.val); });
