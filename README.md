# ONWAY Light Bar Bridge

Control an **ONWAY curved monitor light bar** from your computer, phone, or **Elgato Stream Deck**: power, brightness and color temperature, without touching the remote.

An ESP32 board with a cheap 2.4 GHz radio pretends to be the light bar's wireless remote. It joins your Wi-Fi and accepts commands from:

- a **control page** in any browser (save it to your phone's home screen)
- a **Stream Deck plugin** (brightness and color temperature on the Stream Deck + dials)
- simple **HTTP** and **WebSocket** commands, for your own scripts or home automation

Your original remote keeps working alongside it.

> Not affiliated with ONWAY. This works by imitating the remote's radio signal. Use it at your own risk.

---

## Contents

- [Compatibility](#compatibility)
- [Parts list](#parts-list)
- [Build guide](#build-guide)
  1. [Wire the boards](#1-wire-the-boards)
  2. [Set up Arduino IDE](#2-set-up-arduino-ide)
  3. [Upload the firmware](#3-upload-the-firmware)
  4. [Connect it to Wi-Fi](#4-connect-it-to-wi-fi)
  5. [Pair it with your remote](#5-pair-it-with-your-remote)
  6. [Test it](#6-test-it)
  7. [Choose a spot and power source](#7-choose-a-spot-and-power-source)
- [Stream Deck plugin](#stream-deck-plugin)
- [HTTP and WebSocket API](#http-and-websocket-api)
- [Updating the firmware](#updating-the-firmware)
- [Troubleshooting](#troubleshooting)
- [Optional 3D-printed case](#optional-3d-printed-case)
- [How it works](#how-it-works)
- [Repository layout](#repository-layout)
- [Credits](#credits)

---

## Compatibility

Built and tested with the **ONWAY Curved Monitor Light Bar with Wireless Remote** ([Amazon B0BNT41H7F](https://www.amazon.com/dp/B0BNT41H7F)). The label on the bar says **Item: PCTB-001**. Its remote is a puck with a brightness dial on top and a body that rotates for color temperature.

The bar uses the same radio hardware and protocol as the **Quntis** monitor light bar ([see Lexy1972's work](https://github.com/Lexy1972/Reverse-Engineer-a-Quntis-Monitor-LED-Bar-Controller)), so other bars with a similar remote may work too. That hasn't been tested. If you try one, please open an issue and say how it went.

---

## Parts list

Expect to spend roughly **$20–35**, and less if you already have some of the parts. Multipacks are common and cheap.

| Part | Notes |
|---|---|
| **ESP32 dev board** (ESP32-WROOM-32 "DevKit", 30 or 38 pin) | Any classic ESP32 DevKit works. Note its USB port (micro-USB or USB-C) and its USB chip (CP2102 or CH340, printed on the small chip next to the USB port). |
| **nRF24L01+ radio module**, the plain version with the antenna printed on the board | **Not** the version with a screw-on antenna (PA+LNA). It's more powerful, and more power is a problem here (see [step 7](#7-choose-a-spot-and-power-source)). |
| **nRF24L01 socket adapter board** (3.3 V regulator) | A small board with an 8-hole socket for the radio and a labeled pin row. It takes 5 V and gives the radio clean 3.3 V. |
| **Female-to-female jumper wires**, about 10 cm | You need 7. Short is better. |
| **USB cable** that matches your ESP32 | It must carry **data**, not only charge. Charge-only cables are a common reason the computer doesn't see the board. |
| **USB power** for everyday use | A phone charger (1 A or more) or a powered USB hub. Avoid monitor USB ports (see [step 7](#7-choose-a-spot-and-power-source)). |

No soldering is needed.

---

## Build guide

### 1. Wire the boards

1. Push the radio module into the adapter's 8-hole socket. The radio should stick out **away** from the adapter, with its antenna end (the zigzag line) pointing outward.
2. Connect 7 jumper wires from the adapter's labeled pins to the ESP32:

| Adapter pin | ESP32 pin |
|---|---|
| VCC | **VIN** (may be labeled **5V**) |
| GND | **GND** |
| CE | **D4** (GPIO 4) |
| CSN | **D5** (GPIO 5) |
| SCK | **D18** |
| MOSI / MO | **D23** |
| MISO / MI | **D19** |
| IRQ | not connected |

> **VCC must go to VIN (5 V), not 3V3.** The adapter needs 5 V and steps it down itself.
>
> Some boards label pins **IO4** or **G4** instead of **D4**. They're the same pin.

### 2. Set up Arduino IDE

1. **Install the USB driver** if needed. Plug the ESP32 into your computer. On Windows, open **Device Manager → Ports (COM & LPT)**.
   - If you see something like **"Silicon Labs CP210x… (COM3)"** or **"USB-SERIAL CH340 (COM4)"**, you're set. Note the COM number.
   - If it shows under **Other devices** with a yellow **!**, install the driver for your chip: [CP210x](https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers) or [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html).
2. **Install [Arduino IDE 2](https://www.arduino.cc/en/software).**
3. **Add ESP32 support:**
   1. **File → Preferences → Additional boards manager URLs**, add:
      `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   2. Open the **Boards Manager** (second icon in the left sidebar), search for `esp32`, and install **"esp32 by Espressif Systems"**, version **3.x**. Version 4.x hasn't been tested with this project.
4. **Install three libraries** with the **Library Manager** (third icon in the left sidebar). Check the author, since similar names exist:
   - **RF24** by TMRh20
   - **WiFiManager** by tzapu
   - **WebSockets** by Markus Sattler

### 3. Upload the firmware

1. Download this repository (**Code → Download ZIP**) and unzip it.
2. Open **`firmware/lightbar_bridge/lightbar_bridge.ino`** in Arduino IDE.
3. Set:
   - **Tools → Board → esp32 → ESP32 Dev Module**
   - **Tools → Partition Scheme → Minimal SPIFFS (1.9MB APP with OTA)**
   - **Tools → Port →** your COM port
4. Click **Upload** (the right-arrow button). The first compile can take several minutes.
   - If it hangs on `Connecting.....`, **hold the BOOT button** on the ESP32 until the percentages start.
5. Open **Tools → Serial Monitor**, set it to **115200 baud**, and press the **EN** (reset) button. You should see `Radio ready.`
   - If you see `FAIL: the ESP32 can't talk to the radio`, recheck the wiring.

### 4. Connect it to Wi-Fi

The first time it starts, the bridge creates its own Wi-Fi network for setup. Your Wi-Fi password is entered on your phone and stored on the ESP32. It's never in the code.

1. On your phone, join the Wi-Fi network **LightBar-Setup**. If the phone warns there's no internet, choose to stay connected.
2. A setup page should open. If it doesn't, browse to **192.168.4.1**.
3. Tap **Configure WiFi**, choose your home network, enter its password, and tap **Save**.
4. The Serial Monitor shows **`Connected. IP address: 192.168.x.x`**. Note the address.

The ESP32 only supports **2.4 GHz** Wi-Fi. Networks that combine 2.4 and 5 GHz under one name usually work fine.

### 5. Pair it with your remote

Every remote has its own ID, and the light bar only obeys its own remote. The bridge learns that ID by listening to your remote once:

1. Hold your light bar's remote near the bridge.
2. **Press any button** (or turn the dial one click).
3. The Serial Monitor shows **`Learned remote: address …, ID …`**.

The ID is saved, so you only do this once. To pair with a different remote later, open `http://<bridge address>/learn` and press a button on the new remote within 60 seconds.

### 6. Test it

1. Open **`http://<bridge address>/`** in a browser, for example `http://192.168.1.50/`. On many networks, **http://lightbar.local/** also works.
2. Try **Power**, then tap and hold **Brighter / Dimmer** and **Warmer / Cooler**.
3. On a phone, use your browser's **Add to Home Screen** to get an app-like shortcut.

### 7. Choose a spot and power source

**The most important lesson from building this:** the light bar's receiver is easily overwhelmed by a **strong** signal. Counterintuitively, more transmit power makes it **less** reliable.

- The bridge transmits at **MIN** power by default, which worked reliably up to about 1.5 m (5 ft) from the bar.
- If commands get missed at your distance, go up **one** step to LOW: `http://<bridge address>/pa?level=1`. Levels are `0` = MIN, `1` = LOW, `2` = HIGH, `3` = MAX. HIGH and MAX were unreliable in testing. The setting is saved.
- **Don't power it from a monitor's USB port.** Those are often weak or electrically noisy. Use a phone charger (1 A or more), a powered USB hub, or a computer port.
- **Give it a fixed address.** In your router's DHCP settings, reserve the bridge's current IP for it, so bookmarks and the Stream Deck plugin keep working after restarts.

---

## Stream Deck plugin

The plugin adds three actions under a **Light Bar** category:

| Action | Type | What it does |
|---|---|---|
| **Brightness** | Dial (Stream Deck +) | Turn for brighter/dimmer. Press or tap the touch strip for power. |
| **Color Temperature** | Dial (Stream Deck +) | Turn right for cooler, left for warmer. Press or tap for power. |
| **Power** | Key | Toggles the light on/off. |

**Install:** double-click **`stream-deck-plugin/release/com.gtunak.lightbar.streamDeckPlugin`** and click **Install**. Requires Stream Deck app **7.1 or later**.

**Set up:**
1. Drag **Brightness** onto a dial. Optionally drag **Color Temperature** onto the **same** dial to make a Dial Stack, where pressing the dial switches between the two.
2. Click the dial in the Stream Deck app. In the settings panel:
   - **Bridge address:** your bridge's IP (or `lightbar.local`)
   - **Dial sensitivity:** steps per dial click. 2 matches the real remote.
   - Click **Test connection**. It should say **Connected**.

The plugin keeps a single WebSocket connection open to the bridge, reconnects automatically, and falls back to plain HTTP if the connection drops. The touch strip briefly shows what you did ("Brighter", "Cooler"…) or **Offline**.

To build the plugin from source, see [`stream-deck-plugin/`](stream-deck-plugin/): `npm install`, then `npm run build` and `npm run pack`.

---

## HTTP and WebSocket API

All HTTP endpoints are `GET` and return JSON.

| Endpoint | Description |
|---|---|
| `/` | Control page |
| `/power` | Toggle on/off |
| `/brighter`, `/dimmer` | Change brightness. `?steps=N` (default 4; one remote dial click = 2; max 100) |
| `/cooler`, `/warmer` | Change color temperature. `?steps=N` |
| `/status` | Status: IP, Wi-Fi signal, paired remote, transmit power, counters |
| `/pa?level=0..3` | Set transmit power (0 = MIN default, 1 = LOW, 2 = HIGH, 3 = MAX). Saved. |
| `/learn` | Re-learn the remote: press a remote button within 60 seconds |
| `/update` | Upload new firmware from the browser |

Examples:

```sh
curl http://lightbar.local/power
curl "http://lightbar.local/dimmer?steps=20"
```

**WebSocket** on port **81** (`ws://<bridge>:81/`): send text messages like `power`, `brighter`, `dimmer:6`, `cooler:2`. Use this for rapid input such as dials. The ESP32's web server handles one HTTP connection at a time, so many quick HTTP requests can lag, while the WebSocket stays open and responds instantly.

Commands are queued and sent about every 40 ms. Opposite commands cancel out, so `brighter` followed by `dimmer` sends nothing.

---

## Updating the firmware

You don't need USB after the first upload:

1. In Arduino IDE, open the new `.ino` and click **Sketch → Export Compiled Binary**.
2. Open **`http://<bridge address>/update`**, choose **`lightbar_bridge.ino.bin`** from the sketch's `build/esp32.esp32.esp32/` folder (not the `merged` or `bootloader` file), and click **Update**.

Your Wi-Fi, paired remote and power setting are kept.

---

## Troubleshooting

| Symptom | Things to check |
|---|---|
| Computer doesn't see the ESP32 | Use a **data** USB cable. Install the CP210x or CH340 driver. |
| Upload stuck on `Connecting.....` | Hold **BOOT** until the upload starts. |
| `FAIL: the ESP32 can't talk to the radio` | Recheck all 7 wires. Make sure VCC goes to **VIN/5V**, not 3V3. Make sure the radio is fully seated in the adapter. |
| `BLEDevice.h` or other library errors | Use **esp32 core 3.x**, not 4.x. Check the three libraries are installed. |
| Page loads but the light doesn't react | Check `/status`: `remote_known` should be `true` (if not, do [step 5](#5-pair-it-with-your-remote)). Then **lower the transmit power** with `/pa?level=0`. Move the bridge off any monitor USB port. |
| Works sometimes, misses sometimes | Almost always **too much transmit power** or a poor power source. Use MIN (or LOW if far away) and a phone charger. |
| `lightbar.local` doesn't load | Some networks and phones don't support `.local` names. Use the IP address instead. |
| Controls lag or pile up when clicking fast | Use the control page or the Stream Deck plugin (both use the WebSocket) rather than rapid HTTP requests. |

The Serial Monitor (115200 baud) logs every command sent (`sent cmd 20 counter 1A`) and every time it hears your real remote, which helps with diagnosing.

**Diagnostic sketches** in [`tools/`](tools/):

- `radio_check`: confirms the radio is wired correctly and shows 2.4 GHz activity per channel.
- `xn297_finder`: finds which channel your remote transmits on. Use it if your light bar isn't on channel 2.
- `remote_decoder`: prints every packet your remote sends, with its address, ID and command codes.

---

## Optional 3D-printed case

[`case/`](case/) has an OpenSCAD model and STLs for a small open box with a press-fit lid (59 × 59 × 35 mm, flat back for mounting with Command strips):

- `lightbar_case_case.stl`, `lightbar_case_lid.stl`: print as loaded, no supports, 0.2 mm layers. Printed in PETG on a Prusa MINI.
- `lightbar_case.scad`: every dimension is a variable at the top, if your boards differ.

**Known issues:** the corner guides that are meant to hold the boards are too short and loose to grip them. The boards sit loose in the case, held in place by the lid and wires, which works fine. If you tape boards down, keep tape off the radio's antenna end and the ESP32's antenna area.

---

## How it works

The light bar's remote uses an **XN297** radio chip, a close relative of Nordic's nRF24L01. An nRF24L01+ can imitate it:

- **Radio:** channel 2 (2402 MHz), 1 Mbps. The XN297 preamble `71 0F 55` is used as the nRF24's 3-byte address, with CRC and auto-ack turned off.
- **Packet:** a 5-byte address, then 6 data bytes `[ID ID ID ID] [counter] [command]`, a 2-byte CRC, and a trailing `0x50`. Bytes are scrambled XN297-style.
- **Commands:** `20` power, `30` brighter, `38` dimmer, `40` cooler, `48` warmer.
- **Counter:** goes up by one with every command. The bridge follows the real remote's counter whenever it hears it, and saves its own counter so restarts don't send it backward.

Full details are in [`docs/PROTOCOL.md`](docs/PROTOCOL.md).

---

## Repository layout

```
firmware/lightbar_bridge/   The bridge firmware (this is what you upload)
stream-deck-plugin/         Stream Deck plugin source; prebuilt installer in release/
tools/                      Diagnostic sketches (radio check, channel finder, decoder)
case/                       Optional 3D-printed case (OpenSCAD + STL)
docs/PROTOCOL.md            Radio protocol details
```

---

## Security

The bridge has **no login**. Anyone on your local network can control the light and upload firmware through `/update`. Keep it on a trusted home network, and don't expose it to the internet (no port forwarding).

---

## Credits

- [Lexy1972's Quntis light bar reverse-engineering](https://github.com/Lexy1972/Reverse-Engineer-a-Quntis-Monitor-LED-Bar-Controller), which identified the XN297 radio and the command codes.
- The XN297 scrambling and CRC approach from the DeviationTX and DIY-Multiprotocol RC projects.
- Libraries: [RF24](https://github.com/nRF24/RF24), [WiFiManager](https://github.com/tzapu/WiFiManager), [arduinoWebSockets](https://github.com/Links2004/arduinoWebSockets), [Elgato Stream Deck SDK](https://github.com/elgatosf/streamdeck).
- Built by Gary Tunak with help from Claude (Anthropic).

## License

[MIT](LICENSE)
