# VoidRay Desktop (Qt 6)

Native cross-platform desktop client for **VoidRay**, built with **C++20**, **Qt 6 (Qt Quick / QML + Qt Widgets System Tray)**, **SQLite**, and the **StarRay Dark System** UI matching the Android client.

## Features
- **Faithful StarRay Dark UI**: Exact colors (`#090D16` obsidian canvas, `#111827` surface, `#06D6F0`→`#2563EB` accent gradient), bundled fonts (`Afacad Flux`, `Instrument Sans`, `Spline Sans Mono`), circular country flag avatars, animated central power button, 7-day traffic bar chart, and persistent bottom navigation (`Home`, `Profiles`, `Settings`) + `Statistics`.
- **Dual VPN Core Engines**: Switch live between **`sing-box`** and **`Xray-core`** in Settings.
- **Desktop Proxy Modes**: System Proxy (GNOME/KDE/Windows/macOS), Local Proxy Only (SOCKS5 + HTTP), or TUN mode.
- **Full Protocol & Subscription Support**: VLESS (TLS / Reality), VMess, Trojan, Shadowsocks (SIP002 / Legacy), Hysteria2, TUIC, WireGuard (+ PSK), SOCKS5, HTTP, raw sing-box/Xray JSON, multi-outbound JSON splitting, Base64 subscriptions, quota progress bars, and panel notice separation.
- **Real-Delay Ping (Warm 1-RTT)**: Uses `sing-box` local mixed ports for true end-to-end 1-RTT latency testing (with automatic TCP handshake fallback when no core binary is installed yet).
- **System Tray & Redacting Logs**: Tray quick-toggle, minimize-to-tray, live speed/duration tracking, SQLite traffic history, and credential-redacting connection logs.

## Build Requirements
- **Qt 6.5+** (`Core`, `Gui`, `Widgets`, `Qml`, `Quick`, `QuickControls2`, `Network`, `Sql`, `Svg`, optional `Test`)
- **CMake 3.24+**, **Ninja** (or Make), and a **C++20** compiler (`g++` / `clang++` / MSVC)
- Optional runtime cores: place `sing-box` and/or `xray` in your `PATH`, in `<build>/cores/`, or configure custom binary paths in **Settings → Proxy Mode & Cores**.

## Building & Running

```bash
cd desktop
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

# Run unit tests
ctest --test-dir build --output-on-failure

# Launch VoidRay Desktop
./build/voidray
```

## Installing on Arch Linux (AUR)

```bash
yay -S voidray
# or
paru -S voidray
```

Package page: https://aur.archlinux.org/packages/voidray

## Repository Access

This repository is **public read-only** for transparency, auditing, and building from source. Push and write access are locked to the repository owner; you are free to clone, build, or fork the project under the MIT License.

## License

MIT License — see [LICENSE](LICENSE).
