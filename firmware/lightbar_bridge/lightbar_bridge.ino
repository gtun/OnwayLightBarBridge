// lightbar_bridge.ino - ONWAY light bar Wi-Fi bridge
// https://github.com/gtun/OnwayLightBarBridge
//
// Turns an ESP32 + nRF24L01+ radio into a stand-in for the light bar's
// 2.4 GHz remote, controllable over Wi-Fi (web page, HTTP, WebSocket, and the
// Stream Deck plugin in this repo).
//
// First-time setup
//   1. Wi-Fi: on first boot the ESP32 opens a Wi-Fi network called
//      "LightBar-Setup". Join it from a phone and choose your home network.
//      Your Wi-Fi details are stored on the ESP32, never in this code.
//   2. Remote: press any button on your light bar's remote near the bridge.
//      The bridge learns your remote's ID from that one press and saves it.
//      (Every remote has its own ID, and the bar only obeys its own remote.)
//      Already know your remote's ID? Put it in remote_id.h instead and skip
//      this step: see remote_id.example.h.
//
// HTTP API (replace lightbar.local with the bridge's IP if .local doesn't work)
//   /                 control page (works on a phone)
//   /power            toggle on/off
//   /brighter         brighter   (?steps=N, default 4; one remote dial click = 2)
//   /dimmer           dimmer     (?steps=N)
//   /cooler           cooler     (?steps=N)
//   /warmer           warmer     (?steps=N)
//   /status           JSON status
//   /pa?level=0..3    transmit power: 0=MIN (default) 1=LOW 2=HIGH 3=MAX
//   /wifisleep?on=0|1 Wi-Fi power-save: 0=off (default, snappier) 1=on (a bit cooler)
//   /learn            re-learn the remote (press a remote button within 60 s)
//   /update           upload new firmware (.bin) from the browser
//
// WebSocket on port 81: text messages "power", "brighter", "dimmer:6", ...
// One connection that stays open, so rapid input (dials) isn't delayed.
//
// IMPORTANT: keep transmit power LOW. The light bar's receiver is easily
// overwhelmed: MIN works reliably up to a few metres, HIGH/MAX make it flaky.
//
// IMPORTANT: keep the radio away from heat. Once the bridge warms up, the
// bar stops accepting commands (the radio drifts when the ESP32 heats it).
// Mount the radio outside the case, about 40 mm from the ESP32 (see case/).
// To make less heat, the CPU runs at 80 MHz and loop() rests 1 ms per pass.
//
// Libraries (Arduino Library Manager): "RF24" by TMRh20,
//   "WiFiManager" by tzapu, "WebSockets" by Markus Sattler.
// Board: "ESP32 Dev Module" (esp32 by Espressif Systems, 3.x).
// Partition scheme: "Minimal SPIFFS (1.9MB APP with OTA)".
// Wiring (nRF24 socket adapter -> ESP32):
//   VCC->VIN(5V)  GND->GND  CE->D4  CSN->D5  SCK->D18  MOSI->D23  MISO->D19

#include <WiFi.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <ESPmDNS.h>
#include <WiFiManager.h>
#include <WebSocketsServer.h>
#include <SPI.h>
#include <RF24.h>
#include <Preferences.h>

// Optional, not in git: your remote's ID built in (see remote_id.example.h).
#if __has_include("remote_id.h")
#include "remote_id.h"
#define HAVE_PRESET_REMOTE 1
#endif

const char* HOSTNAME = "lightbar";
const char* SETUP_AP_NAME = "LightBar-Setup";
const uint32_t CPU_MHZ = 80;         // lowest speed that still runs Wi-Fi; less heat

// ---------- Radio / protocol ----------

const uint8_t PIN_CE  = 4;
const uint8_t PIN_CSN = 5;
RF24 radio(PIN_CE, PIN_CSN);

