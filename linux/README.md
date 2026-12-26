# Linux host

Native C11 Wayland / X11 host with PipeWire / PulseAudio audio, Wayland / portal and X11 capture and input, hardware HEVC/H.264 encoding (NVENC, VA-API, and x264/OpenH264 software fallback), native Wayland / X11 Hub UI, clipboard sync (`wl-clipboard` / `xclip`), sleep inhibit, Wake-on-LAN, GDM login-screen remote access, and in-app updates.

## Install

- **Arch Linux / Omarchy (x86_64, Wayland):**
  ```sh
  sudo pacman -U tailremote-*.pkg.tar.zst
  systemctl --user daemon-reload
  systemctl --user enable --now tailremote-host.service
  ```
- **Ubuntu 22.04+ / Debian (amd64 / arm64, GNOME Wayland or X11):**
  ```sh
  sudo apt-get update
  sudo apt-get install -y ./tailremote_<version>_<arch>.deb
  systemctl --user daemon-reload
  systemctl --user enable --now tailremote-host.service
  ```
  The `.deb` installs `/usr/bin/tailremote`, the desktop entry, web assets, the user service `tailremote-host.service`, and the system service `tailremote-greeter.service`. Its `postinst` enables and restarts `tailremote-greeter.service` automatically for GDM login-screen access. On X11, install `xclip` for clipboard sync if it is not already present.

### Tailscale (recommended)

Install Tailscale on the host and all viewing devices, then sign in to the same tailnet. On Ubuntu / Debian:

```sh
curl -fsSL https://tailscale.com/install.sh | sh
sudo systemctl enable --now tailscaled
sudo tailscale up                         # complete the printed login URL
sudo tailscale set --operator="$USER"     # lets the user service run `tailscale serve`
```

On Arch / Omarchy, start with `sudo pacman -S --needed tailscale`, then run the remaining commands.

