#!/bin/bash
# GeneralsX @build Cursor 20/12/2026 Package WorldBuilderX.app for Intel macOS 12.
# Qt 6 frameworks and plugins come from macdeployqt. DXVK, MoltenVK, the Vulkan
# loader, and SDL3 are copied into Contents/Frameworks. Retail game data is never copied.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/../../.." && pwd)"
BUILD_DIR="${PROJECT_ROOT}/build/macos-vulkan-x64"
PREFIX="${GX_PREFIX:-${HOME}/gx-prefix}"
QT_ROOT="${QT_ROOT_DIR:-${HOME}/Qt/6.5.3/macos}"
OUTPUT_ZIP="${OUTPUT_ZIP:-${PROJECT_ROOT}/worldbuilderx-intel-mac-v0.15.zip}"
APP_NAME="WorldBuilderX"
BINARY_SRC="${BUILD_DIR}/Core/WorldBuilderX"
ENGINE_SRC="${BUILD_DIR}/Core/libMapEditorEngine.dylib"
MACDEPLOYQT="${QT_ROOT}/bin/macdeployqt"

if [[ ! -f "${BINARY_SRC}" || ! -f "${ENGINE_SRC}" ]]; then
    echo "ERROR: WorldBuilderX or libMapEditorEngine.dylib is missing. Build MapEditor and MapEditorEngine first." >&2
    exit 1
fi
if [[ ! -x "${MACDEPLOYQT}" ]]; then
    echo "ERROR: macdeployqt not found at ${MACDEPLOYQT}" >&2
    exit 1
fi

STAGE_DIR="$(mktemp -d)"
trap 'rm -rf "${STAGE_DIR}"' EXIT
APP_DIR="${STAGE_DIR}/${APP_NAME}.app"
MACOS_DIR="${APP_DIR}/Contents/MacOS"
FRAMEWORKS_DIR="${APP_DIR}/Contents/Frameworks"
PLUGINS_DIR="${APP_DIR}/Contents/PlugIns"
RESOURCES_DIR="${APP_DIR}/Contents/Resources"
mkdir -p "${MACOS_DIR}" "${FRAMEWORKS_DIR}" "${PLUGINS_DIR}" "${RESOURCES_DIR}"

cat > "${APP_DIR}/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>WorldBuilderX</string>
    <key>CFBundleDisplayName</key>
    <string>WorldBuilderX</string>
    <key>CFBundleIdentifier</key>
    <string>com.generalsx.worldbuilderx</string>
    <key>CFBundleVersion</key>
    <string>0.15</string>
    <key>CFBundleShortVersionString</key>
    <string>0.15</string>
    <key>CFBundleExecutable</key>
    <string>WorldBuilderX</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>LSMinimumSystemVersion</key>
    <string>12.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
</dict>
</plist>
PLIST

cp "${BINARY_SRC}" "${MACOS_DIR}/${APP_NAME}"
cp -L "${ENGINE_SRC}" "${MACOS_DIR}/libMapEditorEngine.dylib"
chmod +x "${MACOS_DIR}/${APP_NAME}" "${MACOS_DIR}/libMapEditorEngine.dylib"

if [[ -f "${PROJECT_ROOT}/resources/dxvk/dxvk.conf" ]]; then
    cp "${PROJECT_ROOT}/resources/dxvk/dxvk.conf" "${RESOURCES_DIR}/dxvk.conf"
fi

cat > "${RESOURCES_DIR}/qt.conf" <<'EOF'
[Paths]
Plugins = PlugIns
EOF

echo "Running macdeployqt"
"${MACDEPLOYQT}" "${APP_DIR}" \
    -executable="${MACOS_DIR}/libMapEditorEngine.dylib" \
    -no-strip \
    -always-overwrite \
    -libpath="${BUILD_DIR}" \
    -libpath="${BUILD_DIR}/Core" \
    -libpath="${BUILD_DIR}/_deps/sdl3-build" \
    -libpath="${PREFIX}/lib"

