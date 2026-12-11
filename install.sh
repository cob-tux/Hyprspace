#!/usr/bin/env bash
# Hyprspace (cob-tux fork) installer.
#
#   curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/install.sh | bash
#
# Pass options after `bash -s --`, e.g.  ... | bash -s -- --dry-run
#
# What it does: checks prerequisites, clones/updates the fork, builds the plugin against your
# installed Hyprland headers, installs it to ~/.local/lib/hyprland-plugins/Hyprspace.so, adds a
# small config (SUPER+E and a 3-finger swipe up), and loads it into the running Hyprland.
# It never uses sudo. Every file it edits is backed up first, and re-running it is safe.

set -euo pipefail

REPO_URL="${HYPRSPACE_REPO:-https://github.com/cob-tux/Hyprspace.git}"
BRANCH="${HYPRSPACE_BRANCH:-angled-overview}"
SRC_DIR="${HYPRSPACE_SRC:-$HOME/.local/src/Hyprspace-cob-tux}"
LIB_DIR="$HOME/.local/lib/hyprland-plugins"
SO_PATH="$LIB_DIR/Hyprspace.so"
CONFIG_HOME="${XDG_CONFIG_HOME:-$HOME/.config}"
HYPR_DIR="$CONFIG_HOME/hypr"
MARKER="Hyprspace overview (cob-tux fork) - managed by install.sh"
LINE_TAG="-- Hyprspace overview (cob-tux install.sh)"
CONF_TAG="# Hyprspace overview (cob-tux install.sh)"
MIN_VERSION="0.57.0"

DRY_RUN=0
NO_RELOAD=0
NO_CONFIG=0
USE_HYPRPM=0
LOCAL_SOURCE=""

usage() {
  cat <<EOF
Usage: install.sh [options]

  --dry-run         Show what would happen; change nothing.
  --no-config       Build and install the plugin only; don't touch your Hyprland config.
  --no-reload       Don't talk to the running Hyprland (no plugin load / reload).
  --hyprpm          Install through hyprpm instead of building by hand (needs sudo for headers;
                    see the README). The config is still written for you.
  --source DIR      Build from an existing checkout instead of cloning.
  -h, --help        Show this help.

Environment: HYPRSPACE_SRC (clone location), HYPRSPACE_BRANCH, HYPRSPACE_REPO.
EOF
}

while (($#)); do
  case "$1" in
  --dry-run) DRY_RUN=1 ;;
  --no-config) NO_CONFIG=1 ;;
  --no-reload) NO_RELOAD=1 ;;
  --hyprpm) USE_HYPRPM=1 ;;
  --source)
    shift
    LOCAL_SOURCE="${1:-}"
    [[ -n $LOCAL_SOURCE ]] || { echo "--source needs a directory" >&2; exit 2; }
    ;;
  -h | --help) usage; exit 0 ;;
  *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
  shift
done

if [[ -t 1 ]]; then
  C_B=$'\e[1m'; C_G=$'\e[32m'; C_Y=$'\e[33m'; C_R=$'\e[31m'; C_0=$'\e[0m'
else
  C_B=""; C_G=""; C_Y=""; C_R=""; C_0=""
fi
step() { printf '%s==>%s %s%s%s\n' "$C_G" "$C_0" "$C_B" "$*" "$C_0"; }
info() { printf '    %s\n' "$*"; }
warn() { printf '%s warn:%s %s\n' "$C_Y" "$C_0" "$*" >&2; }
die() { printf '%s error:%s %s\n' "$C_R" "$C_0" "$*" >&2; exit 1; }
dry() { printf '    [dry-run] %s\n' "$*"; }

((DRY_RUN)) && step "Dry run: nothing will be changed"
[[ ${EUID:-$(id -u)} -ne 0 ]] || die "Run this as your normal user, not root (it installs into your home directory)."

have() { command -v "$1" >/dev/null 2>&1; }

# ---------------------------------------------------------------- distro + hints
DISTRO_ID="unknown"
DISTRO_LIKE=""
if [[ -r /etc/os-release ]]; then
  # shellcheck disable=SC1091
  DISTRO_ID="$(. /etc/os-release && echo "${ID:-unknown}")"
  # shellcheck disable=SC1091
  DISTRO_LIKE="$(. /etc/os-release && echo "${ID_LIKE:-}")"
