#!/usr/bin/env bash
# Host build tools for the Intel macOS runner.
# Tools already on PATH are left alone. Missing ones are fetched as
# upstream source or a zipapp. Homebrew is not used: it no longer
# bottles Intel macOS and compiles LLVM, OpenSSL, and CMake from source.
set -euo pipefail

export HOMEBREW_NO_AUTO_UPDATE="${HOMEBREW_NO_AUTO_UPDATE:-1}"
export HOMEBREW_NO_INSTALL_CLEANUP="${HOMEBREW_NO_INSTALL_CLEANUP:-1}"
export HOMEBREW_NO_ENV_HINTS="${HOMEBREW_NO_ENV_HINTS:-1}"
export HOMEBREW_NO_BOTTLE_SOURCE_FALLBACK="${HOMEBREW_NO_BOTTLE_SOURCE_FALLBACK:-1}"

PREFIX="${HOME}/gx-host-tools"
mkdir -p "${PREFIX}/bin"
export PATH="${PREFIX}/bin:${PATH}"

have() {
    command -v "$1" >/dev/null 2>&1
}

fetch() {
    local url="$1"
    local dest="$2"
    curl -fL --retry 3 --retry-delay 2 --max-time 180 -o "${dest}" "${url}"
}

if have cmake; then
    echo "skip cmake: already on PATH"
else
    echo "ERROR: cmake is not on the runner" >&2
    exit 1
fi

if have ninja; then
    echo "skip ninja: already on PATH"
else
    echo "ERROR: ninja is not on the runner" >&2
    exit 1
fi

if have pkg-config; then
    echo "skip pkg-config: already on PATH"
else
    echo "ERROR: pkg-config is not on the runner" >&2
    exit 1
fi

if have meson; then
    echo "skip meson: already on PATH"
else
    echo "installing meson from the upstream tarball"
    rm -rf "${PREFIX}/meson"
    fetch "https://github.com/mesonbuild/meson/releases/download/1.7.0/meson-1.7.0.tar.gz" "${PREFIX}/meson.tar.gz"
    tar -xzf "${PREFIX}/meson.tar.gz" -C "${PREFIX}"
    rm -f "${PREFIX}/meson.tar.gz"
    mv "${PREFIX}/meson-1.7.0" "${PREFIX}/meson"
    cat > "${PREFIX}/bin/meson" <<EOF
#!/bin/bash
exec /usr/bin/python3 "${PREFIX}/meson/meson.py" "\$@"
EOF
    chmod +x "${PREFIX}/bin/meson"
fi

if have nasm; then
    echo "skip nasm: already on PATH"
else
    echo "building nasm"
    work="$(mktemp -d)"
    fetch "https://www.nasm.us/pub/nasm/releasebuilds/2.16.03/nasm-2.16.03.tar.xz" "${work}/nasm.tar.xz"
    tar -xJf "${work}/nasm.tar.xz" -C "${work}"
    pushd "${work}/nasm-2.16.03" >/dev/null
    ./configure --prefix="${PREFIX}"
    make -j"$(sysctl -n hw.ncpu)"
    make install
    popd >/dev/null
    rm -rf "${work}"
fi

if have glslangValidator; then
    echo "skip glslang: already on PATH"
else
    echo "building glslang without the LLVM optimizer"
    work="$(mktemp -d)"
    fetch "https://github.com/KhronosGroup/glslang/archive/refs/tags/15.4.0.tar.gz" "${work}/glslang.tar.gz"
    tar -xzf "${work}/glslang.tar.gz" -C "${work}"
    cmake -S "${work}/glslang-15.4.0" -B "${work}/build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DENABLE_OPT=OFF \
        -DCMAKE_INSTALL_PREFIX="${PREFIX}"
    cmake --build "${work}/build"
    cmake --install "${work}/build"
    rm -rf "${work}"
fi

if have ccache; then
    echo "skip ccache: already on PATH"
else
    echo "installing the upstream ccache binary"
    work="$(mktemp -d)"
    fetch "https://github.com/ccache/ccache/releases/download/v4.14.4/ccache-4.14.4-darwin.tar.gz" "${work}/ccache.tar.gz"
    tar -xzf "${work}/ccache.tar.gz" -C "${work}"
    install -m 755 "${work}/ccache-4.14.4-darwin/ccache" "${PREFIX}/bin/ccache"
    rm -rf "${work}"
fi

have cmake
have ninja
have meson
have pkg-config
have nasm
have glslangValidator
have ccache
echo "host tools ready"

if [[ -n "${GITHUB_ENV:-}" ]]; then
    echo "PATH=${PREFIX}/bin:${PATH}" >> "${GITHUB_ENV}"
fi
