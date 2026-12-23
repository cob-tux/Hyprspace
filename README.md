# Hyprspace: angled overview

**A workspace overview for Hyprland with slanted, theme-switcher-style cards and workspace number labels.**

<p align="center">
  <img src="assets/overview.png" alt="The overview panel: five slanted workspace cards with number labels, the focused workspace highlighted" width="100%">
</p>

This is a fork of [KZDKM/Hyprspace](https://github.com/KZDKM/Hyprspace). Press **Super + E** or swipe up with three fingers to see all your workspaces at once. Click a card to switch to it, drag a window onto a card to move it, and press **Esc** to close.

## Features

- **Angled cards:** each workspace is a slanted parallelogram card, inspired by Omarchy's theme switcher, with normal spacing and no overlap. The focused workspace is full size with the active border colour; the others are slightly smaller and dimmed.
- **Workspace number labels:** each workspace's number sits centered above its card, bold for the active workspace.
- **Fractional-scale fix:** on monitors with fractional scaling (for example 1.6), the top bar and other layers were drawn too large and shifted inside the thumbnails. They now match the rest of the thumbnail.
- **Low GPU use:** each card is rendered once per frame and masked with a one-pass parallelogram mesh. While the overview is idle, only the panel area is redrawn.
- **Same controls as upstream:** drag and drop windows between workspaces, scroll to move through them, and use touchpad gestures.

## Install on Omarchy

One command, no sudo:

```bash
curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/install.sh | bash
```

The installer builds the plugin against your Hyprland headers, installs it to `~/.local/lib/hyprland-plugins/Hyprspace.so`, writes `~/.config/hypr/overview.lua`, and binds **Super + E** and a **three-finger swipe up**. The swipe replaces Omarchy's default swipe up (the Quake console), which stays on Super + \`. Every edited file is backed up first. To preview without changing anything, add `-s -- --dry-run` after `bash`.

Rebuild after every Hyprland update by running the same command again.

## Other distros

The same one-liner works on other distros with Hyprland **0.57 or newer**. You need matching Hyprland headers, git, make and a C++26 compiler (g++ 16 or clang 19).

| Distro | Build dependencies |
| --- | --- |
| Arch and derivatives | `sudo pacman -S --needed base-devel git pkgconf hyprland libdrm pixman pango cairo libinput systemd-libs wayland libxkbcommon lua` |
| Fedora | `sudo dnf install gcc-c++ make git pkgconf-pkg-config pixman-devel libdrm-devel pango-devel cairo-devel libinput-devel systemd-devel wayland-devel libxkbcommon-devel lua-devel hyprland-devel` then `hyprpm update` once for matching headers |
| NixOS | Use the flake: `Hyprspace.url = "github:cob-tux/Hyprspace/angled-overview";` with `inputs.hyprland.follows = "hyprland"` |
| Debian / Ubuntu | Needs a self-built Hyprland 0.57+ with its headers; see the [upstream README](https://github.com/KZDKM/Hyprspace#readme) for dependencies |

Outside Omarchy, the installer binds Super + E and a three-finger swipe up, and it works with both `hyprland.lua` and `hyprland.conf`.

**hyprpm:** `hyprpm.toml` pins Hyprland 0.57.2 to this fork. To install through hyprpm (it asks for sudo):

```bash
curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/install.sh | bash -s -- --hyprpm
```

**Manual build:**

```bash
git clone -b angled-overview https://github.com/cob-tux/Hyprspace.git ~/.local/src/Hyprspace-cob-tux
cd ~/.local/src/Hyprspace-cob-tux && make all
mkdir -p ~/.local/lib/hyprland-plugins && cp Hyprspace.so ~/.local/lib/hyprland-plugins/
```

## Configuration

Save this as `~/.config/hypr/overview.lua` and add `require("hypr.overview")` to `hyprland.lua` (outside Omarchy, `require("overview")`):

```lua
local HYPRSPACE = os.getenv("HOME") .. "/.local/lib/hyprland-plugins/Hyprspace.so"
hl.plugin.load(HYPRSPACE)

hl.config({ plugin = { overview = {
  disableGestures   = true,  -- let the Hyprland gesture below handle swipes
  affectStrut       = false, -- don't shift windows and the bar while open
  hideOverlayLayers = true,  -- keep notifications and pickers out of thumbnails
  panelHeight       = 236,
} } })

local function toggle_overview()
  if hl.plugin and hl.plugin.overview then hl.plugin.overview.toggle() end
end

hl.bind("SUPER + E", toggle_overview)
hl.gesture({ fingers = 3, direction = "up", action = toggle_overview })
```

For `hyprland.conf`: `bind = SUPER, E, overview:toggle`.

| Option (`plugin:overview:`) | Default | What it does |
| --- | --- | --- |
| `panelHeight` | 250 | Panel height; lower it to fit more workspaces across the screen |
| `affectStrut` | true | Reserve the panel's height while open (pushes windows aside) |
| `hideOverlayLayers` | false | Hide overlay layers such as notifications inside thumbnails |
| `disableGestures` | true | Turn off the plugin's own swipe handler |
| `onBottom` | false | Show the panel at the bottom of the screen |
| `showNewWorkspace` | true | Add an empty workspace at the end |
| `exitOnClick` | true | A click without dragging closes the overview |
| `disableBlur` | false | Turn off the blurred panel background |

The full list of options is in the [upstream README](https://github.com/KZDKM/Hyprspace#configuration).

## Uninstall

```bash
curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/uninstall.sh | bash
```

It unloads the plugin, removes the files the installer wrote (with backups) and reloads Hyprland. On Omarchy, the default three-finger swipe up comes back.

## Credits

All credit for the original plugin goes to [KZDKM](https://github.com/KZDKM) and the [Hyprspace contributors](https://github.com/KZDKM/Hyprspace/graphs/contributors). This fork is licensed under GPL-2.0, like upstream. See [LICENSE](LICENSE).

**Tested on:** Hyprland 0.57.2 with the Lua configuration, on aarch64 (Asahi Linux), including the install and uninstall scripts. Other distros, NixOS, Debian/Ubuntu and the hyprpm route are untested.
