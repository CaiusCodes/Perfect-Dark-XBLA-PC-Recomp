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
# <package> is the package file, a folder holding it, or a folder the package's files were
# extracted to (default.xex, ArcadeInfo.xml and DataFiles/ in it, or one folder down); the same
# checks apply either way. --package=<path> and --game=<path> work too.
#
# Setup without a window (RecompLauncher's setup step, as "Perfect Dark.exe" does on Windows):
#   ./Perfect\ Dark.sh --setup --unattended --package=<path>
# imports and exits without starting the game or opening any window. It prints
# "progress <0..1> <text>" lines as it goes, then one plain line saying how it ended. Exit
# code 0 imported, 1 failed, 2 several packages found (pass one), 3 none found. Without a
# package, a copy whose import is complete counts as set up (exit 0).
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
# The game's own files: an extracted copy must have all of them.
REQUIRED="default.xex ArcadeInfo.xml DataFiles/PackedSegFile"
unattended=0

have_desktop() { [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; }

say() {  # message box when a desktop is there, else the terminal; unattended: one line on stdout
  local kind="$1"; shift
  local text="$*"
  if [ "$unattended" = 1 ]; then
    printf '%s\n' "${text//\\n/ }"
    return
  fi
  if command -v kdialog >/dev/null 2>&1 && have_desktop; then
    kdialog --title "$TITLE" "--$kind" "$text" 2>/dev/null && return
  elif command -v zenity >/dev/null 2>&1 && have_desktop; then
    # (zenity has --info, not --msgbox; plain text, as a path or "<your package>" is no markup)
    local zkind="$kind"
    [ "$zkind" = msgbox ] && zkind=info
    zenity --title="$TITLE" "--$zkind" --no-wrap --no-markup --text="$text" 2>/dev/null && return
  fi
  echo "$TITLE: $text" >&2
}

note() {  # a line for the terminal (not in the unattended output, which ends with the result)
  [ "$unattended" = 1 ] || echo "$TITLE: $*" >&2
}

progress() {  # unattended only: "progress <fraction> <text>"
  [ "$unattended" = 1 ] && printf 'progress %s %s\n' "$1" "$2"
  return 0
}

fraction() {  # a percentage as RecompLauncher's 0..1 ("0", "0.05" ... "1")
  if [ "$1" -le 0 ]; then echo 0
  elif [ "$1" -ge 100 ]; then echo 1
  else printf '0.%02d' "$1"
  fi
}

pick_package() {  # file chooser; prints the chosen path
  if command -v kdialog >/dev/null 2>&1 && have_desktop; then
    kdialog --title "Select your Perfect Dark Xbox 360 package" --getopenfilename "$HOME" 2>/dev/null
  elif command -v zenity >/dev/null 2>&1 && have_desktop; then
    zenity --title="Select your Perfect Dark Xbox 360 package" --file-selection 2>/dev/null
  fi
}

# Why a file is not the Perfect Dark package (nothing when it is), checked as on Windows: an
# STFS package (LIVE / PIRS / CON) for title 584109C2 holding the arcade game itself (content
# type 000D0000; the game's own files include a theme and avatar awards with the same title).
package_problem() {
  local size magic tid type
  if [ ! -f "$1" ]; then echo "The selected file or folder could not be found."; return; fi
  size="$(stat -c %s -- "$1" 2>/dev/null)"
  case "$size" in ''|*[!0-9]*) size=0 ;; esac
  if [ "$size" -lt 49152 ]; then echo "This file is too small to be an Xbox 360 package."; return; fi
  magic="$(head -c 4 -- "$1" 2>/dev/null)"
  case "$magic" in
    LIVE|PIRS|"CON ") ;;
    *) echo "This is not an Xbox 360 package. Choose the Perfect Dark package file itself."; return ;;
  esac
  tid="$(od -An -tx1 -j 0x360 -N 4 -- "$1" 2>/dev/null | tr -d ' \n')"
  if [ "$tid" != "584109c2" ]; then
    echo "This package is for a different game (title ID ${tid^^}). Perfect Dark is 584109C2."; return
  fi
  type="$(od -An -tx1 -j 0x344 -N 4 -- "$1" 2>/dev/null | tr -d ' \n')"
  if [ "$type" != "000d0000" ]; then
    echo "This Perfect Dark package is not the game itself (it may be a title update, save or theme)."
  fi
}
is_pd_package() { [ -f "$1" ] && [ -z "$(package_problem "$1")" ]; }

