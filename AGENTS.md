# AGENTS.md

Guidance for coding agents working on **E46Track**, a Qt 6 / QML real-time telemetry, logging, and video-frame replay application for the BMW E46 M3 (MSS54 DME + MK60 DSC) supporting both BMW DS2 / KWP-over-DS2 over K-Line (Deep OBD Bluetooth, WiFi K+DCAN TCP bridge, or USB K+DCAN cable) and 500 kbps PT-CAN monitoring via OBDLink / STN11xx adapters.

## Repository Layout

- `App/` — Main Qt 6 / QML C++17 application (desktop Linux, Android, and Raspberry Pi).
  - `App/CMakeLists.txt` — CMake build definition using `qt_add_executable` (builds a shared library on Android and executable on desktop; `serialinterface.*` is added conditionally under `if(NOT ANDROID)`). Android package metadata (`QT_ANDROID_*`) is configured here.
  - `App/main.cpp` — Registers QML types under `com.tomicooler.e46track 1.0`, configures org/app metadata, loads `qrc:/main.qml`.
  - `App/ds2message.h` — `DS2Message` serializer and `DS2Parser` stream parser (supports 1-byte ECU DS2 frames for DME `0x12` and 3-byte header KWP-over-DS2 frames for DSC `b829f1` / `b8f129`, both with XOR checksum).
  - `App/canframe.h`, `App/e46candecoder.h` — `CanFrame` and `E46CanDecoder` decoding 500 kbps E46 M3 PT-CAN frames (`0x316` RPM, `0x329` throttle mapped to 0.75–3.94 V, `0x1F0` front-wheel speed average, `0x1F5` steering angle).
  - `App/stncanprotocol.{h,cpp}` — STN11xx / STN21xx (OBDLink LX/MX+/SX/EX) AT/ST init handshake (`STFCP`/`STFAP`/`STM`), ASCII frame parser, and automatic `BUFFER FULL` recovery.
  - `App/imuprocessor.h`, `App/imusensor.{h,cpp}` — Pure 3D IMU calibration/projection/EMA filter (`ImuProcessor`) + `Qt6::Sensors` (`QGyroscope`/`QAccelerometer` at 50 Hz) bridge supplying mount-angle-invariant yaw rate, lateral G, and slip angle in PT-CAN mode (required on Android, optional on desktop).
  - `App/facade.{h,cpp}` — Telemetry controller (`Facade`) supporting both K-Line DS2 polling (grouped DME/DSC order, strict single-in-flight state machine, configurable response timeout & inter-request delay) and `PtCanStn` mode (live gauge updates, phone IMU yaw/lat-G, GPS speed suppression, and 50 Hz `Model::updated()` CSV pacing).
  - `App/requester.h` — `Requester` frequency scheduling and response length validation.
  - `App/extractors.h` — Byte extractors (`SignedTwoByteExtractor`, `SignedTwoStepByteExtractor`) and `ModelUpdater` subclasses (`Throttle`, `RPM`, `Speed`, `SteeringAngle`, `Brake`, `Yaw`, `LatG`).
  - `App/adapterframer.h` — Outgoing adapter framing strategies (`RawKline` pass-through, `DeepObdKline` Ulrich Holeschak `CanAdapterElm` 10-byte K-Line binary telegram `000212c02100003c[len_hi][len_lo]` + payload + 8-bit sum checksum, and `StnPtCan` raw ASCII pass-through).
  - `App/bluetoothinterface.{h,cpp}` — Classic Bluetooth SPP (`Qt6::Bluetooth` `QBluetoothSocket` RFCOMM) transport with device discovery, `QBluetoothPermission` runtime checks, and selectable `AdapterFramer` protocol (defaults to `DeepObdKline`).
  - `App/serialinterface.{h,cpp}` — `QSerialPort` transport (9600 baud, 8E1: 8 data bits, even parity, 1 stop bit). Compiled on non-Android targets only.
  - `App/tcpinterface.{h,cpp}` — `QTcpSocket` transport for WiFi K+DCAN adapters (port 35000) with `TCP_NODELAY` (`LowDelayOption`) and selectable `AdapterFramer` protocol (defaults to `DeepObdKline`).
  - `App/model.{h,cpp}` — Telemetry `Model` (`Q_PROPERTY` bindings + `updated()` signal fired once per full polling cycle).
  - `App/location.{h,cpp}` — Optional GPS via `QGeoPositionInfoSource`, requesting `QLocationPermission` via Qt 6 `QCoreApplication::requestPermission()` and pausing updates when app leaves `ApplicationActive` for Android policy compliance.
  - `App/datalogger.{h,cpp}` — CSV logger writing `e46track_<timestamp>.csv` to `QStandardPaths::DownloadLocation` on each `Model::updated()`.
  - `App/replaymodel.{h,cpp}` — Loads logged CSVs (supporting both local paths and Android `content://` URIs), linearly resamples to 30 fps, drives replay UI, and exports via multi-threaded offscreen `DashboardRenderer` (direct `ffmpeg` WebM pipe on desktop with chunked PNG fallback, or uncompressed ZIP on Android).
  - `App/telemetryhistory.h`, `App/telemetrychartitem.{h,cpp}`, `App/arcpedalitem.{h,cpp}`, `App/dashboardrenderer.{h,cpp}`, `App/dashboarditem.{h,cpp}` — Rolling 10 s time-window buffer (`TelemetryHistory`) and unified C++ `QPainter` dashboard (`DashboardRenderer` + QML `Dashboard` `QQuickPaintedItem`) shared identically by the live UI, Replay preview, and multi-threaded offscreen video/ZIP export.
  - `App/*.qml`, `App/*Form.ui.qml`, `App/qml.qrc` — Qt Quick Controls 2 UI (`*Form.ui.qml` layout separated from `*.qml` logic; unversioned Qt 6 imports, `QtCore` for `Settings`, `QtQuick.Dialogs` for `FileDialog`).
  - `App/+android/` — QML file-selector overrides (`Store.qml`, `SerialPort.qml`) that hide serial support on Android.
  - `App/android/` — Minimal Qt 6 Android overlay (`AndroidManifest.xml` + `res/drawable-*/icon.png`). Gradle files and `libs.xml` are generated automatically by Qt 6's `androiddeployqt` from the active Qt 6 Android kit; do not commit obsolete Gradle wrappers unless adding custom Java/Kotlin dependencies.
  - `App/.clang-format` — C++ and JS/QML formatting configuration.