fi

distro_family() {
  local all=" $DISTRO_ID $DISTRO_LIKE "
  case "$all" in
  *" arch "* | *" cachyos "* | *" endeavouros "* | *" manjaro "*) echo arch ;;
  *" fedora "* | *" rhel "*) echo fedora ;;
  *" debian "* | *" ubuntu "*) echo debian ;;
  *" nixos "*) echo nixos ;;
  *) echo other ;;
  esac
}

print_hints() {
  echo
  echo "  Install the missing build dependencies, then run this installer again:"
  case "$(distro_family)" in
  arch)
    echo "    sudo pacman -S --needed base-devel git pkgconf hyprland libdrm pixman pango cairo libinput systemd-libs wayland libxkbcommon lua"
    ;;
  fedora)
    echo "    sudo dnf install gcc-c++ make git pkgconf-pkg-config pixman-devel libdrm-devel pango-devel cairo-devel libinput-devel systemd-devel wayland-devel libxkbcommon-devel lua-devel"
    echo "    # The Hyprland headers come from 'hyprpm update' (needs: sudo dnf install hyprland-devel), or build Hyprland yourself."
    ;;
  debian)
    echo "    sudo apt install build-essential git pkg-config libpixman-1-dev libdrm-dev libpango1.0-dev libcairo2-dev libinput-dev libudev-dev libwayland-dev libxkbcommon-dev liblua5.4-dev"
    echo "    # Hyprland itself and its headers must match your running version exactly. See the README caveat."
    ;;
  nixos)
    echo "    On NixOS use the flake instead (see the README); this script cannot build against the Nix store."
    ;;
  *)
    echo "    You need: git, make, a recent C++ compiler (g++ 16 / clang 19 or newer), pkg-config, and development files for"
    echo "    pixman, libdrm, pango/cairo, libinput, libudev, wayland, libxkbcommon, lua, and Hyprland itself."
    ;;
  esac
  echo
}

# ---------------------------------------------------------------- prerequisites
version_ge() { [[ "$(printf '%s\n%s\n' "$2" "$1" | sort -V | head -n1)" == "$2" ]]; }

HYPR_RUNNING_VERSION=""
hyprland_running() {
  have hyprctl || return 1
  local out
  out="$(hyprctl version 2>/dev/null)" || return 1
  HYPR_RUNNING_VERSION="$(grep -oE '[0-9]+\.[0-9]+\.[0-9]+' <<<"$out" | head -n1)"
  [[ -n $HYPR_RUNNING_VERSION ]]
}

step "Checking prerequisites"
MISSING=0
need_cmd() { have "$1" || { warn "missing command: $1"; MISSING=1; }; }
need_cmd git
need_cmd make
need_cmd pkg-config
if ! have g++ && ! have c++; then warn "missing command: g++"; MISSING=1; fi

CAN_RELOAD=0
if hyprland_running; then
  info "Hyprland $HYPR_RUNNING_VERSION is running"
  CAN_RELOAD=1
else
  warn "Hyprland is not running (or hyprctl can't reach it); the plugin will be installed but not loaded now."
fi
((NO_RELOAD)) && CAN_RELOAD=0

HEADERS_VERSION=""
if have pkg-config && pkg-config --exists hyprland 2>/dev/null; then
  HEADERS_VERSION="$(pkg-config --modversion hyprland)"
  info "Hyprland headers: $HEADERS_VERSION"
else
  warn "Hyprland development headers not found (pkg-config hyprland)."
  MISSING=1
fi

if [[ -n $HEADERS_VERSION ]]; then
  version_ge "$HEADERS_VERSION" "$MIN_VERSION" || die "Hyprland headers $HEADERS_VERSION are older than $MIN_VERSION; this fork targets $MIN_VERSION or newer (use upstream Hyprspace for older versions)."
