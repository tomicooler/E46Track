# E46Track Development & Release Environment Setup

This guide explains how to set up a development environment from scratch (Arch Linux desktop + Qt 6 + Android SDK/NDK) and how to build, verify, and sign a Google Play–ready Android App Bundle (`.aab`).

---

## 1. Desktop Linux Setup (Arch Linux)

### 1.1 Install System & Qt 6 Packages
```bash
sudo pacman -S --needed \
  base-devel git cmake ninja clang go \
  qt6-base qt6-declarative qt6-positioning qt6-serialport \
  qt6-svg qt6-tools qt6-translations qt6-connectivity qt6-sensors \
  bluez bluez-utils
```
- `qt6-connectivity` and `bluez*` provide Bluetooth OBD support (`Qt6::Bluetooth`).
- `qt6-sensors` is optional on desktop Linux (required on Android for phone IMU yaw/lateral G in PT-CAN mode).
- `go` is only needed if working on `raspberry/webapp`.

### 1.2 USB K+DCAN Serial Access (Optional — Desktop / Raspberry Pi)
Add your user to the `uucp` group (re-login required) to access `/dev/ttyUSB0`:
```bash
sudo usermod -aG uucp "$USER"
```
To reduce FTDI USB serial latency from 16 ms to 1 ms, see `raspberry/42-latency-ttyUSB0.rules` and `raspberry/latency_fixer.sh` (adjusting the script path for your machine).

### 1.3 Build & Test Locally
Build the desktop app and mock ECU server:
```bash
cmake -S App -B build-App -G Ninja
cmake --build build-App

cmake -S TestServer -B build-TestServer -G Ninja
cmake --build build-TestServer
```
Run end-to-end without a car:
```bash
./build-TestServer/TestServer &
./build-App/App
```
In `App`, open **Settings -> WiFi**, enter `127.0.0.1` and port `35000`, and click **Connect**.

---

## 2. Android Build Environment (Docker — Recommended)

Using the provided `docker/android.Dockerfile` and `docker/build-android.sh` gives you a pinned, reproducible Android toolchain (Ubuntu 24.04 + JDK 17 + Android SDK 36 + Build-Tools 36 + NDK r28+ + matching Qt 6.10+ host and `arm64-v8a`/`armeabi-v7a` binaries) without mixing Arch's rolling Qt host version with `aqtinstall` Android kits.

### 2.1 Prerequisites (Arch Linux)
```bash
sudo pacman -S --needed docker android-tools android-udev
sudo systemctl enable --now docker
sudo usermod -aG docker "$USER"   # re-login required
```

### 2.2 Build a Signed Multi-ABI `.aab` with One Command
The helper script builds the Docker image on first run, caches Gradle downloads in `~/.cache/e46track-gradle`, mounts your upload keystore read-only at runtime (passwords prompted via `read -s`), builds the signed `.aab`, and automatically verifies both the signature and 16 KB ELF alignment:
```bash
./docker/build-android.sh \
  --keystore "$HOME/.android-keys/e46track-upload.jks" \
  --alias e46track
```
For a fast local debug `.apk` (arm64-v8a only) to sideload via `adb`:
```bash
./docker/build-android.sh --target apk --build-type Debug --arm64-only
adb install -r build-android-debug/android-build/build/outputs/apk/debug/android-build-debug.apk
```
To override Qt/NDK/SDK versions when building the image:
```bash
docker build -f docker/android.Dockerfile \
  --build-arg QT_VERSION=6.10.3 \
  --build-arg ANDROID_NDK_VERSION=28.2.13676358 \
  -t e46track-android:latest .
```

---

## 3. Android Build Environment (Native Setup from Zero)

If you prefer building Android directly on your host (or inside Qt Creator) without Docker:

Google Play requires:
- **Android App Bundle (`.aab`)** with 64-bit support (`arm64-v8a`; `armeabi-v7a` optional for older 32-bit devices).
- **Target API level 36** (Android 16) for new releases / updates starting Aug 2026.
- **16 KB memory page-size alignment** for all native `.so` libraries — this requires **NDK r28+**, **AGP 8.5.1+** (supplied automatically by Qt 6.10+), and **Qt 6.10+** (or commercial Qt 6.8.5+) prebuilt Android binaries.

### 3.1 Install JDK 17 & Android Host Tools (Arch Linux)
Qt 6 Android Gradle builds standardize on **JDK 17**:
```bash
sudo pacman -S --needed jdk17-openjdk android-tools android-udev unzip python-pipx
```
Verify JDK 17 is installed at `/usr/lib/jvm/java-17-openjdk` (you can either export `JAVA_HOME` per shell or set it system-wide with `sudo archlinux-java set java-17-openjdk`).

