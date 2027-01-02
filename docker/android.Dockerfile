# Reproducible Qt 6 + Android SDK/NDK build image for E46Track
# Targets Google Play API 36 (Android 16) with NDK r28+ and Qt 6.10+ (16 KB page-size compliant).
#
# Build:
#   docker build -f docker/android.Dockerfile -t e46track-android .
# Or use the helper script:
#   ./docker/build-android.sh --help

FROM ubuntu:24.04

ARG QT_VERSION=6.10.2
ARG ANDROID_API=36
ARG ANDROID_BUILD_TOOLS=36.0.0
ARG ANDROID_NDK_VERSION=28.2.13676358
ARG CMDLINE_TOOLS_REV=13114758

ENV DEBIAN_FRONTEND=noninteractive \
    JAVA_HOME=/usr/lib/jvm/java-17-openjdk-amd64 \
    ANDROID_SDK_ROOT=/opt/android-sdk \
    ANDROID_HOME=/opt/android-sdk \
    ANDROID_NDK_ROOT=/opt/android-sdk/ndk/${ANDROID_NDK_VERSION} \
    QT_VERSION=${QT_VERSION} \
    QT_ROOT=/opt/qt \
    QT_HOST_PATH=/opt/qt/${QT_VERSION}/gcc_64 \
    QT_ANDROID_ARM64=/opt/qt/${QT_VERSION}/android_arm64_v8a \
    QT_ANDROID_ARMV7=/opt/qt/${QT_VERSION}/android_armv7 \
    GRADLE_USER_HOME=/gradle-cache

ENV PATH="${JAVA_HOME}/bin:${ANDROID_SDK_ROOT}/cmdline-tools/latest/bin:${ANDROID_SDK_ROOT}/platform-tools:${QT_HOST_PATH}/bin:${PATH}"

# 1. System build tools, JDK 17, Python (for aqtinstall), and runtime libs needed by Qt host tools
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates \
    cmake \
    curl \
    git \
    libdbus-1-3 \
    libegl1 \
    libfontconfig1 \
    libgl1 \
    libglib2.0-0t64 \
    libxkbcommon0 \
    ninja-build \
    openjdk-17-jdk-headless \
    python3 \
    python3-venv \
    unzip \
    && rm -rf /var/lib/apt/lists/*

# 2. Android SDK command-line tools, Platform 36, Build-Tools 36, and NDK r28+
RUN mkdir -p "${ANDROID_SDK_ROOT}/cmdline-tools" \
    && curl -fsSL "https://dl.google.com/android/repository/commandlinetools-linux-${CMDLINE_TOOLS_REV}_latest.zip" \
         -o /tmp/cmdline-tools.zip \
    && unzip -q /tmp/cmdline-tools.zip -d "${ANDROID_SDK_ROOT}/cmdline-tools" \
    && mv "${ANDROID_SDK_ROOT}/cmdline-tools/cmdline-tools" "${ANDROID_SDK_ROOT}/cmdline-tools/latest" \
    && rm -f /tmp/cmdline-tools.zip \
    && yes | sdkmanager --sdk_root="${ANDROID_SDK_ROOT}" --licenses >/dev/null \
    && sdkmanager --sdk_root="${ANDROID_SDK_ROOT}" \
         "platform-tools" \
         "platforms;android-${ANDROID_API}" \
         "build-tools;${ANDROID_BUILD_TOOLS}" \
         "ndk;${ANDROID_NDK_VERSION}"

# 3. Matching Qt 6 desktop host tools + Android ABIs (arm64-v8a & armeabi-v7a)
RUN python3 -m venv /opt/aqt-venv \
    && /opt/aqt-venv/bin/pip install --no-cache-dir aqtinstall \
    && /opt/aqt-venv/bin/aqt install-qt linux desktop "${QT_VERSION}" linux_gcc_64 \
         -m qtpositioning qtconnectivity qtsensors -O "${QT_ROOT}" \
    && /opt/aqt-venv/bin/aqt install-qt linux android "${QT_VERSION}" android_arm64_v8a \
         -m qtpositioning qtconnectivity qtsensors -O "${QT_ROOT}" \
    && /opt/aqt-venv/bin/aqt install-qt linux android "${QT_VERSION}" android_armv7 \
         -m qtpositioning qtconnectivity qtsensors -O "${QT_ROOT}" \
    && rm -rf /opt/aqt-venv

WORKDIR /src
