#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

IMAGE="e46track-android:latest"
BUILD_IMAGE=0
TARGET="aab"
BUILD_TYPE="Release"
BUILD_DIR="build-android-release"
BUILD_DIR_SET=0
KEYSTORE=""
KEY_ALIAS=""
VERIFY=1
ALL_ABIS=1
GRADLE_CACHE="${HOME}/.cache/e46track-gradle"
ANDROID_CACHE="${HOME}/.cache/e46track-android"

usage() {
  cat <<EOF
Build E46Track for Android inside Docker (reproducible Qt 6 + NDK r28+ toolchain).

Usage:
  $(basename "$0") [options]

Options:
  --target <aab|apk>        Build target (default: aab)
  --build-type <Release|Debug>
                            CMake build type (default: Release)
  --build-dir <dir>         Build directory relative to repo root
                            (default: build-android-release or build-android-debug)
  --keystore <path>         Path to upload keystore (.jks/.keystore) to sign AAB/APK
  --alias <name>            Key alias inside the keystore (required with --keystore)
  --arm64-only              Build only arm64-v8a instead of all ABIs (faster for testing)
  --no-verify               Skip jarsigner and 16 KB ELF page-alignment verification
  --build-image             Force (re)building the Docker image before compiling
  --image <name>            Docker image tag (default: ${IMAGE})
  -h, --help                Show this help message

Environment variables (optional; prompted interactively if --keystore is set):
  QT_ANDROID_KEYSTORE_STORE_PASS
  QT_ANDROID_KEYSTORE_KEY_PASS

Examples:
  # Signed multi-ABI Release AAB ready for Google Play:
  $(basename "$0") --keystore ~/.android-keys/e46track-upload.jks --alias e46track

  # Fast unsigned arm64-v8a Debug APK for local adb sideloading:
  $(basename "$0") --target apk --build-type Debug --arm64-only
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --target)
      TARGET="$2"
      shift 2
      ;;
    --build-type)
      BUILD_TYPE="$2"
      shift 2
      ;;
    --build-dir)
      BUILD_DIR="$2"
      BUILD_DIR_SET=1
      shift 2
      ;;
    --keystore)
      KEYSTORE="$2"
      shift 2
      ;;
    --alias)
      KEY_ALIAS="$2"
      shift 2
      ;;
    --arm64-only)
      ALL_ABIS=0
      shift
      ;;
    --no-verify)
      VERIFY=0
      shift
      ;;
    --build-image)
      BUILD_IMAGE=1
      shift
      ;;
    --image)
      IMAGE="$2"
      shift 2
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown argument: $1" >&2
      usage >&2
      exit 2
      ;;
  esac
done

if [[ "${TARGET}" != "aab" && "${TARGET}" != "apk" ]]; then
  echo "Error: --target must be 'aab' or 'apk'." >&2
  exit 2
fi

if [[ "${BUILD_TYPE}" != "Release" && "${BUILD_TYPE}" != "Debug" ]]; then
  echo "Error: --build-type must be 'Release' or 'Debug'." >&2
  exit 2
fi

if [[ "${BUILD_DIR_SET}" -eq 0 && "${BUILD_TYPE}" == "Debug" ]]; then
  BUILD_DIR="build-android-debug"
fi

SIGNED=0
if [[ -n "${KEYSTORE}" ]]; then
  if [[ ! -f "${KEYSTORE}" ]]; then
    echo "Error: Keystore file not found: ${KEYSTORE}" >&2
    exit 1
  fi
  if [[ -z "${KEY_ALIAS}" ]]; then
    echo "Error: --alias is required when --keystore is specified." >&2
    exit 2
  fi
  KEYSTORE="$(realpath "${KEYSTORE}")"
  SIGNED=1
fi

if [[ "${BUILD_IMAGE}" -eq 1 ]] || ! docker image inspect "${IMAGE}" >/dev/null 2>&1; then
  echo "==> Building Docker image ${IMAGE}..."
  docker build -f "${REPO_ROOT}/docker/android.Dockerfile" -t "${IMAGE}" "${REPO_ROOT}"
fi

mkdir -p "${GRADLE_CACHE}" "${ANDROID_CACHE}"

DOCKER_ARGS=(
  --rm
  --user "$(id -u):$(id -g)"
  -e HOME=/tmp
  -e ANDROID_USER_HOME=/android-user-home
  -e GRADLE_USER_HOME=/gradle-cache
  -e "E46_TARGET=${TARGET}"
  -e "E46_BUILD_TYPE=${BUILD_TYPE}"
  -e "E46_BUILD_DIR=${BUILD_DIR}"
  -e "E46_ALL_ABIS=${ALL_ABIS}"
  -e "E46_SIGNED=${SIGNED}"
  -e "E46_VERIFY=${VERIFY}"
  -v "${REPO_ROOT}:/src"
  -v "${GRADLE_CACHE}:/gradle-cache"
  -v "${ANDROID_CACHE}:/android-user-home"
  -v "${ANDROID_CACHE}:/tmp/.android"
  -w /src
)

