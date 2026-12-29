# E46Track PT-CAN Implementation (500 kbps)

E46Track's PT-CAN mode passively monitors the BMW E46 M3's **500 kbps Powertrain CAN bus (PT-CAN)** using an **STN11xx / STN21xx** OBD adapter (such as **OBDLink LX**). Unlike K-Line DS2 polling (~2–6 Hz), PT-CAN broadcasts live telemetry at **50–100 Hz** with negligible latency (~10 ms between DME frames).

---

## 1. Vehicle Hardware Requirement: PT-CAN on OBD2 Pins 6 & 14

The E46 M3 does **not** wire PT-CAN to the interior OBD2 port from the factory (Pins 6 and 14 are empty). To use PT-CAN mode:

- Tap the twisted PT-CAN pair (typically behind the instrument cluster, DSC, or DME harness) and route:
  - **PT-CAN High (`CAN_H`) → OBD2 Pin 6**
  - **PT-CAN Low (`CAN_L`) → OBD2 Pin 14**
- Adding a quick-disconnect plug inline is recommended so the car can be returned to stock OBD2 wiring in seconds.
- This modification does **not** interfere with K-Line DS2 (`Deep OBD` or USB K+DCAN on Pins 7 & 8).

---

## 2. Supported Adapters

| Adapter | Chip | Transport | Notes |
|---|---|---|---|
| **OBDLink LX** | STN1151 | Classic Bluetooth SPP | **Recommended** for Android & Linux; fast 500 kbps HS-CAN with hardware `STFAP` pass filters |
| **OBDLink MX / MX+** | STN1151 / STN2120 | Classic Bluetooth SPP | Same STN protocol as LX |
| **OBDLink SX / EX** | STN1130 / STN2230 | USB Serial | Uses same STN command set |
| **OBDLink MX WiFi / STN WiFi** | STN11xx | WiFi TCP | Select **`PT-CAN (OBDLink / STN)`** on WiFi page |
| **Generic ELM327 clones** | PIC/clone | — | **Not supported** — lack `STFCP`/`STFAP` hardware CAN filters and typically drop frames (`BUFFER FULL`) on a 500 kbps bus |
| **Deep OBD (`CanAdapterElm`)** | PIC18F25K80 | Bluetooth / WiFi | Stock firmware is built for ISO-TP diagnostic CAN (`0x6F1` → `0x6xx`), not passive raw PT-CAN sniffing; use K-Line mode with Deep OBD |

---

## 3. STN11xx / OBDLink Protocol (`App/stncanprotocol.{h,cpp}`)

When connecting with protocol **`PT-CAN (OBDLink / STN)`**, `StnCanProtocol` runs an AT/ST handshake advancing on each `>` prompt:

```text
ATWS                 # fast warm reset (also exits any stale STM session)
ATE0                 # echo off
ATL0                 # linefeeds off
ATS0                 # spaces off (cuts Bluetooth bandwidth by ~33%)
ATH1                 # prepend 3-hex-char 11-bit CAN ID header
ATCAF0               # disable ISO-TP auto-formatting (raw CAN bytes)
ATSP6                # ISO 15765-4 CAN (11-bit, 500 kbps)
STFCP                # clear existing STN pass filters
STFAP 316,7FF        # pass filter: DME1 (RPM)
STFAP 329,7FF        # pass filter: DME2 (Throttle)
STFAP 1F0,7FF        # pass filter: MK60 (4 wheel speeds)
STFAP 1F5,7FF        # pass filter: LWS (Steering angle)
STM                  # start passive filtered CAN monitor
```

### Error Handling & Recovery
- **Non-STN adapter detection**: If the adapter replies `?` to `STFCP` / `STFAP`, E46Track stops initialization and shows an error dialog explaining that an STN11xx/STN21xx adapter is required.
- **Transient `BUFFER FULL` recovery**: If `STM` exits unexpectedly and prints `>`, `StnCanProtocol` automatically re-issues `STM\r` to resume streaming.
- **Clean disconnect**: Before closing the Bluetooth or TCP socket, E46Track transmits `\r` so the OBDLink exits `STM` cleanly (`STOPPED`).

---

## 4. E46 M3 PT-CAN Signal Decoding (`App/e46candecoder.h`)

All multi-byte values on E46 M3 PT-CAN are **little-endian (Intel)** unless noted:

| CAN ID | Source | Rate | Bytes | Decoding Formula | Notes |
|---|---|---:|---|---|---|
| **`0x316`** | MSS54 DME1 | ~100 Hz | Bytes `2..3` (uint16 LE) | `rpm = ((b3 << 8) \| b2) / 6.4` | Also drives the live header latency indicator (~10 ms) |
| **`0x329`** | MSS54 DME2 | ~100 Hz | Byte `5` (uint8) | `pct = clamp(b5 / 254.0, 0, 1)` → `volts = 0.75 + pct * (3.94 - 0.75)` | Mapped to E46Track's `0.75–3.94 V` throttle scale so Dashboard, CSV, and Replay stay identical across K-Line and PT-CAN |
| **`0x1F0`** | MK60 ABS/DSC | 50–100 Hz | FL: `b0 \| ((b1 & 0x0F) << 8)`<br>FR: `b2 \| ((b3 & 0x0F) << 8)` | `kmh = ((flRaw / 16.0) + (frRaw / 16.0)) / 2.0` | **Averages the two non-driven front wheels** so RWD rear wheelspin does not skew vehicle speed |
| **`0x1F5`** | LWS Steering | 50–100 Hz | Bytes `0..1` (15-bit mag + bit 15 sign LE) | `deg = (raw & 0x7FFF) * (bit15 ? -1 : 1) * 0.045` | Identical sign-magnitude encoding to MK60 DS2 DID `0x01F5` (left `+`, right `-`) |

