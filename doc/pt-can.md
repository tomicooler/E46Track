# E46Track PT-CAN Implementation (500 kbps)

E46Track's PT-CAN mode passively monitors the BMW E46 M3's **500 kbps Powertrain CAN bus (PT-CAN)** using an **STN11xx / STN21xx** OBD adapter (such as **OBDLink LX**). Unlike K-Line DS2 polling (~2–6 Hz), PT-CAN broadcasts live telemetry at **50–100 Hz** with negligible latency (~10 ms between DME frames).

---

## 1. Vehicle Hardware Requirement: PT-CAN on OBD2 Pins 6 & 14

The E46 M3 does **not** wire PT-CAN to the interior OBD2 port from the factory (Pins 6 and 14 are empty). To use PT-CAN mode:

- Tap the twisted PT-CAN pair (typically behind the instrument cluster, DSC, or DME harness) and route:
  - **PT-CAN High (`CAN_H`) → OBD2 Pin 6**
  - **PT-CAN Low (`CAN_L`) → OBD2 Pin 14**
- Adding a quick-disconnect plug or toggle switch inline is **strongly recommended** so the PT-CAN tap can be disconnected in seconds.
- This modification does **not** electrically interfere with K-Line DS2 on Pins 7 & 8 (`Deep OBD`, USB K+DCAN, INPA/ISTA).

![E46 M3 twisted PT-CAN pair routed to the OBD2 port with an inline quick-disconnect plug](v2x/PT-CAN-OBD.jpg)

> **Warning — Compatibility with OBD-II apps (OBDLink app, Torque, emissions scanners):**
> Leaving PT-CAN connected to OBD2 Pins 6 & 14 will **break automatic vehicle detection** in standard OBD-II apps such as the **OBDLink** Android/iOS app. Their auto-protocol scan (`ATSP0`) probes 500 kbps CAN first, sees active PT-CAN traffic on Pins 6 & 14, and queries standard OBD-II CAN (`0x7DF` → `0x7E8`), which the E46 MSS54 DME does **not** support (E46 OBD-II is K-Line only on Pin 7).
> - **Best fix:** Unplug/switch off the inline PT-CAN disconnect when using OBDLink, generic OBD-II scanners, or emissions testing.
> - **Workaround without unplugging:** In the OBDLink app's vehicle profile, change the protocol from *Automatic* to **ISO 9141-2** so it skips Pins 6 & 14 and communicates directly over K-Line Pin 7.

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
STFAP 329,7FF        # pass filter: DME2 (Throttle + Brake pedal switch)
STFAP 1F0,7FF        # pass filter: MK60 (4 wheel speeds)
STFAP 1F5,7FF        # pass filter: LWS (Steering angle)
STFAP 1F3,7FF        # pass filter: MK60 ASC3 (Yaw & Lat G; added only when MK60 CAN source is selected)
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
| **`0x329`** | MSS54 DME2 | ~100 Hz | Byte `5` (uint8) + Byte `6` bit `0` | Throttle: `pct = clamp(b5 / 254.0, 0, 1)` → `0.75..3.94 V`<br>Brake switch: `(b6 & 0x01) ? 100.0 : 0.0` | Throttle matches E46Track's `0.75–3.94 V` scale; binary brake switch maps onto the `0–100` brake arc & red chart trace with zero extra bus traffic |
| **`0x1F0`** | MK60 ABS/DSC | 50–100 Hz | FL: `b0 \| ((b1 & 0x0F) << 8)`<br>FR: `b2 \| ((b3 & 0x0F) << 8)` | `kmh = ((flRaw / 16.0) + (frRaw / 16.0)) / 2.0` | **Averages the two non-driven front wheels** so RWD rear wheelspin does not skew vehicle speed |
| **`0x1F3`** | MK60 ASC3 | 50–145 Hz | `B0..B1` (`>> 6`, 10-bit)<br>`B4..B5` (`>> 6`, 10-bit) | Lat G: `((u16_01 >> 6) - 512) * 0.005` g<br>Yaw: `((u16_45 >> 6) - 512) * 0.25` °/s | Optional (`Settings → Configuration → PT-CAN Yaw & Lateral G → MK60 CAN (0x1F3)`). Scaling/sign provisional pending driving verification |
| **`0x1F5`** | LWS Steering | 50–100 Hz | Bytes `0..1` (15-bit mag + bit 15 sign LE) | `deg = (raw & 0x7FFF) * (bit15 ? -1 : 1) * 0.045` | Identical sign-magnitude encoding to MK60 DS2 DID `0x01F5` (left `+`, right `-`) |

