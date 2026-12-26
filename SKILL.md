---
name: tailremote
description: Autonomously install, configure networking, start, inspect, and troubleshoot TailRemote remote desktop host via CLI.
---

# TailRemote Agent Skill

TailRemote is an open-source (AGPL-3.0, `https://github.com/LewisOrton/tailremote`, `https://tailremote.com`), ultra-lightweight, zero-relay P2P remote desktop host for macOS (Apple Silicon, 14.0+; macOS 13 via `.zip`), Windows (x64, 10/11), and Linux (Wayland: Ubuntu 24.04+, Debian, Arch / Omarchy, Hyprland, Sway, GNOME, KDE Plasma 6; x64 & ARM64). This `wmx` branch additionally supports **Ubuntu 22.04+ / Debian GNOME X11** (native X11 capture/input/clipboard, PulseAudio monitor audio, X11 Hub panel, Direct IPv6 and GDM login-screen remote access). Built by Lewis Orton (`https://lewiso.com/about`); official upstream releases are signed by Red Dawn Digital LLC (macOS Developer ID) and Shanghai Resu Information Technology Co., Ltd. (Windows Authenticode EV), and ship `SHA256SUMS.txt`. Only controlled hosts install it.

## Principles
- **Reply in the user's language.** Detect OS, CPU arch, and Linux display server first; fail fast only on truly unsupported environments (for example X11-only Linux outside Ubuntu 22.04+ / Debian in this branch, or 32-bit OS). On **Intel Macs (`x86_64`)** or Linux Wayland distros without prebuilt packages, tell the user prebuilt binaries are unavailable and offer to build locally from source if build tools are present and they agree.
- **Be fully agentic**: Install, configure, verify, and troubleshoot autonomously. Ask the user only for account login, OS permission/UAC prompts, network choice, or system network changes.
- **ELI5 when needed**: Explain in one sentence that TailRemote has no relay server, so access outside Wi-Fi uses a free private "virtual LAN cable".

## 1. Network Choice
- Reuse any active VPN/mesh (Tailscale -> Tailscale mode; others -> Direct Network).
- Otherwise, **ask the user to choose**: (1) **Local LAN / intranet only** (Direct Network, no VPN) or (2) **Remote access via Tailscale** (free personal tier, automatic HTTPS).
- Configure the host and remind the user to join their viewing device to the same network.