> **Calibration tip**: When testing on your car for the first time, check that turning the steering wheel **left** produces a positive angle (matching the wheel graphic on the Dashboard) and that full throttle fills the throttle pedal bar to 100%.

---

## 5. 50 Hz CSV Pacing, GPS Speed Precedence & Dashboard Widgets (`App/facade.cpp`)

- **Live gauges**: Every decoded CAN frame updates `Model` immediately (50–100 Hz).
- **CSV logging (`DataLogger`)**: Emitting `Model::updated()` on every individual CAN frame would write ~300–400 redundant rows/sec. Instead, `Facade` runs a **50 Hz (`20 ms`) snapshot timer** that emits `Model::updated()` whenever at least one CAN frame arrived during the last 20 ms — producing clean, evenly spaced 50 Hz CSV logs that interpolate smoothly to 60 fps in [Replay](../App/replaymodel.cpp).
- **GPS coordinates vs. CAN speed**: GPS continues recording `latitude`, `longitude`, `altitude`, and `bearing` to the 12-column CSV, while `Location::setUseGpsSpeed(false)` prevents 1 Hz GPS `GroundSpeed` fixes from overwriting the 50–100 Hz PT-CAN front-wheel speed.
- **Dashboard & Replay visibility**:
  - In PT-CAN mode (`facade.canMode == true`), the speedometer stays enabled automatically using `0x1F0` front wheel speeds.
  - When **Phone IMU** is enabled on Android (or a sensor-equipped device), **yaw rate, lateral G, and slip angle** are populated at 50 Hz with the exact same units, signs, and CSV columns as K-Line — so K-Line and PT-CAN CSVs work seamlessly in Replay and video export (only hydraulic brake pressure is omitted, and the brake pedal bar hides automatically).
  - If Phone IMU is unavailable or turned off in Configuration, the brake, yaw, lateral G, and slip-angle widgets are hidden automatically (preventing false slip-angle readings).

---

## 6. Phone IMU for Yaw Rate, Lateral G & Slip Angle (`App/imuprocessor.h`, `App/imusensor.{h,cpp}`)

Standard street E46 M3 MK60 units (including M-Track coded and street CSL/ZCP flashes) do **not** broadcast analog brake pressure, yaw rate, or lateral G on PT-CAN:
- The Bosch yaw/lateral-G cluster communicates with MK60 over a separate private **DSC Sensor CAN2** bus.
- The front/rear brake pressure transducers are wired as analog inputs directly into MK60.

To deliver full 50 Hz yaw rate, lateral G, and understeer/oversteer slip angle in PT-CAN mode without modifying the MK60 sensor bus, E46Track uses the phone's built-in 6-axis IMU (`Qt6::Sensors` `QGyroscope` + `QAccelerometer` at **50 Hz**, e.g. STMicroelectronics LSM6DSR on Google Pixel 6a — stays below Android's 200 Hz cap so no extra runtime permissions are required):

- **Mount-angle-invariant yaw rate**: While parked, calibration averages 25 samples (~0.5 s) to measure the gravity vector $\vec{g}_{\text{cal}}$ (unit vertical axis $\hat{u}_{\text{up}}$) and static gyro bias $\vec{b}_{\text{gyro}}$. Live yaw rate is $\omega_{\text{yaw}} = (\vec{\omega} - \vec{b}_{\text{gyro}}) \cdot \hat{u}_{\text{up}}$, which is accurate for any rigid 3D phone mount angle (portrait, landscape, or tilted).
- **Tilt-compensated lateral G**: Subtracts $\vec{g}_{\text{cal}}$ and projects linear acceleration onto the horizontal left axis $\hat{u}_{\text{left}}$ for the chosen mount preset in **Settings → Configuration** (*Facing driver*, *Flat screen up*, or *Facing forward*).
- **Exact MK60 sign parity**: Left turn = `+yaw` (°/s) and `+latg` (g); right turn = `-yaw` and `-latg`.
- **Disabled in K-Line mode**: Phone IMU only runs in PT-CAN mode so it never conflicts with MK60's Bosch sensors in K-Line mode.
- **Mount tip**: Use a **rigid** dash/vent/windshield mount and tap **Calibrate IMU** while parked on level ground (it also auto-calibrates on PT-CAN connect if not yet calibrated).

*(Hydraulic brake pressure still requires K-Line mode, a future Hybrid PT-CAN + K-Line `21 06` mode, or an MK60 Motorsport `MK60R` unit.)*

---

## 7. Connecting in E46Track

### OBDLink LX (Bluetooth)
1. Pair your **OBDLink LX** in Android or Linux Bluetooth settings.
2. Plug it into your PT-CAN-modified OBD2 port (ignition on).
3. In E46Track, open **Settings → Bluetooth**:
   - Set **Protocol** to **`PT-CAN (OBDLink / STN)`**.
   - Tap **Scan**, pick **OBDLink LX**, and tap **Connect**.

### Testing Without a Car (`TestServer --can`)
`TestServer` includes a built-in OBDLink LX (`STN1151`) simulator that handles the full AT/ST handshake and streams animated 50–100 Hz E46 M3 PT-CAN frames (`0x316`, `0x329`, `0x1F0`, `0x1F5`):

```bash
cmake -S TestServer -B build-TestServer
cmake --build build-TestServer -j$(nproc)
./build-TestServer/TestServer --can
```

In E46Track, open **Settings → WiFi**, select **`PT-CAN (OBDLink / STN)`**, enter `127.0.0.1` port `35000`, and tap **Connect**.