fi
if [[ -n $HYPR_RUNNING_VERSION ]]; then
  version_ge "$HYPR_RUNNING_VERSION" "$MIN_VERSION" || die "Running Hyprland $HYPR_RUNNING_VERSION is older than $MIN_VERSION; this fork targets $MIN_VERSION or newer."
  if [[ -n $HEADERS_VERSION && $HEADERS_VERSION != "$HYPR_RUNNING_VERSION" ]]; then
    warn "Running Hyprland ($HYPR_RUNNING_VERSION) differs from the installed headers ($HEADERS_VERSION). Restart Hyprland after updating, or the plugin may refuse to load."
  fi
fi

if have pkg-config; then
  for mod in pixman-1 libdrm pangocairo libinput libudev wayland-server xkbcommon lua; do
    pkg-config --exists "$mod" 2>/dev/null || { warn "missing development files: pkg-config module '$mod'"; MISSING=1; }
  done
fi

if have g++; then
  GCC_MAJOR="$(g++ -dumpversion 2>/dev/null | cut -d. -f1)"
  if [[ $GCC_MAJOR =~ ^[0-9]+$ ]] && ((GCC_MAJOR < 16)); then
    warn "g++ $GCC_MAJOR found. Hyprland 0.57's headers use C++26; g++ 16 (or clang 19) is what they are built with, so the build may fail on an older compiler."
  fi
fi

if ((MISSING)); then
  print_hints
  if ((DRY_RUN)); then
    warn "Prerequisites are missing; a real run would stop here. Continuing the dry run."
  else
    die "Prerequisites missing (see above)."
  fi
fi

# ---------------------------------------------------------------- environment detection
IS_OMARCHY=0
if [[ -d $HOME/.local/share/omarchy || -d /usr/share/omarchy ]] || have omarchy; then IS_OMARCHY=1; fi

CONFIG_KIND=""
if [[ -f $HYPR_DIR/hyprland.lua ]]; then
  CONFIG_KIND="lua"
elif [[ -f $HYPR_DIR/hyprland.conf ]]; then
  CONFIG_KIND="conf"
fi
((IS_OMARCHY)) && [[ $CONFIG_KIND == conf ]] && warn "Omarchy detected but the config is hyprland.conf; using the generic .conf setup."
info "Omarchy: $([[ $IS_OMARCHY == 1 ]] && echo yes || echo no); config format: ${CONFIG_KIND:-none found}"

# ---------------------------------------------------------------- source, build, install
if ((USE_HYPRPM)); then
  step "Installing with hyprpm"
  have hyprpm || die "hyprpm not found. Install it with your Hyprland package (Arch: it is part of 'hyprland'; Fedora: 'hyprland-devel')."
  if ((DRY_RUN)); then
    dry "hyprpm update   (installs matching Hyprland headers; hyprpm asks for sudo)"
    dry "hyprpm add https://github.com/cob-tux/Hyprspace   (if not already added)"
    dry "hyprpm enable Hyprspace"
  else
    hyprpm update
    if hyprpm list 2>/dev/null | grep -q 'Hyprspace'; then
      info "Repository already added"
    else
      hyprpm add "${REPO_URL%.git}"
    fi
    hyprpm enable Hyprspace
  fi
else
  step "Getting the source"
  if [[ -n $LOCAL_SOURCE ]]; then
    SRC_DIR="$(cd "$LOCAL_SOURCE" && pwd)"
    info "Using existing checkout: $SRC_DIR"
  elif [[ -d $SRC_DIR/.git ]]; then
    info "Updating $SRC_DIR"
    if ((DRY_RUN)); then
      dry "git -C $SRC_DIR fetch origin $BRANCH && git checkout $BRANCH && git merge --ff-only origin/$BRANCH"
    else
      git -C "$SRC_DIR" diff --quiet && git -C "$SRC_DIR" diff --cached --quiet ||
        die "$SRC_DIR has local changes. Commit or stash them, or set HYPRSPACE_SRC to another directory."
      git -C "$SRC_DIR" fetch --quiet origin "$BRANCH"
      git -C "$SRC_DIR" checkout --quiet "$BRANCH"
      git -C "$SRC_DIR" merge --quiet --ff-only "origin/$BRANCH"
    fi
  else
    info "Cloning $REPO_URL ($BRANCH) into $SRC_DIR"
    if ((DRY_RUN)); then
      dry "git clone --branch $BRANCH $REPO_URL $SRC_DIR"
    else
      mkdir -p "$(dirname "$SRC_DIR")"
      git clone --quiet --branch "$BRANCH" "$REPO_URL" "$SRC_DIR"
    fi
  fi

  step "Building"
  if ((DRY_RUN)); then
    dry "make -C $SRC_DIR all"
  else
    make -C "$SRC_DIR" all
    [[ -f $SRC_DIR/Hyprspace.so ]] || die "Build finished but Hyprspace.so is missing."
  fi

  step "Installing the plugin to $SO_PATH"
  if ((DRY_RUN)); then
    dry "copy Hyprspace.so to $SO_PATH (written to a temp name and renamed, so a loaded copy is never overwritten in place)"
  else
    mkdir -p "$LIB_DIR"
    cp "$SRC_DIR/Hyprspace.so" "$SO_PATH.new"
    chmod 0755 "$SO_PATH.new"
    mv -f "$SO_PATH.new" "$SO_PATH"
  fi
