# Supported OBD Adapters & E46 Car Modifications

E46Track communicates with the BMW E46 M3 (**MSS54 DME** + **MK60 DSC**) via **BMW DS2 / KWP-over-DS2** over the K-Line (`9600 baud, 8E1`). This document covers supported OBD adapters, how to configure them in the app, and optional E46 OBD2 port modifications (including PT-CAN).

---

## 1. Supported Adapters

| Adapter | Transport | Protocol Setting in App | Pin 7+8 Bridge | Platforms | Notes |
|---|---|---|---|---|---|
| **Deep OBD Bluetooth K+DCAN** *(Ulrich Holeschak `CanAdapterElm` firmware)* | Bluetooth (Classic SPP) | `Deep OBD (CanAdapterElm)` | Switchable (bridge for DME + DSC) | Android, Linux | **Recommended wireless option** — no need to disable mobile data; low jitter |
| **WiFi K+DCAN Wireless Interface** *(e.g. eBay `catastefy`, `192.168.0.10:35000`)* | WiFi (TCP) | `Deep OBD / WiFi K+DCAN` | Permanently bridged | Android, Linux, RPi | Uses the exact same `CanAdapterElm` K-Line binary framing over TCP; disable mobile data on Android |
| **USB K+DCAN Cable** *(FTDI FT232RL/RQ)* | USB Serial (`9600 8E1`) | Raw K-Line (built-in) | Switchable (bridge for DME + DSC) | Linux, RPi | Set FTDI `latency_timer` to `1` ms (see `raspberry/latency_fixer.sh`) |
| **Transparent BT/WiFi-to-UART K-Line Bridge** *(HC-05/ESP32 + L9637D, `ser2net`/`socat`)* | Bluetooth or WiFi | `Raw K-Line` | Depends on wiring | Android, Linux | Pass-through raw DS2 bytes (see [doc/raw-kline-bridge.md](raw-kline-bridge.md)) |
| **Stock ELM327 Bluetooth/WiFi** | — | **Not supported** | — | — | Standard ELM327 firmware does not speak raw BMW DS2 (`9600 8E1`); must be PIC18F25K80 hardware reflashed with Ulrich Holeschak's `CanAdapterElm` firmware |

---

## 2. How Deep OBD & WiFi K+DCAN Framing Works

Both Ulrich Holeschak's **`CanAdapterElm` firmware** (from [`uholeschak/ediabaslib`](https://github.com/uholeschak/ediabaslib)) and the **`catastefy` WiFi K+DCAN Wireless Interface** (TCP port `35000`) use the **same binary K-Line telegram format** implemented in `App/adapterframer.h`:

```text
00 02 12 C0 21 00 00 3C [LEN_HI] [LEN_LO] [DS2 PAYLOAD...] [SUM8]
```

| Byte(s) | Value | Meaning (`CanAdapterElm.X/main.c`) |
|---|---|---|
| `0` | `0x00` | Custom adapter telegram escape prefix |
| `1` | `0x02` | Telegram type: **`0x02` = K-Line** (`0x01` = CAN) |
| `2..3` | `0x12 0xC0` | `kline_baud / 2` big-endian (`0x12C0 << 1 = 9600` baud) |
| `4` | `0x21` | `kline_flags1 = KLINEF1_NO_ECHO (0x20) \| KLINEF1_PARITY_EVEN (0x01)` -> `8E1` with adapter-side echo removal |
| `5` | `0x00` | `kline_flags2` |
| `6` | `0x00` | `kline_interbyte` (`0` ms) |
| `7` | `0x3C` | `kline_kwp1281_to` (`60` ms) |
| `8..9` | `len_hi len_lo` | 16-bit big-endian length of the DS2 payload |
| `10..` | `payload` | Raw DS2 (`12 ...`) or KWP-over-DS2 (`b8 29 f1 ...`) frame |
| Last | `sum8` | 8-bit additive checksum of all preceding bytes |

The adapter handles K-Line UART framing (`9600 8E1`), strips the half-duplex TX echo (`KLINEF1_NO_ECHO`), and streams the raw ECU response bytes back over Bluetooth SPP or TCP.

> **Why this matters if your OBD port also has PT-CAN wired:** Sending the explicit `00 02 ...` K-Line telegram forces `CanAdapterElm` into K-Line mode at `9600 8E1`, even when CAN traffic is present on OBD2 Pins 6 & 14 (where `CAN_MODE_AUTO` might otherwise try to use CAN).

---

## 3. Configuring Your Adapter in E46Track

### 3.1 Deep OBD Bluetooth Adapter
1. Pair the adapter in your Android (or Linux) system Bluetooth settings first (default PIN is usually `1234` or `0000`).
2. Set the adapter's physical Pin 7+8 switch:
   - **Bridged (Pin 7 + Pin 8)** — required to read both **MSS54 DME** (RPM, throttle) and **MK60 DSC** (steering angle, brake pressure, yaw rate, lateral G).
   - **Unbridged (Pin 7 only)** — reads **DME only**. Open **Settings -> Configuration** and set all DSC sliders (`DSC offsets`, `Steering Angle`, `Brake & Yaw & LatG`) to `0` so the app doesn't wait on DSC timeouts.