- `TestServer/` — Standalone Qt 6 TCP mock server listening on port `35000` (default: K-Line DS2 with `CanAdapterElm` framing; `--can`: STN11xx/OBDLink LX 500 kbps E46 PT-CAN simulator).
- `raspberry/` — Raspberry Pi (Arch Linux ARM) deployment assets:
  - `webapp/main.go` — Go launcher web server on `:5000` serving `static/` and `~/Downloads` at `/downloads/`.
  - `e46track.service`, `e46launcher.service`, `bbpi.service`, `bbpi.socket` — systemd units (note: `qt5-webglplugin` was removed in Qt 6; update Raspberry Pi display strategy if reviving Pi deployment on Qt 6).
  - `42-latency-ttyUSB0.rules`, `latency_fixer.sh` — udev rule setting FTDI USB serial `latency_timer` to `1` ms.
- `doc/` — Reverse-engineering notes, calibration charts, screenshots, `doc/k-line.md` (DS2 / KWP-over-DS2 architecture, wire limits, queries, and tuning), `doc/pt-can.md` (500 kbps PT-CAN via OBDLink/STN, CAN IDs, 50 Hz pacing, and `TestServer --can`), `doc/adapters.md` (supported OBD adapters and E46 OBD2/PT-CAN modifications), `doc/raw-kline-bridge.md` (`ser2net` / `socat` USB-to-WiFi & DIY UART bridge how-to), and `doc/setup-dev-env.md` (from-zero dev setup and signed Google Play `.aab` release workflow).
- `docker/` — Reproducible Android build container (`docker/android.Dockerfile` + `docker/build-android.sh`) bundling JDK 17, Android SDK 36, NDK r28+, and matching Qt 6 host + Android ABIs.

## Build & Run

### Requirements
- CMake 3.16+, C++17 compiler, Qt 6 (6.8 LTS or newer recommended; tested on Qt 6.12):
  - `Bluetooth`, `Core`, `Gui`, `Quick`, `QuickControls2`, `Network`, `Positioning`, `Svg`, `LinguistTools`, plus `SerialPort` on desktop (`qt6-connectivity` provides `Qt6::Bluetooth` on Arch Linux) and `Sensors` (`qt6-sensors`, required on Android, optional on desktop).
- Android builds (Google Play target API 36 / 16 KB page-size compliance):
  - Recommended: `./docker/build-android.sh` (see `doc/setup-dev-env.md`).
  - Native host: Qt 6 for Android (Qt 6.10+ or Qt 6.8.5+ with 16 KB-aligned prebuilts), Android SDK Platform 36, Build-Tools 36.x, Android NDK r28+, JDK 17.
