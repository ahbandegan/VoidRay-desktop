#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DESKTOP_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
VERSION="1.1.0"
ARCH="$(uname -m)"
DIST_DIR="${DESKTOP_DIR}/dist"
STAGE_DIR="${DIST_DIR}/voidray-${VERSION}-linux-${ARCH}"
APPDIR="${DESKTOP_DIR}/build-appimage/VoidRay.AppDir"
OUT_APPIMAGE="${DIST_DIR}/VoidRay-${VERSION}-${ARCH}.AppImage"

if [ ! -x "${STAGE_DIR}/bin/voidray" ]; then
    echo "Portable bundle not found at ${STAGE_DIR}. Run build_linux_release.sh first."
    exit 1
fi

APPIMAGETOOL=""
if command -v appimagetool >/dev/null 2>&1; then
    APPIMAGETOOL="$(command -v appimagetool)"
elif [ -x "/tmp/appimagetool" ]; then
    APPIMAGETOOL="/tmp/appimagetool"
else
    echo "appimagetool not found in PATH or /tmp/appimagetool."
    exit 1
fi

echo "==> [1/3] Preparing AppDir..."
rm -rf "${APPDIR}"
mkdir -p "${APPDIR}/usr/bin" "${APPDIR}/usr/lib" "${APPDIR}/usr/share"

cp -a "${STAGE_DIR}/bin/." "${APPDIR}/usr/bin/"
cp -a "${STAGE_DIR}/lib/." "${APPDIR}/usr/lib/"
cp -a "${STAGE_DIR}/share/." "${APPDIR}/usr/share/"

# Ensure offscreen & Wayland plugins + SQLite driver are present
QT_PLUGINS_DIR="$(qmake6 -query QT_INSTALL_PLUGINS)"
mkdir -p "${APPDIR}/usr/lib/qt6/plugins/platforms"
[ -f "${QT_PLUGINS_DIR}/platforms/libqoffscreen.so" ] && cp -a "${QT_PLUGINS_DIR}/platforms/libqoffscreen.so" "${APPDIR}/usr/lib/qt6/plugins/platforms/"

# Collect all transitive non-OS shared libraries needed by voidray, Qt6 libs, and plugins
# (follows AppImage excludelist so the AppImage works across Ubuntu, Debian, Fedora, Arch, etc.)
python3 - "${APPDIR}" <<'PY'
import os, re, shutil, subprocess, sys

appdir = sys.argv[1]
usr_lib = os.path.join(appdir, "usr", "lib")

# Standard AppImage excludelist: core glibc/C++/GPU/X11/Wayland/GLib/font/system libs
EXCLUDE_PREFIXES = (
    "ld-linux", "libc.so", "libm.so", "libdl.so", "libpthread.so", "librt.so",
    "libresolv.so", "libutil.so", "libanl.so", "libnsl.so", "libcrypt.so",
    "libgcc_s.so", "libstdc++.so", "libgomp.so",
    "libGL", "libEGL", "libOpenGL", "libdrm", "libgbm", "libvulkan", "libglapi",
    "libX11", "libXau", "libXdmcp", "libXext", "libXrender", "libXi",
    "libXfixes", "libXdamage", "libXcomposite", "libXcursor", "libXrandr",
    "libxcb.so", "libwayland-client", "libwayland-cursor", "libwayland-egl", "libwayland-server",
    "libxkbcommon.so",
    "libglib-2.0", "libgobject-2.0", "libgio-2.0", "libgmodule-2.0",
    "libdbus-1", "libsystemd", "libudev", "libcap", "libuuid", "libmount", "libblkid",
    "libfontconfig", "libfreetype", "libharfbuzz", "libexpat", "libz.so",
    "libffi.so", "libpcre2-8", "libcom_err", "libgssapi_krb5", "libk5crypto", "libkrb5", "libkeyutils",
    "libgtk-", "libgdk-", "libcairo", "libpango", "libatk", "libatspi", "libepoxy",
    "libasound", "libpulse", "libpipewire", "libthai", "libdatrie", "libfribidi",
    "libpixman", "libcloudproviders", "libselinux", "libseccomp", "libgcrypt", "libgpg-error",
)

def is_excluded(soname: str) -> bool:
    return any(soname.startswith(p) for p in EXCLUDE_PREFIXES)

def scan_elfs():
    elfs = [os.path.join(appdir, "usr", "bin", "voidray")]
    for root, _, files in os.walk(usr_lib):
        for fn in files:
            if ".so" in fn:
                p = os.path.join(root, fn)
                if not os.path.islink(p):
                    elfs.append(p)
    return elfs

copied = set()
for _ in range(4):
    added = 0
    for elf in scan_elfs():
        try:
            out = subprocess.check_output(["ldd", elf], stderr=subprocess.DEVNULL, text=True)
        except Exception:
            continue
        for line in out.splitlines():
            m = re.search(r"(\S+)\s+=>\s+(/\S+)", line)
            if not m:
                continue
            soname, src = m.group(1), m.group(2)
            if src.startswith(appdir) or is_excluded(soname):
                continue
            dst = os.path.join(usr_lib, soname)
            if not os.path.exists(dst) and os.path.exists(src):
                real_src = os.path.realpath(src)
                shutil.copy2(real_src, dst)
                copied.add(soname)
                added += 1
    if added == 0:
        break

print(f"Bundled {len(copied)} cross-distro support libraries into usr/lib")
PY

# Root AppImage metadata files
cp "${SCRIPT_DIR}/voidray.desktop" "${APPDIR}/voidray.desktop"
cp "${DESKTOP_DIR}/resources/icons/voidray.png" "${APPDIR}/voidray.png"
ln -sf voidray.png "${APPDIR}/.DirIcon"

cat > "${APPDIR}/AppRun" <<'EOF'
#!/usr/bin/env bash
HERE="$(dirname "$(readlink -f "${0}")")"
export VOIDRAY_ORIG_LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-}"
export LD_LIBRARY_PATH="${HERE}/usr/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export QT_PLUGIN_PATH="${HERE}/usr/lib/qt6/plugins"
export QML_IMPORT_PATH="${HERE}/usr/lib/qt6/qml"
export QML2_IMPORT_PATH="${HERE}/usr/lib/qt6/qml"
export XDG_DATA_DIRS="${HERE}/usr/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
exec "${HERE}/usr/bin/voidray" "$@"
EOF
chmod +x "${APPDIR}/AppRun"

echo "==> [2/3] Building AppImage with appimagetool..."
rm -f "${OUT_APPIMAGE}"
RUNTIME_ARGS=()
if [ -f "/tmp/runtime-${ARCH}" ]; then
    RUNTIME_ARGS+=(--runtime-file "/tmp/runtime-${ARCH}")
fi
ARCH="${ARCH}" "${APPIMAGETOOL}" --appimage-extract-and-run "${RUNTIME_ARGS[@]}" "${APPDIR}" "${OUT_APPIMAGE}"
chmod +x "${OUT_APPIMAGE}"

echo "==> [3/3] Cleaning temporary AppDir..."
rm -rf "${DESKTOP_DIR}/build-appimage"

echo "==> AppImage ready:"
ls -lh "${OUT_APPIMAGE}"
