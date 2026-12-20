#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
INSTALL_ROOT="${HOME}/.local/opt/voidray"
BIN_DIR="${HOME}/.local/bin"
APP_DIR="${HOME}/.local/share/applications"
ICON_DIR="${HOME}/.local/share/icons/hicolor/512x512/apps"

echo "Installing VoidRay Desktop into ${INSTALL_ROOT}..."
rm -rf "${INSTALL_ROOT}"
mkdir -p "${INSTALL_ROOT}" "${BIN_DIR}" "${APP_DIR}" "${ICON_DIR}"

cp -a "${SCRIPT_DIR}/bin" "${INSTALL_ROOT}/"
[ -d "${SCRIPT_DIR}/lib" ] && cp -a "${SCRIPT_DIR}/lib" "${INSTALL_ROOT}/"
[ -d "${SCRIPT_DIR}/plugins" ] && cp -a "${SCRIPT_DIR}/plugins" "${INSTALL_ROOT}/"
[ -d "${SCRIPT_DIR}/qml" ] && cp -a "${SCRIPT_DIR}/qml" "${INSTALL_ROOT}/"
cp -a "${SCRIPT_DIR}/share" "${INSTALL_ROOT}/"

cat > "${BIN_DIR}/voidray" <<EOF
#!/usr/bin/env bash
export VOIDRAY_ORIG_LD_LIBRARY_PATH="\${LD_LIBRARY_PATH:-}"
exec "${INSTALL_ROOT}/bin/voidray" "\$@"
EOF
chmod +x "${BIN_DIR}/voidray"

cp "${SCRIPT_DIR}/share/icons/hicolor/512x512/apps/voidray.png" "${ICON_DIR}/voidray.png"
sed "s|^Exec=voidray$|Exec=${BIN_DIR}/voidray|" \
    "${SCRIPT_DIR}/share/applications/voidray.desktop" > "${APP_DIR}/voidray.desktop"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "${APP_DIR}" >/dev/null 2>&1 || true
fi

echo "Done! Launch VoidRay from your application menu or run: ${BIN_DIR}/voidray"
