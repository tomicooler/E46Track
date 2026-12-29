# AGENTS.md

Guidance for coding agents working on **E46Track**, a Qt/QML real-time telemetry, logging, and video-frame replay application for the BMW E46 M3 (MSS54 DME + MK60 DSC) communicating via BMW DS2 / KWP-over-DS2 over K-Line (USB K+DCAN cable or WiFi K+DCAN TCP bridge).

## Repository Layout

- `App/` — Main Qt/QML C++17 application (desktop Linux, Android, and Raspberry Pi via `qt5-webglplugin`).
  - `App/CMakeLists.txt` — CMake build definition (**note**: source files are listed separately inside `if(ANDROID)` and `else()`; update both blocks when adding/removing cross-platform files).
  - `App/main.cpp` — Registers QML types under `com.tomicooler.e46track 1.0`, requests Android permissions, loads `qrc:/main.qml`.
  - `App/ds2message.h` — `DS2Message` serializer and `DS2Parser` stream parser (supports 1-byte ECU DS2 frames for DME `0x12` and 3-byte header KWP-over-DS2 frames for DSC `b829f1` / `b8f129`, both with XOR checksum).
  - `App/facade.{h,cpp}` — Polling state machine (`Facade`), requester list, response timeout timer (5000 ms), and inter-request delay (`m_delay`).
  - `App/requester.h` — `Requester` frequency scheduling and response length validation.
  - `App/extractors.h` — Byte extractors (`SignedTwoByteExtractor`, `SignedTwoStepByteExtractor`) and `ModelUpdater` subclasses (`Throttle`, `RPM`, `Speed`, `SteeringAngle`, `Brake`, `Yaw`, `LatG`).
  - `App/serialinterface.{h,cpp}` — `QSerialPort` transport (9600 baud, 8E1: 8 data bits, even parity, 1 stop bit). Compiled on non-Android targets only.
  - `App/tcpinterface.{h,cpp}` — `QTcpSocket` transport for WiFi K+DCAN adapters (port 35000). Wraps outgoing DS2 messages in the 9-byte adapter header `000212c02100003c00` + 1-byte length + payload + 8-bit sum checksum.
  - `App/model.{h,cpp}` — Telemetry `Model` (`Q_PROPERTY` bindings + `updated()` signal fired once per full polling cycle).
  - `App/location.{h,cpp}` — Optional GPS via `QGeoPositionInfoSource` (pauses updates when app leaves `ApplicationActive` for Android policy compliance).
  - `App/datalogger.{h,cpp}` — CSV logger writing `e46track_<timestamp>.csv` to `QStandardPaths::DownloadLocation` on each `Model::updated()`.
  - `App/replaymodel.{h,cpp}` — Loads logged CSVs, linearly interpolates to 60 fps, drives replay UI, and exports frames + `input.txt` / `ffmpeg.sh` for video rendering.
  - `App/converter.{h,cpp}` — Linear range mapping helper used by QML gauges.
  - `App/*.qml`, `App/*Form.ui.qml`, `App/qml.qrc` — Qt Quick Controls 2 UI (`*Form.ui.qml` layout separated from `*.qml` logic).
  - `App/+android/` — QML file-selector overrides (`Store.qml`, `SerialPort.qml`) that hide serial support on Android.
  - `App/android/` — Android Gradle project and `AndroidManifest.xml` (legacy Qt5 / Gradle 3.5.0 / SDK 30).
  - `App/.clang-format` — C++ and JS/QML formatting configuration.
- `TestServer/` — Standalone Qt5 TCP mock server listening on port `35000`. Strips the WiFi K+DCAN framing header and replies with captured sample hex responses for all 5 ECU requests.
- `raspberry/` — Raspberry Pi (Arch Linux ARM) deployment assets:
  - `webapp/main.go` — Go launcher web server on `:5000` serving `static/` and `~/Downloads` at `/downloads/`.
  - `e46track.service`, `e46launcher.service`, `bbpi.service`, `bbpi.socket` — systemd units (`App -platform webgl:port=8080`).
  - `42-latency-ttyUSB0.rules`, `latency_fixer.sh` — udev rule setting FTDI USB serial `latency_timer` to `1` ms.
