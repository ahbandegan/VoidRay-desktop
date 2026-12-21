#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DESKTOP_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
VERSION="1.1.0"
ARCH="$(uname -m)"
DIST_DIR="${DESKTOP_DIR}/dist"
STAGE_NAME="voidray-${VERSION}-linux-${ARCH}"
STAGE_DIR="${DIST_DIR}/${STAGE_NAME}"
BUILD_DIR="${DESKTOP_DIR}/build-release"

echo "==> [1/4] Building VoidRay Desktop (Release)..."
cmake -S "${DESKTOP_DIR}" -B "${BUILD_DIR}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DVOIDRAY_BUNDLE_QT=ON \
    -DCMAKE_INSTALL_PREFIX="${STAGE_DIR}"
cmake --build "${BUILD_DIR}" --target voidray

echo "==> [2/4] Staging portable Linux bundle..."
rm -rf "${STAGE_DIR}"
mkdir -p "${DIST_DIR}"
cmake --install "${BUILD_DIR}" --strip

# Ensure Wayland platform plugins are also included alongside XCB
QT_PLUGINS_DIR="$(qmake6 -query QT_INSTALL_PLUGINS)"
QT_LIBS_DIR="$(qmake6 -query QT_INSTALL_LIBS)"
mkdir -p "${STAGE_DIR}/lib/qt6/plugins/platforms"
for wp in libqwayland.so libqwayland-generic.so libqwayland-egl.so; do
    [ -f "${QT_PLUGINS_DIR}/platforms/${wp}" ] && cp -a "${QT_PLUGINS_DIR}/platforms/${wp}" "${STAGE_DIR}/lib/qt6/plugins/platforms/"
done
for wdir in wayland-decoration-client wayland-graphics-integration-client wayland-shell-integration; do
    if [ -d "${QT_PLUGINS_DIR}/${wdir}" ]; then
        cp -a "${QT_PLUGINS_DIR}/${wdir}" "${STAGE_DIR}/lib/qt6/plugins/"
    fi
done
for wlib in libQt6WaylandClient.so* libQt6WaylandEglClientHwIntegration.so* libQt6WlShellIntegration.so*; do
    for f in "${QT_LIBS_DIR}"/${wlib}; do
        [ -e "$f" ] && cp -a "$f" "${STAGE_DIR}/lib/"
    done
done

# Remove core OS & GPU driver libraries that must always come from the host system
for pattern in \
    "ld-linux*.so*" "libc.so*" "libm.so*" "libdl.so*" "libpthread.so*" "librt.so*" \
    "libresolv.so*" "libutil.so*" "libgcc_s.so*" "libstdc++.so*" \
    "libGL*.so*" "libEGL*.so*" "libOpenGL*.so*" "libdrm*.so*" "libgbm*.so*" "libvulkan*.so*" \
    "libX11*.so*" "libXau*.so*" "libXdmcp*.so*" "libXext*.so*" "libXrender*.so*" "libXi*.so*" \
    "libXfixes*.so*" "libXdamage*.so*" "libXcomposite*.so*" "libXcursor*.so*" "libXrandr*.so*" \
    "libxcb*.so*" "libwayland-*.so*" "libxkbcommon*.so*" \
    "libglib-2.0.so*" "libgobject-2.0.so*" "libgio-2.0.so*" "libgmodule-2.0.so*" \
    "libgtk-*.so*" "libgdk-*.so*" "libcairo*.so*" "libpango*.so*" "libharfbuzz*.so*" \
    "libfreetype*.so*" "libfontconfig*.so*" "libexpat*.so*" "libdbus-1.so*" "libsystemd*.so*" \
    "libatk*.so*" "libatspi*.so*" "libmount*.so*" "libblkid*.so*" "libffi*.so*" \
    "libz.so*" "libbz2*.so*" "libzstd*.so*" "liblzma*.so*" "libpcre2*.so*" \
    "libkrb5*.so*" "libk5crypto*.so*" "libgssapi*.so*" "libcom_err*.so*" "libkeyutils*.so*" \
    "libssl*.so*" "libcrypto*.so*" "libcurl*.so*" "libproxy*.so*" "libpxbackend*.so*" \
    "libcloudproviders*.so*" "libepoxy*.so*" "libfribidi*.so*" "libthai*.so*" "libdatrie*.so*" \
    "libpixman*.so*" "libpng*.so*" "libjpeg*.so*" "libtiff*.so*" "libwebp*.so*" \
    "libbrotli*.so*" "libnghttp*.so*" "libngtcp2*.so*" "libidn2*.so*" "libssh2*.so*" \
    "libpsl*.so*" "libunistring*.so*" "libduktape*.so*" "libgomp*.so*" "liburing*.so*" \
    "libgraphite2*.so*" "libmd4c*.so*" "libb2*.so*" "libdouble-conversion*.so*" \
    "libicudata*.so*" "libicui18n*.so*" "libicuuc*.so*" "libsqlite3*.so*" "libudev*.so*" \
    "libcap*.so*" "libuuid*.so*" "libseccomp*.so*" "libgcrypt*.so*" "libgpg-error*.so*" \
    "liblz4*.so*" "libselinux*.so*" "libpcre*.so*" "libtasn1*.so*" "libp11-kit*.so*" \
    "libnettle*.so*" "libhogweed*.so*" "libgmp*.so*" "libgnutls*.so*"
do
    rm -f "${STAGE_DIR}/lib/"${pattern} 2>/dev/null || true
done

# Drop extra Qt translations to keep the bundle crisp
rm -rf "${STAGE_DIR}/share/qt6/translations"

echo "==> [3/4] Creating portable tarball..."
TARBALL="${DIST_DIR}/${STAGE_NAME}.tar.gz"
rm -f "${TARBALL}"
tar -C "${DIST_DIR}" -czf "${TARBALL}" "${STAGE_NAME}"

echo "==> [4/4] Building native Arch Linux package (if makepkg is available)..."
if command -v makepkg >/dev/null 2>&1; then
    PKG_WORK="${DESKTOP_DIR}/build-archpkg"
    rm -rf "${PKG_WORK}"
    mkdir -p "${PKG_WORK}"
    cp "${SCRIPT_DIR}/PKGBUILD" "${PKG_WORK}/PKGBUILD"
    (
        cd "${PKG_WORK}"
        VOIDRAY_DESKTOP_SRC="${DESKTOP_DIR}" PKGDEST="${DIST_DIR}" makepkg -f --noconfirm --nodeps
    )
    rm -rf "${PKG_WORK}"
fi

echo "==> Linux release artifacts in ${DIST_DIR}:"
ls -lh "${DIST_DIR}"