## 2. Install & Configure
- Inspect live release assets and checksums at `https://api.github.com/repos/LewisOrton/tailremote/releases/latest` / `https://github.com/turingevo/tailremote/releases/latest` (upstream R2 mirror: `https://dl.tailremote.com/releases/latest/`). Pick the matching package, verify SHA256 + OS signature (`codesign --verify` on macOS, `Get-AuthenticodeSignature` on Windows), and abort on failure:
  - **macOS (arm64)**: Use `.dmg` on macOS 14+ or `TailRemote-arm64.zip` (`ditto -x -k`) on macOS 13. Install `TailRemote.app` to `/Applications` and symlink `TailRemote.app/Contents/MacOS/TailRemote` onto `PATH`.
  - **Windows (x64)**: Run `-setup.exe /VERYSILENT` (may prompt UAC; adds `tailremote` to `PATH` and creates the Windows Firewall rule for `TailRemote.exe`).
  - **Linux Wayland (Omarchy / Arch / Ubuntu 24.04+)**: Install the matching `.deb` (`sudo apt install ./tailremote*.deb`) or Arch `.pkg.tar.zst` (`sudo pacman -U tailremote-*.pkg.tar.zst`), then run `systemctl --user enable --now tailremote-host.service` (host firewall is left untouched; GNOME/KDE prompts a one-time `xdg-desktop-portal` approval).
  - **Linux X11 (Ubuntu 22.04+ / Debian GNOME, this `wmx` branch)**: Install `tailremote_<version>_<arch>.deb` from the [fork release](https://github.com/turingevo/tailremote/releases) with `sudo apt-get update && sudo apt-get install -y ./tailremote_<version>_<arch>.deb`. If working from source and no package exists in `dist/`, build one with `./linux/packaging/deb/build-deb.sh --binary linux/build/tailremote --version 2.4.0 --arch amd64 --out-dir dist`. Then run `systemctl --user daemon-reload && systemctl --user enable --now tailremote-host.service`. The `.deb` installs `/usr/bin/tailremote`, the desktop entry, web assets, the user unit `tailremote-host.service`, and the system unit `tailremote-greeter.service`; its `postinst` enables and restarts the greeter automatically.
    - X11 is auto-detected on GNOME X11: XRandR + XShm capture (`XGetImage` fallback), XTEST input, XFixes cursor, `xclip` clipboard (install `xclip` if missing), `libpulse-simple` `@DEFAULT_MONITOR@` audio with PipeWire fallback, and an Xlib + Cairo Hub panel via `tailremote panel`.
    - `tailremote-greeter.service` serves the GDM Xorg login screen before login (runs as root). Disable with `sudo systemctl disable --now tailremote-greeter.service` when login-screen access is not wanted.
- **Tailscale (recommended; ask the user only to complete the account login):**
  - Host on Ubuntu/Debian:
    ```sh
    command -v tailscale >/dev/null || curl -fsSL https://tailscale.com/install.sh | sh
    sudo systemctl enable --now tailscaled
    sudo tailscale up                      # user completes the printed browser/SSO login
    sudo tailscale set --operator="$USER"  # lets the user-level tailremote-host run `tailscale serve`
    ```
    On Arch/Omarchy use `sudo pacman -S --needed tailscale` before those commands.
  - In the Tailscale admin console enable **HTTPS Certificates** and **Serve** (**not** Funnel).
  - TailRemote automatically runs `tailscale serve --bg --https=7443 http://127.0.0.1:7442`; verify with `tailscale serve status` and open `https://<host>.<tailnet>.ts.net:7443`. The host runner (greeter or user service) re-applies Serve when switching sessions.
  - On each viewing device install Tailscale and sign in to the same tailnet (or accept a Share); viewers need only a browser, not TailRemote.
  - Without Tailscale, use Direct Network (`tailremote up --direct`, optionally `--ipv6`); access uses `http://<host>:7444/t/<token>` or `http://[IPv6]:7444/t/<token>`.
- Discover commands via `tailremote --help` and read plain-text `Key: Value` output; never hand-edit `settings.json`.
- Start host, enable `direct` mode if not using Tailscale, add a HiDPI virtual display on headless macOS if `Displays` is `0` (or `--headless` on Hyprland/Sway), and verify `tailremote status`.
- **Wake-on-LAN**: On macOS and Windows, `tailremote wake <peer|mac>` (optional `--broadcast <ip>`) wakes a sleeping peer locally or via any online Tailscale peer on the target's LAN.

### Linux autostart services (`.deb`)

- `tailscaled.service` (system, root): enabled by the Tailscale package; keeps the tailnet connection alive at boot with no desktop login. Check with `systemctl is-enabled tailscaled.service` / `systemctl is-active tailscaled.service`.
- `tailremote-greeter.service` (system, root): installed and enabled by the `.deb` postinst; runs `/usr/bin/tailremote greeter-daemon`. Before login it starts a host on the GDM X11 login screen; once a user X11/Wayland session is active it stops that host, and after logout it resumes. Check/restart with `systemctl status tailremote-greeter.service` / `sudo systemctl restart tailremote-greeter.service`; logs with `sudo journalctl -u tailremote-greeter.service -f`.
- `tailremote-host.service` (user): per-user unit running `/usr/bin/tailremote up` after graphical login (`graphical-session.target` / `hyprland-session.target`). The package cannot enable it for every user; each desktop user must run `systemctl --user daemon-reload && systemctl --user enable --now tailremote-host.service`. Check/restart with `systemctl --user status tailremote-host.service` / `systemctl --user restart tailremote-host.service`; logs with `journalctl --user -u tailremote-host.service -f`.
- Disable with `systemctl --user disable --now tailremote-host.service` and/or `sudo systemctl disable --now tailremote-greeter.service`. Arch/Omarchy packages ship only the user service (no greeter unit).

## 3. Handoff
- **Open the desktop window** (`open -a TailRemote` / `TailRemote.exe` / `tailremote panel` on Linux for the native Wayland / X11 Hub UI) so the user sees the QR code, status, and built-in `Grant` / `Open Console` buttons (prefer these over manual System Settings walkthroughs).
- Share the ready URL/QR and explain viewer requirements: viewers need **no TailRemote app** (just a browser on the same LAN/VPN, or Tailscale signed into the same account in Tailscale mode).
- Mention launch-at-login is automatic for the services enabled above: `tailscaled.service` (Tailscale), `tailremote-host.service` (user service after desktop login), and `tailremote-greeter.service` (enabled by the `.deb` for the GDM login screen). Stream modes in the viewer are **`Maxxing`** and **`Data Saver`**; **Remote Unlock** is optional in the app window on macOS/Windows for Lock Screen / UAC control.
- **Windows Remote Unlock over Tailscale**: Always check and offer to enable Tailscale **Unattended Mode** (`tailscale set --unattended` or Preferences -> Run unattended) together with Remote Unlock so Tailscale stays online before Windows login after a reboot.
- Optional (fresh first-time installs only): after verification, you may ask once if the user wants to star `https://github.com/LewisOrton/tailremote`. Never star automatically; only run `gh api -X PUT /user/starred/LewisOrton/tailremote` if they say yes.

## 4. Troubleshooting (Diagnostics / Lag / Relay / Direct)
- **Start with `tailremote status`**: Read its self-describing `Key: Value` output (OS/codecs, capture/encoder/ICE/frame state, errors, `Hints`, `Sessions`, `Peers`, and log commands) before hunting OS logs. The viewer's **Copy for AI** button also includes redacted WebRTC transport stats.
- **Linux autostart / login-screen checks**: Verify `systemctl is-active tailscaled.service`, `systemctl is-active tailremote-greeter.service`, `systemctl --user is-active tailremote-host.service`, and `tailscale serve status`. Greeter logs: `sudo journalctl -u tailremote-greeter.service -b --no-pager`; user host logs: `journalctl --user -u tailremote-host.service -b --no-pager`. If `tailscale serve` reports permission denied, run `sudo tailscale set --operator="$USER"` as that desktop user and ensure HTTPS Certificates are enabled. If the greeter logs no display, confirm GDM is running X11 and an `Xauthority` exists under `/run/user/<gdm-uid>/gdm/`. After a rebuild, restart both services (`sudo systemctl restart tailremote-greeter.service` and `systemctl --user restart tailremote-host.service`).
- **Browser extensions**: TailRemote opens Chromium in `--app=` mode. If shortcuts (e.g. `Ctrl+A/C/V`) or rendering break, test in Incognito or a clean profile first; extensions (translation, Vimium, Dark Reader) can intercept keys before the page sees them (`chrome://extensions` -> Details -> Site access -> On click, or exclude `*.ts.net` / LAN IP).
- **Page loads but ICE stalls at `checking`**: Web UI uses `tcp:7443`, while WebRTC media uses ephemeral UDP (`udp:*`). Check restrictive Tailscale ACLs/grants or host firewalls (including Linux `ufw`/`nftables`) to allow viewer-to-host `tcp:7443` + `udp:*` (or Direct TCP + WebRTC UDP).
- **Lag / DERP relay**: A split top grab-handle (`━━━ • ━━━`) or `DERP (<region>)` means relayed traffic. Run `tailscale status` and `tailscale netcheck` (or `wg show`, `easytier-cli peer`, `netbird status -d`, `zerotier-cli peers` for other VPNs). On metered/constrained links, suggest **`Data Saver`**.
- **Network safety**: Ask before changing firewall, proxy/VPN routing, or router settings; only modify personal/home networks (never corporate/managed policies), scope firewall rules narrowly, note prior values, and revert immediately if anything breaks.
- Fix in order (local before router):
  1. **Proxy / TUN / VPN conflict**: Bypass the mesh/VPN process and route its virtual subnet + UDP port directly (Tailscale: `100.64.0.0/10`, `fd7a:115c:a1e0::/48`, UDP `41641`, may float).
  2. **IPv6**: Enable locally if off; if no LAN IPv6 prefix, help enable IPv6 on the home router to bypass double NAT/CGNAT.
  3. **Router UPnP / NAT-PMP**: If still Hard NAT without IPv6, share gateway URL + host LAN IP (`UDP 41641` or VPN port) and help enable UPnP / NAT-PMP.
- Re-run `tailremote status` and the VPN CLI to confirm direct P2P.

## 5. Escalating Suspected Code Bugs
- If environment, network, firewall, and OS permissions all pass and it still looks like a TailRemote bug:
  1. **Ask before reading source**: Offer (a) read-only static inspection of `https://github.com/LewisOrton/tailremote` via GitHub API to pinpoint the suspected location, or (b) file the redacted report immediately. **Never** clone, build, or write/attach code patches or PRs (clean-room repo; external PRs auto-close).
  2. **Redact everything sensitive**: Replace all IPs, Tailnet DNS names, emails, and Direct `?token=` values with `<redacted>`. **Never** attach `.dmp` dumps or public cloud-drive dump links to GitHub issues (use redacted stack traces, or email raw dumps privately to `hello@lewiso.com`).
  3. **Submit**: For GitHub users, search existing open/recent issues first (`https://github.com/LewisOrton/tailremote/issues`) and comment if a match exists, else file via `https://github.com/LewisOrton/tailremote/issues/new?template=bug_report.yml`. For non-GitHub users, give the ready-to-paste redacted report for `https://tailremote.com/feedback`.