if [[ "${SIGNED}" -eq 1 ]]; then
  if [[ -z "${QT_ANDROID_KEYSTORE_STORE_PASS:-}" ]]; then
    read -rsp "Keystore store password: " QT_ANDROID_KEYSTORE_STORE_PASS
    echo
  fi
  if [[ -z "${QT_ANDROID_KEYSTORE_KEY_PASS:-}" ]]; then
    read -rsp "Keystore key password: " QT_ANDROID_KEYSTORE_KEY_PASS
    echo
  fi
  export QT_ANDROID_KEYSTORE_STORE_PASS
  export QT_ANDROID_KEYSTORE_KEY_PASS

  DOCKER_ARGS+=(
    -v "${KEYSTORE}:/run/keystore/upload.jks:ro"
    -e QT_ANDROID_KEYSTORE_PATH=/run/keystore/upload.jks
    -e "QT_ANDROID_KEYSTORE_ALIAS=${KEY_ALIAS}"
    -e QT_ANDROID_KEYSTORE_STORE_PASS
    -e QT_ANDROID_KEYSTORE_KEY_PASS
  )
fi

echo "==> Building Android ${BUILD_TYPE} ${TARGET} in ${BUILD_DIR}..."
docker run "${DOCKER_ARGS[@]}" "${IMAGE}" bash -euo pipefail -c '
  CMAKE_ARGS=(
    -S App
    -B "${E46_BUILD_DIR}"
    -G Ninja
    -DCMAKE_BUILD_TYPE="${E46_BUILD_TYPE}"
    -DQT_HOST_PATH="${QT_HOST_PATH}"
    -DANDROID_SDK_ROOT="${ANDROID_SDK_ROOT}"
    -DANDROID_NDK_ROOT="${ANDROID_NDK_ROOT}"
  )

  if [[ "${E46_ALL_ABIS}" -eq 1 ]]; then
    CMAKE_ARGS+=(-DQT_ANDROID_BUILD_ALL_ABIS=TRUE)
  else
    CMAKE_ARGS+=(-DQT_ANDROID_BUILD_ALL_ABIS=FALSE -DANDROID_ABI=arm64-v8a)
  fi

  if [[ "${E46_SIGNED}" -eq 1 ]]; then
    if [[ "${E46_TARGET}" == "aab" ]]; then
      CMAKE_ARGS+=(-DQT_ANDROID_SIGN_AAB=TRUE)
    else
      CMAKE_ARGS+=(-DQT_ANDROID_SIGN_APK=TRUE)
    fi
  fi

  "${QT_ANDROID_ARM64}/bin/qt-cmake" "${CMAKE_ARGS[@]}"
  cmake --build "${E46_BUILD_DIR}" --target "${E46_TARGET}"

  if [[ "${E46_VERIFY}" -eq 1 && "${E46_TARGET}" == "aab" ]]; then
    BUILD_TYPE_LOWER=$(echo "${E46_BUILD_TYPE}" | tr "[:upper:]" "[:lower:]")
    AAB_PATH="${E46_BUILD_DIR}/android-build/build/outputs/bundle/${BUILD_TYPE_LOWER}/android-build-${BUILD_TYPE_LOWER}.aab"
    if [[ ! -f "${AAB_PATH}" ]]; then
      echo "Warning: Could not find expected AAB at ${AAB_PATH}" >&2
      exit 0
    fi

    if [[ "${E46_SIGNED}" -eq 1 ]]; then
      echo "==> Verifying AAB signature..."
      jarsigner -verify -certs "${AAB_PATH}"
    fi

    echo "==> Verifying 16 KB ELF page alignment (arm64-v8a)..."
    TMPDIR=$(mktemp -d)
    trap '\''rm -rf "${TMPDIR}"'\'' EXIT
    unzip -q "${AAB_PATH}" "base/lib/arm64-v8a/*" -d "${TMPDIR}"
    OBJDUMP="${ANDROID_NDK_ROOT}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-objdump"
    FAILED=0
    for so in "${TMPDIR}"/base/lib/arm64-v8a/*.so; do
      align=$("${OBJDUMP}" -p "${so}" | awk "/LOAD/{print \$NF}" | sort -u | tr "\n" " ")
      echo "  $(basename "${so}"): ${align}"
      if echo "${align}" | grep -q "2\*\*12"; then
        echo "  ERROR: $(basename "${so}") is 4 KB aligned (2**12), not 16 KB aligned!" >&2
        FAILED=1
      fi
    done
    if [[ "${FAILED}" -ne 0 ]]; then
      exit 1
    fi
    echo "==> Ready: ${AAB_PATH}"
  fi
'
