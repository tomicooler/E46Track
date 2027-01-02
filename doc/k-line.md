# E46Track K-Line Implementation (DS2 / KWP-over-DS2)

E46Track's K-Line mode communicates with the BMW E46 M3 (**MSS54 DME** + **MK60 DSC**) over the factory OBD2 K-Line without any vehicle wiring modifications. It speaks the same request/response diagnostic protocols used by BMW INPA.

---

## 1. Bus & Physical Layer

- **Serial framing**: Fixed **9,600 baud, 8E1** (1 start + 8 data + 1 even parity + 1 stop = **11 bits/byte** → `872.7 bytes/sec`, **~1.146 ms per byte**).
- **No runtime baud escalation**: Neither MSS54 DME (`0x12`) nor MK60 DSC (`0x29`) supports increasing baud rate during normal live-data diagnostic sessions (higher rates such as `38400` baud exist only inside bootloader/flashing routines).
- **Single-wire half-duplex**: Raw K-Line cables echo every transmitted byte back on RX before the ECU replies. `Facade::dataReceived()` filters TX echoes via `isResponse()`, while `CanAdapterElm` (`DeepObdKline`) sets `KLINEF1_NO_ECHO` (`0x20`) to suppress echoes inside the adapter MCU.
- **OBD2 pinout**:
  - **Pin 7** — Powertrain K-Line (**MSS54 DME**, `0x12`)
  - **Pin 8** — Body / Chassis K-Line (**MK60 DSC**, `0x29`)
  - Standard K+DCAN cables/adapters bridge Pins 7 and 8 together so a single UART can talk to both ECUs. With an unbridged Pin 7 adapter (DME only), set all DSC frequencies to `0` in **Settings → Configuration** (or tap the **DME only (Pin 7)** preset).

---

## 2. Protocol Framing (`App/ds2message.h`)

E46Track's `DS2Message` and `DS2Parser` handle two frame formats on the same bus, both terminated by an 8-bit XOR checksum of all preceding bytes:

1. **DS2 (1-byte address — MSS54 DME `0x12`)**
   ```text
   [ECU (1B)] [TOTAL_LEN (1B)] [PAYLOAD...] [XOR]
   ```
   - `TOTAL_LEN` includes `ECU`, `TOTAL_LEN`, `PAYLOAD`, and `XOR`.
   - Responses begin with `0xA0` as the first payload byte.

2. **KWP-over-DS2 (3-byte header — MK60 DSC `b8 29 f1` → `b8 f1 29`)**
   ```text
   [B8] [DST] [SRC] [DATA_LEN (1B)] [PAYLOAD...] [XOR]
   ```
   - `DATA_LEN` is the payload length only (total frame length is `DATA_LEN + 5`).
   - Requests use header `b8 29 f1`; responses use `b8 f1 29`.

`DS2Parser::parse()` guards against length underflow/overflow and resynchronizes byte-by-byte on checksum mismatch or invalid headers so noise on the K-Line does not stall subsequent frames.

---

## 3. ECU Queries & Wire-Time Breakdown (`App/facade.cpp`)

Requests are **grouped by ECU** (`DME 0x12` then `DSC 0x29`, with `DSC 21 02` offsets first on initial connect) to minimize DME↔DSC protocol switching on bridged Pins 7 & 8:

| Order | Query | ECU | Request | Response | Total Bytes | Wire Time (9600 8E1) | Default Freq | Channels |
|---:|---|---|---:|---:|---:|---:|---:|---|
| 1 | `12 05 0b 03 1f` | DME `0x12` | 5 B | 39 B | 44 B | **50.4 ms** | `1` | Throttle (V), RPM |
| 2 | `12 05 0b 13 0f` | DME `0x12` | 5 B | 94 B | 99 B | **113.4 ms** | `0` (off) | Vehicle speed (km/h) — GPS preferred by default |
| 3 | `b8 29 f1 02 21 02 41` | DSC `0x29` | 7 B | 17 B | 24 B | **27.5 ms** | `20` | DSC offsets / keep-alive (sent first before DSC reads) |
| 4 | `b8 29 f1 03 22 01 f5 b5` | DSC `0x29` | 8 B | 17 B | 25 B | **28.6 ms** | `1` | Steering angle (°) |
| 5 | `b8 29 f1 02 21 06 45` | DSC `0x29` | 7 B | 20 B | 27 B | **30.9 ms** | `1` | Brake pressure (bar), Yaw (°/s), Lat G (g) |

