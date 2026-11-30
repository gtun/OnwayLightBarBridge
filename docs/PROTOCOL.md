# ONWAY light bar remote protocol

These notes come from decoding an ONWAY curved monitor light bar's remote (bar label "PCTB-001") with an ESP32 and an nRF24L01+. The protocol matches the Quntis monitor light bar documented by [Lexy1972](https://github.com/Lexy1972/Reverse-Engineer-a-Quntis-Monitor-LED-Bar-Controller).

## Radio

| | |
|---|---|
| Chip in the remote | XN297 (nRF24L01-compatible, Chinese) |
| Frequency | Channel 2 = 2402 MHz |
| Data rate | 1 Mbps, GFSK |
| Preamble | `71 0F 55` |
| Copies | Each packet is sent 6 times |
| Dial | Each click of the dial sends 2 commands |

**Receiving or sending with an nRF24L01+:** use `0x710F55` as a 3-byte address, with CRC and auto-ack disabled and static payloads. The XN297 preamble then acts as the address, and everything after it (the remote's real address, data and CRC) appears as payload bytes.

**Transmit power:** the bar's receiver saturates easily. With a PCB-antenna nRF24L01+, `RF24_PA_MIN` was reliable up to about 1.5 m. `HIGH` and `MAX` caused frequent missed commands, including at close range.

## Packet layout (over the air, after the preamble)

```
byte  0-4   address        (5 bytes, scrambled)
byte  5-10  data           (6 bytes, bit-reversed then scrambled)
byte 11-12  CRC-16         (high byte first)
byte 13     0x50           (always present after the CRC on the real remote)
```

### Scrambling

```
SCRAMBLE = E3 B1 4B EA 85 BC E5 66 0D AE 8C

address byte i (0-4):  air[i]     = addr[i] ^ SCRAMBLE[i]
data byte j (0-5):     air[5 + j] = bitreverse(data[j]) ^ SCRAMBLE[5 + j]
```

### CRC

CRC-16-CCITT (polynomial `0x1021`, initial value `0xB5D2`), computed over the 11 scrambled bytes `air[0..10]`, then XORed with `0x6B24`. The result goes in `air[11]` (high byte) and `air[12]` (low byte).

## Data

```
data = [ID0] [ID1] [ID2] [ID3] [counter] [command]
```

- **Address and ID:** identify the remote. The light bar only obeys the remote it's paired with. Two remotes seen so far share the address `AA 31 01 21 20` but have different IDs (`01 04 CF 31` vs `01 08 BC 31`). The bridge learns both from one press of the user's remote.
- **Counter:** goes up by one per command and wraps at `FF`. The remote keeps its own counter.
- **Command:**

| Code | Remote action | Effect |
|---|---|---|
| `20` | Press center | Power on/off toggle |
| `30` | Dial clockwise | Brighter |
| `38` | Dial counter-clockwise | Dimmer |
| `40` | Rotate body clockwise | Cooler |
| `48` | Rotate body counter-clockwise | Warmer |
| `22` | Double-click center | Probably toggles auto-dimming (ambient light sensor); unverified |

The light bar never transmits, so its state (on/off, level) can't be read back.

## Example

Power toggle, counter `B5`, address `AA 31 01 21 20`, ID `01 08 BC 31`:

```
49 80 4A CB A5 3C F5 5B 81 03 88 59 37 50
```