const uint8_t CHANNEL = 2;           // 2402 MHz
const uint8_t COPIES = 6;            // the remote sends each packet 6 times
const uint16_t COPY_GAP_US = 1500;
const uint8_t PKT_LEN = 14;          // 13 bytes + the 0x50 the remote sends after its checksum
const uint8_t DEFAULT_PA = 0;        // RF24_PA_MIN
const uint16_t STEP_GAP_MS = 40;     // pause between queued commands
const int DEFAULT_STEPS = 4;         // commands per request (one remote dial click = 2)
const int MAX_PENDING = 100;         // cap on queued commands in each direction
const uint32_t LEARN_WINDOW_MS = 60000;
const uint64_t XN297_PREAMBLE = 0x710F55LL;

// XN297 scrambling sequence: each over-the-air byte is XORed with this.
const uint8_t SCRAMBLE[] = {
  0xE3, 0xB1, 0x4B, 0xEA, 0x85, 0xBC, 0xE5, 0x66, 0x0D, 0xAE, 0x8C
};
const uint16_t CRC_INIT = 0xB5D2;
const uint16_t CRC_XOR  = 0x6B24;

const uint8_t CMD_POWER    = 0x20;
const uint8_t CMD_BRIGHTER = 0x30;
const uint8_t CMD_DIMMER   = 0x38;
const uint8_t CMD_COOLER   = 0x40;
const uint8_t CMD_WARMER   = 0x48;

Preferences prefs;

// ---- Learned remote identity ----
// Packet data is: [id0 id1 id2 id3] [counter] [command]; the radio address is
// 5 bytes. Both are learned from one press of the user's own remote.
uint8_t remoteAddr[5];
uint8_t remoteId[4];
bool remoteKnown = false;
bool learning = false;
uint32_t learnUntilMs = 0;

String hexBytes(const uint8_t* b, uint8_t n) {
  String s;
  for (uint8_t i = 0; i < n; i++) {
    if (i) s += ' ';
    if (b[i] < 16) s += '0';
    s += String(b[i], HEX);
  }
  s.toUpperCase();
  return s;
}

void loadRemote() {
  remoteKnown = prefs.getBytesLength("raddr") == 5 && prefs.getBytesLength("rid") == 4;
  if (remoteKnown) {
    prefs.getBytes("raddr", remoteAddr, 5);
    prefs.getBytes("rid", remoteId, 4);
    Serial.println("Remote: address " + hexBytes(remoteAddr, 5) + ", ID " + hexBytes(remoteId, 4));
  } else {
#ifdef HAVE_PRESET_REMOTE
    // Nothing learned yet: use the ID from remote_id.h and save it.
    memcpy(remoteAddr, PRESET_REMOTE_ADDR, 5);
    memcpy(remoteId, PRESET_REMOTE_ID, 4);
    prefs.putBytes("raddr", remoteAddr, 5);
    prefs.putBytes("rid", remoteId, 4);
    remoteKnown = true;
    Serial.println("Remote (from remote_id.h): address " + hexBytes(remoteAddr, 5) + ", ID " + hexBytes(remoteId, 4));
    return;
#endif
    learning = true;
    learnUntilMs = 0;  // 0 = no time limit until the first remote is learned
    Serial.println("No remote learned yet: press any button on your light bar's remote near the bridge.");
  }
}

void startLearning() {
  learning = true;
  learnUntilMs = millis() + LEARN_WINDOW_MS;
  if (learnUntilMs == 0) learnUntilMs = 1;
  Serial.println("Learning: press any button on your light bar's remote within 60 seconds.");
}

// ---- Counter memory ----
// Each command carries a counter. The bridge follows the real remote's counter
// whenever it hears it, and saves its own to flash so a restart doesn't send
// it back to an old number.
uint8_t nextCounter = 0x10;
const uint8_t COUNTER_BOOT_MARGIN = 8;
const uint32_t COUNTER_SAVE_DELAY_MS = 1000;
uint8_t savedCounter = 0;
bool counterDirty = false;
uint32_t counterChangedMs = 0;
int lastHeardCounter = -1;

void counterChanged() {
  counterDirty = true;
  counterChangedMs = millis();
}

void loadCounter() {
  if (prefs.isKey("ctr")) {
    savedCounter = prefs.getUChar("ctr", nextCounter);
    nextCounter = savedCounter + COUNTER_BOOT_MARGIN;
  }
  savedCounter = nextCounter;
  prefs.putUChar("ctr", savedCounter);
}