> **Calibration tip**: When testing on your car for the first time, check that turning the steering wheel **left** produces a positive angle (matching the wheel graphic on the Dashboard) and that full throttle fills the throttle pedal bar to 100%.

---

## 5. 50 Hz CSV Pacing, GPS Speed Precedence & Dashboard Widgets (`App/facade.cpp`)

- **Live gauges**: Every decoded CAN frame updates `Model` immediately (50–100 Hz).
- **CSV logging (`DataLogger`)**: Emitting `Model::updated()` on every individual CAN frame would write ~300–400 redundant rows/sec. Instead, `Facade` runs a **50 Hz (`20 ms`) snapshot timer** that emits `Model::updated()` whenever at least one CAN frame arrived during the last 20 ms — producing clean, evenly spaced 50 Hz CSV logs that resample cleanly to 30 fps in [Replay](../App/replaymodel.cpp).
- **GPS coordinates vs. CAN speed**: GPS continues recording `latitude`, `longitude`, `altitude`, and `bearing` to the 12-column CSV, while `Location::setUseGpsSpeed(false)` prevents 1 Hz GPS `GroundSpeed` fixes from overwriting the 50–100 Hz PT-CAN front-wheel speed.
- **Dashboard & Replay visibility**:
  - In PT-CAN mode (`facade.canMode == true`), the speedometer uses `0x1F0` front wheel speeds and the brake pedal arc / red chart trace uses the 100 Hz binary brake switch from `0x329` (`B6 & 0x01`).
  - **Yaw rate, lateral G, and slip angle** are configurable under **Settings → Configuration → PT-CAN Yaw & Lateral G**: choose **Off**, **Phone IMU**, or **MK60 CAN (`0x1F3`)**.
  - When **Off** is selected (or **Phone IMU** on a device without inertial sensors), the yaw, lateral G, and slip-angle widgets hide automatically to avoid false slip-angle readings.

---

## 6. Yaw Rate, Lateral G & Slip Angle Sources (`MK60 0x1F3` or Phone IMU)

Stock RWD E46 M3 MK60 units do **not** broadcast analog hydraulic brake pressure on PT-CAN (only the binary brake switch on `0x329` / `0x153`), while `0x1F3` (ASC3) broadcasts two 10-bit zero-centered (`512`) inertial channels from MK60's Bosch sensor cluster (`B0..B1` and `B4..B5`; `B2..B3` is `00 FF` as RWD MK60 has no longitudinal accelerometer).

E46Track lets you choose either source in **Settings → Configuration → PT-CAN Yaw & Lateral G**:
- **MK60 CAN (`0x1F3`)**: Adds `STFAP 1F3,7FF` to the STN filter list and decodes lateral G and yaw rate directly from the car's chassis-mounted Bosch sensor cluster (works on desktop and Android without phone-mount calibration).
- **Phone IMU** (`App/imuprocessor.h`, `App/imusensor.{h,cpp}`): Uses the phone's built-in 6-axis IMU (`Qt6::Sensors` `QGyroscope` + `QAccelerometer` at **50 Hz**, staying below Android's 200 Hz cap so no extra runtime permissions are required):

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
`TestServer` includes a built-in OBDLink LX (`STN1151`) simulator that handles the full AT/ST handshake and streams animated 50–100 Hz E46 M3 PT-CAN frames (`0x316`, `0x329` including brake switch, `0x1F0`, `0x1F5`, and `0x1F3` when filtered):

```bash
cmake -S TestServer -B build-TestServer
cmake --build build-TestServer -j$(nproc)
./build-TestServer/TestServer --can
```

