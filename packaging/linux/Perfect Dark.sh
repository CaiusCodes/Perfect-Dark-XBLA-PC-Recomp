#!/usr/bin/env bash
# Perfect Dark XBLA PC Recomp - Linux launcher.
#
# First run (or --setup): imports the game data from your own Xbox 360 Perfect Dark XBLA
# package (title ID 584109C2) into resources/assets, then starts the game. Later runs start
# the game at once.
#
#   ./Perfect\ Dark.sh                      start (import first if needed)
#   ./Perfect\ Dark.sh --setup [package]    import again (from <package>, or pick one)
#   ./Perfect\ Dark.sh --package <package>  import from <package> if needed, then start
#
# Steam Deck / Steam: add this file as a non-Steam game. No Proton is needed.

set -u
HERE="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
RES="$HERE/resources"
RUNTIME="$RES/runtime"
ASSETS="$RES/assets"
GAME="$RUNTIME/Perfect Dark"
TITLE="Perfect Dark"
MARKER=".pd-import-ok"
# The two packages this version supports: the 2010 release (version 1.3) and the re-release
# signed for the late-2010 dashboard (version 1.4); the same game code, only the header differs.
PACKAGES="4287CC74C591DB37B577DAEA43BB6E51692D7A8E58 8292DB976888C5DCD68C695F11B3DFED5F4512E858"
XEX_SHA256="530feff718b6c1649b7d1e4ad2fd342e9037db058361ebbb0a2109f1cfbdb6eb 77f8f2c5fab157fbf46bf0081524715c19a385eccb19e3c717a04f5ef30dbcbb"

have_desktop() { [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; }

say() {  # message box when a desktop is there, else the terminal
  local kind="$1"; shift
  if command -v kdialog >/dev/null 2>&1 && have_desktop; then
    kdialog --title "$TITLE" "--$kind" "$*" 2>/dev/null && return
  elif command -v zenity >/dev/null 2>&1 && have_desktop; then
    zenity --title="$TITLE" "--$kind" --no-wrap --text="$*" 2>/dev/null && return
  fi
  echo "$TITLE: $*" >&2
}

pick_package() {  # file chooser; prints the chosen path
  if command -v kdialog >/dev/null 2>&1 && have_desktop; then
    kdialog --title "Select your Perfect Dark Xbox 360 package" --getopenfilename "$HOME" 2>/dev/null
  elif command -v zenity >/dev/null 2>&1 && have_desktop; then
    zenity --title="Select your Perfect Dark Xbox 360 package" --file-selection 2>/dev/null
  fi
}

# An STFS package (LIVE / PIRS / CON) whose title ID is 584109C2.
is_pd_package() {
  [ -f "$1" ] || return 1
  local magic tid
  magic="$(head -c 4 "$1" 2>/dev/null)"
  case "$magic" in LIVE|PIRS|"CON ") ;; *) return 1 ;; esac
  tid="$(od -An -tx1 -j 0x360 -N 4 "$1" 2>/dev/null | tr -d ' \n')"
  [ "$tid" = "584109c2" ]
}

find_package() {  # one of the two packages in the usual places (as named on the console)
  local dir name f
  for dir in "$HERE" "$HERE/.." "$HOME/Downloads" "$HOME/Desktop" "$HOME"; do
    [ -d "$dir" ] || continue
    for name in $PACKAGES; do
      for f in "$dir/$name" "$dir"/*/"$name" "$dir/584109C2/000D0000/$name" "$dir"/*/584109C2/000D0000/"$name"; do
        if is_pd_package "$f"; then echo "$f"; return 0; fi
      done
    done
  done
  return 1
}

