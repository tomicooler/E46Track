# E46Track Latency Analysis & Roadmap

This document summarizes the hard protocol speed limits of the BMW E46 M3 diagnostic bus (DS2 / KWP-over-DS2 on K-Line), the software bottlenecks currently present in E46Track, and concrete next steps—including upcoming Bluetooth OBD dongle support.

## 1. Hard Protocol Limit: DS2 on K-Line

- **Line speed**: Fixed at **9,600 baud, 8E1** (1 start + 8 data + 1 even parity + 1 stop = **11 bits/byte**).
- **Raw wire throughput**: `9600 / 11 = 872.7 bytes/sec` (**~1.146 ms per byte**).
- **No dynamic baud-rate escalation**: Neither MSS54 DME (`0x12`, DS2) nor MK60 DSC (`b8 29 f1`, KWP-over-DS2) supports switching to a higher baud rate during normal live-data diagnostic sessions. (Higher rates like `38400` baud exist only inside factory bootloader/flashing routines.)
- **Half-duplex echo**: K-Line is single-wire half-duplex, so every transmitted request is echoed back on RX before the ECU replies.

### Wire-Time Breakdown for Current Queries (`App/facade.cpp`)

| Query | ECU | Request | Response | Total Bytes | Wire Time (9600 8E1) | Default Freq |
|---|---|---:|---:|---:|---:|---:|
| Throttle + RPM (`12 05 0b 03 1f`) | DME `0x12` | 5 B | 39 B | 44 B | **50.4 ms** | 1 |
| Steering angle (`b8 29 f1 03 22 01 f5 b5`) | DSC `0x29` | 8 B | 17 B | 25 B | **28.6 ms** | 1 |
| Brake / Yaw / LatG (`b8 29 f1 02 21 06 45`) | DSC `0x29` | 7 B | 20 B | 27 B | **30.9 ms** | 1 |
| DSC Offsets / keep-alive (`b8 29 f1 02 21 02 41`) | DSC `0x29` | 7 B | 17 B | 24 B | **27.5 ms** | 20 |
| Speed (`12 05 0b 13 0f`) | DME `0x12` | 5 B | 94 B | 99 B | **113.4 ms** | 0 (off) |

- **3 default active queries combined**: **~110 ms pure wire time** (~9 Hz theoretical ceiling).
- **With ECU processing/turnaround (~15–30 ms per request)**: **~160–200 ms per full cycle (~5–6 Hz realistic single-K-Line ceiling)**.
- **Current observed rate** (`README.md` / `replaymodel.cpp`): **~400–500 ms per full cycle (~2 Hz)** (~150 ms per query, ~250 ms for Speed). E46Track is currently leaving **~2–2.5× speed** on the table.

---

## 2. Software Bottlenecks Fixed (No Hardware Changes)

### 2.1 Configurable Inter-Request Delay (`App/Store.qml`, `App/Configuration.qml`) — Done
- Previously `facade.setDelay(40)` slept **40 ms after every response** on serial (**120 ms/cycle** wasted across 3 queries).
- Serial default is now **10 ms** (WiFi stays **0 ms**), persisted separately in `Settings` (`serialDelay` / `wifiDelay`), and tunable live in **Configuration** (`0–100 ms`).

### 2.2 `TCP_NODELAY` on WiFi (`App/tcpinterface.cpp`) — Done
- `QTcpSocket` now enables `QAbstractSocket::LowDelayOption` (`TCP_NODELAY`) on connect, eliminating Nagle + Delayed ACK stalls (**40–200 ms per round-trip**) on small ~15–40 byte frames.

### 2.3 Response Timeout & Parser Resync (`App/facade.cpp`, `App/ds2message.h`) — Done
- Default response timeout lowered from **5,000 ms** to **500 ms** and exposed in **Configuration** (`100–5000 ms`, persisted in `Settings`).
- `DS2Parser::parse()` now guards against length underflow/overflow and resynchronizes byte-by-byte on checksum mismatch or invalid framing instead of swallowing subsequent valid frames.

