#!/usr/bin/env bash
# Hyprspace (cob-tux fork) uninstaller. Undoes what install.sh did.
#
#   curl -fsSL https://raw.githubusercontent.com/cob-tux/Hyprspace/angled-overview/uninstall.sh | bash
#
# Options (after `bash -s --`):  --dry-run   --purge (also delete the cloned source)   --no-reload
# Files it edits are backed up first. Config files it did not create are left alone.

set -euo pipefail

SRC_DIR="${HYPRSPACE_SRC:-$HOME/.local/src/Hyprspace-cob-tux}"
SO_PATH="$HOME/.local/lib/hyprland-plugins/Hyprspace.so"
CONFIG_HOME="${XDG_CONFIG_HOME:-$HOME/.config}"
HYPR_DIR="$CONFIG_HOME/hypr"
MARKER="Hyprspace overview (cob-tux fork) - managed by install.sh"
LINE_TAG="Hyprspace overview (cob-tux install.sh)"

DRY_RUN=0
PURGE=0
NO_RELOAD=0
while (($#)); do
  case "$1" in
  --dry-run) DRY_RUN=1 ;;
  --purge) PURGE=1 ;;
  --no-reload) NO_RELOAD=1 ;;
  -h | --help) sed -n '2,8p' "$0" 2>/dev/null || true; exit 0 ;;
  *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done

step() { printf '==> %s\n' "$*"; }
info() { printf '    %s\n' "$*"; }
dry() { printf '    [dry-run] %s\n' "$*"; }
have() { command -v "$1" >/dev/null 2>&1; }
backup() { local b="$1.bak-hyprspace-$(date +%Y%m%d-%H%M%S)"; cp -a "$1" "$b"; info "backed up $(basename "$1") -> $(basename "$b")"; }

((DRY_RUN)) && step "Dry run: nothing will be changed"

step "Config"
remove_tagged_lines() {
  local f="$1"
  [[ -f $f ]] || return 0
  if grep -q "$LINE_TAG" "$f"; then
    if ((DRY_RUN)); then dry "remove the line tagged '$LINE_TAG' from $f"; return 0; fi
    [[ -L $f ]] && { info "$f is a symlink; remove the line tagged '$LINE_TAG' yourself."; return 0; }
    backup "$f"
    grep -v "$LINE_TAG" "$f" >"$f.hyprspace-tmp" || true
    cat "$f.hyprspace-tmp" >"$f" && rm -f "$f.hyprspace-tmp"
    info "removed the overview line from $(basename "$f")"
  else
    if grep -Eq 'overview|hyprspace' "$f"; then
      info "$(basename "$f") mentions the overview, but not through a line this installer added; leaving it."
    fi
  fi
}
remove_managed_file() {
  local f="$1"
  [[ -f $f ]] || return 0
  if grep -q "$MARKER" "$f"; then
    if ((DRY_RUN)); then dry "delete $f"; else backup "$f"; rm -f "$f"; info "removed $f"; fi
  else
    info "$f was not created by the installer; leaving it."
  fi
}
remove_tagged_lines "$HYPR_DIR/hyprland.lua"
remove_tagged_lines "$HYPR_DIR/hyprland.conf"
remove_managed_file "$HYPR_DIR/overview.lua"
remove_managed_file "$HYPR_DIR/hyprspace.conf"

step "Plugin"
if ! ((NO_RELOAD)) && have hyprctl && hyprctl plugin list >/dev/null 2>&1; then
  if hyprctl plugin list 2>/dev/null | grep -qi 'Hyprspace'; then
    if ((DRY_RUN)); then dry "hyprctl plugin unload $SO_PATH"; else hyprctl plugin unload "$SO_PATH" >/dev/null 2>&1 && info "plugin unloaded" || info "could not unload the plugin; it will be gone after you log out and in."; fi
  fi
fi
if [[ -f $SO_PATH ]]; then
  if ((DRY_RUN)); then dry "delete $SO_PATH"; else rm -f "$SO_PATH"; info "removed $SO_PATH"; fi
fi
if ((PURGE)) && [[ -d $SRC_DIR ]]; then
  if ((DRY_RUN)); then dry "delete $SRC_DIR"; else rm -rf "$SRC_DIR"; info "removed $SRC_DIR"; fi
fi

if have hyprpm && hyprpm list 2>/dev/null | grep -q 'Hyprspace'; then
  info "hyprpm still has Hyprspace installed. To remove it:  hyprpm disable Hyprspace && hyprpm remove cob-tux/Hyprspace"
fi

if ! ((NO_RELOAD)) && ! ((DRY_RUN)) && have hyprctl; then
  hyprctl reload >/dev/null 2>&1 || true
fi
step "Done"
((DRY_RUN)) && info "That was a dry run; nothing was changed." || info "Overview removed. Omarchy's default 3-finger swipe up returns after the config reload."