import_package() {
  local pkg="$1" staging="$RES/.assets-import"
  if ! is_pd_package "$pkg"; then
    say error "This is not the Perfect Dark XBLA package (title ID 584109C2):\n$pkg"
    return 1
  fi
  if ! command -v python3 >/dev/null 2>&1; then
    say error "Importing needs Python 3 (python3), which was not found."
    return 1
  fi
  rm -rf "$staging"; mkdir -p "$staging"
  echo "$TITLE: importing from $pkg ..." >&2
  if ! python3 "$RUNTIME/extract_stfs.py" "$pkg" "$staging" >&2; then
    rm -rf "$staging"
    say error "The package could not be read. Check that it is complete and try again."
    return 1
  fi
  local got known=0 h
  got="$(sha256sum "$staging/default.xex" 2>/dev/null | cut -d' ' -f1)"
  for h in $XEX_SHA256; do [ "$got" = "$h" ] && known=1; done
  if [ "$known" != 1 ]; then
    rm -rf "$staging"
    say error "This package holds a different build of Perfect Dark, which this version does not support.\nUse 4287CC74... (version 1.3) or 8292DB97... (version 1.4)."
    return 1
  fi
  if [ ! -f "$staging/ArcadeInfo.xml" ] || [ ! -f "$staging/DataFiles/PackedSegFile" ]; then
    rm -rf "$staging"
    say error "The package is missing some of the game's files. Check that it is complete and try again."
    return 1
  fi
  : > "$staging/$MARKER"
  rm -rf "$ASSETS.previous"
  [ -d "$ASSETS" ] && mv "$ASSETS" "$ASSETS.previous"
  mv "$staging" "$ASSETS" && rm -rf "$ASSETS.previous"
  echo "$TITLE: game data imported." >&2
}

setup=0 package=""
args=()
while [ $# -gt 0 ]; do
  case "$1" in
    --setup) setup=1; if [ $# -gt 1 ] && [ "${2#--}" = "$2" ]; then package="$2"; shift; fi ;;
    --package) package="${2:-}"; shift ;;
    *) args+=("$1") ;;
  esac
  shift
done

if [ ! -x "$GAME" ]; then
  say error "resources/runtime/Perfect Dark is missing. Extract the whole download again."
  exit 1
fi

if [ "$setup" = 1 ] || [ ! -f "$ASSETS/$MARKER" ]; then
  [ -n "$package" ] || package="$(find_package)" || package=""
  if [ -z "$package" ]; then
    say msgbox "First run: select your Xbox 360 Perfect Dark XBLA package\n(the file named 4287CC74... or 8292DB97..., in 584109C2/000D0000 on the console's drive)."
    package="$(pick_package)"
  fi
  if [ -z "$package" ]; then
    say error "No package selected. Start again with:\n\"$HERE/Perfect Dark.sh\" --package <your package>"
    exit 3
  fi
  import_package "$package" || exit 1
fi

# Saves and settings: resources/userdata, with the shipped settings the first time.
mkdir -p "$RES/userdata"
if [ ! -f "$RES/userdata/perfect_dark.toml" ] && [ -f "$RUNTIME/perfect_dark.toml" ]; then
  cp "$RUNTIME/perfect_dark.toml" "$RES/userdata/perfect_dark.toml"
fi

# On a Wayland desktop (KDE Plasma, GNOME...) draw through Wayland directly. SDL otherwise picks
# its X11 driver there, and through that layer (Xwayland) the picture froze every few seconds on
# a Steam Deck in desktop mode while the game itself ran evenly (seen in GoldenEye's port).
# Steam's Game Mode (gamescope) keeps X11, which runs smoothly. Set SDL_VIDEO_DRIVER yourself
# (for example to x11) to choose otherwise.
if [ -z "${SDL_VIDEO_DRIVER:-}" ] && [ -n "${WAYLAND_DISPLAY:-}" ] &&
   [ -z "${GAMESCOPE_WAYLAND_DISPLAY:-}" ] && [ "${XDG_CURRENT_DESKTOP:-}" != gamescope ]; then
  export SDL_VIDEO_DRIVER=wayland,x11
fi

cd "$RUNTIME" || exit 1
exec "$GAME" ${args[@]+"${args[@]}"}
