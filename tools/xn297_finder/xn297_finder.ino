// xn297_finder.ino - Diagnostic: finds which channel/speed an XN297-based remote uses.
//
// Many cheap 2.4 GHz remotes (including the Quntis light bar's) use an XN297
// chip, a Chinese cousin of the nRF24. Its packets start with a fixed
// 3-byte preamble, 71 0F 55, which the earlier finder couldn't lock onto.
// This version listens specifically for that preamble, so the only thing it
// should hear is XN297-style remotes.
//
// Same two passes as before:
//   A) "quiet" pass  - remote untouched
//   B) "remote" pass - you keep turning the brightness dial
//
// Same wiring as the bridge. Needs the "RF24" library by TMRh20.

#include <SPI.h>
#include <RF24.h>

const uint8_t PIN_CE  = 4;
const uint8_t PIN_CSN = 5;
RF24 radio(PIN_CE, PIN_CSN);

const uint8_t NUM_CH = 126;
const uint8_t NUM_RATES = 3;
const rf24_datarate_e RATES[NUM_RATES] = { RF24_1MBPS, RF24_250KBPS, RF24_2MBPS };
const char* RATE_NAMES[NUM_RATES] = { "1 Mbps", "250 kbps", "2 Mbps" };

const uint16_t DWELL_MS = 100;  // time spent listening on each channel/speed
const uint8_t CMP_LEN   = 8;    // bytes compared when looking for repeats
const uint8_t HIST      = 16;   // recent packets remembered per channel

struct Result {
  uint16_t packets;
  uint16_t repeats;
  bool hasSample;
  bool sampleIsRepeat;
  uint8_t sample[32];
};

Result quietPass[NUM_RATES][NUM_CH];
Result remotePass[NUM_RATES][NUM_CH];

void printHex(const uint8_t* b, uint8_t n) {
  for (uint8_t i = 0; i < n; i++) {
    if (b[i] < 16) Serial.print('0');
    Serial.print(b[i], HEX);
    Serial.print(' ');
  }
}

bool isNoise(const uint8_t* b) {
  for (uint8_t i = 1; i < CMP_LEN; i++) {
    if (b[i] != b[0]) return false;
  }
  return true;
}

void waitForEnter() {
  while (Serial.available()) Serial.read();
  while (!Serial.available()) delay(10);
  delay(50);
  while (Serial.available()) Serial.read();
}

void listenOn(uint8_t r, uint8_t ch, Result& res) {
  uint8_t hist[HIST][CMP_LEN];
  uint8_t histCount = 0, histNext = 0;
  uint8_t buf[32];

  res.packets = 0;
  res.repeats = 0;
  res.hasSample = false;
  res.sampleIsRepeat = false;

  radio.stopListening();
  radio.setDataRate(RATES[r]);
  radio.setChannel(ch);
  radio.flush_rx();
  radio.startListening();

  uint32_t start = millis();
  while (millis() - start < DWELL_MS) {
    while (radio.available()) {
      radio.read(buf, 32);
      if (isNoise(buf)) continue;
      if (res.packets < 65535) res.packets++;

      bool seen = false;
      for (uint8_t i = 0; i < histCount; i++) {
        if (memcmp(hist[i], buf, CMP_LEN) == 0) { seen = true; break; }
      }

      if (seen) {
        if (res.repeats < 65535) res.repeats++;
        if (!res.sampleIsRepeat) {
          memcpy(res.sample, buf, 32);
          res.hasSample = true;
          res.sampleIsRepeat = true;
        }
      } else {
        if (!res.hasSample) {
          memcpy(res.sample, buf, 32);
          res.hasSample = true;
        }
        memcpy(hist[histNext], buf, CMP_LEN);
        histNext = (histNext + 1) % HIST;
        if (histCount < HIST) histCount++;
      }
    }
  }
}

void sweep(Result table[][NUM_CH]) {
  for (uint8_t r = 0; r < NUM_RATES; r++) {
    Serial.print("  ");
    Serial.print(RATE_NAMES[r]);
    Serial.print(": ");
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
      listenOn(r, ch, table[r][ch]);
      if (ch % 10 == 9) Serial.print('.');
    }
    Serial.println(" done");
  }
}

