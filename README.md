# E46Track

E46Track is a "not so serious" Real-Time Telemetry application for BMW E46 M3 owners.

**What data is collected?**
 - speed (km/h)
 - engine rpm
 - steering angle (°)
 - yaw rate (°/sec)
 - lateral G (g)
 - brake pressure (bar)
 - throttle sensor position (V)
 - latitude, longitude, altitude, bearing (if available)

**What can you do with the collected data?**
 - replay them with E46Track
 - export frames for video rendering from E46Track
 - whatever you like, it's a simple CSV

**Do I need to modify my car in any way?**
 - **No** for K-Line mode — it works directly through the factory OBD2 port.
 - **Yes** if you want to use **PT-CAN** mode — the E46 M3 does not wire PT-CAN to the OBD2 port from the factory, so PT-CAN High/Low must be routed to OBD2 Pins 6 & 14 (see [doc/pt-can.md](doc/pt-can.md)).

**Why it is a "not so serious" application?**
 - It started as a hobby project, and in **K-Line** mode data is queried from the car like INPA over the fixed 9600-baud bus (~160–200 ms per full cycle / ~5–6 Hz with interleaved DME/DSC polling; queries are configurable and speed is disabled by default in favor of GPS).
 - In **PT-CAN** mode (500 kbps), latency drops to **~10–20 ms** (50–100 Hz live, 50 Hz CSV), though hydraulic brake pressure is not broadcast on street MK60 units.
 - In both modes, the replay tool linearly resamples the CSV to **30 fps** for smooth video overlays.

 **Why don't I use CAN?**
  - There are already cool options out there. [RaceCapture](https://wiki.autosportlabs.com/BMW_E46_CAN)
  - The goal of this project was to get familiar with my car and improve myself and share the knowledge with everyone interested.
  - Update: E46Track now **does** offer a **PT-CAN** option (using an OBDLink LX / STN11xx adapter) combined with the **phone's built-in gyroscope & accelerometer** for 50 Hz yaw rate, lateral G, and slip angle (see [doc/pt-can.md](doc/pt-can.md)).


<a href="https://www.youtube.com/watch?v=AsgBUrbKjHc">Demo Video</a>

## Documentation

- [K-Line Implementation (DS2 / KWP-over-DS2)](doc/k-line.md) — 9600-baud wire-time breakdown, DME/DSC queries, extractors, and latency tuning.
- [PT-CAN Implementation (500 kbps / OBDLink LX)](doc/pt-can.md) — OBD2 Pins 6 & 14 wiring, STN11xx hardware pass filters (`STFAP`/`STM`), E46 M3 CAN IDs, 50 Hz CSV pacing, and `TestServer --can`.
- [Supported OBD Adapters & E46 Car Modifications](doc/adapters.md) — OBDLink LX, Deep OBD Bluetooth (`CanAdapterElm`), WiFi K+DCAN, USB K+DCAN, and Pin 7+8 switching.
- [Raw K-Line Bridge How-To (`ser2net` / `socat`)](doc/raw-kline-bridge.md) — Sharing a USB K+DCAN cable over WiFi or building a transparent BT/WiFi-to-UART K-Line bridge.
- [Development Environment & Google Play Release Guide](doc/setup-dev-env.md) — Setting up Qt 6 / Android from scratch, Docker Android builds, and building signed `.aab` bundles.
- [Raspberry Pi Deployment](raspberry/README.md) — Running E46Track on a Raspberry Pi with a USB K+DCAN cable.


## Screenshots

**Video**

[![Watch the E46Track demo video on YouTube](doc/v2x/adapters.jpg)](https://youtu.be/lEv47FpWFC0)

**Android App**

<img src="doc/v2x/main-screen-chart-off.png" alt="Main dashboard without chart" width="300"/> <img src="doc/v2x/main-screen-chart-on.png" alt="Main dashboard with telemetry chart" width="300"/>

<img src="doc/v2x/config-1.png" alt="Configuration presets, ECU polling schedule, and timing" width="300"/> <img src="doc/v2x/config-2.png" alt="Configuration steering ratio and PT-CAN yaw/lateral G source" width="300"/>

<img src="doc/v2x/wifi.png" alt="WiFi connection settings" width="300"/> <img src="doc/v2x/bluetooth.png" alt="Bluetooth connection settings" width="300"/>

<img src="doc/v2x/export-chart-off.png" alt="Replay and export without chart" width="300"/> <img src="doc/v2x/export-chart-on.png" alt="Replay and export with telemetry chart" width="300"/>

**Raspberry App**

<img src="doc/v1x/Screenshot_20200404-174906.png" alt="Add E46Launcher to home screen in Chrome" width="300"/> <img src="doc/v1x/Screenshot_20200404-174935.png" alt="E46Launcher splash screen" width="300"/>

<img src="doc/v1x/Screenshot_20200404-175007.png" alt="E46Launcher main menu" width="300"/> <img src="doc/v1x/Screenshot_20200404-175018.png" alt="Raspberry Pi E46Track dashboard" width="300"/>

<img src="doc/v1x/Screenshot_20200406-195815.png" alt="Raspberry Pi E46Track configuration" width="300"/> <img src="doc/v1x/Screenshot_20200406-195823.png" alt="Raspberry Pi E46Track navigation drawer" width="300"/>

<img src="doc/v1x/Screenshot_20200404-175038.png" alt="Raspberry Pi E46Track SerialPort settings" width="300"/> <img src="doc/v1x/Screenshot_20200404-175044.png" alt="Raspberry Pi E46Track WiFi settings" width="300"/>

<img src="doc/v1x/Screenshot_20200404-175058.png" alt="Raspberry Pi E46Track Replay view" width="300"/>

**Sample Telemetry CSV**

Try the Replay and video export view without connecting to a car using [doc/e46track_understeer_oversteer_demo.csv](doc/e46track_understeer_oversteer_demo.csv) — a 14-second sample demonstrating both understeer and oversteer (68–75 km/h, 7050–7950 RPM).

## Requirements

 - **Technical skills and patience!**

 - BMW E46 M3

   - If you have INPA, make sure these options work for you:

![INPA MS S54 engine option](doc/v1x/requirements_inpa_engine.png "MS S54 for S54 M3")

![INPA DSC MK60 option](doc/v1x/requirements_inpa_dsc.png "DSC MK60")

 - Deep OBD Bluetooth K+DCAN adapter (Ulrich Holeschak firmware), WiFi K+DCAN interface, or USB K+DCAN cable (see [doc/adapters.md](doc/adapters.md))

![v1.x OBD adapters and tools](doc/v1x/requirements_tools.jpg "Tools")
![v2.x OBD adapters (OBDLink LX, WiFi K+DCAN, Deep OBD Bluetooth)](doc/v2x/adapters.jpg "Adapters")

 ## Android App
  - **Mobile data must be disabled!**
  - Connect your mobile phone to the WiFi K+DCAN interface's WiFi hotspot
  - The gateway's IP address should be configured in the app's settings, the port should be 35000.
    Unfortunately my phone (Nokia 7 plus) adds some periodic delay on the communication (even 4-5 sec sometimes).
    A Nokia 2.2 works even though it is a much cheaper phone.
    The location update rate on my phone is maximum 1 seconds, couldn't get any lower than that.
  - <a href="https://play.google.com/store/apps/details?id=com.tomicooler.bmw.e46track">Available on Google Play</a>

## Raspberry Pi deployment

[DETAILS](https://github.com/tomicooler/E46Track/tree/master/raspberry)

## Under the hood

 - Basically E46Track mimics the INPA BMW diagnostics software.
 - E46Track communicates with the car, the same way as INPA does - DS2 protocol - a request response
   binary protocol.
 - NOTE: the WiFi K+DCAN interface adds an additional framing over the DS2 requests. Details later.

**DS2 request**
```
12050b031f
```

 - 12: motronic ECU   (address)
 - 05: 5 bytes long   (length)
 - 0b03: data
 - 1f: checksum       (xor bytes[0]..bytes[length-1])

**DS2 response**
```
122da002c30000000038003899bbb5a7c80188fc4e64359c79887c2f7c55fefefefe1447097605050d2e9086c2
```

 - 12: motronic ECU
 - 2d: 45 bytes long
 - a0: acknowledged
 - ..: data
 - c2: checksum

NOTE: It looks like that the ECU address for DSC module is 3 bytes long (b829f1), and the length
field's value equals for the data size without the ecu address, length field and checksum field's
size. The response starts with a 3 bytes address also (b8f129).

Further information: [BMW E46 Oil](https://github.com/tomicooler/bmwe46oil)

## Reverse engineering

Environment
 - WiFi K+DCAN interface and a running INPA
 - Wireshark for capturing the network traffic
   - if your INPA runs in a VBOX then Wireshark should be installed on your host
 - tools/scripts from my BMW E46 Oil project (branch: [e46track-app-reverse-engineering](https://github.com/tomicooler/bmwe46oil/tree/e46track-app-reverse-engineering/scripts))
   - inpatrafficparser --help for details

**WiFi K+DCAN interface additional framing**

```
000212c02100003c00[LENGTH][DS2REQUEST][CHECKSUM]
```

This was pretty easy, the framing always starts with a 9 bytes long header then a LENGTH field
which is the length of the whole DS2 request then the actual DS2 message and a CHECKSUM.
The CHECKSUM is just an addition of the bytes[0]..[size-1] on a 8-bit signed two's complement integer.

**Throttle pedal position (V) [0-5, mine goes from 0.75-3.96]**

![Throttle INPA](doc/v1x/inpa_throttle.png "Throttle INPA")

```
DS2 request: 12050b031f
DS2 response: 1227a0000003b600000000000069858b65073a7c8181a600080001e201dd0223022f0223635ce0
```

Two byte is used for the encoding. Let's call this a two byte "step" encoding.
As I found out, the first byte is the "big_step" (8 bit signed two's complement integer if the value can
also be negative) the second byte is the "small_step". The value can be calculated as follows:
```
value = big_step * 2.56 + small_step / 100.0
```
Cool, isn't it?

The byte 24 (big_step) and byte 25 (small_step) is almost OK, but need to be scaled a bit for better
match.

```
10.85 * multiplier + offset = 3.96
0 * multiplier + offset = 0.75

multiplier ~= 0.295
offset ~= 0.75
```

![Throttle: INPA vs E46Track](doc/v1x/calculations_throttle.png "Throttle: INPA vs E46Track")

**RPM (revolutions per minute)**

![RPM INPA](doc/v1x/inpa_rpm.png "RPM INPA")

```
DS2 request: 12050b031f
DS2 response: 1227a00ceb036600b1024d007966808c6a0e3a888181a600810000000000000100000000635c35
```

Two byte "step" encoding.

```
big_step = byte 1
small_step = byte 2
additional multiplier = 100
```

![RPM: INPA vs E46Track](doc/v1x/calculations_rpm.png "RPM: INPA vs E46Track")

The resolution of the data was just 1 seconds~ that's the only problem with the chart.

**Speed (km per hour)**


```
DS2 request: 12050b130f
DS2 response: 125ea00037037000000f730f560f740f7f0f500f9e0f7a0f7a012a012a012a012a012a012a000000007f3c7f1881a200000000000200000000000000000000fb0500000000000000000000000a23127200007276011330000000000000dc
```

Byte position 2 as unsigned integer. TODO: what happens over 255 km/h? Maybe + unsigned bytepos 1?

![Speed: INPA vs E46Track](doc/v1x/calculations_speed.png "Speed: INPA vs E46Track")


**Brake pressure (bar) [-10:200, mine goes from -0.7-100]**

![Brake INPA](doc/v1x/inpa_brake_pressure.png "Brake INPA")

Brake pressure, Steering angle, Lateral G and Yaw Rate comes in one screen in INPA.
Three different requests is used, one goes for the offsets. I don't use the offsets, but the request
must be sent, otherwise the communication stops after N minutes.

Offsets
```
DS2 request: b829f102210241
DS2 response: b8f1290c6102fb62f680fbc007640000b8
```

Brake pressure, Yaw Rate, Lat G
```
DS2 request: b829f102210645
DS2 response: b8f1290f6106ff00c3dcffa5ff6533d501c3131f
```

Brake pressure:
```
big_step = byte 6
small_step = byte 7
```

![Brake pressure: INPA vs E46Track](doc/v1x/calculations_brake.png "Brake pressure: INPA vs E46Track")

Yaw Rate (degree/sec) [-60,60]:
```
big_step = byte 10
small_step = byte 11
additional multiplier = 0.1
additional offset = 2.85
```

![Yaw Rate: INPA vs E46Track](doc/v1x/calculations_yaw_rate.png "Yaw Rate: INPA vs E46Track")

Lat G (g) [-1,1]:
```
big_step = byte 12
small_step = byte 13
additional multiplier = 0.1
```

![Lat G: INPA vs E46Track](doc/v1x/calculations_lat_g.png "Lat G: INPA vs E46Track")

Steering angle (degree) [-600,600]:
```
DS2 request: b829f1032201f5b5
DS2 response: b8f1290c6201f5010110dd8180810000b7
```

left: positive, right: negative

Encoding: two byte LSB. The first bit is the negative bit. It is not a 16-bit signed two's complement integer like short in Java.

```
multiplier = 0.045
```

![Steering angle: INPA vs E46Track](doc/v1x/calculations_steering_angle.png "Steering angle: INPA vs E46Track")
