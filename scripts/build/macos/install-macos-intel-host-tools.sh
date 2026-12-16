#!/usr/bin/env bash
# Host build tools for the Intel macOS runner.
# Skip anything already on PATH. Install only bottled formulas.
# Homebrew no longer builds Intel bottles, and a plain `brew install`
# otherwise compiles LLVM from source.
set -euo pipefail

export HOMEBREW_NO_AUTO_UPDATE="${HOMEBREW_NO_AUTO_UPDATE:-1}"
export HOMEBREW_NO_INSTALL_CLEANUP="${HOMEBREW_NO_INSTALL_CLEANUP:-1}"
export HOMEBREW_NO_ENV_HINTS="${HOMEBREW_NO_ENV_HINTS:-1}"
export HOMEBREW_NO_BOTTLE_SOURCE_FALLBACK="${HOMEBREW_NO_BOTTLE_SOURCE_FALLBACK:-1}"

have() {
    command -v "$1" >/dev/null 2>&1
}

install_bottle() {
    local cmd="$1"
    local formula="$2"
    if have "$cmd"; then
        echo "skip ${formula}: ${cmd} is already on PATH"
        return 0
    fi
    echo "brew install --force-bottle ${formula}"
    brew install --force-bottle "${formula}"
}

install_bottle cmake cmake
install_bottle ninja ninja
install_bottle meson meson
if ! have pkg-config; then
    install_bottle pkg-config pkgconf || install_bottle pkg-config pkg-config
fi
install_bottle nasm nasm

if ! have glslangValidator; then
    if ! brew install --force-bottle glslang; then
        echo "glslang has no Intel bottle; building it without LLVM"
        src="$(mktemp -d)"
        curl -fsSL --retry 3 --max-time 120 \
            -o "${src}/glslang.tar.gz" \
            "https://github.com/KhronosGroup/glslang/archive/refs/tags/15.4.0.tar.gz"
        tar -xzf "${src}/glslang.tar.gz" -C "${src}"
        cmake -S "${src}/glslang-15.4.0" -B "${src}/build" -G Ninja \
            -DCMAKE_BUILD_TYPE=Release \
            -DENABLE_OPT=OFF \
            -DCMAKE_INSTALL_PREFIX=/usr/local
        cmake --build "${src}/build"
        cmake --install "${src}/build"
        rm -rf "${src}"
    fi
fi

if ! have ccache; then
    brew install --force-bottle ccache || echo "ccache bottle unavailable; continuing without it"
fi

have cmake
have ninja
have meson
have pkg-config
have nasm
have glslangValidator
echo "host tools ready"
