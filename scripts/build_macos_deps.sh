#!/usr/bin/env bash
set -euo pipefail

# Builds static libsndfile 1.2.2 and portaudio 19.7.0 for macOS (native arch)
# and installs them into src/libs/{libsndfile,portaudio}/{lib,include}.

if [ "$(uname -s)" != "Darwin" ]; then
    echo "Error: scripts/build_macos_deps.sh is intended to run on macOS." >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

ARCH="$(uname -m)"
if [ "$ARCH" != "arm64" ] && [ "$ARCH" != "x86_64" ]; then
    echo "Error: unsupported macOS architecture: ${ARCH} (expected arm64 or x86_64)." >&2
    exit 1
fi

if [ -z "${MACOSX_DEPLOYMENT_TARGET:-}" ]; then
    if [ "$ARCH" = "arm64" ]; then
        export MACOSX_DEPLOYMENT_TARGET="11.0"
    else
        export MACOSX_DEPLOYMENT_TARGET="10.13"
    fi
fi

DEPS_DIR="${BC_DEPS_DIR:-$HOME/bc-deps}"
BUILD_DIR="${DEPS_DIR}/_build-${ARCH}"

SNDFILE_VERSION="1.2.2"
SNDFILE_ARCHIVE="libsndfile-${SNDFILE_VERSION}.tar.xz"
SNDFILE_URL="https://github.com/libsndfile/libsndfile/releases/download/${SNDFILE_VERSION}/${SNDFILE_ARCHIVE}"
SNDFILE_PREFIX="${DEPS_DIR}/libsndfile"
SNDFILE_LIB="${SNDFILE_PREFIX}/lib/libsndfile.a"

PORTAUDIO_VERSION="19.7.0"
PORTAUDIO_ARCHIVE="pa_stable_v190700_20210406.tgz"
PORTAUDIO_URL="https://files.portaudio.com/archives/${PORTAUDIO_ARCHIVE}"
PORTAUDIO_PREFIX="${DEPS_DIR}/portaudio"
PORTAUDIO_LIB="${PORTAUDIO_PREFIX}/lib/libportaudio.a"

NCPU="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"

echo "==> macOS dependency setup"
echo "    Architecture:            ${ARCH}"
echo "    MACOSX_DEPLOYMENT_TARGET:${MACOSX_DEPLOYMENT_TARGET}"
echo "    Cache directory:         ${DEPS_DIR}"
echo "    Jobs:                    ${NCPU}"

mkdir -p "${DEPS_DIR}" "${BUILD_DIR}"

check_lib_arch() {
    local lib_path="$1"
    local expected_arch="$2"
    if [ ! -f "$lib_path" ]; then
        return 1
    fi
    local info
    info="$(lipo -info "$lib_path" 2>/dev/null || true)"
    echo "$info" | grep -qw "$expected_arch"
}

verify_lib_arch() {
    local lib_path="$1"
    local expected_arch="$2"
    if [ ! -f "$lib_path" ]; then
        echo "Error: expected library not found: ${lib_path}" >&2
        exit 1
    fi
    local info
    info="$(lipo -info "$lib_path")"
    echo "    lipo -info: ${info}"
    if ! echo "$info" | grep -qw "$expected_arch"; then
        echo "Error: architecture mismatch for ${lib_path} (expected ${expected_arch})." >&2
        exit 1
    fi
}

# --- libsndfile 1.2.2 ---
if check_lib_arch "$SNDFILE_LIB" "$ARCH"; then
    echo "==> libsndfile ${SNDFILE_VERSION} already built for ${ARCH} at ${SNDFILE_LIB}"
else
    echo "==> Building libsndfile ${SNDFILE_VERSION} (${ARCH})..."
    rm -rf "${SNDFILE_PREFIX}" "${BUILD_DIR}/libsndfile-${SNDFILE_VERSION}"
    mkdir -p "${SNDFILE_PREFIX}"
    if [ ! -f "${BUILD_DIR}/${SNDFILE_ARCHIVE}" ]; then
        echo "    Downloading ${SNDFILE_URL}..."
        curl -fsSL -o "${BUILD_DIR}/${SNDFILE_ARCHIVE}" "${SNDFILE_URL}"
    fi
    tar -xf "${BUILD_DIR}/${SNDFILE_ARCHIVE}" -C "${BUILD_DIR}"
    pushd "${BUILD_DIR}/libsndfile-${SNDFILE_VERSION}" >/dev/null
    ./configure \
        --disable-shared \
        --enable-static \
        --disable-external-libs \
        --prefix="${SNDFILE_PREFIX}"
    make -j"${NCPU}"
    make install
    popd >/dev/null
    verify_lib_arch "$SNDFILE_LIB" "$ARCH"
fi

# --- portaudio 19.7.0 ---
if check_lib_arch "$PORTAUDIO_LIB" "$ARCH"; then
    echo "==> portaudio ${PORTAUDIO_VERSION} already built for ${ARCH} at ${PORTAUDIO_LIB}"
else
    echo "==> Building portaudio ${PORTAUDIO_VERSION} (${ARCH})..."
    rm -rf "${PORTAUDIO_PREFIX}" "${BUILD_DIR}/portaudio"
    mkdir -p "${PORTAUDIO_PREFIX}"
    if [ ! -f "${BUILD_DIR}/${PORTAUDIO_ARCHIVE}" ]; then
        echo "    Downloading ${PORTAUDIO_URL}..."
        curl -fsSL -o "${BUILD_DIR}/${PORTAUDIO_ARCHIVE}" "${PORTAUDIO_URL}"
    fi
    tar -xzf "${BUILD_DIR}/${PORTAUDIO_ARCHIVE}" -C "${BUILD_DIR}"
    pushd "${BUILD_DIR}/portaudio" >/dev/null
    ./configure \
        --disable-shared \
        --enable-static \
        --disable-mac-universal \
        --prefix="${PORTAUDIO_PREFIX}"
    make -j"${NCPU}"
    make install
    popd >/dev/null
    verify_lib_arch "$PORTAUDIO_LIB" "$ARCH"
fi

# --- Copy libraries and headers into repository src/libs ---
SNDFILE_DEST="${REPO_ROOT}/src/libs/libsndfile"
PORTAUDIO_DEST="${REPO_ROOT}/src/libs/portaudio"

echo "==> Installing static libraries and headers into src/libs..."
mkdir -p "${SNDFILE_DEST}/lib" "${SNDFILE_DEST}/include"
mkdir -p "${PORTAUDIO_DEST}/lib" "${PORTAUDIO_DEST}/include"

cp -f "${SNDFILE_LIB}" "${SNDFILE_DEST}/lib/libsndfile.a"
cp -f "${SNDFILE_PREFIX}/include/"*.h "${SNDFILE_DEST}/include/"
if compgen -G "${SNDFILE_PREFIX}/include/*.hh" >/dev/null; then
    cp -f "${SNDFILE_PREFIX}/include/"*.hh "${SNDFILE_DEST}/include/"
fi

cp -f "${PORTAUDIO_LIB}" "${PORTAUDIO_DEST}/lib/libportaudio.a"
cp -f "${PORTAUDIO_PREFIX}/include/"*.h "${PORTAUDIO_DEST}/include/"

echo "==> Verifying copied libraries..."
verify_lib_arch "${SNDFILE_DEST}/lib/libsndfile.a" "$ARCH"
verify_lib_arch "${PORTAUDIO_DEST}/lib/libportaudio.a" "$ARCH"

echo "==> Done. macOS dependencies are ready for ${ARCH}."
