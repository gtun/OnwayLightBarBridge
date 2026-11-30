// radio_check.ino - Diagnostic: checks the ESP32 can talk to the nRF24L01+,
// then scans all 126 channels so you can see 2.4 GHz activity.
// 1) Confirms the ESP32 can talk to the nRF24L01+ radio module.
// 2) Then scans all 126 radio channels (2400-2525 MHz) over and over,
//    so we can see which channels the light bar remote transmits on.
//
// Wiring (nRF24 adapter board -> ESP32 DevKit):
//   VCC -> VIN (5V)   GND -> GND
//   CE  -> D4         CSN -> D5
//   SCK -> D18        MO  -> D23      MI -> D19      IRQ -> not connected
//
// Needs the "RF24" library by TMRh20 (Arduino Library Manager).

#include <SPI.h>
#include <RF24.h>

const uint8_t PIN_CE  = 4;
const uint8_t PIN_CSN = 5;
// SPI uses the ESP32 defaults: SCK=18, MISO=19, MOSI=23

RF24 radio(PIN_CE, PIN_CSN);

const uint8_t NUM_CHANNELS = 126;
const int SWEEPS_PER_LINE = 30;   // roughly 2 seconds per printed line
uint8_t hits[NUM_CHANNELS];
unsigned int lineCount = 0;

// Prints three rows of digits so each column shows its channel number
// (read top to bottom: hundreds, tens, ones). Channel N = 2400+N MHz.
void printHeader() {
  Serial.println();
  for (uint8_t ch = 0; ch < NUM_CHANNELS; ch++) Serial.print(ch / 100);
  Serial.println();
  for (uint8_t ch = 0; ch < NUM_CHANNELS; ch++) Serial.print((ch / 10) % 10);
  Serial.println();
  for (uint8_t ch = 0; ch < NUM_CHANNELS; ch++) Serial.print(ch % 10);
  Serial.println();
  for (uint8_t ch = 0; ch < NUM_CHANNELS; ch++) Serial.print('-');
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(2000);  // give the Serial Monitor a moment to connect
  Serial.println();
  Serial.println("=== nRF24 radio check ===");

  if (!radio.begin()) {
    Serial.println("FAIL: the ESP32 can't talk to the radio.");
    Serial.println("Check the 7 wires, and that the adapter's VCC goes to VIN/5V (not 3V3).");
    while (true) delay(1000);
  }

  Serial.print("OK: radio found. Chip: ");
  Serial.println(radio.isPVariant() ? "nRF24L01+ (good)"
                                    : "nRF24L01 non-plus (still fine for scanning)");

  radio.setAutoAck(false);
  radio.setDataRate(RF24_1MBPS);
  radio.startListening();
  radio.stopListening();
  radio.flush_rx();

  Serial.println();
  Serial.println("Scanning all channels. Each line is about 2 seconds of listening.");
  Serial.println(".  = nothing heard on that channel");
  Serial.println("1-9 = heard something that many times,  * = 10 or more");
  printHeader();
}

void loop() {
  memset(hits, 0, sizeof(hits));

  for (int sweep = 0; sweep < SWEEPS_PER_LINE; sweep++) {
    for (uint8_t ch = 0; ch < NUM_CHANNELS; ch++) {
      radio.setChannel(ch);
      radio.startListening();
      delayMicroseconds(130);
      radio.stopListening();
      if (radio.testRPD() && hits[ch] < 255) hits[ch]++;
    }
  }

  for (uint8_t ch = 0; ch < NUM_CHANNELS; ch++) {
    uint8_t h = hits[ch];
    char c = (h == 0) ? '.' : (h < 10 ? char('0' + h) : '*');
    Serial.print(c);
  }
  Serial.println();

  lineCount++;
  if (lineCount % 20 == 0) printHeader();
}