- Go (only for `raspberry/webapp`).

### Desktop Build (`App`)
```bash
cmake -S App -B build-App
cmake --build build-App -j$(nproc)
./build-App/App
```

### Mock Server (`TestServer`)
```bash
cmake -S TestServer -B build-TestServer
cmake --build build-TestServer -j$(nproc)
./build-TestServer/TestServer        # K-Line DS2 mode on :35000
./build-TestServer/TestServer --can  # STN/OBDLink PT-CAN mode on :35000
```
To test end-to-end without a car, start `TestServer` (optionally with `--can`) and connect via **WiFi** in `App` to `127.0.0.1` port `35000` with the matching protocol (`Deep OBD / WiFi K+DCAN` or `PT-CAN (OBDLink / STN)`).

### Raspberry Pi Launcher (`raspberry/webapp`)
```bash
cd raspberry/webapp
go run main.go
```

## Protocol & Hardware Notes

- **Bus & Serial Settings**: E46 K-Line DS2 runs at **9600 baud, 8E1** (8 data bits, even parity, 1 stop bit; 11 bits/byte -> 872.7 B/s). K-Line is single-wire half-duplex, so USB serial cables echo every transmitted request back to RX; `Facade::dataReceived()` filters echoes via `isResponse()`.
- **ECUs & Requests** (defined in `App/facade.cpp`):
  - DME MSS54 (`0x12`, DS2 1-byte address):
    - `12 05 0b 03 1f` -> 39-byte response (Throttle + RPM, default freq `1`)
    - `12 05 0b 13 0f` -> 94-byte response (Speed, default freq `0` / disabled)
  - DSC MK60 (`b8 29 f1`, KWP-over-DS2 3-byte header, response `b8 f1 29`):
    - `b8 29 f1 02 21 02 41` -> 17-byte response (DSC offsets / keep-alive, default freq `20`)
    - `b8 29 f1 03 22 01 f5 b5` -> 17-byte response (Steering angle, default freq `1`)
    - `b8 29 f1 02 21 06 45` -> 20-byte response (Brake pressure, Yaw rate, Lat G, default freq `1`)
- **Inter-request delay**: Configured in `App/Store.qml` / `App/Configuration.qml` and persisted via `Settings` (defaults: `20` ms Bluetooth for Deep OBD K-Line turnaround headroom, `15` ms USB serial, `0` ms WiFi).
- **E46 OBD2 Pinout**: DME (`0x12`) is on OBD2 **Pin 7** and DSC MK60 (`0x29`) is on **Pin 8**; standard single K+DCAN cables bridge Pins 7 and 8 together. Optional PT-CAN mod routes 500 kbps PT-CAN High/Low to **Pins 6 & 14** (see `doc/pt-can.md`).
- See `doc/k-line.md` and `doc/pt-can.md` for detailed protocol specs and architecture.

## Conventions & Caveats

- **Formatting**: Follow `App/.clang-format` (LLVM-based, 2-space indent, 80-column limit for C++, 100-column limit for JS/QML).
- **QML Structure**: Keep declarative layout in `*Form.ui.qml` and imperative bindings/handlers in the matching `*.qml`. Register any new QML/icon files in `App/qml.qrc`.
- **Android Overrides**: Changes to `App/Store.qml` or `App/SerialPort.qml` may also need mirroring in `App/+android/Store.qml` or `App/+android/SerialPort.qml`.
- **Android Permissions & Storage**: Use Qt 6's `QCoreApplication::requestPermission()` (`QLocationPermission`, and future `QBluetoothPermission`) rather than removed Qt 5 `QtAndroid` APIs. Do not re-add `WRITE_EXTERNAL_STORAGE`/`READ_EXTERNAL_STORAGE` (disallowed for Google Play API 33+); handle `content://` URIs directly with `QFile`.
- **Tracked IDE File**: `App/CMakeLists.txt.user` is committed in git; avoid modifying it unless intentionally cleaning up repo hygiene.
- **Tests**: Unit tests live in `App/tests/` using `Qt6::Test` and `CTest` (enabled automatically on desktop builds when `BUILD_TESTING=ON`, skipped on Android). Run with:
  ```bash
  cmake -S App -B build-App -G Ninja -DBUILD_TESTING=ON
  cmake --build build-App
  QT_QPA_PLATFORM=offscreen ctest --test-dir build-App --output-on-failure
  ```
  PRs and pushes to `master`/`main` are checked by `.github/workflows/ci.yml`.