### 2.4 Request Scheduling & Payload Efficiency (`App/facade.cpp`) — Done
- **ECU interleaving**: Requesters are ordered `DSC Steering -> DME Throttle/RPM -> DSC Brake/Yaw/LatG -> DME Speed (off by default) -> DSC Offsets (1/20)` so DME and DSC alternate instead of hitting one ECU back-to-back.
- **Speed query**: `12 05 0b 13 0f` transfers **94 bytes (~113 ms)** and remains disabled by default (`speedFrequency = 0`) because GPS speed is preferred when available.
- **Live gauges vs CSV cadence**: QML gauges update immediately on every individual ECU response via `Model::*Changed`, while `Model::updated()` fires once per complete cycle so each CSV row captures a full consistent frame.
- **USB FTDI latency timer**: Keep setting `/sys/bus/usb-serial/devices/ttyUSB0/latency_timer` to `1` ms on Linux/Raspberry Pi (default 16 ms adds up to 16 ms per RX chunk).

---

## 3. Hardware & Protocol Upgrades (Beyond ~5–6 Hz)

1. **Dual K-Line (Parallel Pin 7 + Pin 8) — ~10–12 Hz (Pure OBD2, No Car Mods)**
   - On the E46 OBD2 port, **MSS54 DME is on Pin 7** and **MK60 DSC is on Pin 8** (standard K+DCAN cables bridge Pins 7 and 8 together).
   - Using two unbridged K-Line interfaces lets E46Track poll DME (~50 ms + ECU time) and DSC (~60 ms + ECU time) **concurrently**, roughly doubling the full-frame update rate.
2. **Compact MSS54 RAM Reads (`0x06`)**
   - Reading only the needed DME RAM addresses instead of the 39-byte `0b 03` status block can shave ~25–30 ms off the DME leg.
3. **PT-CAN Bus (500 kbps) — 50–100 Hz**
   - RPM, throttle, wheel speeds (`0x1F0`), steering angle (`0x1F5`), yaw rate, lateral G, and brake pressure are natively broadcast on E46 PT-CAN every 10–20 ms.
   - Requires tapping PT-CAN wires (E46 does not expose PT-CAN on the OBD2 port).

---

## 4. Planned: Bluetooth OBD Dongle Support

Adding Bluetooth support enables wireless telemetry on Android (and Linux/Raspberry Pi) without disabling mobile data for an ad-hoc WiFi OBD hotspot and without WiFi power-save latency spikes.

### Hardware Compatibility Caveat (Important for E46 DS2)
- **Generic ELM327 Bluetooth dongles** generally **do not** natively speak BMW DS2 (`9600 baud, 8E1`, raw `12 ...` / `b8 29 f1 ...` framing with XOR checksum). Standard ELM327 firmware expects ISO 9141-2 / KWP2000 at 10,400 baud `8N1`.
- **Adapters that DO work well for E46 DS2**:
  - **Deep OBD / Ulrich Holeschak firmware-flashed Bluetooth K-Line adapters** (specifically built for BMW DS2/KWP over K-Line, low latency, supports Pin 7/8 bridging).
  - **Raw Bluetooth-to-K-Line bridges** (e.g., ESP32 / HC-05 + L9637D/SI9241 K-Line transceiver configured at `9600 8E1` over Classic BT SPP or BLE UART).
  - **STN11xx / STN21xx / UniCarScan / BimmerGeeks ProTool-style adapters** if configured into raw K-Line / BMW mode (adapter-specific AT setup).

### Planned Implementation Architecture (Qt 6)
- **Qt module**: `Qt6::Bluetooth` (`qt6-connectivity` on Arch Linux; `Qt6::Bluetooth` in Qt 6 Android kit).
- **Transport abstraction**: Introduce a common transport interface (or matching signal/slot contract) alongside `SerialInterface` and `TCPInterface`:
  - **Classic Bluetooth SPP (`QBluetoothSocket` / RFCOMM)** for low-latency streaming adapters (typically ~5–15 ms RTT overhead, lower jitter than WiFi on phones).
  - **BLE GATT (`QLowEnergyController`)** for modern BLE UART / OBD adapters (watch BLE connection interval — request high-priority connection parameters on Android to keep interval near 7.5–15 ms instead of 30–50 ms).
- **Android 12+ (API 31+) permissions**:
  - Manifest: `BLUETOOTH_SCAN` (with `usesPermissionFlags="neverForLocation"` if not using BT for location) and `BLUETOOTH_CONNECT`.
  - Runtime: `QBluetoothPermission` via Qt 6's `QCoreApplication::requestPermission()` API (matching `Location` in `App/location.cpp`).
- **Framing**: Support both raw DS2 stream mode (same as `SerialInterface`) and optional adapter-framed protocols (Deep OBD / WiFi-style / AT-init) selectable per adapter profile.