3. In E46Track, open **Settings -> Bluetooth**:
   - Keep **Protocol** set to **`Deep OBD (CanAdapterElm)`**.
   - Tap **Scan**, select your adapter (this fills and saves its MAC address), and tap **Connect**.
   - On subsequent drives, the MAC address is remembered — just tap **Connect** directly.
4. Recommended delay in **Configuration**: `0 ms` (the adapter MCU handles K-Line framing).

### 3.2 WiFi K+DCAN Adapter (`catastefy` / `WiFi_OBDII`)
1. On Android, **disable mobile data** and connect to the adapter's WiFi hotspot (`WiFi_OBDII`).
2. In E46Track, open **Settings -> WiFi**:
   - Keep **Protocol** set to **`Deep OBD / WiFi K+DCAN`**, Host `192.168.0.10`, Port `35000`.
   - Tap **Connect**. (`TCP_NODELAY` is enabled automatically.)

### 3.3 USB K+DCAN Cable (Linux / Raspberry Pi)
1. Ensure your user is in the `uucp` (Arch) or `dialout` (Debian/Ubuntu) group, and set the FTDI `latency_timer` to `1` ms.
2. Bridge Pins 7 & 8 on the cable for full DME + DSC data.
3. Open **Settings -> SerialPort**, select `/dev/ttyUSB0` and `9600` baud, and click **Open**.
4. Default serial inter-request delay in **Configuration** is `10 ms` (tunable down to `0–15 ms` depending on your car/cable).

---

## 4. E46 M3 OBD2 Pinout & Car Modifications

### 4.1 Factory E46 OBD2 Pinout
| OBD2 Pin | E46 M3 Signal | ECUs Accessible |
|---|---|---|
| **Pin 4, 5** | Chassis / Signal Ground | — |
| **Pin 7** | Powertrain K-Line (`9600 8E1`) | **MSS54 DME** (`0x12`), SMG/EGS |
| **Pin 8** | Body / Chassis K-Line (`9600 8E1`) | **MK60 DSC** (`0x29`), Kombi, LWS, GM5, etc. |
| **Pin 16** | Battery `+12V` | — |
| **Pin 6, 14** | *(Not populated from factory on E46)* | — |

### 4.2 Optional Mod: Routing PT-CAN (500 kbps) to OBD2 Pins 6 & 14
On E46 M3, the 500 kbps powertrain CAN bus (**PT-CAN**, twisted pair behind the cluster / DSC / DME) is not wired to the OBD2 socket from the factory, but many track owners route **PT-CAN High -> Pin 6** and **PT-CAN Low -> Pin 14** (often with a quick-disconnect plug).

- **Does it interfere with K-Line DS2 in E46Track?**
  - **No**, when using `Deep OBD (CanAdapterElm)` framing (`00 02 ...`) or a standard USB K-Line cable — K-Line runs on Pins 7 & 8 independently of Pins 6 & 14.
- **Signals natively broadcast on E46 M3 PT-CAN at 50–100 Hz** *(planned for Phase 3 CAN telemetry)*:
  - `0x316` (DME1): **Engine RPM**
  - `0x329` (DME2): **Throttle / pedal position**, coolant temp, brake/clutch switches
  - `0x1F0` (MK60): **All 4 wheel speeds** (vehicle speed)
  - `0x1F5` (LWS / MK60): **Steering angle**
  - `0x153` (MK60): Vehicle speed & binary brake light switch
  - **Brake pressure & Yaw / Lateral G caveat:** Standard RWD E46 MK60 units (including M-Track coded and street CSL/ZCP MK60 firmware) do **not** natively broadcast brake pressure or yaw/lateral-G on PT-CAN (the Bosch yaw/lat-G sensor sits on MK60's private **DSC Sensor CAN2**, `0x130`/`0x131`/`0x132`). Only Continental Motorsport (`MK60R`) firmware or tapping the analog/sensor bus exposes them over CAN; on street MK60 units, polling `b8 29 f1 02 21 06 45` over K-Line (optionally alongside PT-CAN for ~20 Hz brake/yaw/lat-G + 50–100 Hz everything else) keeps all 7 telemetry channels without losing street DSC.
- **Adapter note for passive PT-CAN sniffing**:
  - Standard `CanAdapterElm` firmware on PIC18F25K80 is designed for **BMW diagnostic ISO-TP CAN (`0x6F1` -> `0x6xx`)** rather than passive raw CAN monitoring.
  - Reading passive 50–100 Hz PT-CAN broadcasts in Phase 3 will either require a passive-CAN-capable adapter (e.g., `SLCAN` / `SocketCAN` / `STN11xx`/`ELM327 ATMA` / ESP32 CAN bridge) or a custom firmware mode on the PIC18F25K80 that forwards filtered passive CAN IDs (`0x316`, `0x329`, `0x1F0`, `0x1F5`, `0x1F8`, `0x1F3`).