### 3.2 Install Android SDK Command-Line Tools, Platform 36 & NDK r28+
If you don't already have Android Studio / `~/Android/Sdk`, bootstrap the SDK purely from the CLI:
```bash
mkdir -p "$HOME/Android/Sdk/cmdline-tools"
cd /tmp
# Download the latest "Command line tools only" for Linux from:
# https://developer.android.com/studio#command-tools
curl -fLO https://dl.google.com/android/repository/commandlinetools-linux-13114758_latest.zip
unzip -q commandlinetools-linux-*.zip -d "$HOME/Android/Sdk/cmdline-tools"
mv "$HOME/Android/Sdk/cmdline-tools/cmdline-tools" "$HOME/Android/Sdk/cmdline-tools/latest"
rm -f commandlinetools-linux-*.zip
```
Accept licenses and install Platform 36, Build-Tools 36, Platform-Tools, and NDK r28+:
```bash
export ANDROID_SDK_ROOT="$HOME/Android/Sdk"
export JAVA_HOME="/usr/lib/jvm/java-17-openjdk"
export PATH="$ANDROID_SDK_ROOT/cmdline-tools/latest/bin:$ANDROID_SDK_ROOT/platform-tools:$PATH"

yes | sdkmanager --sdk_root="$ANDROID_SDK_ROOT" --licenses
sdkmanager --sdk_root="$ANDROID_SDK_ROOT" \
  "platform-tools" \
  "platforms;android-36" \
  "build-tools;36.0.0" \
  "ndk;28.2.13676358"
```
*(You can check newer NDK r28/r29 patch versions with `sdkmanager --list | grep ndk`.)*

### 3.3 Install Qt 6 for Android (with Matching Host Tools)
Arch Linux's `qt6-*` packages are Linux x86_64 only. Furthermore, Qt 6 cross-compilation requires `QT_HOST_PATH` to be the **exact same Qt 6 version** as the Android target binaries (so you cannot mix Arch's rolling Qt 6.12 host with a Qt 6.10 Android kit).

Install both Android ABIs and the matching Linux host kit via `aqtinstall` (or the official Qt Online Installer):
```bash
pipx install aqtinstall

# Check available 6.10+ versions:
aqt list-qt linux android

# Set the Qt version you want (must be >= 6.10.0 for 16 KB prebuilts):
QT_VER="6.10.2"
QT_DIR="$HOME/Qt"

# Install arm64-v8a + matching Linux host (gcc_64) via --autodesktop:
aqt install-qt linux android "$QT_VER" android_arm64_v8a \
  -m qtpositioning qtconnectivity qtsensors --autodesktop -O "$QT_DIR"

# Install armeabi-v7a (needed for multi-ABI builds):
aqt install-qt linux android "$QT_VER" android_armv7 \
  -m qtpositioning qtconnectivity qtsensors -O "$QT_DIR"
```
This produces:
```text
~/Qt/6.10.2/
├── gcc_64/             # Host tools (moc, rcc, androiddeployqt)
├── android_arm64_v8a/  # 64-bit Android target
└── android_armv7/      # 32-bit Android target
```

### 3.4 OpenSSL on Android — Not Needed
E46Track communicates with the WiFi OBD adapter via plain `QTcpSocket` (no HTTPS / `QSslSocket`). You **do not** need to bundle OpenSSL (`libssl_3.so` / `libcrypto_3.so`), which also avoids maintaining 16 KB-aligned OpenSSL builds for Google Play.

*(If HTTPS support is ever added in the future, build or fetch 16 KB-aligned OpenSSL 3.x compiled with NDK r28+ and attach it via `QT_ANDROID_EXTRA_LIBS` in `App/CMakeLists.txt`.)*

---

## 4. Signing Keystore Setup

- **Updating the existing Google Play listing (`com.tomicooler.bmw.e46track`)**: Use your existing upload keystore (`.jks` / `.keystore`). If you lost it and Google Play App Signing is enabled, you can request an upload key reset in Play Console under **Setup -> App signing**.
- **Creating a new upload keystore** (first-time setup or after an upload key reset):
  ```bash
  mkdir -p "$HOME/.android-keys"
  chmod 700 "$HOME/.android-keys"

  keytool -genkeypair -v \
    -keystore "$HOME/.android-keys/e46track-upload.jks" \
    -storetype PKCS12 \
    -keyalg RSA \
    -keysize 4096 \
    -validity 10000 \
    -alias e46track
  ```
- **Never commit** your keystore file or passwords to git. Keep an encrypted backup offline.

---

## 5. Preparing a Release (Updating Version & Metadata)

All Android version and SDK metadata lives in **`App/CMakeLists.txt`** (not hardcoded in `AndroidManifest.xml`):

1. Bump the user-facing version name in `App/CMakeLists.txt`:
   ```cmake
   project(App VERSION 2.0 LANGUAGES CXX)
   ```
