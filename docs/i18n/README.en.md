<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote

**The fastest remote desktop. 0.5 MB native host (macOS · Windows · Linux) over Tailscale & LAN.**

**[Native Apps: iPad, Android, Desktop & Steam Deck (via Steam) · Join TestFlight →](https://tailremote.com/apps)**

**[Website](https://tailremote.com)** &nbsp;·&nbsp; **[Docs](https://tailremote.com/docs)** &nbsp;·&nbsp; **[#1 Benchmark](https://tailremote.com/blog/fastest-remote-desktop-benchmark)** &nbsp;·&nbsp; **[Mac Benchmark](https://tailremote.com/blog/best-remote-desktop-for-mac-benchmark)** &nbsp;·&nbsp; **[Support](https://buymeacoffee.com/lewisorton)**

<sub>
<a href="../../README.md">简体中文（默认）</a> ·
<b>English</b> ·
<a href="README.zh-TW.md">繁體中文</a> ·
<a href="README.ja.md">日本語</a> ·
<a href="README.ko.md">한국어</a> ·
<a href="README.de.md">Deutsch</a> ·
<a href="README.fr.md">Français</a> ·
<a href="README.es.md">Español</a> ·
<a href="README.pt.md">Português</a>
</sub>

<br /><br />

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/hero-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="../assets/hero-light.svg" />
  <img src="../assets/hero-dark.svg" width="900" alt="TailRemote: under-0.5 MB native macOS, Windows, and Linux (Wayland / X11) remote desktop host streaming 120fps hardware HEVC via P2P WebRTC to any browser over Tailscale or LAN" />
</picture>

</div>

<br />

> Every modern browser already decodes hardware HEVC over WebRTC. Your devices already share an encrypted WireGuard tunnel. Yet remote desktop software still demands 100 MB Electron clients, cloud accounts, and third-party relays.
>
> **TailRemote is the missing 0.5 MB native host.** Install it on macOS, Windows, or Linux (Wayland / X11), open a link or scan a QR code on any desktop, iPad, or phone, and your screen is right there - at up to 120fps, peer-to-peer.

<br />

## Real-World Benchmark

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/bench-apps-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="../assets/bench-apps-light.svg" />
  <img src="../assets/bench-apps-dark.svg" width="900" alt="TailRemote 9-App Benchmark (240 ms RTT)" />
</picture>

<sub>**[▶ 4K60 Video](https://www.youtube.com/watch?v=Bq3B-bukrRM)** · **[Full Report](https://tailremote.com/blog/fastest-remote-desktop-benchmark)** · **[Mac Benchmark](https://tailremote.com/blog/best-remote-desktop-for-mac-benchmark)** · **[Benchmark Repo](https://github.com/LewisOrton/remote-desktop-benchmark)**</sub>
</div>

<br />

## Quick Start

Ask your agent to install it:

```text
Read https://tailremote.com/SKILL.md and install TailRemote on this machine.
```

Or, if you prefer the traditional way:

| Platform | Requirements | Direct Download |
| :--- | :--- | :--- |
| **macOS** | macOS 13.0+ (Apple Silicon) | [TailRemote-arm64.dmg](https://github.com/LewisOrton/tailremote/releases/latest/download/TailRemote-arm64.dmg) (0.57 MB) · [R2 Mirror](https://dl.tailremote.com/releases/latest/TailRemote-arm64.dmg) |
| **Windows** | Windows 10 / 11 (x64) | [TailRemote-windows-x64-setup.exe](https://github.com/LewisOrton/tailremote/releases/latest/download/TailRemote-windows-x64-setup.exe) (0.53 MB) · [Portable .zip](https://github.com/LewisOrton/tailremote/releases/latest/download/TailRemote-windows-x64.zip) · [R2 Mirror](https://dl.tailremote.com/releases/latest/TailRemote-windows-x64-setup.exe) |
| **Linux** | Wayland / X11 · Arch (x86_64) · Ubuntu 22.04+ / Debian (amd64 / arm64) | [Arch `.pkg.tar.zst` & Ubuntu/Debian `.deb`](https://github.com/LewisOrton/tailremote/releases/latest) (~0.30 MB) · [Support Matrix](../../linux/README.md) |

1. **Install the host** on the machine you want to control - on macOS, drag **TailRemote.app** to `/Applications` and grant **Screen Recording** & **Accessibility**; on Windows, run the single-file installer (see [windows/README.md](../../windows/README.md)); on Linux (Wayland / X11), install the `.pkg.tar.zst` or `.deb` package and enable `tailremote-host.service` (`tailremote-greeter.service` is enabled automatically for login-screen access; see [linux/README.md](../../linux/README.md) for the full support matrix).
2. **Enable HTTPS Certificates** in your [Tailscale Admin Console](https://login.tailscale.com/admin/dns) - or switch TailRemote to **LAN / VPN** mode for local networks, Headscale, NetBird, ZeroTier, or custom WireGuard.
3. **Connect** by opening `https://<your-machine>.ts.net:7443` in any browser or scanning the QR code in TailRemote - no TailRemote viewer app needed (in Tailscale mode, your viewing device needs tailnet access; in LAN / VPN mode, open directly).

> **Restrictive Tailscale grants / firewalls:** the web UI uses `tcp:7443`, while WebRTC media uses ephemeral peer-to-peer UDP (`udp:*`). Allow both from viewer to host so ICE does not stall at `checking`.

<br />

## Branch Additions (Linux X11 / IPv6 / Login-Screen Remote Access)

> The following capabilities are added on top of v2.4.0 in the `wmx` branch and are included in this source tree and the `.deb` package.

### Native X11 support on Linux (besides Wayland)

- Automatically enabled on GNOME X11 sessions (tested on Ubuntu 22.04): XRandR display enumeration, XShm capture (falls back to `XGetImage` for cross-user/denied SHM), XFixes cursor compositing.
- XTEST mouse/wheel/keyboard injection; Unicode text via temporary keycode remapping; clipboard via `xclip`.
- `tailremote panel` (Dash icon) opens a native Xlib + Cairo window on X11; defaults to the **LAN / VPN** tab when Tailscale is not installed.
- Audio capture adds a `libpulse-simple` backend (`@DEFAULT_MONITOR@`) for PulseAudio systems such as Ubuntu 22.04, with the existing PipeWire backend kept as fallback.
- Also fixes OpenSSL-backend SRTP tag re-initialization in TailRTC and pushes host clipboard changes to the web viewer.

### Direct Network IPv6 switch

- Enable **IPv6** in the Hub **LAN / VPN** tab or pass `tailremote up --ipv6`.
- Persisted as `directNetwork.ipv6` in `~/.config/tailremote/settings.json`; can also be toggled with `POST /api/direct {"ipv6":true|false}`.
- When enabled, the Direct HTTP listener binds dual-stack (falls back to IPv4 when IPv6 is unavailable) and advertises global IPv6 host candidates in SDP. Use bracketed URLs:
  - short token: `http://[240e:...]:7444/t/<token>`
  - custom long token: `http://[240e:...]:7444/?token=<token>`
- Note: the viewer device needs IPv6 and the router's IPv6 firewall must allow inbound TCP 7444 (many home routers such as Huawei BE3 Pro only expose a global firewall toggle; use Tailscale or a router with IPv6 firewall rules otherwise).

### Login-screen remote access (root greeter daemon)

- New system service `tailremote-greeter.service` (enabled at boot, runs as root): when no user desktop session is active, it finds the GDM Xorg greeter display and `Xauthority` and starts a TailRemote host on `127.0.0.1:7442` capturing the login screen.
- When a user X11/Wayland session becomes active, the greeter host stops and the user-level `tailremote-host.service` takes over; after logout the greeter host resumes automatically.
- Viewers use the same Tailscale Serve URL `https://<host>.<tailnet>.ts.net:7443`, enter credentials on the greeter, and the page reconnects to the desktop after login.
- The greeter host waits for Tailscale `Running`, configures `tailscale serve` itself, and uses `--keep-serve` so Serve config survives the user/greeter handoff.
- Root accessing the gdm-owned Xorg cannot use MIT-SHM; the greeter disables XShm and falls back to `XGetImage`, with a non-fatal Xlib error handler.
- Logs: `sudo journalctl -u tailremote-greeter.service -f`.
- Limits: GDM greeter must be X11 (Ubuntu 22.04 default), and Tailscale login + HTTPS Certificates + Serve must be configured.

### Tailscale setup (recommended)

- Install Tailscale on the host and all viewing devices and sign in to the same tailnet (same account or Share). Viewers **do not need TailRemote installed** — just a browser.
- On an Ubuntu 22.04+ / Debian host, install and sign in to Tailscale (`tailscale up` prints a login URL for the user to complete):

  ```sh
  curl -fsSL https://tailscale.com/install.sh | sh
  sudo systemctl enable --now tailscaled
  sudo tailscale up
  sudo tailscale set --operator="$USER"   # lets the user-level service run `tailscale serve`
  ```

  On Arch / Omarchy, install with `sudo pacman -S --needed tailscale`, then run the remaining commands.
- In the Tailscale admin console enable **HTTPS Certificates** and **Serve** (**not** Funnel). TailRemote runs `tailscale serve --bg --https=7443 http://127.0.0.1:7442` automatically; verify with `tailscale serve status`.
- `tailscale status` shows `direct` for P2P connections (no own relay server bandwidth); only NAT failures fall back to Tailscale DERP.

### Autostart services

The `.deb` package together with the Tailscale package provides three boot-time systemd services covering "boot -> login-screen remote access -> desktop remote access":

| Service | Scope / user | Role and start timing | How it is enabled |
| :--- | :--- | :--- | :--- |
| `tailscaled.service` | System / root | Starts the Tailscale daemon at boot so the tailnet is online before login | Enabled by the Tailscale package; can also run `sudo systemctl enable --now tailscaled` |
| `tailremote-greeter.service` | System / root | Runs `/usr/bin/tailremote greeter-daemon`; serves the GDM Xorg login screen while no user desktop session is active | The `.deb` `postinst` enables and restarts it automatically; no manual step |
| `tailremote-host.service` | User / desktop user | Runs `/usr/bin/tailremote up`; starts after graphical login via `graphical-session.target` / `hyprland-session.target` | As the desktop user after first login: `systemctl --user daemon-reload && systemctl --user enable --now tailremote-host.service` (do **not** use `sudo`) |

Lifecycle: after boot `tailscaled` comes online and `tailremote-greeter.service` serves the GDM login screen while no user session exists; when a user X11/Wayland session becomes active the greeter host stops and `tailremote-host.service` takes over; after logout the greeter resumes automatically. Login-screen access requires GDM Xorg (the Ubuntu 22.04 default) and is not part of the Arch `.pkg.tar.zst` package (which ships only the user service).

Useful commands:

```sh
# Check enablement and runtime state
systemctl is-enabled tailremote-greeter.service
systemctl is-active tailremote-greeter.service
systemctl --user is-enabled tailremote-host.service
systemctl --user is-active tailremote-host.service
systemctl is-active tailscaled.service
tailscale serve status
tailremote status

# Logs
sudo journalctl -u tailremote-greeter.service -f
journalctl --user -u tailremote-host.service -f

# Restart after a rebuild / reinstall
sudo systemctl restart tailremote-greeter.service
systemctl --user restart tailremote-host.service

# Disable autostart
systemctl --user disable --now tailremote-host.service
sudo systemctl disable --now tailremote-greeter.service   # when login-screen access is not wanted
```

Notes:

- The user-level service calls `tailscale serve`, so run `sudo tailscale set --operator="$USER"` as the desktop user; otherwise `tailscale serve` fails with a permission error.
- The `.deb` cannot enable a user-level service for every desktop user; run `systemctl --user enable --now tailremote-host.service` as the target user.
- See [linux/README.md](../../linux/README.md) for detailed Linux install, support matrix and source build instructions.

### Build & package (Linux)

Requires CMake 3.20+, Ninja, pkg-config, a C11 compiler, Wayland dev packages, X11 dev packages (`libx11-dev`, `libxrandr-dev`, `libxtst-dev`, `libxfixes-dev`, `libxext-dev`), OpenSSL; optional `libpipewire-0.3-dev`, `libsystemd-dev`, `libpulse-simple` (`libpulse-dev`).

```sh
cmake -S linux -B linux/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DTAILREMOTE_VERSION=2.4.0
# On Ubuntu 22.04 (glibc 2.35) disable DT_RELR:
# cmake ... -DTR_HAVE_LD_PACK_REL=OFF
cmake --build linux/build --parallel
ctest --test-dir linux/build --output-on-failure

# Build and install .deb
./linux/packaging/deb/build-deb.sh --binary linux/build/tailremote --version 2.4.0 --arch amd64 --out-dir dist
sudo dpkg -i dist/tailremote_2.4.0_amd64.deb
```

<br />

## How It Compares

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/compare-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="../assets/compare-light.svg" />
  <img src="../assets/compare-dark.svg" width="800" alt="TailRemote feature comparison matrix against TeamViewer, RustDesk, Parsec, and Moonlight + Sunshine: 0.5 MB native host, any browser viewer without an app, no vendor account or paywall, 120fps hardware HEVC, built-in virtual display and screen match, remote unlock, agent-friendly CLI and SKILL.md, Linux Wayland host, and Windows HDR10" />
</picture>
</div>

<details>
<summary>View full text comparison table</summary>

| | **TailRemote** | TeamViewer | RustDesk | Parsec | Moonlight + Sunshine |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Browser viewer (no viewer app)** | **Any browser** | Paid / account | Pro / preview | Chromium (Windows hosts) | No |
| **Host size** | **~0.5 MB** (macOS / Win / Linux) | 65–200 MB | 26–89 MB | 50–120 MB installed (3–5 MB downloader) | 10–43 MB (Sunshine) |
| **No account / paywall** | **Yes** (AGPL-3.0, P2P) | Paid / popups | **Yes** (self-host) | Account / Warp paid | **Yes** |
| **120fps hardware HEVC** | **Yes** | No (60fps max) | **Yes** | **Yes** | **Yes** |
| **Virtual display + Match** | **Yes** (macOS / Win / Linux) | Paid / limited | Windows only | Windows (extras paid) | External VDD |
| **Remote unlock (Lock / UAC)** | **Yes** | **Yes** | **Yes** | **Yes** | **Yes** |
| **Agent-friendly** | **Yes** (CLI + `SKILL.md`) | No | No | No | No |
| **Linux host** | **Yes** (Wayland / X11 · [matrix](../../linux/README.md)) | **Yes** | **Yes** | Client only | **Yes** |
| **HDR10 streaming** | **Yes** (Windows) | No | No | No | **Yes** |
| **Ad-hoc support (no VPN)** | No | **Yes** | **Yes** | Account | No |
| **4:4:4 chroma** | No (4:2:0) | No | **Yes** | Paid (Warp) | **Yes** |
| **Gamepad** | No | No | No | **Yes** | **Yes** |

</details>

<br />

## Under the Hood

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/arch-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="../assets/arch-light.svg" />
  <img src="../assets/arch-dark.svg" width="900" alt="TailRemote zero-relay P2P architecture: any browser connects directly to the macOS, Windows, or Linux host via WebRTC DTLS/SRTP over Tailscale WireGuard or LAN with no cloud server" />
</picture>
<br /><br />
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/stack-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="../assets/stack-light.svg" />
  <img src="../assets/stack-dark.svg" width="900" alt="TailRemote zero-framework native stack: ScreenCaptureKit, DXGI, and Wayland/PipeWire capture; VideoToolbox, NVENC/AMF/QSV, and VA-API HEVC encoding; and custom TailRTC without Electron or Qt" />
</picture>
<br /><br />
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://tailremote.com/api/size-history.svg?theme=dark" />
  <source media="(prefers-color-scheme: light)" srcset="https://tailremote.com/api/size-history.svg?theme=light" />
  <img src="https://tailremote.com/api/size-history.svg?theme=dark" width="900" alt="TailRemote release binary size history chart: signed macOS .dmg, Windows setup.exe, and Linux packages tracked against the 500 KB ceiling across releases" />
</picture>
</div>

<br />

- **Custom pure-C WebRTC engine (`TailRTC`)** - Replaces Google's multi-megabyte `libwebrtc` with a small C11 stack ([`tailrtc/`](../../tailrtc/README.md)) supporting hardware HEVC/H.264 video (`VideoToolbox`, NVENC, AMF, QuickSync, VA-API), Opus audio (Apple `AudioToolbox` on macOS, in-tree `TailOpus` on Windows & Linux), congestion control, and data channels. Brings the signed macOS `.dmg` down to **`0.57 MB`**.
- **Zero-framework native hosts** - Written directly against OS APIs: pure AppKit and `Network.framework` on macOS, pure Win32/Direct2D and Winsock2 on Windows (`0.53 MB` installer), and pure C11 Wayland / X11 Hub UI, PipeWire / PulseAudio audio, Wayland/portal & X11 capture & input, clipboard, automatic display wake & sleep inhibit, Wake-on-LAN, and GDM login-screen remote access on Linux ([linux/README.md](../../linux/README.md)). No WebView, no FFmpeg, and no bundled runtime DLLs.
- **Built for desktop and touch** - Opens as a frameless desktop app window on macOS and Windows, or a native Wayland / X11 Hub UI on Linux; on phones and tablets, adds a smooth local cursor, floating touch controls with one-handed hold-and-slide drag, OS-aware modifier keys (`⌘ ⌃ ⌥ ⇧` / `Ctrl Win Alt`), **`Maxxing`** / **`Data Saver`** stream modes, and drag-and-drop file transfer (**Downloads**, **Desktop**, **Clipboard**).
- **Virtual displays & remote unlock** - Creates native HiDPI virtual displays on headless Macs, offers a 1-click signed virtual display driver on Windows, supports native virtual displays on Linux (Hyprland, Sway, GNOME, and KDE Plasma 6), and includes an optional local background helper so you can unlock the Lock Screen and answer UAC prompts remotely.

### `TailRTC` vs. Google `libwebrtc` Benchmark

Measured on Apple M3 Pro (`macOS 27.2`, `swift test -c release`, commit `55cca6c`) on a high-entropy modern desktop workload (`1440p120 HEVC`, `4K60 HEVC`, and impaired `1440p60`), driving both Google `libwebrtc` and `TailRTC` into the same black-box `libwebrtc` receiver through a seeded UDP network-impairment proxy (full details in [tailrtc/README.md](../../tailrtc/README.md)):

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/bench-tailrtc-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="../assets/bench-tailrtc-light.svg" />
  <img src="../assets/bench-tailrtc-dark.svg" width="900" alt="TailRTC vs. Google libwebrtc Release benchmark on Apple M3 Pro: -87% 1440p120 HEVC steady p99 latency (11.7 vs 87.3 ms, 120.3 fps, 0 drops), -84% 4K60 HEVC full p99 (23.9 vs 151.2 ms, 60.0 fps, 0 drops), -92% congestion step p95 latency (126 vs 1,723 ms), 8.2x FPS under 3% loss + 80 ms RTT, and -96% binary footprint (0.49 MB vs 12.1 MiB)" />
</picture>
</div>

<details>
<summary>View exact TailRTC vs. libwebrtc benchmark numbers</summary>

| Workload (Apple M3 Pro, Release) | TailRTC | Google libwebrtc M158 | Delta |
| --- | ---: | ---: | ---: |
| 1440p120 HEVC · Steady p99 (120.3 fps, 0 vs 20 drops) | **11.7 ms** | 87.3 ms | **-87%** |
| 1440p120 HEVC · Full p99 (351/351 vs 341/361 decoded) | **33.4 ms** | 159.8 ms | **-79%** |
| 4K60 HEVC · Full p99 (60.0 fps, 0 vs 11 drops) | **23.9 ms** | 151.2 ms | **-84%** |
| 1440p60 Step 20→4→15 Mbps · p95 (139 vs 2,930 drops) | **126 ms** | 1,723 ms | **-92%** |
| 1440p60 H.264 Clean LAN (0 drops) | **60.0 fps** | 0.5 fps | **120×** |
| 1440p60 · 3% Loss + 80 ms RTT (0 queue drops) | **39.6 fps** | 4.8 fps | **8.2×** |
| 79.8 KiB DataChannel Ordered Delivery (SCTP) | **24.9 ms** | 27.0 ms | **-8%** |
| Binary Footprint (compressed signed `.dmg` vs uncompressed arm64 `WebRTC.framework`) | **0.49 MB** | 12.1 MiB | **-96%** |

</details>

### `TailHTTP` Benchmark (macOS, Windows & Linux)

All three hosts replace third-party HTTP libraries (`FlyingFox 0.27.1` on macOS, `cpp-httplib 0.20.1` on Windows, and `GNU libmicrohttpd 1.0.11` on Linux) with purpose-built RFC 9112 HTTP/1.1 servers (`TailHTTP`, zero external HTTP dependencies) verified against black-box contract tests:

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/bench-tailhttp-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="../assets/bench-tailhttp-light.svg" />
  <img src="../assets/bench-tailhttp-dark.svg" width="900" alt="TailHTTP 3-OS loopback benchmark: macOS vs FlyingFox 0.27.1 (1,901 MiB/s download, 4.25x faster chunked upload, -97% peak RAM), Windows vs cpp-httplib 0.20.1 (715 MiB/s download, 6.46x faster concurrent API, -89% peak RAM), and Linux vs GNU libmicrohttpd 1.0.11 (3,750 MiB/s download, 325.6k req/s 32-client keep-alive, -57% peak RAM, -90% binary size)" />
</picture>
</div>

<details>
<summary>View exact TailHTTP loopback benchmark numbers (macOS · Windows · Linux)</summary>

| Platform & Baseline | Metric | TailHTTP | Baseline | Delta |
| --- | --- | ---: | ---: | ---: |
| **macOS** (M3 Pro, vs. FlyingFox 0.27.1) | 256 MiB Download | **1,901 MiB/s** | 1,163 MiB/s | **1.63×** |
| **macOS** | 256 MiB Upload | **1,025 MiB/s** | 528 MiB/s | **1.94×** |
| **macOS** | 64 MiB Chunked Upload | **513 MiB/s** | 121 MiB/s | **4.25×** |
| **macOS** | 256 MiB Peak RAM | **8.3 MiB** | 267.8 MiB | **-97%** |
| **macOS** | Stripped Binary | **1.47 MiB** | 2.28 MiB | **-35%** |
| **Windows** (i9-14900K, vs. cpp-httplib 0.20.1) | 256 MiB Download | **715 MiB/s** | 388 MiB/s | **1.84×** |
| **Windows** | 256 MiB Upload | **697 MiB/s** | 568 MiB/s | **1.23×** |
| **Windows** | Concurrent API + 256 MiB | **10.2k req/s** | 1.57k req/s | **6.46×** |
| **Windows** | 256 MiB Peak RAM | **30.8 MiB** | 283.4 MiB | **-89%** |
| **Windows** | 32-Client Keep-Alive | **16.8k req/s** | 14.7k req/s | **+15%** |
| **Linux** (Ryzen 5 4600H, vs. libmicrohttpd 1.0.11) | 256 MiB Download | **3,750 MiB/s** | 3,281 MiB/s | **+14%** |
| **Linux** | 256 MiB Upload | **2,929 MiB/s** | 2,561 MiB/s | **+14%** |
| **Linux** | 64 MiB Chunked Upload | **2,189 MiB/s** | 1,791 MiB/s | **+22%** |
| **Linux** | Concurrent API + 256 MiB | **216.9k req/s** | 181.7k req/s | **+19%** |
| **Linux** | 32-Client Keep-Alive (p99 0.35 vs 0.43 ms) | **325.6k req/s** | 277.7k req/s | **+17%** |
| **Linux** | 256 MiB Peak RAM | **2.62 MiB** | 6.14 MiB | **-57%** |
| **Linux** | Stripped Binary | **26.4 KiB** | 260.2 KiB | **-90%** |

</details>

<br />

## CLI & AI Agents

macOS, Windows, and Linux ship a clean `tailremote` CLI with plain-text output for humans and AI agents (see [SKILL.md](../../SKILL.md)):

```sh
tailremote start                                           # Start host silently & print URL (Linux: tailremote up)
tailremote status                                          # URL, displays, permissions, active sessions & peers
tailremote wake <peer|mac>                                 # Wake a sleeping peer over LAN or Tailnet relay (macOS / Windows)
tailremote display add --width 1920 --height 1080 --hidpi  # Create a 2x HiDPI virtual display (macOS)
tailremote stop                                            # Stop host (Linux: systemctl --user stop tailremote-host.service)
```

<details>
<summary><b>Build from source &amp; development</b></summary>

<br />

```sh
# macOS (Swift 5.10+ / Xcode Command Line Tools)
./macos/install.sh
open ~/Applications/TailRemote.app

# Windows (CMake 3.24+ / Visual Studio 2022 Build Tools)
.\windows\build.ps1 -Architecture x64

# Linux (CMake + Ninja + Wayland / X11 + PipeWire/PulseAudio + OpenSSL)
cmake -S linux -B linux/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build linux/build
```

See **[docs/DEVELOPMENT.md](../DEVELOPMENT.md)** for Apple notarization (`macos/release.sh`), benchmark harness, and E2E test instructions.

</details>

<br />

## Philosophy

TailRemote is an **opinionated, open-source** (not open-contribution) project maintained clean-room, so external pull requests and suggested code patches or implementations are not needed or accepted (PRs are closed automatically). What genuinely helps is opening an [Issue](https://github.com/LewisOrton/tailremote/issues) with clear bug reports and reproduction steps, test cases, real-world diagnostics (including `tailremote status`), or feature and design directions.

<br />

## Star History

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://tailremote.com/api/stars.svg?theme=dark" />
  <source media="(prefers-color-scheme: light)" srcset="https://tailremote.com/api/stars.svg?theme=light" />
  <img src="https://tailremote.com/api/stars.svg?theme=dark" width="900" alt="TailRemote GitHub Star History chart" />
</picture>
</div>

<br />

## Support

If TailRemote replaced a paid remote desktop subscription or saved you a headache, consider supporting ongoing development:

[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-Support%20TailRemote-FFDD00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=000000)](https://buymeacoffee.com/lewisorton)

---

<div align="center">

<sub>
Licensed under <a href="../../LICENSE">AGPL-3.0</a> · <a href="../../SECURITY.md">Security</a> · <a href="../../THIRD_PARTY_LICENSES.md">Third-Party Licenses</a> · Not affiliated with Tailscale Inc.<br />
Built by <a href="https://lewiso.com/about">Lewis Orton</a> · <a href="https://x.com/mumblinglewis">X (@mumblinglewis)</a> · <a href="https://buymeacoffee.com/lewisorton">Support</a>
</sub>

</div>