Enable **HTTPS Certificates** and **Serve** (**not** Funnel) in the [Tailscale Admin Console](https://login.tailscale.com/admin/dns). TailRemote runs `tailscale serve --bg --https=7443 http://127.0.0.1:7442` automatically; verify with `tailscale serve status`, then open the `https://<host>.<tailnet>.ts.net:7443` URL or run `tailremote panel` for the Hub UI. Use **LAN / VPN** (Direct Network) mode when not using Tailscale.

## Autostart services

| Service | Scope / user | Role and start timing | How it is enabled |
| :--- | :--- | :--- | :--- |
| `tailscaled.service` | System / root | Starts Tailscale at boot so the tailnet is online before login | Enabled by the Tailscale package; or `sudo systemctl enable --now tailscaled` |
| `tailremote-greeter.service` | System / root | Runs `/usr/bin/tailremote greeter-daemon`; serves the GDM Xorg login screen while no user session is active | `.deb` `postinst` enables and restarts it automatically |
| `tailremote-host.service` | User / desktop user | Runs `/usr/bin/tailremote up` after graphical login (`graphical-session.target` / `hyprland-session.target`) | As the desktop user: `systemctl --user daemon-reload && systemctl --user enable --now tailremote-host.service` |

When a user X11/Wayland session becomes active, the greeter stops its login-screen host and `tailremote-host.service` takes over; after logout the greeter resumes automatically. Login-screen access requires a GDM Xorg greeter (the Ubuntu 22.04 default) and is not shipped by the Arch `.pkg.tar.zst` package.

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

# Restart after rebuild / reinstall
sudo systemctl restart tailremote-greeter.service
systemctl --user restart tailremote-host.service

# Disable autostart
systemctl --user disable --now tailremote-host.service
sudo systemctl disable --now tailremote-greeter.service   # when login-screen access is not wanted
```

The user-level service runs `tailscale serve`, so `sudo tailscale set --operator="$USER"` must be applied for that desktop user.

## Support Matrix

### Tested & Supported

These environments are actively tested on real x86_64 and ARM64 (`.deb`) setups and receive full bugfix support:

| Environment | Packaging | Capture & Input | Audio | Virtual Display | Hardware Video |
| :--- | :--- | :--- | :---: | :---: | :--- |
| **Hyprland** (Omarchy / Arch) | `.pkg.tar.zst` | Native Wayland / wlroots | **Yes** | **Yes** | NVENC / VA-API / SW |
| **Sway** (Arch / Ubuntu / Debian) | `.pkg.tar.zst` / `.deb` | Native Wayland / wlroots | **Yes** | **Yes** | NVENC / VA-API / SW |
| **GNOME Wayland** (Ubuntu 24.04+ / Arch) | `.deb` / `.pkg.tar.zst` | `xdg-desktop-portal` + PipeWire | **Yes** | **Yes**¹ | NVENC / VA-API / SW |
| **GNOME X11** (Ubuntu 22.04+ / Debian) | `.deb` | X11 / XShm + XTEST + XFixes | **Yes**³ | — | NVENC / VA-API / SW |
| **KDE Plasma 6 Wayland** (Arch / Ubuntu / Debian) | `.pkg.tar.zst` / `.deb` | `xdg-desktop-portal` + PipeWire | **Yes** | **Yes**² | NVENC / VA-API / SW |

<sub>¹ GNOME virtual displays use `xdg-desktop-portal` with live Match Screen resize; requires a one-time local approval (remembered automatically) and an active unlocked session.</sub><br />
<sub>² KDE virtual displays require Plasma 6.5+ (live Match Screen resize requires Plasma 6.8+) and a one-time local approval (remembered automatically).</sub><br />
<sub>³ Wayland sessions use PipeWire for system audio; X11 adds a `libpulse-simple` `@DEFAULT_MONITOR@` backend and falls back to PipeWire when PulseAudio is unavailable. Display wake (DPMS) works on Hyprland and Sway; sleep inhibit works everywhere.</sub>

### Best-Effort

May work via standard Wayland protocols, without per-compositor guarantees:

- Other Wayland compositors implementing `xdg-desktop-portal` (`ScreenCast` + `RemoteDesktop`) + PipeWire, or standard `wlroots` screencopy / virtual-pointer / virtual-keyboard protocols (e.g. Niri, River, COSMIC).
- Other Linux distributions (e.g. Fedora, NixOS, openSUSE) built from source with CMake + Ninja.
- Non-GDM X11 login managers: desktop sessions use the X11 backend, but the root greeter only detects GDM Xorg login screens.

### Not Supported

- Wayland sessions without PipeWire and `xdg-desktop-portal`.
- Wayland GDM greeters for login-screen remote access (the greeter requires GDM Xorg).
- Legacy distributions without PipeWire and `xdg-desktop-portal` for Wayland sessions.

## Requesting New Distros or Compositors

To keep issues organized, please upvote or comment on the pinned **[Linux Support Tracking Issue (#1)](https://github.com/LewisOrton/tailremote/issues/1)** for additional distributions, package formats (`.rpm`, Nix, Flatpak), Wayland compositors, or architectures. Open a separate issue only for concrete bugs on **Tested & Supported** setups above.

## Build from source

Requires CMake 3.20+, Ninja, pkg-config, a C11 compiler, Wayland development headers (`wayland-protocols`), X11 development headers (`libx11-dev`, `libxrandr-dev`, `libxtst-dev`, `libxfixes-dev`, `libxext-dev`), DRM headers (`libdrm-dev` / `libdrm`), OpenSSL (`libssl-dev` / `openssl`), and PAM headers (`libpam0g-dev` / `pam`). Install PipeWire (`libpipewire-0.3-dev`) for audio/portal capture, `libsystemd` (`libsystemd-dev`) for `xdg-desktop-portal` and greeter session detection, `libpulse` (`libpulse-dev`) for PulseAudio monitor audio, plus `libei` (`libei-dev`) for virtual display input (`libxkbcommon`, `wl-clipboard`, `xclip`, and `cairo`/`pango` are runtime dependencies).

```sh
# Ubuntu 22.04 (glibc 2.35) requires disabling DT_RELR:
cmake -S linux -B linux/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DTAILREMOTE_VERSION=2.4.0 -DTR_HAVE_LD_PACK_REL=OFF
cmake --build linux/build --parallel
```

Build and install the `.deb`:

```sh
./linux/packaging/deb/build-deb.sh --binary linux/build/tailremote \
  --version 2.4.0 --arch amd64 --out-dir dist
sudo dpkg -i dist/tailremote_2.4.0_amd64.deb
```

Run the C contract test suite with:

```sh
ctest --test-dir linux/build --output-on-failure
```