- **3 default active queries combined**: **~110 ms pure wire time** (~9 Hz theoretical limit).
- **Including ECU processing & turnaround (~15–30 ms per request)**: **~160–200 ms per full cycle (~5–6 Hz realistic single-K-Line ceiling)**.
- **Live gauges vs CSV**: QML gauges update immediately on each ECU response via `Model::*Changed`, while `Model::updated()` fires once per completed polling cycle so every CSV row captures a consistent full sample.

---

## 4. Value Extractors (`App/extractors.h`)

- **`SignedTwoByteExtractor`** (MK60 steering angle DID `0x01F5`):
  - 16-bit little-endian **sign-magnitude** (bits `0..14` = magnitude, bit `15` = sign where `0` = left/`+`, `1` = right/`-`), multiplied by `0.045°/LSB`.
- **`SignedTwoStepByteExtractor`** (MSS54 RPM/throttle, MK60 brake/yaw/lat-G):
  - `value = (int8(b0) * 2.56 + uint8(b1) / 100.0) * multiplier + offset`
  - **RPM**: `pos = 1`, `multiplier = 100.0`
  - **Throttle**: `pos = 24`, `multiplier = 0.295`, `offset = 0.75` (maps to `0.75–3.94 V`)
  - **Brake pressure**: `pos = 6`, `multiplier = 1.0` (bar)
  - **Yaw rate**: `pos = 10`, `multiplier = 0.285` (°/s)
  - **Lateral G**: `pos = 12`, `multiplier = 0.1` (g)
- **Speed (`12 05 0b 13 0f`)**: `uint8(data[2])` km/h.

---

## 5. Adapter Framing & Latency Tuning

- **Deep OBD / WiFi K+DCAN (`AdapterFramer::DeepObdKline`)**: Wraps each DS2 request in Ulrich Holeschak's `CanAdapterElm` 10-byte K-Line binary telegram (`00 02 12 C0 21 00 00 3C [len_hi] [len_lo] [payload] [sum8]`). See [doc/adapters.md](adapters.md).
- **Raw K-Line (`AdapterFramer::RawKline`)**: Pass-through bytes for USB K+DCAN cables (`SerialInterface`) or transparent UART bridges (`ser2net` / `socat` / ESP32; see [doc/raw-kline-bridge.md](raw-kline-bridge.md)).
- **Configurable inter-request delay**: Defaults to `20 ms` on Bluetooth (Deep OBD Bluetooth requires `>= 15 ms` for K-Line ECU/adapter bus-idle turnaround; `<= 10 ms` triggers timeouts), `15 ms` on USB serial, and `0 ms` on WiFi; persisted separately per transport and tunable in **Settings → Configuration** (`0–100 ms`).
- **Configurable response timeout**: Defaults to `500 ms` (`100–5000 ms`) with automatic buffer flush and retry.
- **Transport tweaks**:
  - WiFi (`TCPInterface`) enables `TCP_NODELAY` (`QAbstractSocket::LowDelayOption`) to prevent Nagle + Delayed ACK stalls.
  - Linux / Raspberry Pi FTDI USB cables should set `/sys/bus/usb-serial/devices/ttyUSB0/latency_timer` to `1` ms (see `raspberry/latency_fixer.sh`).

---

## 6. Testing Without a Car

Start `TestServer` in its default K-Line DS2 mode on port `35000`:

```bash
cmake -S TestServer -B build-TestServer
cmake --build build-TestServer -j$(nproc)
./build-TestServer/TestServer
```

Then in E46Track, open **Settings → WiFi**, select **`Deep OBD / WiFi K+DCAN`**, enter `127.0.0.1` port `35000`, and tap **Connect**.

---

## 7. Further K-Line Optimization Ideas

If you need faster rates without switching to [PT-CAN](pt-can.md):
- **Dual unbridged K-Line (Pin 7 + Pin 8 concurrently)**: Polling DME and DSC in parallel over two independent UARTs can roughly double the cycle rate to **~10–12 Hz**.
- **Compact MSS54 RAM reads (`0x06`)**: Reading only the specific RAM addresses for RPM/throttle instead of the full 39-byte `0b 03` status block shaves ~25–30 ms off the DME query.