# The package's files extracted by another tool: every one of the game's files in the folder.
is_extracted() {
  local name
  for name in $REQUIRED; do [ -f "$1/$name" ] || return 1; done
  return 0
}

known_xex() {  # $1: a default.xex; true when it is one of the two builds this version runs
  local got h
  got="$(sha256sum -- "$1" 2>/dev/null | cut -d' ' -f1)"
  for h in $XEX_SHA256; do [ "$got" = "$h" ] && return 0; done
  return 1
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

# What a path the player gave holds: sets SRC_KIND (package or extracted) and SRC. Returns 0
# found one, 2 several, 3 none (WHY says why). A folder is an extracted copy itself, holds one
# a folder down (an archive unpacked into a folder of its own), or holds the package.
resolve_source() {
  local path="$1" d f n=0
  local -a extracted=() kept=() packages=()
  SRC_KIND="" SRC="" WHY=""
  # A file picker shows files: default.xex chosen inside an extracted folder stands for that folder.
  if [ -f "$path" ] && [ "$(basename -- "$path" | tr '[:upper:]' '[:lower:]')" = default.xex ] &&
     is_extracted "$(dirname -- "$path")"; then
    path="$(dirname -- "$path")"
  fi
  if [ -f "$path" ]; then
    WHY="$(package_problem "$path")"
    if [ -z "$WHY" ]; then SRC_KIND=package; SRC="$path"; return 0; fi
    return 3
  fi
  if [ ! -d "$path" ]; then
    WHY="The selected file or folder could not be found."
    return 3
  fi
  if is_extracted "$path"; then
    extracted+=("$path")
  else
    for d in "$path"/*/; do
      d="${d%/}"
      [ -d "$d" ] && [ ! -L "$d" ] && is_extracted "$d" && extracted+=("$d")
    done
  fi
  for d in "${extracted[@]+"${extracted[@]}"}"; do
    if [ "$(readlink -f -- "$d")" = "$(readlink -f -- "$ASSETS")" ]; then
      WHY="That is this copy's own game data. Choose your Xbox 360 package instead."
      continue
    fi
    kept+=("$(readlink -f -- "$d")")
  done
  if [ ${#extracted[@]} -gt 0 ]; then
    [ ${#kept[@]} -eq 0 ] && return 3
    if [ ${#kept[@]} -gt 1 ]; then WHY="${#kept[@]} extracted game folders found; choose one."; return 2; fi
    SRC_KIND=extracted; SRC="${kept[0]}"; return 0
  fi
  while IFS= read -r -d '' f; do
    n=$((n + 1)); [ "$n" -gt 2000 ] && break
    is_pd_package "$f" && packages+=("$f")
  done < <(find "$path" -maxdepth 4 -type f -size +48k -print0 2>/dev/null)
  if [ ${#packages[@]} -eq 1 ]; then SRC_KIND=package; SRC="${packages[0]}"; return 0; fi
  if [ ${#packages[@]} -gt 1 ]; then WHY="${#packages[@]} Perfect Dark packages found; choose one."; return 2; fi
  WHY="No Perfect Dark package or extracted game folder was found in that folder."
  return 3
}

enough_space() {  # $1 bytes needed (plus 64 MB to spare) where the game data goes
  local free
  free="$(df -Pk -- "$RES" 2>/dev/null | awk 'NR == 2 { print $4 }')"
  case "$free" in ''|*[!0-9]*) return 0 ;; esac
  if [ $((free * 1024)) -lt $(($1 + 67108864)) ]; then
    say error "There is not enough free disk space here. The game data needs about $(($1 / 1048576)) MB; $((free / 1024)) MB is free."
    return 1
  fi
}

# Unpacks the package, with progress lines from the extractor's per-file lines.
extract_with_progress() {  # $1 package, $2 staging
  local total done=0 last=5 line size pct
  total="$(stat -c %s -- "$1" 2>/dev/null)"
  case "$total" in ''|*[!0-9]*|0) total=1 ;; esac
  python3 -u "$RUNTIME/extract_stfs.py" "$1" "$2" 2>&1 | while IFS= read -r line; do
    line="${line%$'\r'}"
    [ "$unattended" = 1 ] || echo "$line" >&2
    case "$line" in
      *"FILE: "*" bytes)")
        size="${line##*(}"; size="${size%% bytes)}"
        case "$size" in ''|*[!0-9]*) size=0 ;; esac
        done=$((done + size))
        pct=$((5 + 85 * done / total)); [ "$pct" -gt 90 ] && pct=90
        if [ "$pct" != "$last" ]; then last=$pct; progress "$(fraction "$pct")" "Importing your game data"; fi ;;
    esac
  done
  return "${PIPESTATUS[0]}"
}

# The package's own files in an extracted folder, NUL-separated: the .xex, .xml, .png and .bin
# files and the AvatarAwards file (a small package of its own) at the top, and everything in
# DataFiles/ (and AvatarAwards/, should another extractor make it a folder), as the Windows
# launcher's ExtractedFiles; never the import marker or a symbolic link. A folder the package was
# unpacked into among other things (Downloads, the desktop) gives only the game's files.
extracted_files() {  # $1 extracted folder
  find "$1" -mindepth 1 -maxdepth 1 -type f \( -iname '*.xex' -o -iname '*.xml' -o -iname '*.png' -o -iname '*.bin' \
    -o -iname AvatarAwards \) ! -name "$MARKER" -print0
  find "$1" -mindepth 1 -maxdepth 1 -type d \( -iname DataFiles -o -iname AvatarAwards \) -print0 |
    while IFS= read -r -d '' d; do find "$d" -type f ! -name "$MARKER" -print0; done
}
extracted_bytes() {  # $1 extracted folder: the size of what extracted_files lists
  extracted_files "$1" | xargs -0 -r stat -c %s -- 2>/dev/null | awk '{ s += $1 } END { print s + 0 }'
}

# Copies an extracted folder (the package's own files, extracted_files), with progress lines.
copy_with_progress() {  # $1 extracted folder, $2 staging
  local src="$1" dst="$2" total done=0 last=5 f rel size pct
  total="$(extracted_bytes "$src")"
  case "$total" in ''|*[!0-9]*|0) total=1 ;; esac
  while IFS= read -r -d '' f; do
    rel="${f#"$src"/}"
    [ "$rel" = "$MARKER" ] && continue
    mkdir -p -- "$dst/$(dirname -- "$rel")" && cp -p -- "$f" "$dst/$rel" || return 1
    size="$(stat -c %s -- "$f" 2>/dev/null)"
    case "$size" in ''|*[!0-9]*) size=0 ;; esac
    done=$((done + size))
    pct=$((5 + 85 * done / total)); [ "$pct" -gt 90 ] && pct=90
    if [ "$pct" != "$last" ]; then last=$pct; progress "$(fraction "$pct")" "Importing your game data"; fi
  done < <(extracted_files "$src")
}

# Checks the copy in the staging folder (the game's files, the same default.xex) and puts it
# in place of resources/assets.
install_staging() {  # $1 staging, $2 the default.xex SHA-256 it must have ("" = any known build)
  local staging="$1" name
  progress 0.92 "Checking the game data"
  for name in $REQUIRED; do
    if [ ! -f "$staging/$name" ]; then
      rm -rf "$staging"
      say error "After importing, $name is missing. Check that your copy is complete and try again."
      return 1
    fi
  done
  if [ -n "$2" ] && [ "$(sha256sum -- "$staging/default.xex" | cut -d' ' -f1)" != "$2" ]; then
    rm -rf "$staging"
    say error "The imported default.xex does not match the original. The disk may be failing; try again."
    return 1
  fi
  : > "$staging/$MARKER"
  rm -rf "$ASSETS.previous"
  [ -d "$ASSETS" ] && mv "$ASSETS" "$ASSETS.previous"
  if ! mv "$staging" "$ASSETS"; then
    [ -d "$ASSETS.previous" ] && mv "$ASSETS.previous" "$ASSETS"
    say error "The game data could not be put in place in $RES."
    return 1
  fi
  rm -rf "$ASSETS.previous"
}

import_package() {
  local pkg="$1" staging="$RES/.assets-import"
  if ! command -v python3 >/dev/null 2>&1; then
    say error "Importing needs Python 3 (python3), which was not found."
    return 1
  fi
  enough_space "$(stat -c %s -- "$pkg" 2>/dev/null || echo 0)" || return 1
  rm -rf "$staging"; mkdir -p "$staging"
  note "importing from $pkg ..."
  progress 0.05 "Importing your game data"
  if ! extract_with_progress "$pkg" "$staging"; then
    rm -rf "$staging"
    say error "The package could not be read. Check that it is complete and try again."
    return 1
  fi
  if ! known_xex "$staging/default.xex"; then
    rm -rf "$staging"
    say error "This package holds a different build of Perfect Dark, which this version does not support.\nUse 4287CC74... (version 1.3) or 8292DB97... (version 1.4)."
    return 1
  fi
  install_staging "$staging" "" || return 1
  note "game data imported."
}

# The package's files extracted by another tool: checked like the package (every file there,
# a default.xex this version runs) before anything is copied, then copied like an import.
import_extracted() {
  local src="$1" staging="$RES/.assets-import" name xex
  for name in $REQUIRED; do
    if [ ! -f "$src/$name" ]; then
      say error "The extracted folder is missing $name. Choose your Xbox 360 package instead."
      return 1
    fi
  done
  progress 0.02 "Checking your extracted game folder"
  if ! known_xex "$src/default.xex"; then
    say error "The extracted folder holds a build of the game program this port cannot use (it needs the package named 4287CC74... or 8292DB97...). Choose your Xbox 360 package instead."
    return 1
  fi
  xex="$(sha256sum -- "$src/default.xex" | cut -d' ' -f1)"
  enough_space "$(extracted_bytes "$src")" || return 1
  rm -rf "$staging"; mkdir -p "$staging"
  note "copying the game data from $src ..."
  progress 0.05 "Importing your game data"
  if ! copy_with_progress "$src" "$staging"; then
    rm -rf "$staging"
    say error "The extracted folder could not be copied. Check that it is complete and try again."
    return 1
  fi
  install_staging "$staging" "$xex" || return 1
  note "game data imported."
}

import_source() {  # $1 package file or folder; returns 0 imported, 1 failed, 2 several, 3 none
  local rc
  resolve_source "$1"; rc=$?
  if [ "$rc" != 0 ]; then
    if [ "$unattended" = 1 ]; then
      if [ "$rc" = 2 ]; then printf '%s\n' "$WHY"; else printf 'No Perfect Dark package found: %s\n' "$WHY"; fi
    else
      say error "$WHY"
    fi
    return "$rc"
  fi
  if [ "$SRC_KIND" = extracted ]; then
    import_extracted "$SRC" || return 1
    DESCRIBED="Extracted folder: $SRC"
  else
    import_package "$SRC" || return 1
    DESCRIBED="$SRC"
  fi
  return 0
}

# Saves and settings: resources/userdata, with the shipped settings the first time.
prepare_userdata() {
  mkdir -p "$RES/userdata"
  if [ ! -f "$RES/userdata/perfect_dark.toml" ] && [ -f "$RUNTIME/perfect_dark.toml" ]; then
    cp "$RUNTIME/perfect_dark.toml" "$RES/userdata/perfect_dark.toml"
  fi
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
    --unattended) unattended=1; setup=1 ;;
    --package|--game) package="${2:-}"; [ $# -gt 1 ] && shift ;;
    --package=*) package="${1#--package=}" ;;
    --game=*) package="${1#--game=}" ;;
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

if [ "$unattended" = 1 ]; then
  # RecompLauncher's setup step: import (or confirm the import), never start the game.
  progress 0 "Looking for your Perfect Dark package"
  if [ -z "$package" ]; then
    if [ -f "$ASSETS/$MARKER" ]; then
      progress 1 "Ready to play"
      echo "Perfect Dark is already set up."
      exit 0
    fi
    if ! package="$(find_package)"; then
      echo "No Perfect Dark package found: choose your Xbox 360 package (the file named 4287CC74... or 8292DB97...) or the folder you extracted it to."
      exit 3
    fi
  fi
  import_source "$package"; rc=$?
  [ "$rc" = 0 ] || exit "$rc"
  prepare_userdata
  progress 1 "Ready to play"
  echo "Perfect Dark is set up: the game data is imported from $DESCRIBED."
  exit 0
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
  import_source "$package"; rc=$?
  [ "$rc" = 0 ] || exit "$rc"
fi

prepare_userdata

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