void saveCounterIfQuiet() {
  if (!counterDirty || millis() - counterChangedMs < COUNTER_SAVE_DELAY_MS) return;
  counterDirty = false;
  if (nextCounter == savedCounter) return;
  savedCounter = nextCounter;
  prefs.putUChar("ctr", savedCounter);
}

// ---- Transmit power ----
uint8_t paLevel = DEFAULT_PA;
const char* PA_NAMES[] = { "MIN", "LOW", "HIGH", "MAX" };

void applyPaLevel() {
  radio.setPALevel(paLevel);
  Serial.printf("Transmit power: %s\n", PA_NAMES[paLevel]);
}

void loadPaLevel() {
  paLevel = prefs.getUChar("pa", DEFAULT_PA);
  if (paLevel > 3) paLevel = DEFAULT_PA;
  applyPaLevel();
}

// ---- Wi-Fi power-save ----
// On, the Wi-Fi radio naps between messages: slightly cooler, but the
// Stream Deck dials feel sluggish. Off by default; switch with /wifisleep.
bool wifiSleep = false;

void applyWifiSleep() {
  WiFi.setSleep(wifiSleep ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
  Serial.printf("Wi-Fi power-save: %s\n", wifiSleep ? "on" : "off");
}

// ---- Packets ----
uint32_t commandsSent = 0;
uint32_t txFailures = 0;

uint8_t bitReverse(uint8_t b) {
  b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
  b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
  b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
  return b;
}

uint16_t crc16(const uint8_t* data, uint8_t len) {
  uint16_t c = CRC_INIT;
  for (uint8_t i = 0; i < len; i++) {
    c ^= uint16_t(data[i]) << 8;
    for (uint8_t b = 0; b < 8; b++) {
      c = (c & 0x8000) ? (c << 1) ^ 0x1021 : (c << 1);
    }
  }
  return c ^ CRC_XOR;
}

void buildPacket(uint8_t counter, uint8_t code, uint8_t* out) {
  uint8_t data[6] = { remoteId[0], remoteId[1], remoteId[2], remoteId[3], counter, code };
  for (uint8_t i = 0; i < 5; i++) out[i] = remoteAddr[i] ^ SCRAMBLE[i];
  for (uint8_t i = 0; i < 6; i++) out[5 + i] = bitReverse(data[i]) ^ SCRAMBLE[5 + i];
  uint16_t c = crc16(out, 11);
  out[11] = c >> 8;
  out[12] = c & 0xFF;
  out[13] = 0x50;
}

void sendCommand(uint8_t code) {
  if (!remoteKnown) return;
  uint8_t buf[32] = {0};
  buildPacket(nextCounter, code, buf);
  radio.stopListening();
  for (uint8_t i = 0; i < COPIES; i++) {
    if (!radio.write(buf, PKT_LEN)) txFailures++;
    delayMicroseconds(COPY_GAP_US);
  }
  radio.startListening();
  Serial.printf("sent cmd %02X counter %02X\n", code, nextCounter);
  nextCounter++;
  counterChanged();
  commandsSent++;
}

// Listens for the real remote: learns its identity (when learning) and keeps
// our counter in step with it.
void checkForRemote() {
  if (learning && learnUntilMs && (int32_t)(millis() - learnUntilMs) > 0) {
    learning = false;
    Serial.println("Learning window closed (nothing heard).");
  }

  uint8_t buf[32];
  while (radio.available()) {
    radio.read(buf, PKT_LEN);
    uint16_t c = crc16(buf, 11);
    if (buf[11] != (c >> 8) || buf[12] != (c & 0xFF)) continue;  // not a valid packet

    uint8_t addr[5], data[6];
    for (uint8_t i = 0; i < 5; i++) addr[i] = buf[i] ^ SCRAMBLE[i];
    for (uint8_t i = 0; i < 6; i++) data[i] = bitReverse(buf[5 + i] ^ SCRAMBLE[5 + i]);

    if (learning) {
      memcpy(remoteAddr, addr, 5);
      memcpy(remoteId, data, 4);
      prefs.putBytes("raddr", remoteAddr, 5);
      prefs.putBytes("rid", remoteId, 4);
      remoteKnown = true;
      learning = false;
      lastHeardCounter = -1;
      Serial.println("Learned remote: address " + hexBytes(remoteAddr, 5) + ", ID " + hexBytes(remoteId, 4));
    }

    if (!remoteKnown || memcmp(addr, remoteAddr, 5) != 0 || memcmp(data, remoteId, 4) != 0) continue;

    uint8_t counter = data[4];
    if (counter == lastHeardCounter) continue;  // one of the 6 copies
    lastHeardCounter = counter;
    nextCounter = counter + 1;
    counterChanged();
    Serial.printf("heard remote: cmd %02X counter %02X (synced)\n", data[5], counter);
  }
}

// ---------- Web server ----------

WebServer server(80);

const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Light bar</title>
<style>
body{font-family:system-ui,sans-serif;background:#1b1b1d;color:#eee;margin:0;padding:24px;max-width:420px}
h1{font-size:20px;margin:0 0 16px}
.row{display:flex;gap:10px;margin-bottom:10px}
button{flex:1;padding:18px 0;font-size:17px;border:0;border-radius:10px;background:#333;color:#eee;cursor:pointer;touch-action:none;user-select:none;-webkit-user-select:none}
button:active{background:#555}
.power{background:#5a3b12}
#msg{color:#999;font-size:13px;margin-top:14px;min-height:1em}
#pair{display:none;background:#5a3b12;color:#fff;padding:12px;border-radius:10px;margin-bottom:14px;font-size:14px}
</style></head><body>
<h1>Light bar</h1>
<div id="pair">Not paired yet: press any button on your light bar's remote near the bridge, then reload this page.</div>
<div class="row"><button class="power" data-a="power">Power</button></div>
<div class="row"><button data-a="dimmer" data-hold>Dimmer</button><button data-a="brighter" data-hold>Brighter</button></div>
<div class="row"><button data-a="warmer" data-hold>Warmer</button><button data-a="cooler" data-hold>Cooler</button></div>
<div id="msg">Tap for a small change, hold to keep going.</div>
<script>
const msg=document.getElementById('msg');
fetch('/status').then(r=>r.json()).then(j=>{if(!j.remote_known)document.getElementById('pair').style.display='block'}).catch(()=>{});
let ws=null;
function connect(){
  // Direct: ws://<ip>:81/  Behind an HTTPS reverse proxy: wss://<name>/ws (forward /ws to port 81)
  const url=location.protocol==='https:'?'wss://'+location.host+'/ws':'ws://'+location.hostname+':81/';
  ws=new WebSocket(url);
  ws.onopen=()=>{msg.textContent='Connected. Tap for a small change, hold to keep going.'};
  ws.onmessage=e=>{msg.textContent=e.data};
  ws.onclose=()=>{msg.textContent='Reconnecting...';setTimeout(connect,1000)};
}
connect();
function go(a){
  if(ws&&ws.readyState===1){ws.send(a)}
  else{fetch('/'+a).then(r=>r.json()).then(j=>{msg.textContent=j.queued||j.error}).catch(()=>{msg.textContent='no response'})}
}
let timer=null;
function stop(){if(timer){clearInterval(timer);timer=null}}
document.querySelectorAll('button').forEach(b=>{
  const a=b.dataset.a, hold=b.hasAttribute('data-hold');
  b.addEventListener('pointerdown',e=>{e.preventDefault();stop();go(a);if(hold)timer=setInterval(()=>go(a),200)});
  ['pointerup','pointerleave','pointercancel'].forEach(ev=>b.addEventListener(ev,stop));
  b.addEventListener('contextmenu',e=>e.preventDefault());
});
</script></body></html>)HTML";

const char* NOT_PAIRED_MSG = "not paired yet: press any button on your remote near the bridge";

void sendJson(int code, const String& body) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Connection", "close");
  server.send(code, "application/json", body);
}

// Requests are queued and sent one every STEP_GAP_MS. Opposite requests cancel
// out (brighter then dimmer = nothing), so fast input never builds a backlog.
int pendingPower = 0;
int pendingBright = 0;   // + brighter, - dimmer
int pendingTemp = 0;     // + cooler,   - warmer
uint32_t lastSendMs = 0;

int clampPending(int v) {
  if (v > MAX_PENDING) return MAX_PENDING;
  if (v < -MAX_PENDING) return -MAX_PENDING;
  return v;
}

int cleanSteps(int steps) {
  if (steps < 1) return 1;
  if (steps > MAX_PENDING) return MAX_PENDING;
  return steps;
}

// Adds an action to the queue. Returns false if the name isn't recognized.
bool queueAction(const String& name, int steps) {
  steps = cleanSteps(steps);
  if (name == "power")         { if (pendingPower < 2) pendingPower++; }
  else if (name == "brighter") { pendingBright = clampPending(pendingBright + steps); }
  else if (name == "dimmer")   { pendingBright = clampPending(pendingBright - steps); }
  else if (name == "cooler")   { pendingTemp = clampPending(pendingTemp + steps); }
  else if (name == "warmer")   { pendingTemp = clampPending(pendingTemp - steps); }
  else return false;
  return true;
}

void handleHttpAction(const char* name) {
  if (!remoteKnown) {
    sendJson(409, String("{\"ok\":false,\"error\":\"") + NOT_PAIRED_MSG + "\"}");
    return;
  }
  int steps = server.hasArg("steps") ? server.arg("steps").toInt() : DEFAULT_STEPS;
  queueAction(name, steps);
  int shown = (String(name) == "power") ? 1 : cleanSteps(steps);
  sendJson(200, String("{\"ok\":true,\"queued\":\"") + name + "\",\"steps\":" + String(shown) + "}");
}

// ---------- WebSocket (port 81) ----------

WebSocketsServer ws(81);

// Messages look like "brighter" or "brighter:6".
void onWsEvent(uint8_t client, WStype_t type, uint8_t* payload, size_t length) {
  if (type != WStype_TEXT) return;
  String msg;
  msg.reserve(length);
  for (size_t i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  String name = msg;
  int steps = DEFAULT_STEPS;
  int colon = msg.indexOf(':');
  if (colon > 0) {
    name = msg.substring(0, colon);
    steps = msg.substring(colon + 1).toInt();
  }

  String reply;
  if (!remoteKnown) reply = NOT_PAIRED_MSG;
  else reply = queueAction(name, steps) ? name : ("unknown: " + name);
  ws.sendTXT(client, reply.c_str());
}

void serviceQueue() {
  if (millis() - lastSendMs < STEP_GAP_MS) return;
  if (pendingPower > 0)       { sendCommand(CMD_POWER);    pendingPower--; }
  else if (pendingBright > 0) { sendCommand(CMD_BRIGHTER); pendingBright--; }
  else if (pendingBright < 0) { sendCommand(CMD_DIMMER);   pendingBright++; }
  else if (pendingTemp > 0)   { sendCommand(CMD_COOLER);   pendingTemp--; }
  else if (pendingTemp < 0)   { sendCommand(CMD_WARMER);   pendingTemp++; }
  else return;
  lastSendMs = millis();
}

void handleStatus() {
  String s = "{";
  s += "\"ok\":true";
  s += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
  s += ",\"rssi\":" + String(WiFi.RSSI());
  s += ",\"uptime_s\":" + String(millis() / 1000);
  s += ",\"remote_known\":" + String(remoteKnown ? "true" : "false");
  s += ",\"learning\":" + String(learning ? "true" : "false");
  if (remoteKnown) {
    s += ",\"remote_address\":\"" + hexBytes(remoteAddr, 5) + "\"";
    s += ",\"remote_id\":\"" + hexBytes(remoteId, 4) + "\"";
  }
  s += ",\"pa_level\":" + String(paLevel);
  s += ",\"pa_name\":\"" + String(PA_NAMES[paLevel]) + "\"";
  s += ",\"wifi_sleep\":" + String(wifiSleep ? "true" : "false");
  s += ",\"cpu_mhz\":" + String(getCpuFrequencyMhz());
  s += ",\"radio_ok\":" + String(radio.isChipConnected() ? "true" : "false");
  s += ",\"commands_sent\":" + String(commandsSent);
  s += ",\"tx_failures\":" + String(txFailures);
  s += ",\"next_counter\":" + String(nextCounter);
  s += "}";
  sendJson(200, s);
}

HTTPUpdateServer updater;

void setupServer() {
  server.on("/", []() {
    server.sendHeader("Connection", "close");
    server.send_P(200, "text/html", PAGE);
  });
  server.on("/power",    []() { handleHttpAction("power"); });
  server.on("/brighter", []() { handleHttpAction("brighter"); });
  server.on("/dimmer",   []() { handleHttpAction("dimmer"); });
  server.on("/cooler",   []() { handleHttpAction("cooler"); });
  server.on("/warmer",   []() { handleHttpAction("warmer"); });
  server.on("/status", handleStatus);
  server.on("/pa", []() {
    if (server.hasArg("level")) {
      int lvl = server.arg("level").toInt();
      if (lvl >= 0 && lvl <= 3) {
        paLevel = lvl;
        prefs.putUChar("pa", paLevel);
        applyPaLevel();
      }
    }
    sendJson(200, String("{\"ok\":true,\"pa_level\":") + String(paLevel) + ",\"pa_name\":\"" + PA_NAMES[paLevel] + "\"}");
  });
  server.on("/wifisleep", []() {
    if (server.hasArg("on")) {
      wifiSleep = server.arg("on").toInt() != 0;
      prefs.putBool("wps", wifiSleep);   // not v7.1's "wsleep" key, so v8 starts with power-save off
      applyWifiSleep();
    }
    sendJson(200, String("{\"ok\":true,\"wifi_sleep\":") + (wifiSleep ? "true" : "false") + "}");
  });
  server.on("/learn", []() {
    startLearning();
    sendJson(200, "{\"ok\":true,\"learning\":true,\"message\":\"press any button on your remote near the bridge within 60 seconds\"}");
  });
  updater.setup(&server);   // adds the /update page
  server.onNotFound([]() { sendJson(404, "{\"ok\":false,\"error\":\"not found\"}"); });
  server.begin();

  ws.begin();
  ws.onEvent(onWsEvent);
}

// ---------- Setup / loop ----------

void setup() {
  setCpuFrequencyMhz(CPU_MHZ);
  Serial.begin(115200);
  delay(1000);
  Serial.println();
  Serial.println("=== Light bar bridge ===");

  if (!radio.begin()) {
    Serial.println("FAIL: the ESP32 can't talk to the radio. Check the wiring.");
  }
  radio.setAutoAck(false);
  radio.disableCRC();
  radio.disableDynamicPayloads();
  radio.setPayloadSize(PKT_LEN);
  radio.setAddressWidth(3);
  radio.setDataRate(RF24_1MBPS);
  radio.setChannel(CHANNEL);
  radio.openWritingPipe(XN297_PREAMBLE);
  radio.openReadingPipe(1, XN297_PREAMBLE);
  radio.startListening();
  Serial.println("Radio ready.");

  prefs.begin("lightbar", false);
  loadRemote();
  loadCounter();
  loadPaLevel();

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFiManager wm;
  wm.setConfigPortalTimeout(300);   // give up after 5 minutes, then reboot and retry
  Serial.print("Connecting to Wi-Fi (first run: join \"");
  Serial.print(SETUP_AP_NAME);
  Serial.println("\" from your phone)...");
  if (!wm.autoConnect(SETUP_AP_NAME)) {
    Serial.println("Wi-Fi setup timed out. Restarting.");
    delay(1000);
    ESP.restart();
  }
  wifiSleep = prefs.getBool("wps", false);
  applyWifiSleep();

  Serial.print("Connected. IP address: ");
  Serial.println(WiFi.localIP());

  if (MDNS.begin(HOSTNAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.println("Also reachable as http://lightbar.local/");
  }

  setupServer();
  Serial.println("Ready.");
}

void loop() {
  server.handleClient();
  ws.loop();
  checkForRemote();
  serviceQueue();
  saveCounterIfQuiet();
  delay(1);   // let the CPU idle between passes (less heat)
}