is_system_dep() {
    local dep="$1"
    [[ "${dep}" == /System/* || "${dep}" == /usr/lib/* ]]
}

resolve_dep() {
    local owner="$1"
    local dep="$2"
    local name="${dep##*/}"
    local search_dirs=(
        "$(dirname "${owner}")"
        "${FRAMEWORKS_DIR}"
        "${MACOS_DIR}"
        "${PREFIX}/lib"
        "${BUILD_DIR}"
        "${BUILD_DIR}/Core"
        "${BUILD_DIR}/_deps/sdl3-build"
        "${BUILD_DIR}/_deps/sdl3_image-build"
        "${BUILD_DIR}/_deps/dxvk-build-macos/src/d3d8"
        "${BUILD_DIR}/_deps/dxvk-build-macos/src/d3d9"
        "${QT_ROOT}/lib"
    )
    local dir
    for dir in "${search_dirs[@]}"; do
        if [[ -f "${dir}/${name}" ]]; then
            echo "${dir}/${name}"
            return 0
        fi
    done
    if [[ "${dep}" == /* && -f "${dep}" ]]; then
        echo "${dep}"
        return 0
    fi
    return 1
}

copy_library() {
    local source="$1"
    local name
    name="$(basename "${source}")"
    local dest="${FRAMEWORKS_DIR}/${name}"
    if [[ ! -f "${dest}" ]]; then
        echo "  + ${name}" >&2
        cp -L "${source}" "${dest}"
        chmod 755 "${dest}"
    fi
    echo "${dest}"
}

PENDING="${STAGE_DIR}/pending.txt"
SEEN="${STAGE_DIR}/seen.txt"
: > "${PENDING}"
: > "${SEEN}"

# Seed the editor binary, the engine library, Qt plugins, and libraries loaded with dlopen.
find "${APP_DIR}/Contents" -type f \( -name '*.dylib' -o -name 'WorldBuilderX' \) -print >> "${PENDING}"
for known in \
    "${BUILD_DIR}/libdxvk_d3d8.0.dylib" \
    "${BUILD_DIR}/libdxvk_d3d9.0.dylib" \
    "${BUILD_DIR}/libdxvk_d3d8.dylib" \
    "${BUILD_DIR}/libdxvk_d3d9.dylib" \
    "${BUILD_DIR}/_deps/dxvk-build-macos/src/d3d8/libdxvk_d3d8.0.dylib" \
    "${BUILD_DIR}/_deps/dxvk-build-macos/src/d3d9/libdxvk_d3d9.0.dylib" \
    "${BUILD_DIR}/_deps/sdl3-build/libSDL3.0.dylib" \
    "${BUILD_DIR}/_deps/sdl3-build/libSDL3.dylib" \
    "${BUILD_DIR}/libSDL3.0.dylib" \
    "${BUILD_DIR}/libSDL3.dylib" \
    "${PREFIX}/lib/libMoltenVK.dylib" \
    "${PREFIX}/lib/libvulkan.dylib" \
    "${PREFIX}/lib/libvulkan.1.dylib"
do
    if [[ -f "${known}" ]]; then
        copied="$(copy_library "${known}")"
        echo "${copied}" >> "${PENDING}"
    fi
done

while [[ -s "${PENDING}" ]]; do
    target="$(head -n 1 "${PENDING}")"
    tail -n +2 "${PENDING}" > "${PENDING}.next" && mv "${PENDING}.next" "${PENDING}"
    if grep -Fqx "${target}" "${SEEN}"; then
        continue
    fi
    echo "${target}" >> "${SEEN}"
    if ! file "${target}" | grep -q "Mach-O"; then
        continue
    fi
    while IFS= read -r dep; do
        [[ -z "${dep}" ]] && continue
        if is_system_dep "${dep}"; then
            continue
        fi
        # Qt frameworks stay where macdeployqt placed them.
        if [[ "${dep}" == *.framework/* || "${dep}" == @rpath/*.framework/* ]]; then
            continue
        fi
        resolved="$(resolve_dep "${target}" "${dep}" || true)"
        if [[ -z "${resolved}" ]]; then
            echo "WARNING: unresolved dependency '${dep}' from ${target}" >&2
            continue
        fi
        if is_system_dep "${resolved}"; then
            continue
        fi
        copied="$(copy_library "${resolved}")"
        if ! grep -Fqx "${copied}" "${SEEN}" && ! grep -Fqx "${copied}" "${PENDING}"; then
            echo "${copied}" >> "${PENDING}"
        fi
    done < <(otool -L "${target}" | awk 'NR > 1 { print $1 }')
done

stage_dlopen_alias() {
    local versioned="$1"
    local plain="$2"
    if [[ ! -f "${FRAMEWORKS_DIR}/${versioned}" ]]; then
        echo "ERROR: ${versioned} is not in Contents/Frameworks" >&2
        exit 1
    fi
    cp -f "${FRAMEWORKS_DIR}/${versioned}" "${FRAMEWORKS_DIR}/${plain}"
    chmod 755 "${FRAMEWORKS_DIR}/${plain}"
}
stage_dlopen_alias "libdxvk_d3d8.0.dylib" "libdxvk_d3d8.dylib"
stage_dlopen_alias "libdxvk_d3d9.0.dylib" "libdxvk_d3d9.dylib"
if [[ ! -f "${FRAMEWORKS_DIR}/libMoltenVK.dylib" || ! -f "${FRAMEWORKS_DIR}/libvulkan.dylib" ]]; then
    echo "ERROR: MoltenVK or the Vulkan loader is missing from Contents/Frameworks" >&2
    exit 1
fi

# Keep the ICD manifest in Resources. codesign treats a JSON file inside
# Contents/Frameworks as an unsigned nested component of WorldBuilderX.
cat > "${RESOURCES_DIR}/MoltenVK_icd.json" <<'EOF'
{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "../Frameworks/libMoltenVK.dylib",
        "api_version": "1.3.0",
        "is_portability_driver": true
    }
}
EOF

thin_x86_64() {
    local bin="$1"
    local info
    info="$(lipo -info "${bin}" 2>/dev/null || true)"
    if [[ "${info}" == *"Architectures in the fat file"* && "${info}" == *"x86_64"* ]]; then
        lipo "${bin}" -thin x86_64 -output "${bin}.thin"
        mv "${bin}.thin" "${bin}"
        chmod 755 "${bin}"
    fi
}

rewrite_macho() {
    local bin="$1"
    local dep
    chmod u+w "${bin}" || true
    thin_x86_64 "${bin}"
    while IFS= read -r dep; do
        [[ -z "${dep}" ]] && continue
        local name
        name="$(basename "${dep}")"
        if [[ -f "${FRAMEWORKS_DIR}/${name}" ]]; then
            install_name_tool -change "${dep}" "@rpath/${name}" "${bin}"
        fi
    done < <(otool -L "${bin}" | awk 'NR > 1 { print $1 }')

    if [[ "${bin}" == *.dylib ]]; then
        install_name_tool -id "@rpath/$(basename "${bin}")" "${bin}"
    fi

    local rpath
    while IFS= read -r rpath; do
        [[ -z "${rpath}" ]] && continue
        case "${rpath}" in
            @executable_path/*|@loader_path/*) ;;
            *) install_name_tool -delete_rpath "${rpath}" "${bin}" || true ;;
        esac
    done < <(otool -l "${bin}" | awk '$1 == "cmd" && $2 == "LC_RPATH" { keep=1; next } keep && $1 == "path" { print $2; keep=0 }')

    local wanted="@executable_path/../Frameworks"
    if [[ "${bin}" == "${MACOS_DIR}/libMapEditorEngine.dylib" ]]; then
        wanted="@loader_path/../Frameworks"
    elif [[ "${bin}" == *.dylib && "${bin}" == "${FRAMEWORKS_DIR}/"* ]]; then
        wanted="@loader_path"
    elif [[ "${bin}" == "${PLUGINS_DIR}/"* ]]; then
        wanted="@loader_path/../../Frameworks"
    fi
    if ! otool -l "${bin}" | awk '$1 == "path" { print $2 }' | grep -Fqx "${wanted}"; then
        install_name_tool -add_rpath "${wanted}" "${bin}" || true
    fi
}

# Rewrite only the editor binaries and loose dylibs. Qt framework internals
# already have the install names macdeployqt wrote; changing them breaks signing.
rewrite_macho "${MACOS_DIR}/${APP_NAME}"
rewrite_macho "${MACOS_DIR}/libMapEditorEngine.dylib"
while IFS= read -r -d '' dylib; do
    rewrite_macho "${dylib}"
done < <(find "${FRAMEWORKS_DIR}" "${PLUGINS_DIR}" -type f -name "*.dylib" -print0)

# Official Qt 6.5.3 macOS frameworks are universal. Keep the x86_64 slice only.
while IFS= read -r -d '' macho; do
    if file "${macho}" | grep -q "Mach-O"; then
        chmod u+w "${macho}" || true
        thin_x86_64 "${macho}"
    fi
done < <(find "${FRAMEWORKS_DIR}" -type f -print0)

xattr -cr "${APP_DIR}" || true
# Match the game bundle: sign loose dylibs, then the app. Qt frameworks are
# signed as bundles so codesign does not treat their inner binaries separately.
set -x
while IFS= read -r -d '' dylib; do
    chmod u+w "${dylib}" || true
    codesign --force --sign - "${dylib}"
done < <(find "${FRAMEWORKS_DIR}" "${PLUGINS_DIR}" -type f -name "*.dylib" -print0)
while IFS= read -r -d '' framework; do
    codesign --force --sign - "${framework}"
done < <(find "${FRAMEWORKS_DIR}" -maxdepth 1 -type d -name "*.framework" -print0)
chmod u+w "${MACOS_DIR}/libMapEditorEngine.dylib" "${MACOS_DIR}/${APP_NAME}"
codesign --force --sign - "${MACOS_DIR}/libMapEditorEngine.dylib"
codesign --force --deep --sign - "${APP_DIR}"
set +x

rm -f "${OUTPUT_ZIP}"
(cd "${STAGE_DIR}" && zip -y -r "${OUTPUT_ZIP}" "${APP_NAME}.app")
echo "Bundle written to ${OUTPUT_ZIP}"
du -sh "${OUTPUT_ZIP}"
