#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DESKTOP_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
VERSION="1.0.0"
HOST_ARCH="$(uname -m)"
DEB_ARCH="amd64"
[ "${HOST_ARCH}" = "aarch64" ] && DEB_ARCH="arm64"

DIST_DIR="${DESKTOP_DIR}/dist"
STAGE_DIR="${DIST_DIR}/voidray-${VERSION}-linux-${HOST_ARCH}"
WORK_DIR="${DESKTOP_DIR}/build-deb"
DATA_DIR="${WORK_DIR}/data"
CTRL_DIR="${WORK_DIR}/control"
OUT_DEB="${DIST_DIR}/voidray_${VERSION}_${DEB_ARCH}.deb"

if [ ! -x "${STAGE_DIR}/bin/voidray" ]; then
    echo "Portable bundle not found at ${STAGE_DIR}. Run build_linux_release.sh first."
    exit 1
fi

echo "==> [1/3] Staging Debian/Ubuntu package tree..."
rm -rf "${WORK_DIR}"
mkdir -p "${DATA_DIR}/opt/voidray" \
         "${DATA_DIR}/usr/bin" \
         "${DATA_DIR}/usr/share/applications" \
         "${DATA_DIR}/usr/share/icons/hicolor/512x512/apps" \
         "${CTRL_DIR}"

cp -a "${STAGE_DIR}/bin" "${DATA_DIR}/opt/voidray/"
[ -d "${STAGE_DIR}/lib" ] && cp -a "${STAGE_DIR}/lib" "${DATA_DIR}/opt/voidray/"
[ -d "${STAGE_DIR}/share" ] && cp -a "${STAGE_DIR}/share" "${DATA_DIR}/opt/voidray/"

cat > "${DATA_DIR}/usr/bin/voidray" <<'EOF'
#!/usr/bin/env bash
export VOIDRAY_ORIG_LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-}"
export LD_LIBRARY_PATH="/opt/voidray/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export QT_PLUGIN_PATH="/opt/voidray/lib/qt6/plugins"
export QML_IMPORT_PATH="/opt/voidray/lib/qt6/qml"
export QML2_IMPORT_PATH="/opt/voidray/lib/qt6/qml"
exec /opt/voidray/bin/voidray "$@"
EOF
chmod 0755 "${DATA_DIR}/usr/bin/voidray"

cp "${SCRIPT_DIR}/voidray.desktop" "${DATA_DIR}/usr/share/applications/voidray.desktop"
chmod 0644 "${DATA_DIR}/usr/share/applications/voidray.desktop"
cp "${DESKTOP_DIR}/resources/icons/voidray.png" "${DATA_DIR}/usr/share/icons/hicolor/512x512/apps/voidray.png"
chmod 0644 "${DATA_DIR}/usr/share/icons/hicolor/512x512/apps/voidray.png"

INSTALLED_KB="$(du -sk "${DATA_DIR}" | awk '{print $1}')"

cat > "${CTRL_DIR}/control" <<EOF
Package: voidray
Version: ${VERSION}
Section: net
Priority: optional
Architecture: ${DEB_ARCH}
Installed-Size: ${INSTALLED_KB}
Maintainer: VoidRay Team <https://github.com/amirhesambandegan/VoidRay>
Depends: libc6, libstdc++6, libgl1, libxcb1, libxkbcommon0
Recommends: policykit-1 | pkexec, libcap2-bin, iproute2
Description: Privacy-focused multi-protocol VPN desktop client
 Native Qt 6 desktop VPN client supporting sing-box and Xray-core
 with both Proxy Mode and system-wide TUN Mode.
EOF

cat > "${CTRL_DIR}/postinst" <<'EOF'
#!/bin/sh
set -e
if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database /usr/share/applications >/dev/null 2>&1 || true
fi
EOF
chmod 0755 "${CTRL_DIR}/postinst"

echo "==> [2/3] Packing ${OUT_DEB}..."
printf '2.0\n' > "${WORK_DIR}/debian-binary"
tar -C "${CTRL_DIR}" --owner=0 --group=0 -czf "${WORK_DIR}/control.tar.gz" .
tar -C "${DATA_DIR}" --owner=0 --group=0 -czf "${WORK_DIR}/data.tar.gz" .

rm -f "${OUT_DEB}"
(
    cd "${WORK_DIR}"
    ar rcs "${OUT_DEB}" debian-binary control.tar.gz data.tar.gz
)

echo "==> [3/3] Cleaning temporary work dir..."
rm -rf "${WORK_DIR}"

echo "==> Debian/Ubuntu package ready:"
ls -lh "${OUT_DEB}"