2. Increment **`QT_ANDROID_VERSION_CODE`** in `App/CMakeLists.txt` (must be strictly greater than every previous Play Console upload — v1.9 was `10`, v2.0 is `11`):
   ```cmake
   if(ANDROID)
     set_target_properties(App PROPERTIES
       QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
       QT_ANDROID_PACKAGE_NAME "com.tomicooler.bmw.e46track"
       QT_ANDROID_MIN_SDK_VERSION 28
       QT_ANDROID_TARGET_SDK_VERSION 36
       QT_ANDROID_VERSION_CODE 11
       QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
       QT_ANDROID_ABIS "arm64-v8a;armeabi-v7a"
     )
   endif()
   ```
3. Update `privacy_policy.md` or Play Console Data Safety / permission declarations if you add new permissions (e.g., Bluetooth in a future release).
4. Commit the version bump and tag the release:
   ```bash
   git tag -a v2.0 -m "Release v2.0"
   ```

---

## 6. Building a Signed Multi-ABI `.aab` (Native Host CLI)

*(If using Docker, just run `./docker/build-android.sh --keystore ... --alias ...` from Section 2.2 instead.)*

### 6.1 Export Toolchain & Keystore Environment Variables
Use `read -s` so keystore passwords are not saved in shell history:
```bash
export JAVA_HOME="/usr/lib/jvm/java-17-openjdk"
export ANDROID_SDK_ROOT="$HOME/Android/Sdk"
export ANDROID_NDK_ROOT="$ANDROID_SDK_ROOT/ndk/28.2.13676358"
export QT_VER="6.10.2"
export QT_ANDROID_ROOT="$HOME/Qt/$QT_VER/android_arm64_v8a"
export QT_HOST_PATH="$HOME/Qt/$QT_VER/gcc_64"

export QT_ANDROID_KEYSTORE_PATH="$HOME/.android-keys/e46track-upload.jks"
export QT_ANDROID_KEYSTORE_ALIAS="e46track"
read -rsp "Keystore store password: " QT_ANDROID_KEYSTORE_STORE_PASS && echo
read -rsp "Keystore key password: "   QT_ANDROID_KEYSTORE_KEY_PASS && echo
export QT_ANDROID_KEYSTORE_STORE_PASS
export QT_ANDROID_KEYSTORE_KEY_PASS
```

### 6.2 Configure & Build the Signed `.aab`
```bash
rm -rf build-android-release

"$QT_ANDROID_ROOT/bin/qt-cmake" \
  -S App \
  -B build-android-release \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DQT_HOST_PATH="$QT_HOST_PATH" \
  -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
  -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
  -DQT_ANDROID_BUILD_ALL_ABIS=TRUE \
  -DQT_ANDROID_SIGN_AAB=TRUE

cmake --build build-android-release --target aab
```
The signed Play-Store-ready bundle is generated at:
```text
build-android-release/android-build/build/outputs/bundle/release/android-build-release.aab
```

### 6.3 Building an `.apk` for Local USB Device Testing
To sideload onto a connected phone via `adb` (unsigned debug or signed release):
```bash
cmake --build build-android-release --target apk
adb install -r build-android-release/android-build/build/outputs/apk/release/android-build-release-signed.apk
```
*(Or use `-DCMAKE_BUILD_TYPE=Debug` without `-DQT_ANDROID_SIGN_AAB=TRUE` for quick local debug APKs.)*

---

## 7. Pre-Publish Verification Checklist

Before uploading to Google Play Console:

1. **Verify the AAB signature**:
   ```bash
   jarsigner -verify -verbose -certs \
     build-android-release/android-build/build/outputs/bundle/release/android-build-release.aab
   ```
   Confirm it ends with `jar verified.` and shows your upload certificate.

2. **Verify 16 KB ELF page alignment** on every `.so` inside the `.aab`:
   ```bash
   tmpdir=$(mktemp -d)
   unzip -q build-android-release/android-build/build/outputs/bundle/release/android-build-release.aab 'base/lib/*' -d "$tmpdir"
   OBJDUMP="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-objdump"
   for so in "$tmpdir"/base/lib/arm64-v8a/*.so; do
     align=$("$OBJDUMP" -p "$so" | awk '/LOAD/{print $NF}' | sort -u | tr '\n' ' ')
     echo "$(basename "$so"): $align"
   done
   rm -rf "$tmpdir"
   ```
   Every `arm64-v8a/*.so` must report `2**14` (16 KB) or higher (`2**16`), **never** `2**12` (4 KB).

3. **Test the bundle on a real Android 15/16 device** (or via Google Play Internal Testing / `bundletool`):
   - Confirm edge-to-edge UI does not overlap the status bar or navigation bar.
   - Confirm runtime GPS permission dialog appears and denying it does **not** crash/exit the app.
   - Connect to `TestServer` or WiFi OBD adapter, start/stop CSV recording, and open the saved CSV in **Replay** (`content://` URI).

4. **Upload to Google Play Console**:
   - Upload `android-build-release.aab` to the **Internal testing** track first, verify Play Console pre-launch reports (no 16 KB warnings, no target SDK warnings, no permission policy issues), then promote to **Production**.
