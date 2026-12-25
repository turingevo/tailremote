<div align="center">

<br />

<img src="docs/assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote

**最快的远程桌面。0.5 MB 原生被控端（macOS · Windows · Linux），支持 Tailscale 与局域网直连。**

**[原生客户端：iPad、Android、桌面端与 Steam Deck（经由 Steam）· 报名 TestFlight →](https://tailremote.com/zh/apps)**

**[官网](https://tailremote.com/zh)** &nbsp;·&nbsp; **[文档](https://tailremote.com/zh/docs)** &nbsp;·&nbsp; **[对比 UU 远程](https://tailremote.com/zh/compare/uu-remote)** &nbsp;·&nbsp; **[实测第一](https://tailremote.com/blog/fastest-remote-desktop-benchmark)** &nbsp;·&nbsp; **[Mac 评测](https://tailremote.com/blog/best-remote-desktop-for-mac-benchmark)** &nbsp;·&nbsp; **[赞助](https://buymeacoffee.com/lewisorton)**

<sub>
<a href="docs/i18n/README.en.md">English</a> ·
<b>简体中文</b> ·
<a href="docs/i18n/README.zh-TW.md">繁體中文</a> ·
<a href="docs/i18n/README.ja.md">日本語</a> ·
<a href="docs/i18n/README.ko.md">한국어</a> ·
<a href="docs/i18n/README.de.md">Deutsch</a> ·
<a href="docs/i18n/README.fr.md">Français</a> ·
<a href="docs/i18n/README.es.md">Español</a> ·
<a href="docs/i18n/README.pt.md">Português</a>
</sub>

<br /><br />

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/hero-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/hero-light.svg" />
  <img src="docs/assets/hero-dark.svg" width="900" alt="TailRemote: 小于 0.5 MB 的 macOS、Windows 与 Linux (Wayland / X11) 原生被控端，通过 P2P WebRTC 向任意浏览器串流 120fps 硬件 HEVC" />
</picture>

</div>

<br />

> 现代浏览器早已原生支持 WebRTC 硬件 HEVC 解码，你的设备之间也早已有了加密的 WireGuard 隧道。但远程桌面软件依然要求你安装上百 MB 的 Electron 客户端、注册云端账号、经过第三方中转服务器。
>
> **TailRemote 就是那块缺失的 0.5 MB 原生被控端。** 在 macOS、Windows 或 Linux (Wayland / X11) 上安装后，用任意电脑、iPad 或手机浏览器打开链接或扫码即可直连，最高 120fps，端到端 P2P。

<br />

## 快速开始

让你的 Agent 自动安装：

```text
请阅读 https://tailremote.com/SKILL.zh.md 并在这台电脑上安装 TailRemote。
```

或者，如果你更习惯传统方式：

| 平台 | 系统要求 | 直接下载 |
| :--- | :--- | :--- |
| **macOS** | macOS 13.0+ (Apple Silicon) | [TailRemote-arm64.dmg](https://github.com/LewisOrton/tailremote/releases/latest/download/TailRemote-arm64.dmg) (0.57 MB) · [R2 镜像](https://dl.tailremote.com/releases/latest/TailRemote-arm64.dmg) |
| **Windows** | Windows 10 / 11 (x64) | [TailRemote-windows-x64-setup.exe](https://github.com/LewisOrton/tailremote/releases/latest/download/TailRemote-windows-x64-setup.exe) (0.53 MB) · [便携版 .zip](https://github.com/LewisOrton/tailremote/releases/latest/download/TailRemote-windows-x64.zip) · [R2 镜像](https://dl.tailremote.com/releases/latest/TailRemote-windows-x64-setup.exe) |
| **Linux** | Wayland / X11 · Arch (x86_64) · Ubuntu 22.04+ / Debian (amd64 / arm64) | [Arch `.pkg.tar.zst` & Ubuntu/Debian `.deb`](https://github.com/LewisOrton/tailremote/releases/latest) (~0.30 MB) · [支持矩阵](linux/README.md) |

1. **安装被控端**：macOS 将 **TailRemote.app** 拖入 `/Applications` 并授予**屏幕录制**与**辅助功能**权限；Windows 运行单文件安装程序（详见 [windows/README.md](windows/README.md)）；Linux (Wayland / X11) 安装 `.pkg.tar.zst` 或 `.deb` 包并启用 `tailremote-host.service`（登录界面远控自动启用 `tailremote-greeter.service`；完整支持矩阵见 [linux/README.md](linux/README.md)）。
2. **开启 HTTPS 证书**：在 [Tailscale 控制台](https://login.tailscale.com/admin/dns) 开启 HTTPS 证书；或切换为**局域网 / VPN** 模式，兼容本地局域网、Headscale、NetBird、ZeroTier 或自建 WireGuard。
3. **打开即连**：在任意浏览器访问 `https://<你的主机名>.ts.net:7443`，或直接扫描 TailRemote 窗口中的二维码；无需安装 TailRemote 控制端（Tailscale 模式需控制设备已接入 tailnet，局域网 / VPN 模式直接打开）。

> **严格的 Tailscale 权限 / 防火墙：** Web 界面使用 `tcp:7443`，WebRTC 媒体使用临时点对点 UDP（`udp:*`）。请同时放行控制端到被控端的这两个通道，避免 ICE 卡在 `checking`。

<br />

## 本分支新增功能（Linux X11 / IPv6 / 登录界面远控）

> 以下为 `wmx` 分支在 v2.4.0 基础上新增的能力，已包含在本仓库源码与 `.deb` 打包中。

### Linux 原生 X11 支持（Wayland 之外）

- GNOME X11 会话（Ubuntu 22.04 实测）下自动启用 X11 后端：XRandR 枚举显示器，XShm 抓屏（跨用户/不可用时自动回退 `XGetImage`），XFixes 合成光标；
- XTEST 注入鼠标、滚轮与键盘，Unicode 文本通过临时 keycode 重映射输入；剪贴板通过 `xclip` 读写；
- `tailremote panel`（Dash 图标）在 X11 下使用原生 Xlib + Cairo 面板窗口，不再要求 Wayland；未安装 Tailscale 时默认打开 **LAN / VPN** 标签页；
- 音频采集新增 `libpulse-simple` 后端（录制 `@DEFAULT_MONITOR@`），在 Ubuntu 22.04 等 PulseAudio 环境可用；PipeWire 不可用时回退原 PipeWire 实现；
- 同时修复 TailRTC OpenSSL 后端 SRTP 认证标签重初始化问题，以及主机剪贴板变化通知浏览器的推送。

### Direct Network IPv6 开关

- 在 Hub 面板 **LAN / VPN** 标签页勾选 **IPv6**，或启动时使用 `tailremote up --ipv6`；
- 设置持久化于 `~/.config/tailremote/settings.json` 的 `directNetwork.ipv6`，也可 `POST /api/direct {"ipv6":true|false}` 切换；
- 开启后 Direct HTTP 监听双栈绑定（IPv6 不可用时自动回退 IPv4），并在 SDP 中公布公网 IPv6 host candidate；访问地址需使用方括号：
  - 短 token：`http://[240e:...]:7444/t/<token>`
  - 自定义长 token：`http://[240e:...]:7444/?token=<token>`
- 注意：观看设备需具备 IPv6，且路由器 IPv6 防火墙需放行入站 TCP 7444（华为 BE3 Pro 等家用路由通常只有总防火墙开关，不支持按端口放行；此时请使用 Tailscale 或更换可配置 IPv6 防火墙的路由器）。

### 登录界面远控（root greeter 守护进程）

- 新增系统服务 `tailremote-greeter.service`（开机自启、root 运行）：在没有用户桌面会话时检测 GDM 的 Xorg 登录界面显示与 `Xauthority`，在 `:0` 上以 root 启动 TailRemote 主机监听 `127.0.0.1:7442`，远程抓取并控制登录界面；
- 检测到用户登录 X11/Wayland 会话后自动停止 greeter 主机，由用户级 `tailremote-host.service` 接管；用户注销后自动切回登录界面主机；
- 观看端使用同一个 Tailscale Serve 地址 `https://<主机名>.<tailnet>.ts.net:7443` 即可在登录界面输入用户名/密码，登录后页面自动重连到桌面；
- greeter 主机会等待 Tailscale 就绪、自行配置 `tailscale serve`，并用 `--keep-serve` 在切换期间保留 Serve 配置；
- root 进程访问 gdm 用户的 Xorg 时 MIT-SHM 会被拒绝，greeter 自动禁用 XShm 改用 `XGetImage`，并向 Xlib 注册非致命错误处理；
- 日志：`sudo journalctl -u tailremote-greeter.service -f`；
- 限制：GDM 登录界面需为 X11（当前 Ubuntu 22.04 默认即为 Xorg greeter）；必须配置好 Tailscale 登录、HTTPS Certificates 与 Serve。

### Tailscale 配合方式（推荐）

- 被控主机与所有观看设备都安装 Tailscale 并登录同一 tailnet（同一账号，或通过 Share 共享），观看端**不需要安装 TailRemote**，浏览器即可；
- 在 Ubuntu 22.04+ / Debian 主机安装并启用 Tailscale（`tailscale up` 会打印登录链接，由用户完成账号认证）：

  ```sh
  curl -fsSL https://tailscale.com/install.sh | sh
  sudo systemctl enable --now tailscaled
  sudo tailscale up
  sudo tailscale set --operator="$USER"   # 允许用户级服务执行 tailscale serve
  ```

  Arch / Omarchy 可先执行 `sudo pacman -S --needed tailscale`，再运行其余命令。
- 在 Tailscale 管理台开启 **HTTPS Certificates** 与 **Serve**（**不要**开启 Funnel）；TailRemote 会自动执行 `tailscale serve --bg --https=7443 http://127.0.0.1:7442`，可用 `tailscale serve status` 验证；
- `tailscale status` 显示 `direct` 表示 P2P 直连，不经过任何自有服务器带宽；仅打洞失败时才走 Tailscale DERP 中继。

### 开机自启动服务

`.deb` 包配合 Tailscale 安装包共涉及三个开机自启 systemd 服务，覆盖“开机 → 登录界面远控 → 登录后桌面远控”：

| 服务 | 类型 / 用户 | 作用与启动时机 | 启用方式 |
| :--- | :--- | :--- | :--- |
| `tailscaled.service` | 系统级 / root | 开机启动 Tailscale 守护进程，登录前即可保持 tailnet 在线 | Tailscale 安装包默认启用；可执行 `sudo systemctl enable --now tailscaled` |
| `tailremote-greeter.service` | 系统级 / root | 运行 `/usr/bin/tailremote greeter-daemon`，无用户桌面会话时抓取 GDM Xorg 登录界面并远程提供服务 | `.deb` 的 `postinst` 自动 `enable` 并重启，无需手动启用 |
| `tailremote-host.service` | 用户级 / 桌面用户 | 运行 `/usr/bin/tailremote up`，用户图形登录后由 `graphical-session.target` / `hyprland-session.target` 启动 | 目标用户首次登录后执行 `systemctl --user daemon-reload && systemctl --user enable --now tailremote-host.service`（不要加 `sudo`） |

生命周期：开机后 `tailscaled` 上线，`tailremote-greeter.service` 在无用户会话时接管 GDM 登录界面；检测到用户 X11/Wayland 桌面会话后自动停止 greeter 主机，由 `tailremote-host.service` 接管；用户注销后 greeter 自动恢复。登录界面远控仅支持 GDM Xorg（Ubuntu 22.04 默认），且不适用于 Arch `.pkg.tar.zst`（该包只包含用户级服务）。

常用管理命令：

```sh
# 查看开机自启与运行状态
systemctl is-enabled tailremote-greeter.service
systemctl is-active tailremote-greeter.service
systemctl --user is-enabled tailremote-host.service
systemctl --user is-active tailremote-host.service
systemctl is-active tailscaled.service
tailscale serve status
tailremote status

# 查看日志
sudo journalctl -u tailremote-greeter.service -f
journalctl --user -u tailremote-host.service -f

# 重启服务（重新编译/安装后）
sudo systemctl restart tailremote-greeter.service
systemctl --user restart tailremote-host.service

# 关闭自启动
systemctl --user disable --now tailremote-host.service
sudo systemctl disable --now tailremote-greeter.service   # 不需要登录界面远控时执行
```

注意：

- 用户级服务会调用 `tailscale serve`，因此需要执行过 `sudo tailscale set --operator="$USER"`；否则会出现 `tailscale serve` 权限不足。
- `.deb` 安装时无法替所有桌面用户启用用户级服务，必须由目标桌面用户自行执行 `systemctl --user enable --now tailremote-host.service`。
- 详细 Linux 安装、支持矩阵与源码构建说明见 [linux/README.md](linux/README.md)。

### 构建与打包（Linux）

依赖：CMake 3.20+、Ninja、pkg-config、C11 编译器、Wayland 开发包、X11 开发包（`libx11-dev`、`libxrandr-dev`、`libxtst-dev`、`libxfixes-dev`、`libxext-dev`）、OpenSSL；可选 `libpipewire-0.3-dev`、`libsystemd-dev`、`libpulse-simple`（`libpulse-dev`）。

```sh
cmake -S linux -B linux/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DTAILREMOTE_VERSION=2.4.0
# Ubuntu 22.04（glibc 2.35）需关闭 DT_RELR：
# cmake ... -DTR_HAVE_LD_PACK_REL=OFF
cmake --build linux/build --parallel
ctest --test-dir linux/build --output-on-failure

# 打包并安装 .deb
./linux/packaging/deb/build-deb.sh --binary linux/build/tailremote --version 2.4.0 --arch amd64 --out-dir dist
sudo dpkg -i dist/tailremote_2.4.0_amd64.deb
```

<br />

## 对比

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/compare-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/compare-light.svg" />
  <img src="docs/assets/compare-dark.svg" width="800" alt="TailRemote 与 TeamViewer、RustDesk、Parsec 和 Moonlight + Sunshine 的功能对比" />
</picture>
</div>

<details>
<summary>查看完整文字对比表</summary>

| | **TailRemote** | TeamViewer | RustDesk | Parsec | Moonlight + Sunshine |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **浏览器控制端（免装应用）** | **任意浏览器** | 付费 / 需账号 | Pro / 预览 | Chromium（Windows 被控端） | 不支持 |
| **被控端体积** | **~0.5 MB** (macOS / Win / Linux) | 65–200 MB | 26–89 MB | 安装后 50–120 MB（下载器 3–5 MB） | 10–43 MB (Sunshine) |
| **无需账号 / 无付费墙** | **支持** (AGPL-3.0, P2P) | 付费 / 弹窗 | **支持** (自建) | 需账号 / Warp 付费 | **支持** |
| **120fps 硬件 HEVC** | **支持** | 不支持 (最高 60fps) | **支持** | **支持** | **支持** |
| **虚拟显示器 + 分辨率匹配** | **支持** (macOS / Win / Linux) | 付费 / 受限 | 仅 Windows | Windows（额外功能付费） | 外部 VDD |
| **远程解锁（锁屏 / UAC）** | **支持** | **支持** | **支持** | **支持** | **支持** |
| **Agent 友好** | **支持** (CLI + `SKILL.md`) | 不支持 | 不支持 | 不支持 | 不支持 |
| **Linux 被控端** | **支持** (Wayland / X11 · [支持矩阵](linux/README.md)) | **支持** | **支持** | 仅客户端 | **支持** |
| **HDR10 串流** | **支持** (Windows) | 不支持 | 不支持 | 不支持 | **支持** |
| **临时远程协助（无需 VPN）** | 不支持 | **支持** | **支持** | 需账号 | 不支持 |
| **4:4:4 色度** | 不支持 (4:2:0) | 不支持 | **支持** | 付费（Warp） | **支持** |
| **手柄** | 不支持 | 不支持 | 不支持 | **支持** | **支持** |

</details>

<br />

## 技术架构

<div align="center">
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/arch-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/arch-light.svg" />
  <img src="docs/assets/arch-dark.svg" width="900" alt="TailRemote 零中转 P2P 架构：任意浏览器通过 Tailscale WireGuard 或局域网以 WebRTC DTLS/SRTP 直连 macOS、Windows 或 Linux 被控端，无需云端中转服务器" />
</picture>
<br /><br />
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/stack-dark.svg" />
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/stack-light.svg" />
  <img src="docs/assets/stack-dark.svg" width="900" alt="TailRemote 无框架原生软件架构：采用 ScreenCaptureKit、DXGI 与 Wayland/PipeWire 抓屏，VideoToolbox、NVENC/AMF/QSV 与 VA-API 硬件 HEVC 编码及自研 TailRTC，不依赖 Electron 或 Qt" />
</picture>
</div>

<br />

- **自研纯 C WebRTC 引擎（`TailRTC`）**：以精巧的 C11 协议栈（[`tailrtc/`](tailrtc/README.md)）替代庞大的 Google `libwebrtc`，支持硬件 HEVC/H.264 视频（`VideoToolbox`、NVENC、AMF、QuickSync、VA-API）、Opus 音频（macOS 使用 Apple `AudioToolbox`，Windows 与 Linux 使用内置 `TailOpus`）、拥塞控制与数据通道，将签名后的 macOS `.dmg` 压到 **`0.57 MB`**。
- **零框架原生被控端**：直接基于操作系统原生 API 编写：macOS 为纯 AppKit + `Network.framework`，Windows 为纯 Win32/Direct2D + Winsock2（`0.53 MB` 安装器），Linux 为纯 C11 原生 Wayland / X11 Hub 界面、PipeWire / PulseAudio 音频、Wayland/Portal 与 X11 抓屏/输入、剪贴板、自动亮屏与防休眠、网络唤醒（Wake-on-LAN）以及 GDM 登录界面远控（详见 [linux/README.md](linux/README.md)）。无 WebView、无 FFmpeg、无第三方运行时 DLL。
- **为桌面与触控而生**：macOS 与 Windows 自动以无边框独立应用窗口打开，Linux 提供原生 Wayland / X11 Hub 界面；手机与平板端提供流畅本地光标、支持单手按住滑动拖拽的悬浮触控栏、随系统自适应的修饰键（`⌘ ⌃ ⌥ ⇧` / `Ctrl Win Alt`）、**拉满** / **省流** 串流模式以及三区拖拽文件传输（**下载**、**桌面**、**剪贴板**）。
- **虚拟显示器与远程解锁**：无显示器 Mac 原生创建 HiDPI Retina 虚拟屏，Windows 一键安装开源虚拟显示器驱动（带 SHA-256 校验），Linux 原生支持虚拟显示器（Hyprland、Sway、GNOME 与 KDE Plasma 6），并通过仅监听本地的轻量后台服务（`SMAppService` / Windows 服务）支持锁屏与 UAC 远程输入。

<br />

## CLI 与 AI Agent 自动化

macOS、Windows 和 Linux 均内置纯文本输出的 `tailremote` CLI，方便人与 AI Agent 直接读取（完整 Agent 指引见 [SKILL.md](SKILL.md)）：

```sh
tailremote start                                           # 静默启动被控端并输出访问链接 (Linux: tailremote up)
tailremote status                                          # 查询链接、显示器、权限、会话与在线节点
tailremote wake <peer|mac>                                 # 通过局域网或 Tailnet 中继唤醒休眠节点 (macOS / Windows)
tailremote display add --width 1920 --height 1080 --hidpi  # 创建 2x HiDPI 虚拟显示器 (macOS)
tailremote stop                                            # 停止被控端 (Linux: systemctl --user stop tailremote-host.service)
```

<details>
<summary><b>从源码构建与开发</b></summary>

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

Apple 公证（`macos/release.sh`）、基准测试与端到端测试指南见 **[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)**。

</details>

<br />

## 理念

TailRemote 是一个**独立维护的开源项目**（开放源码，不接受外部贡献），代码库由作者严格把控与维护，因此不需要也不接受外部 Pull Request 以及代码补丁或实现建议（外部 PR 会自动关闭）。真正有帮助的参与方式是提交 [Issue](https://github.com/LewisOrton/tailremote/issues)，提供清晰的 Bug 报告与复现步骤、测试用例、真实环境诊断信息（如 `tailremote status`）或功能与设计方向建议。

<br />

## 赞助支持

如果 TailRemote 帮你省下了远控会员费或解决了痛点，欢迎请作者喝杯咖啡，支持后续开发：

[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-Support%20TailRemote-FFDD00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=000000)](https://buymeacoffee.com/lewisorton)

---

<div align="center">

<sub>
基于 <a href="LICENSE">AGPL-3.0</a> 协议开源 · <a href="SECURITY.md">安全策略</a> · <a href="THIRD_PARTY_LICENSES.md">第三方许可</a> · 与 Tailscale Inc. 无隶属关系<br />
由 <a href="https://lewiso.com/about">Lewis Orton</a> 构建 · <a href="https://buymeacoffee.com/lewisorton">赞助支持</a>
</sub>

</div>
