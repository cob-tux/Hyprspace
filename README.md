# Hyprspace (fork with angled overview)

> This is a fork of [KZDKM/Hyprspace](https://github.com/KZDKM/Hyprspace) with a few changes to the workspace overview. All credit for the original plugin goes to [KZDKM](https://github.com/KZDKM) and the Hyprspace contributors. The upstream README follows below. This fork is GPL-2.0, like upstream.

## What this fork adds

- **Workspace number labels:** each workspace's number is drawn centered above its thumbnail, in white on a faint dark pill, and bold for the active workspace. The label band is carved out of the panel height, so `panelHeight` keeps its meaning.
- **Fractional-scale layer fix:** on monitors with fractional scaling (for example 1.6), layer surfaces such as the top bar were drawn too large and shifted inside the thumbnails. They are now scaled with the rest of the thumbnail, so each thumbnail looks like a small copy of the real desktop.
- **Angled cards:** the workspace thumbnails are drawn as slanted parallelogram cards, inspired by the look of Omarchy's theme switcher, with normal spacing and no overlap. The focused workspace is drawn full size with the active border colour; the other workspaces are slightly smaller and dimmed.
- **Lower GPU use:** the angled cards now render each workspace only once per frame and mask it to the slanted shape with a one-pass parallelogram mesh, instead of redrawing it for every strip. At rest the overview also redraws only the panel area, so the GPU does much less work while the overview is open.

The changes are three commits on the `angled-overview` branch (the default branch of this fork), applied on top of upstream commit `8345bf6`.

**Tested on:** Hyprland 0.57.2 with the Lua configuration, on aarch64 (Asahi Linux). Everything else below is written from the documentation and has only been exercised with mock environments, so treat other distros as best effort.

## Install on Omarchy

One command, no sudo:

```bash
curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/install.sh | bash
```

It builds the plugin against your installed Hyprland headers and switches it on:

1. checks that Hyprland is 0.57 or newer and that the headers and build tools are installed;
2. clones this fork to `~/.local/src/Hyprspace-cob-tux` (or updates it) and runs `make all`;
3. installs the plugin to `~/.local/lib/hyprland-plugins/Hyprspace.so`;
4. writes `~/.config/hypr/overview.lua` and adds one `require("hypr.overview")` line to `~/.config/hypr/hyprland.lua`, right after your `hypr.bindings` line;
5. loads the plugin into the running Hyprland and reloads the config.

What you get:

- **Super (Command) + E** opens and closes the overview, using Omarchy's `o.bind`. If something in your config or Omarchy already uses Super+E, the installer says so and leaves that binding alone.
- **Three-finger swipe up** opens it too. This replaces Omarchy's default swipe up, which opens the Quake console. The console is still on Super + \`.
- Click a workspace to switch to it, drag a window onto a workspace to move it, and press Esc to close.

The installer backs up every file it edits (`*.bak-hyprspace-<date>`), never adds anything twice, and leaves an existing `overview.lua` that it did not write untouched. Add `--dry-run` to see what it would do without changing anything:

```bash
curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/install.sh | bash -s -- --dry-run
```

Plugins have to be rebuilt after every Hyprland update. If the overview stops opening after an update, run the same command again.

## Install on other distros

Requirements: Hyprland **0.57 or newer**, its development headers (`pkg-config hyprland` must work, and the headers must match the running Hyprland exactly), git, make, a recent C++ compiler (Hyprland 0.57's headers use C++26, so g++ 16 or clang 19), and the libraries below. The same installer works there. It detects whether you use `hyprland.lua` or the older `hyprland.conf`, writes a separate file for the overview (`overview.lua` or `hyprspace.conf`), and adds a single line to load it:

```bash
curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/install.sh | bash
```

Outside Omarchy it binds **Super + E** with a plain `hl.bind` (or `bind = SUPER, E, overview:toggle` in `hyprland.conf`) and a three-finger swipe up. If you already have a binding on Super+E, the installer warns and does not override it; if you already have a three-finger swipe up gesture, remove it first.

Build dependencies:

| Distro | Packages |
| --- | --- |
| **Arch** and derivatives (CachyOS, EndeavourOS, Manjaro) | `sudo pacman -S --needed base-devel git pkgconf hyprland libdrm pixman pango cairo libinput systemd-libs wayland libxkbcommon lua`. The `hyprland` package already ships the headers. |
| **Fedora** | `sudo dnf install gcc-c++ make git pkgconf-pkg-config pixman-devel libdrm-devel pango-devel cairo-devel libinput-devel systemd-devel wayland-devel libxkbcommon-devel lua-devel hyprland-devel`. Fedora's `hyprland-devel` only pulls in what `hyprpm` needs; run `hyprpm update` once (it asks for sudo) to install the Hyprland headers that match your running version. Fedora's own repos lag far behind Hyprland, so you will typically be on a COPR build. |
| **NixOS** | Use the flake, not the script: add `Hyprspace.url = "github:cob-tux/Hyprspace/angled-overview";` to your inputs, make its `inputs.hyprland.follows = "hyprland"`, and add `inputs.Hyprspace.packages.${pkgs.system}.Hyprspace` to your Hyprland plugins, as described in the Nix section of the upstream README below. Untested here. |
| **Debian / Ubuntu** | `sudo apt install build-essential git pkg-config libpixman-1-dev libdrm-dev libpango1.0-dev libcairo2-dev libinput-dev libudev-dev libwayland-dev libxkbcommon-dev liblua5.4-dev`. See the caveat below. |

**Debian / Ubuntu caveat:** Hyprland is not packaged on Ubuntu, and Debian's packages are far older than 0.57. A plugin must be built against headers from the exact Hyprland version you run, so you need a Hyprland 0.57+ that you built yourself (then `sudo make installheaders` in its source tree) or that you got from a third-party repository that ships the headers. This fork's Makefile also asks `pkg-config` for a module called `lua`, while Debian only ships `lua5.4`, and Hyprland itself is built against a newer Lua. In practice this works only if you build Hyprland and its Lua from source, and it has not been tested.

### Using hyprpm instead

hyprpm (Hyprland's plugin manager) also works with this fork. Its default branch is `angled-overview`, and `hyprpm.toml` pins Hyprland 0.57.2 to this fork's commit `6dfb193`, so hyprpm builds this version rather than stock upstream on 0.57.2. For other Hyprland versions hyprpm falls back to the newest commit on the default branch, which may not compile against them. The 0.57.0 pin still points at upstream's code, which is the stock plugin.

```bash
curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/install.sh | bash -s -- --hyprpm
```

That runs `hyprpm update`, `hyprpm add https://github.com/cob-tux/Hyprspace` and `hyprpm enable Hyprspace` (hyprpm asks for sudo to install headers), writes the same config, and loads the plugin at login with `hyprpm reload -n`. This route is not tested: only the manual build was run on real hardware.

## Manual install

1. Install the build dependencies and Hyprland headers for your distro (table above).
2. Build and install:

   ```bash
   git clone -b angled-overview https://github.com/cob-tux/Hyprspace.git ~/.local/src/Hyprspace-cob-tux
   cd ~/.local/src/Hyprspace-cob-tux
   make all
   mkdir -p ~/.local/lib/hyprland-plugins
   cp Hyprspace.so ~/.local/lib/hyprland-plugins/
   hyprctl plugin load ~/.local/lib/hyprland-plugins/Hyprspace.so
   ```

3. Configure it. For the Lua config, save this as `~/.config/hypr/overview.lua` and add `require("overview")` to `hyprland.lua` (on Omarchy use `require("hypr.overview")` and `o.bind("SUPER + E", "Overview", toggle_overview)`):

   ```lua
   local HYPRSPACE = os.getenv("HOME") .. "/.local/lib/hyprland-plugins/Hyprspace.so"

   local f = io.open(HYPRSPACE, "r")
   if f then
     f:close()
     hl.plugin.load(HYPRSPACE)
   end

   local function toggle_overview()
     if hl.plugin and hl.plugin.overview then
       hl.plugin.overview.toggle()
     end
   end

   if hl.plugin and hl.plugin.overview then
     hl.config({
       plugin = {
         overview = {
           -- Use Hyprland's own gesture handling below instead of the plugin's swipe handler.
           disableGestures = true,
           -- Don't reserve the panel's height while open; otherwise windows and the bar shift
           -- and the thumbnails look squashed.
           affectStrut = false,
           -- Don't draw overlay layers (notifications, pickers) inside thumbnails.
           hideOverlayLayers = true,
           -- Lets five workspaces fit across a 2560px-wide screen (default 250).
           panelHeight = 236,
         },
       },
     })
   end

   -- SUPER + E opens/closes the overview. Click a workspace to switch, Esc to close.
   hl.bind("SUPER + E", function() toggle_overview() end)

   -- Three-finger swipe up opens the overview. Clear any existing binding for that gesture first.
   pcall(hl.gesture, { fingers = 3, direction = "up", action = "unset" })
   hl.gesture({ fingers = 3, direction = "up", action = toggle_overview })
   ```

   For the older `hyprland.conf`, use:

   ```ini
   exec-once = hyprctl plugin load /home/YOU/.local/lib/hyprland-plugins/Hyprspace.so
   plugin {
       overview {
           disableGestures = true
           affectStrut = false
           hideOverlayLayers = true
           panelHeight = 236
       }
   }
   bind = SUPER, E, overview:toggle
   gesture = 3, up, dispatcher, overview:toggle
   ```

   Replace `/home/YOU` with your home directory; Hyprland needs an absolute path.

## Uninstall

If you used the installer:

```bash
curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/uninstall.sh | bash
```

It unloads the plugin, deletes `Hyprspace.so`, removes the `overview.lua` / `hyprspace.conf` it wrote and the one line it added to your main config (with backups), and reloads Hyprland. Config files it did not create are left alone. Add `-s -- --purge` after `bash` to also delete the cloned source, or `-s -- --dry-run` to preview.

On Omarchy, the default three-finger swipe up (the Quake console) comes back after the reload.

To remove it by hand: delete the `require` line and `overview.lua` (or the `source` line and `hyprspace.conf`), run `hyprctl plugin unload ~/.local/lib/hyprland-plugins/Hyprspace.so`, and delete the `.so`. If you used hyprpm: `hyprpm disable Hyprspace` and `hyprpm remove` the repository.

---

# Hyprspace

A plugin for Hyprland that implements a workspace overview feature similar to that of KDE Plasma, GNOME and macOS, aimed to provide a efficient way of workspace and window management.

> [!NOTE]
> **Latest compatible release: Hyprland v0.57.0.**
>
> This plugin is still maintained, by combined efforts of me and all the awesome contributors. However, I do not have as much time that I could spend on this plugin as before, and Hyprland is a rapidly changing codebase. Therefore, at this time, I could not guarantee that new issues could be resolved promptly. I appreciate your acknowledgement and support for this project!
> 
> P.S.: I could recommend giving [niri](https://github.com/YaLTeR/niri) a try for anyone who is considering an alternative to Hyprland. It is a scrolling window manager that offers a great built-in overview feature that allows dragging windows in-between workspaces just like this plugin does. It also has better workspace management as it cleans up empty workspaces like GNOME does.

https://github.com/KZDKM/Hyprspace/assets/41317840/ed1a585a-30d5-4a79-a6da-8cc0713828f9

### [Jump to installation](#installation)

## Plugin Compatibility
- [x] [hyprsplit](https://github.com/shezdy/hyprsplit) (tested, explicit support)
- [x] [split-monitor-workspaces](https://github.com/Duckonaut/split-monitor-workspaces) (tested, explicit support)
- [x] [hyprexpo](https://github.com/hyprwm/hyprland-plugins/tree/main/hyprexpo) (tested, minor bugs)
- [x] Any layout plugin (except ones that override Hyprland's workspace management)

## Roadmap
- [x] Overview interface
    - [x] Workspace minimap
    - [x] Workspace display
- [ ] Mouse controls
    - [x] Moving window between workspaces
    - [x] Creating new workspaces
    - [ ] Dragging windows between workspace views
- [ ] Configurability
  - [ ] Styling
    - [x] Panel background
    - [x] Workspace background & border
    - [x] Panel on Bottom
    - [ ] Vertical layout (on left / right)
    - [x] Panel top padding (reserved for bar / notch)
    - [x] Panel border (color / thickness)
    - [ ] Unique styling for special workspaces
  - [x] Behavior
    - [x] Autodrag windows
    - [x] Autoscroll workspaces
    - [x] Responsive workspace switching
    - [x] Responsive exiting
      - [x] Exit on click / switch
      - [x] Exit with escape key
    - [x] Blacklisting workspaces
      - [x] Show / hide new workspace and empty workspaces
      - [x] Show / hide special workspace (#11)
- [x] Animation support
- [x] Multi-monitor support (tested)
- [x] Monitor scaling support (tested)
- [x] aarch64 support (No function hook used)
- [x] Touchpad & gesture support
  - [x] Workspace swipe (#9)
  - [x] Scrolling through workspace panel
  - [x] Swipe to open

## Installation

### Manual

To build, have hyprland headers installed and under the repo directory do:
```
make all
```
Then use `hyprctl plugin load` followed by the absolute path to the `.so` file to load, you could add this to your `exec-once` to load the plugin on startup

### Hyprpm
```
hyprpm add https://github.com/KZDKM/Hyprspace
hyprpm enable Hyprspace
```

### Nix
Refer to the [Hyprland wiki](https://wiki.hyprland.org/Nix/Hyprland-on-Home-Manager/#plugins) on plugins, but your flake might look like this:
```nix
{
  inputs = {
    # Hyprland is **such** eye candy
    hyprland = {
      type = "git";
      url = "https://github.com/hyprwm/Hyprland";
      submodules = true;
      inputs.nixpkgs.follows = "nixpkgs";
    };
    Hyprspace = {
      url = "github:KZDKM/Hyprspace";

      # Hyprspace uses latest Hyprland. We declare this to keep them in sync.
      inputs.hyprland.follows = "hyprland";
    };
  };

... # your normal setup with hyprland

  wayland.windowManager.hyprland.plugins = [
    # ... whatever
    inputs.Hyprspace.packages.${pkgs.system}.Hyprspace
  ];
}
```

## Usage

### Opening Overview
- Bind the `overview:toggle` or perform a workspace swipe vertically would open / close the panel.
### Interaction
- Window management:
    - Click on workspace to change to it
    - Click on a window to drag it
    - Drag a window into a workspace would move the window to the workspace
- Exiting
    - Click without dragging the window exits the overview
    - Pressing ESC exits the overview
- Navigating
    - When there are many workspaces open, scroll / swipe on the panel to pan through opened workspaces

## Configuration
### Dispatchers
- Use `overview:toggle` dispatcher to toggle workspace overview on current monitor
- Use `overview:close` to close the overview on current monitor if opened
- Use `overview:open` to open the overview on current monitor if closed
- Adding the `all` argument to these dispatchers would toggle / open / close overview on all monitors

### Lua Configuration (Hyprland 0.55+)

Starting with Hyprland 0.55+, the configuration format has transitioned to Lua as the default (`~/.config/hypr/hyprland.lua`).

#### 1. Setting Config Options
Plugin settings are structured nested within the `hl.config()` table under `plugin.overview`.

```lua
hl.config({
    plugin = {
        overview = {
            panelColor = "#1e1e2e",
            panelBorderColor = "#cba6f7",
            workspaceActiveBackground = "rgba(49, 50, 68, 0.8)",
            workspaceActiveBorder = "rgb(203, 166, 247)",
            onBottom = false,
            autoDrag = true,
            -- Add other overview settings here
        }
    }
})
```

#### 2. Using Lua Dispatchers
To invoke dispatchers, Hyprspace registers Lua wrapper functions in the `hl.plugin.overview` namespace. These can be bound in your configuration, run inside callbacks, or executed from the command line.

The following Lua functions are available:
*   `hl.plugin.overview.toggle(arg)`: Toggles the overview on the current monitor.
*   `hl.plugin.overview.open(arg)`: Opens the overview on the current monitor.
*   `hl.plugin.overview.close(arg)`: Closes the overview on the current monitor.

#### 3. Examples

##### Keybindings in `hyprland.lua`:
When binding Lua wrapper functions using `hl.bind`, you must wrap the call in a function definition:

```lua
-- Toggle overview on the current monitor using SUPER + TAB
hl.bind("SUPER + TAB", function()
    hl.plugin.overview.toggle()
end, { description = "Toggle Hyprspace overview" })

-- Toggle overview on all monitors
hl.bind("SUPER + SHIFT + TAB", function()
    hl.plugin.overview.toggle("all")
end, { description = "Toggle Hyprspace overview on all monitors" })
```

### Styling
#### Colors
- `plugin:overview:panelColor`
- `plugin:overview:panelBorderColor`
- `plugin:overview:workspaceActiveBackground`
- `plugin:overview:workspaceInactiveBackground`
- `plugin:overview:workspaceActiveBorder`
- `plugin:overview:workspaceInactiveBorder`
- `plugin:overview:dragAlpha` overrides the alpha of window when dragged in overview (0 - 1, 0 = transparent, 1 = opaque)
- `plugin:overview:disableBlur`
#### Layout
- `plugin:overview:panelHeight`
- `plugin:overview:panelBorderWidth`
- `plugin:overview:onBottom` whether if panel should be on bottom instead of top
- `plugin:overview:workspaceMargin` spacing of workspaces with eachother and the edge of the panel
- `plugin:overview:reservedArea` padding on top of the panel, for Macbook camera notch
- `plugin:overview:workspaceBorderSize`
- `plugin:overview:centerAligned` whether if workspaces should be aligned at the center (KDE / macOS style) or at the left (Windows style)
- `plugin:overview:hideBackgroundLayers` do not draw background and bottom layers in overview
- `plugin:overview:hideTopLayers` do not draw top layers in overview
- `plugin:overview:hideOverlayLayers` do not draw overlay layers in overview
- `plugin:overview:hideRealLayers` whether to hide layers in actual workspace
- `plugin:overview:drawActiveWorkspace` draw the active workspace in overview as-is
- `plugin:overview:overrideGaps` whether if overview should override the layout gaps in the current workspace using the following values
- `plugin:overview:gapsIn`
- `plugin:overview:gapsOut`
- `plugin:overview:affectStrut` whether the panel should push window aside, disabling this option also disables `overrideGaps`

### Animation
- The panel uses the `windows` curve for a slide-in animation
- Use `plugin:overview:overrideAnimSpeed` to override the animation speed

### Behaviors
- `plugin:overview:autoDrag` mouse click always drags window when overview is open
- `plugin:overview:autoScroll` mouse scroll on active workspace area always switch workspace
- `plugin:overview:exitOnClick` mouse click without dragging exits overview
- `plugin:overview:switchOnDrop` switch to the workspace when a window is droppped into it
- `plugin:overview:exitOnSwitch` overview exits when overview is switched by clicking on workspace view or by `switchOnDrop`
- `plugin:overview:showNewWorkspace` add a new empty workspace at the end of workspaces view
- `plugin:overview:showEmptyWorkspace` show empty workspaces that are inbetween non-empty workspaces
- `plugin:overview:showSpecialWorkspace` defaults to false
- `plugin:overview:disableGestures`
- `plugin:overview:reverseSwipe` reverses the direction of swipe gesture, for macOS peeps?
- `plugin:overview:exitKey` key used to exit overview mode (default: Escape). Leave empty to disable keyboard exit.
- Touchpad gesture behavior follows Hyprland workspace swipe behavior
  - `gestures:workspace_swipe_fingers`
  - `gestures:workspace_swipe_cancel_ratio`
  - `gestures:workspace_swipe_min_speed_to_force`
