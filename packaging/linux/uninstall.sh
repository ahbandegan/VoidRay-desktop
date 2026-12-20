#!/usr/bin/env bash
set -euo pipefail

rm -rf "${HOME}/.local/opt/voidray"
rm -f "${HOME}/.local/bin/voidray"
rm -f "${HOME}/.local/share/applications/voidray.desktop"
rm -f "${HOME}/.local/share/icons/hicolor/512x512/apps/voidray.png"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "${HOME}/.local/share/applications" >/dev/null 2>&1 || true
fi

echo "VoidRay Desktop uninstalled."
