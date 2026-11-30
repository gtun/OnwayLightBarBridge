// remote_decoder.ino - Diagnostic: listens on channel 2 (2402 MHz, 1 Mbps),
// unscrambles each packet from an XN297 remote, and prints it. Shows your
// remote's address and ID, and how many copies of each packet arrive.
// It walks you through each control one at a time so you can see which
// command code each control sends.
// Same wiring as the bridge. Needs the "RF24" library by TMRh20.

#include <SPI.h>
#include <RF24.h>

const uint8_t PIN_CE  = 4;
const uint8_t PIN_CSN = 5;
RF24 radio(PIN_CE, PIN_CSN);

const uint8_t CHANNEL = 2;
const uint8_t ADDR_LEN = 5;
const uint8_t DATA_LEN = 8;     // decoded bytes shown after the address
const uint8_t CMP_LEN = 13;     // bytes compared to spot copies of one packet
const uint16_t BURST_GAP_MS = 40;

// XN297 scrambling sequence: each over-the-air byte is XORed with this.
const uint8_t SCRAMBLE[] = {
  0xE3, 0xB1, 0x4B, 0xEA, 0x85, 0xBC, 0xE5, 0x66, 0x0D, 0xAE, 0x8C, 0x88,
  0x12, 0x69, 0xEE, 0x1F, 0xC7, 0x62, 0x97, 0xD5, 0x0B, 0x79, 0xCA, 0xCC,
  0x1B, 0x5D, 0x19, 0x10, 0x24, 0xD3, 0xDC, 0x3F
};

const char* STEPS[] = {
  "Press the CENTER button once (light turns off)",
  "Press the CENTER button once more (light turns back on)",
  "Turn the BRIGHTNESS dial CLOCKWISE 3 clicks, slowly",
  "Turn the BRIGHTNESS dial COUNTER-CLOCKWISE 3 clicks, slowly",
  "Turn the TEMPERATURE (outer body) CLOCKWISE 3 clicks, slowly",
  "Turn the TEMPERATURE (outer body) COUNTER-CLOCKWISE 3 clicks, slowly",
  "DOUBLE-CLICK the center button (auto-dimming)",
  "DOUBLE-CLICK the center button again"
};
const uint8_t NUM_STEPS = sizeof(STEPS) / sizeof(STEPS[0]);
uint8_t step = 0;

uint8_t cur[32];
uint8_t curCopies = 0;
uint32_t lastPacketMs = 0;
uint16_t packetNum = 0;

uint8_t bitReverse(uint8_t b) {
  b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
  b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
  b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
  return b;
}

void printByte(uint8_t b) {
  if (b < 16) Serial.print('0');
  Serial.print(b, HEX);
  Serial.print(' ');
}

void finishBurst() {
  if (curCopies == 0) return;
  packetNum++;

  Serial.print("  #");
  Serial.print(packetNum);
  Serial.print("  addr ");
  for (uint8_t i = 0; i < ADDR_LEN; i++) printByte(cur[i] ^ SCRAMBLE[i]);
  Serial.print("| data ");
  for (uint8_t i = 0; i < DATA_LEN; i++) {
    uint8_t j = ADDR_LEN + i;
    printByte(bitReverse(cur[j] ^ SCRAMBLE[j]));
  }
  Serial.print("| raw ");
  for (uint8_t i = 0; i < 16; i++) printByte(cur[i]);
  Serial.print("| x");
  Serial.println(curCopies);

  curCopies = 0;
}

void showStep() {
  Serial.println();
  if (step < NUM_STEPS) {
    Serial.print("=== STEP ");
    Serial.print(step + 1);
    Serial.print(" of ");
    Serial.print(NUM_STEPS);
    Serial.print(": ");
    Serial.print(STEPS[step]);
    Serial.println(", then press Enter ===");
  } else {
    Serial.println("=== ALL DONE. Copy everything and send it over. ===");
    Serial.println("(Packets will keep printing if you use the remote.)");
  }
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println();
  Serial.println("=== Remote decoder ===");

  if (!radio.begin()) {
    Serial.println("FAIL: the ESP32 can't talk to the radio. Check the wiring.");
    while (true) delay(1000);
  }

  radio.setAutoAck(false);
  radio.disableCRC();
  radio.disableDynamicPayloads();
  radio.setPayloadSize(32);
  radio.setAddressWidth(3);
  radio.setDataRate(RF24_1MBPS);
  radio.setChannel(CHANNEL);
  radio.openReadingPipe(0, 0x710F55LL);
  radio.startListening();

  Serial.println("Listening on channel 2 at 1 Mbps.");
  Serial.println("Hold the remote about 6 inches from the radio's antenna.");
  Serial.println("Do each step, wait a second, then click the message box and press Enter.");
  showStep();
}

void loop() {
  uint8_t buf[32];
  while (radio.available()) {
    radio.read(buf, 32);
    if (curCopies > 0 && memcmp(buf, cur, CMP_LEN) == 0) {
      if (curCopies < 255) curCopies++;
    } else {
      finishBurst();
      memcpy(cur, buf, 32);
      curCopies = 1;
    }
    lastPacketMs = millis();
  }

  if (curCopies > 0 && millis() - lastPacketMs > BURST_GAP_MS) {
    finishBurst();
  }

  if (Serial.available()) {
    delay(50);
    while (Serial.available()) Serial.read();
    finishBurst();
    if (step < NUM_STEPS) step++;
    showStep();
  }
}