- `doc/` — Reverse-engineering notes, calibration charts, and screenshots.

## Build & Run

### Requirements
- CMake (3.5+; update `cmake_minimum_required` if modernizing), C++17 compiler, Qt 5.15 (`Core`, `Quick`, `QuickControls2`, `Network`, `Svg`, `LinguistTools`, `Location`/`Positioning`, plus `SerialPort` on desktop or `AndroidExtras` on Android).
  - **Known quirk in `App/CMakeLists.txt`**: `find_package(Qt5 ...)` requests `Location` while `target_link_libraries` links `Qt5::Positioning`. On systems without `qt5-location` installed (e.g., if only Qt 6 or base Qt 5 is present), `App` configure will fail until `qt5-location` is installed or the app is migrated to Qt 6.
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
./build-TestServer/TestServer
```
To test end-to-end without a car, start `TestServer` and connect via **WiFi** in `App` to `127.0.0.1` port `35000`.

### Raspberry Pi Launcher (`raspberry/webapp`)
```bash
cd raspberry/webapp
go run main.go
```

## Protocol & Hardware Notes

- **Bus & Serial Settings**: E46 K-Line DS2 runs at **9600 baud, 8E1** (8 data bits, even parity, 1 stop bit; 11 bits/byte). K-Line is single-wire half-duplex, so USB serial cables echo every transmitted request back to RX; `Facade::dataReceived()` filters echoes via `isResponse()`.
- **ECUs & Requests** (defined in `App/facade.cpp`):
  - DME MSS54 (`0x12`, DS2 1-byte address):
    - `12 05 0b 03 1f` -> 39-byte response (Throttle + RPM, default freq `1`)
    - `12 05 0b 13 0f` -> 94-byte response (Speed, default freq `0` / disabled)
  - DSC MK60 (`b8 29 f1`, KWP-over-DS2 3-byte header, response `b8 f1 29`):
    - `b8 29 f1 02 21 02 41` -> 17-byte response (DSC offsets / keep-alive, default freq `20`)
    - `b8 29 f1 03 22 01 f5 b5` -> 17-byte response (Steering angle, default freq `1`)
    - `b8 29 f1 02 21 06 45` -> 20-byte response (Brake pressure, Yaw rate, Lat G, default freq `1`)
- **Inter-request delay**: Configured in `App/Store.qml` (`40` ms for `SerialInterface`, `0` ms for `TCPInterface`).
- **E46 OBD2 Pinout**: DME (`0x12`) is on OBD2 **Pin 7** and DSC MK60 (`0x29`) is on **Pin 8**; standard single K+DCAN cables bridge Pins 7 and 8 together.

## Conventions & Caveats

- **Formatting**: Follow `App/.clang-format` (LLVM-based, 2-space indent, 80-column limit for C++, 100-column limit for JS/QML).
- **QML Structure**: Keep declarative layout in `*Form.ui.qml` and imperative bindings/handlers in the matching `*.qml`. Register any new QML/icon files in `App/qml.qrc`.
- **Android Overrides**: Changes to `App/Store.qml` or `App/SerialPort.qml` may also need mirroring in `App/+android/Store.qml` or `App/+android/SerialPort.qml`.
- **Tracked IDE File**: `App/CMakeLists.txt.user` is committed in git; avoid modifying it unless intentionally cleaning up repo hygiene.
- **Tests**: There is currently no automated test suite. When adding protocol/parser/extractor logic, prefer adding unit tests (e.g., `QtTest` / CTest) covering `DS2Parser`, `extractors.h`, and `Requester` since they are self-contained.