void printTotals(const char* label, Result table[][NUM_CH]) {
  Serial.print(label);
  for (uint8_t r = 0; r < NUM_RATES; r++) {
    uint32_t p = 0, rep = 0;
    for (uint8_t ch = 0; ch < NUM_CH; ch++) {
      p += table[r][ch].packets;
      rep += table[r][ch].repeats;
    }
    Serial.print("  ");
    Serial.print(RATE_NAMES[r]);
    Serial.print(": ");
    Serial.print(p);
    Serial.print(" pkts/");
    Serial.print(rep);
    Serial.print(" rpt");
  }
  Serial.println();
}

void printResults() {
  Serial.println();
  Serial.println("========== RESULTS ==========");
  printTotals("Quiet pass totals: ", quietPass);
  printTotals("Remote pass totals:", remotePass);
  Serial.println();
  Serial.println("Channels with XN297-style packets during the REMOTE pass (channel N = 2400+N MHz):");
  Serial.println();

  bool used[NUM_RATES][NUM_CH] = {};
  int found = 0;

  for (int rank = 0; rank < 12; rank++) {
    int bestR = -1, bestCh = -1, bestScore = 0;
    for (uint8_t r = 0; r < NUM_RATES; r++) {
      for (uint8_t ch = 0; ch < NUM_CH; ch++) {
        if (used[r][ch]) continue;
        const Result& a = remotePass[r][ch];
        const Result& q = quietPass[r][ch];
        int score = (int(a.packets) - int(q.packets)) + 3 * (int(a.repeats) - int(q.repeats));
        if (a.packets >= 1 && score > bestScore) {
          bestScore = score;
          bestR = r;
          bestCh = ch;
        }
      }
    }
    if (bestR < 0) break;
    used[bestR][bestCh] = true;
    found++;

    const Result& a = remotePass[bestR][bestCh];
    const Result& q = quietPass[bestR][bestCh];
    Serial.print("#");
    Serial.print(rank + 1);
    Serial.print("  ch ");
    Serial.print(bestCh);
    Serial.print(" @ ");
    Serial.print(RATE_NAMES[bestR]);
    Serial.print("   remote: ");
    Serial.print(a.packets);
    Serial.print(" pkts/");
    Serial.print(a.repeats);
    Serial.print(" rpt   quiet: ");
    Serial.print(q.packets);
    Serial.print(" pkts/");
    Serial.print(q.repeats);
    Serial.println(" rpt");
    if (a.hasSample) {
      Serial.print(a.sampleIsRepeat ? "    repeated: " : "    sample:   ");
      printHex(a.sample, 32);
      Serial.println();
    }
  }

  if (found == 0) {
    Serial.println("Nothing XN297-style showed up.");
  }
  Serial.println("=============================");
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println();
  Serial.println("=== XN297 finder ===");

  if (!radio.begin()) {
    Serial.println("FAIL: the ESP32 can't talk to the radio. Check the wiring.");
    while (true) delay(1000);
  }

  // Listen for the XN297 preamble 71 0F 55 as a 3-byte "address".
  // Everything after it (the remote's own address and data) lands in the
  // payload, still scrambled, which is fine for spotting repeats.
  radio.setAutoAck(false);
  radio.disableCRC();
  radio.disableDynamicPayloads();
  radio.setPayloadSize(32);
  radio.setAddressWidth(3);
  radio.openReadingPipe(0, 0x710F55LL);
  radio.startListening();

  Serial.println("Radio ready.");
}

void loop() {
  Serial.println();
  Serial.println("STEP A - QUIET PASS (about 40 seconds)");
  Serial.println("Put the remote down and don't touch it.");
  Serial.println(">> Click the message box at the top, then press Enter to start.");
  waitForEnter();
  sweep(quietPass);

  Serial.println();
  Serial.println("STEP B - REMOTE PASS (about 40 seconds)");
  Serial.println("Hold the remote about 6 inches from the radio's antenna.");
  Serial.println(">> Press Enter, then KEEP TURNING THE BRIGHTNESS DIAL until all three say done.");
  waitForEnter();
  sweep(remotePass);

  printResults();

  Serial.println();
  Serial.println("Press Enter to run both passes again.");
  waitForEnter();
}
