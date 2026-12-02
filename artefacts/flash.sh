#!/usr/bin/env bash
# Flash a prebuilt Tinker Pad game onto the board.
#
#   ./flash.sh                 list the games in games.json
#   ./flash.sh candy_cannon    flash the candy_cannon build that fits the connected board
#   ./flash.sh some/file.uf2   flash any .uf2 file
#
# Every game has two builds in this folder: <game>_rp2350.uf2 (Pico 2, the drive is called RP2350) and
# <game>_rp2040.uf2 (the RP2040 stick, the drive is called RPI-RP2). The script picks the one that
# matches the board.
#
# If a game is running, the board is rebooted into flash mode with the 1200-baud trick. If it is
# already in flash mode (BOOT held while plugging in), the script just copies the file.
#
# Settings, all optional:
#   SERIAL_PORT   (default /dev/ttyACM0)
#   WAIT          seconds to wait for the drive (default 20)
#
# Linux only. It needs stty, and udisksctl if your desktop doesn't mount the drive by itself.

set -euo pipefail

HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
SERIAL_PORT="${SERIAL_PORT:-/dev/ttyACM0}"
WAIT="${WAIT:-20}"

say() { printf '==> %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

# games.json has one key to a line, so the list can be read with awk.
list() {
    echo "Games in $HERE:"
    [ -f "$HERE/games.json" ] || die "no games.json in $HERE"
    awk -F'"' '
        /^      "id":/          { id = $4 }
        /^      "name":/        { name = $4 }
        /^      "kind":/        { kind = $4 }
        /^      "version":/     { ver = $4 }
        /^      "description":/ { printf "  %-16s %-16s %-9s v%s\n    %s\n", id, name, kind, ver, $4 }
    ' "$HERE/games.json"
    echo
    echo "Usage: $0 <game>"
}

[ $# -ge 1 ] || { list; exit 0; }
case "$1" in -h|--help|help) list; exit 0 ;; esac

GAME=""
UF2=""
if [ -f "$1" ]; then UF2="$1"; elif [ -f "$HERE/$1_rp2350.uf2" ] || [ -f "$HERE/$1_rp2040.uf2" ]; then GAME="$1"; else
    list >&2; die "no such game: $1"
fi

# The RP2350 shows up as RP2350, the RP2040 as RPI-RP2.
find_drive() {
    local label
    for label in RP2350 RPI-RP2; do
        findmnt -rn -o TARGET -S "LABEL=$label" 2>/dev/null | head -n 1 && return 0
    done
    return 1
}

mount_drive() {
    command -v udisksctl >/dev/null 2>&1 || return 0
    local dev
    dev=$(lsblk -rno NAME,LABEL 2>/dev/null | awk '$2=="RP2350"||$2=="RPI-RP2"{print "/dev/"$1; exit}')
    [ -n "$dev" ] && udisksctl mount -b "$dev" >/dev/null 2>&1 || true
}

DRIVE="$(find_drive || true)"
if [ -z "$DRIVE" ]; then
    if [ -e "$SERIAL_PORT" ]; then
        say "rebooting the board into flash mode ($SERIAL_PORT at 1200 baud)"
        stty -F "$SERIAL_PORT" 1200 || true
    else
        say "no serial port $SERIAL_PORT: assuming the board is already in flash mode"
    fi
    say "waiting for the drive"
    for _ in $(seq 1 $((WAIT * 2))); do
        DRIVE="$(find_drive || true)"
        [ -n "$DRIVE" ] && break
        mount_drive
        sleep 0.5
    done
fi
[ -n "$DRIVE" ] || die "the RP2350 / RPI-RP2 drive did not appear. Hold BOOT while plugging the board in, then run this again."

if [ -n "$GAME" ]; then # pick the build for the chip on the board
    case "$DRIVE" in *RPI-RP2*) CHIP=rp2040 ;; *) CHIP=rp2350 ;; esac
    UF2="$HERE/${GAME}_${CHIP}.uf2"
    [ -f "$UF2" ] || die "there is no $CHIP build of $GAME in $HERE"
fi

say "copying $(basename "$UF2") ($(stat -c %s "$UF2") bytes) to $DRIVE"
cp "$UF2" "$DRIVE"/
sync
say "done. The board reboots into the game."
