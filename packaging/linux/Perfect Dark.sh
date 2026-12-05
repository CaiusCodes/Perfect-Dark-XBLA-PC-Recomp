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
#   ./Perfect\ Dark.sh --update             install the latest release from GitHub (the game's
#                                           Check for Updates > Update now), then start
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

# --update: download, check and install the latest release (resources/runtime/pd_update.py,
# which replaces only the program files: never resources/assets, resources/userdata or
# resources/texture-packs), with a progress window when zenity is there, then start the game,
# updated or not. The game's Check for Updates > Update now turns itself into this (the same
# process, so whatever started the game sees no exit) and this turns back into the game.
run_update() {
  if [ "${RECOMPLAUNCHER:-0}" != 0 ] && [ -n "${RECOMPLAUNCHER:-}" ]; then
    say error "RecompLauncher keeps Perfect Dark up to date. Check for updates there."
    return 1
  fi
  if ! command -v python3 >/dev/null 2>&1; then
    say error "Updating needs Python 3 (python3), which was not found."
    return 1
  fi
  if [ ! -f "$RUNTIME/pd_update.py" ]; then
    say error "resources/runtime/pd_update.py is missing. Download the new release and extract it over this folder."
    return 1
  fi
  exec 9>"$RES/.update.lock"
  if command -v flock >/dev/null 2>&1 && ! flock -n 9; then
    say error "An update is already running."
    exec 9>&-
    return 1
  fi
  local result log
  result="$(mktemp)" || { exec 9>&-; return 1; }
  mkdir -p "$RUNTIME/logs"; log="$RUNTIME/logs/update.log"
  echo "== $(date) update from v$(cat "$RUNTIME/version.txt" 2>/dev/null)" >> "$log"
  python3 "$RUNTIME/pd_update.py" install "$HERE" > "$result" 2>> "$log" &
  local pid=$!
  if command -v zenity >/dev/null 2>&1 && have_desktop; then
    # Only this feeder ends if the window is closed; the install itself carries on.
    while kill -0 "$pid" 2>/dev/null; do
      grep '^progress ' "$result" | tail -n 1 | sed -E 's/^progress ([0-9]+) (.*)$/\1\n# \2/'
      sleep 0.3
    done | zenity --progress --title="$TITLE" --text="Updating Perfect Dark..." --percentage=0 \
             --auto-close --no-cancel --width=420 2>/dev/null
  else
    echo "$TITLE: updating..." >&2
  fi
  wait "$pid"
  grep -v '^progress ' "$result" >> "$log"
  local outcome
  outcome="$(grep -E '^(done|current|error) ' "$result" | tail -n 1)"
  rm -f "$result"
  exec 9>&-
  case "$outcome" in
    done*) echo "$TITLE: updated to v${outcome#done }." >&2 ;;
    current*) say msgbox "Perfect Dark is up to date (v${outcome#current })." ;;
    error*) say error "The update did not work: ${outcome#error }.\nThe game starts as it was." ;;
    *) say error "The update did not work (details: resources/runtime/logs/update.log).\nThe game starts as it was." ;;
  esac
  return 0
}

setup=0 package="" update=0
args=()
while [ $# -gt 0 ]; do
  case "$1" in
    --setup) setup=1; if [ $# -gt 1 ] && [ "${2#--}" = "$2" ]; then package="$2"; shift; fi ;;
    --package) package="${2:-}"; shift ;;
    --update) update=1 ;;
    *) args+=("$1") ;;
  esac
  shift
done

# An update cut off half-way (power loss, killed): put the old program files back.
if [ "$update" = 0 ] && [ -d "$RES/.update" ] && command -v python3 >/dev/null 2>&1 &&
   [ -f "$RUNTIME/pd_update.py" ]; then
  if ! command -v flock >/dev/null 2>&1 || flock -n "$RES/.update.lock" true 2>/dev/null; then
    python3 "$RUNTIME/pd_update.py" recover "$HERE" >&2
  fi
fi

if [ ! -x "$GAME" ]; then
  say error "resources/runtime/Perfect Dark is missing. Extract the whole download again."
  exit 1
fi

if [ "$update" = 1 ]; then
  run_update
  # Start the game through the (possibly new) launcher script, without --update.
  exec "$HERE/Perfect Dark.sh" ${args[@]+"${args[@]}"}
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

# On a Wayland desktop (KDE Plasma, GNOME...) draw through Wayland directly. Through X11 there
# (Xwayland) the picture froze every few seconds on a Steam Deck in desktop mode while the game
# itself ran evenly. Steam's Game Mode (gamescope) stays on X11, which runs smoothly. Without
# SDL_VIDEO_DRIVER the game uses X11; --video_driver=x11 (or wayland) on the command line wins
# over both.
if [ -z "${SDL_VIDEO_DRIVER:-}" ] && [ -n "${WAYLAND_DISPLAY:-}" ] &&
   [ -z "${GAMESCOPE_WAYLAND_DISPLAY:-}" ] && [ "${XDG_CURRENT_DESKTOP:-}" != gamescope ]; then
  export SDL_VIDEO_DRIVER=wayland,x11
fi

cd "$RUNTIME" || exit 1
exec "$GAME" ${args[@]+"${args[@]}"}