fi

# ---------------------------------------------------------------- config
backup() {
  local f="$1" b
  b="$f.bak-hyprspace-$(date +%Y%m%d-%H%M%S)"
  cp -a "$f" "$b"
  info "backed up $(basename "$f") -> $(basename "$b")"
}

# True if some other config file already binds SUPER+E (our own files are ignored).
existing_super_e_bind() {
  local files=() f
  shopt -s nullglob
  for f in "$HYPR_DIR"/*.lua "$HYPR_DIR"/*.conf; do
    case "$(basename "$f")" in overview.lua | hyprspace.conf | *.bak*) continue ;; esac
    files+=("$f")
  done
  shopt -u nullglob
  ((IS_OMARCHY)) && [[ -d /usr/share/omarchy/default/hypr ]] && while IFS= read -r f; do files+=("$f"); done < <(find /usr/share/omarchy/default/hypr -name '*.lua' 2>/dev/null)
  ((${#files[@]})) || return 1
  # Lua: "SUPER + E" in a bind call; conf: bind = SUPER, E, ...  Comment lines are ignored.
  {
    grep -hEi "[\"']SUPER[[:space:]]*\\+[[:space:]]*E[\"']" "${files[@]}" 2>/dev/null || true
    grep -hEi "^[[:space:]]*bind[a-z]*[[:space:]]*=[[:space:]]*(SUPER|\\\$[A-Za-z_]+)[[:space:]]*,[[:space:]]*E[[:space:]]*," "${files[@]}" 2>/dev/null || true
  } | grep -vE '^[[:space:]]*(--|#)' | sed -n '1p' | grep .
}

gen_lua() {
  local bind_line gesture_block
  if [[ $BIND_E == 1 ]]; then
    if ((IS_OMARCHY)); then
      bind_line='o.bind("SUPER + E", "Overview", toggle_overview)'
    else
      bind_line='hl.bind("SUPER + E", function() toggle_overview() end, { description = "Toggle overview" })'
    fi
  else
    bind_line='-- SUPER + E was already bound in your config, so no key is bound here. To use another key:
-- hl.bind("SUPER + TAB", function() toggle_overview() end, { description = "Toggle overview" })'
  fi
  if ((IS_OMARCHY)); then
    gesture_block='-- Three-finger swipe up: replace Omarchy'"'"'s default (the Quake console) with the overview.
-- The console is still on SUPER + grave.
hl.gesture({ fingers = 3, direction = "up", action = "unset" })
hl.gesture({ fingers = 3, direction = "up", action = toggle_overview })'
  else
    gesture_block='-- Three-finger swipe up. Clear a default 3-finger-up gesture first (harmless if there is none).
pcall(hl.gesture, { fingers = 3, direction = "up", action = "unset" })
hl.gesture({ fingers = 3, direction = "up", action = toggle_overview })'
  fi
  local plugin_load
  if ((USE_HYPRPM)); then
    plugin_load='-- Loaded by hyprpm. Load it at login, then reload so the options below apply.
hl.on("hyprland.start", function()
  hl.exec_cmd("hyprpm reload -n && hyprctl reload")
end)'
  else
    plugin_load='local HYPRSPACE = "'"$SO_PATH"'"
local f = io.open(HYPRSPACE, "r")
if f then
  f:close()
  hl.plugin.load(HYPRSPACE)
end'
  fi
  cat <<EOF
-- $MARKER
-- Re-running the installer rewrites this file; remove it with uninstall.sh.
-- Fork: https://github.com/cob-tux/Hyprspace (based on KZDKM/Hyprspace)

$plugin_load

local function toggle_overview()
  if hl.plugin and hl.plugin.overview then
    hl.plugin.overview.toggle()
  end
end

if hl.plugin and hl.plugin.overview then
  hl.config({
    plugin = {
      overview = {
        -- Hyprland's own gesture (below) opens the overview, not the plugin's swipe handler.
        disableGestures = true,
        -- Don't reserve the panel's height while open; that shifts windows and the bar.
        affectStrut = false,
        -- Keep notifications and pickers out of the thumbnails.
        hideOverlayLayers = true,
        panelHeight = 236,
      },
    },
  })
end

-- Open/close the overview. Click a workspace to switch, Esc to close.
$bind_line

$gesture_block
EOF
}

gen_conf() {
  local bind_line load_line
  if [[ $BIND_E == 1 ]]; then
    bind_line='bind = SUPER, E, overview:toggle'
  else
    bind_line='# SUPER + E was already bound in your config. To use another key:
# bind = SUPER, TAB, overview:toggle'
  fi
  if ((USE_HYPRPM)); then
    load_line='exec-once = hyprpm reload -n'
  else
    load_line="exec-once = hyprctl plugin load $SO_PATH"
  fi
  cat <<EOF
# $MARKER
# Re-running the installer rewrites this file; remove it with uninstall.sh.
$load_line

plugin {
    overview {
        disableGestures = true
        affectStrut = false
        hideOverlayLayers = true
        panelHeight = 236
    }
}

$bind_line
# Three-finger swipe up (if you already have a 3-finger up gesture, remove it first).
gesture = 3, up, dispatcher, overview:toggle
EOF
}

# Writes generated content to $1 unless an unmanaged file is already there.
install_config_file() {
  local target="$1" generated="$2"
  if [[ -f $target ]]; then
    if grep -q "$MARKER" "$target"; then
      if printf '%s\n' "$generated" | cmp -s "$target" -; then
        info "$(basename "$target") already up to date"
        return 0
      fi
      if ((DRY_RUN)); then dry "update managed $target (with backup)"; return 0; fi
      backup "$target"
      printf '%s\n' "$generated" >"$target"
      info "updated $target"
      return 0
    fi
    info "$(basename "$target") exists and was not created by this installer; leaving it exactly as is."
    EXISTING_UNMANAGED=1
    return 0
  fi
  if ((DRY_RUN)); then dry "create $target"; return 0; fi
  printf '%s\n' "$generated" >"$target"
  info "created $target"
}

# Adds a line to the main config unless something already loads the file.
ensure_loaded() {
  local main="$1" pattern="$2" newline="$3" after_pattern="${4:-}"
  if grep -Eq "$pattern" "$main"; then
    info "$(basename "$main") already loads the overview config; nothing to add."
    return 0
  fi
  if [[ -L $main ]]; then
    warn "$main is a symlink; not editing it. Add this line yourself:  $newline"
    return 0
  fi
  if ((DRY_RUN)); then dry "append to $main: $newline"; return 0; fi
  backup "$main"
  if [[ -n $after_pattern ]] && grep -Eq "$after_pattern" "$main"; then
    LINE="$newline" PAT="$after_pattern" awk '{ print } !done && $0 ~ ENVIRON["PAT"] { print ENVIRON["LINE"]; done = 1 }' "$main" >"$main.hyprspace-tmp"
  else
    { cat "$main"; printf '\n%s\n' "$newline"; } >"$main.hyprspace-tmp"
  fi
  cat "$main.hyprspace-tmp" >"$main" && rm -f "$main.hyprspace-tmp"
  info "added to $(basename "$main"): $newline"
}

EXISTING_UNMANAGED=0
BIND_E=1
if ((NO_CONFIG)); then
  step "Skipping config (--no-config)"
elif [[ -z $CONFIG_KIND ]]; then
  warn "No Hyprland config found in $HYPR_DIR (hyprland.lua or hyprland.conf). Skipping config; see the README for the snippet."
else
  step "Configuring Hyprland ($CONFIG_KIND)"
  if [[ $CONFIG_KIND == lua ]]; then
    TARGET="$HYPR_DIR/overview.lua"
    if [[ -f $TARGET ]] && ! grep -q "$MARKER" "$TARGET"; then
      : # a hand-written overview.lua: left alone below
    elif conflict="$(existing_super_e_bind)" && [[ -n $conflict ]]; then
      warn "SUPER + E is already bound elsewhere in your config:"
      warn "  $conflict"
      warn "Not overriding it. The overview is still available from the 3-finger swipe; edit $TARGET to pick another key."
      BIND_E=0
    fi
    install_config_file "$TARGET" "$(gen_lua)"
    if ((IS_OMARCHY)); then
      REQ_LINE="require(\"hypr.overview\") $LINE_TAG"
      PATTERN='^[[:space:]]*require\([[:space:]]*["'"'"'](hypr\.)?overview["'"'"']'
      ensure_loaded "$HYPR_DIR/hyprland.lua" "$PATTERN" "$REQ_LINE" '^[[:space:]]*require\([[:space:]]*["'"'"']hypr\.bindings["'"'"']'
    else
      REQ_LINE="require(\"overview\") $LINE_TAG"
      PATTERN='^[[:space:]]*require\([[:space:]]*["'"'"'](hypr\.|\./)?overview["'"'"']'
      ensure_loaded "$HYPR_DIR/hyprland.lua" "$PATTERN" "$REQ_LINE"
    fi
    ((EXISTING_UNMANAGED)) && info "Your own overview.lua is used as is; compare it with the README example if something is missing."
  else
    TARGET="$HYPR_DIR/hyprspace.conf"
    if [[ ! -f $TARGET ]] && conflict="$(existing_super_e_bind)" && [[ -n $conflict ]]; then
      warn "SUPER + E is already bound elsewhere in your config:"
      warn "  $conflict"
      warn "Not overriding it; edit $TARGET to pick another key."
      BIND_E=0
    fi
    install_config_file "$TARGET" "$(gen_conf)"
    ensure_loaded "$HYPR_DIR/hyprland.conf" '^[[:space:]]*source[[:space:]]*=.*hyprspace\.conf' "source = $TARGET $CONF_TAG"
  fi
fi

# ---------------------------------------------------------------- load live
if ((USE_HYPRPM)); then
  step "Loading"
  if ((DRY_RUN)); then dry "hyprpm reload -n && hyprctl reload"
  elif ((CAN_RELOAD)); then hyprpm reload -n || warn "hyprpm reload failed"; hyprctl reload >/dev/null || true
  else info "Not loaded now; it will load at your next login."; fi
elif ((CAN_RELOAD)); then
  step "Loading the plugin into Hyprland"
  if ((DRY_RUN)); then
    dry "hyprctl plugin unload $SO_PATH   (only if an older copy is loaded)"
    dry "hyprctl plugin load $SO_PATH"
    dry "hyprctl reload"
  else
    if hyprctl plugin list 2>/dev/null | grep -qi 'Hyprspace'; then
      hyprctl plugin unload "$SO_PATH" >/dev/null 2>&1 || true
    fi
    if out="$(hyprctl plugin load "$SO_PATH" 2>&1)" && [[ $out != *rror* && $out != *ailed* ]]; then
      info "plugin loaded"
    else
      warn "Hyprland did not load the plugin: $out"
      warn "If it says the version differs, restart Hyprland (log out and in) and run the installer again."
    fi
    hyprctl reload >/dev/null 2>&1 || true
  fi
else
  step "Not loading now"
  info "Log out and back in (or restart Hyprland) and the overview will be ready."
fi

step "Done"
if ((DRY_RUN)); then
  info "That was a dry run; nothing was changed."
else
  if ((BIND_E)); then
    info "Press SUPER + E or swipe up with three fingers to open the overview. Esc closes it."
  else
    info "Swipe up with three fingers to open the overview (SUPER + E was already taken). Esc closes it."
  fi
  info "After a Hyprland update, run this installer again to rebuild the plugin."
fi