In E46Track, open **Settings → WiFi**, select **`PT-CAN (OBDLink / STN)`**, enter `127.0.0.1` port `35000`, and tap **Connect**.

---

## 8. Future Plan: Verifying MK60 `0x1F3` Lateral G & Yaw Rate with Live Driving Data

Static bench/ignition-on captures from an E46 M3 confirmed that MK60 broadcasts `0x1F3` (`ASC3`, ~100–145 Hz) with two live 10-bit zero-centered (`512`, `raw16 >> 6`) inertial channels in `B0..B1` and `B4..B5` (`B2..B3 = 00 FF` unpopulated longitudinal accel, `B4` bit 0 = `1` status flag, `B6..B7 = 00 08`). Because stationary captures cannot distinguish which channel is lateral G vs. yaw rate, their sign convention, or their exact LSB scale, the current constants in [App/e46candecoder.h](../App/e46candecoder.h) (`kMk60LatgScaleGPerLsb = 0.005`, `kMk60YawScaleDegPerSecPerLsb = 0.25`) are **provisional**.

### How to Capture Verification Data (10–20 s Short Drive)

1. Connect **Serial Bluetooth Terminal** (Newline = `CR` / `\r`) to **OBDLink LX** and run:
   ```text
   ATWS
   ATE0
   ATL1
   ATS0
   ATH1
   ATCAF0
   ATSP6
   STFCP
   STFAP 1F3,7FF
   STFAP 1F0,7FF
   STFAP 1F5,7FF
   STM
   ```
   *(If `BUFFER FULL` occurs, drop `STFAP 1F0,7FF` and capture `1F3` + `1F5`, or use E46Track with **MK60 CAN (`0x1F3`)** selected and record a short CSV log alongside a matching K-Line DS2 log on the same corner.)*
2. Drive straight for ~2 seconds (establishes the stationary/straight-line zero baseline), make one smooth **LEFT** turn, straighten out, then make one smooth **RIGHT** turn.
3. Press **Send** to stop `STM` and save the log.

### How to Verify Channel Assignment, Sign & Scale

1. **Zero baseline & static offset**: Compare straight-line (`0x1F5` steering ≈ `0°`) raw 10-bit counts `(u16 >> 6) - 512` for `B0..B1` and `B4..B5`. Confirm whether MK60 already removes static gyro/accel bias once moving or if a stationary zero offset should be subtracted.
2. **Sign convention (match K-Line MK60 & Phone IMU)**:
   - Use `0x1F5` steering angle (`+` = left turn, `-` = right turn) to confirm both channels produce **positive** values on a left turn and **negative** values on a right turn (negate the scale constant if inverted).
3. **Channel identity & exact scale via vehicle kinematics**:
   - In steady-state cornering at speed $v$ (m/s, from `0x1F0`) and yaw rate $\omega$ (rad/s), lateral acceleration must satisfy:
     $$a_y = \frac{v \cdot \omega}{g} \quad \left(\text{with } g = 9.80665\text{ m/s}^2\right)$$
   - At two different speeds (e.g. a slow ~20 km/h turn vs. a faster ~50 km/h turn), yaw rate scales linearly with $v / R$ while lateral G scales with $v^2 / R$, unambiguously separating yaw rate from lateral G and locking down the exact ratio between their LSB scales.
   - Cross-check yaw rate against bicycle-model kinematic yaw rate $\omega \approx \frac{v \cdot \delta}{L}$ (E46 wheelbase $L = 2.731\text{ m}$, road-wheel angle $\delta = \text{steeringAngle} / \text{steeringRatio}$), or compare directly against a K-Line `21 06` CSV recorded on the same turn.
4. **Update constants**: Apply the verified channel mapping, signs, and scale factors to `decodeMk60Latg()` / `decodeMk60YawDegPerSec()` in [App/e46candecoder.h](../App/e46candecoder.h) and update the corresponding assertions in [App/tests/test_e46candecoder.cpp](../App/tests/test_e46candecoder.cpp) and [TestServer/main.cpp](../TestServer/main.cpp).
