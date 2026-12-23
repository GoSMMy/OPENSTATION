#!/bin/sh
# Safe uninstaller for OpenStation Midi (YNDX-00054 / cucumber)
set -eu

INIT_SCRIPT="/etc/init.d/S99openstation"
if [ -x "$INIT_SCRIPT" ]; then
    "$INIT_SCRIPT" stop 2>/dev/null || true
fi
killall openstationd 2>/dev/null || true

ROOT_WAS_RO=0
if mount | grep -q ' on / .*[(,]ro[,)]'; then
    mount -o remount,rw / 2>/dev/null || true
    ROOT_WAS_RO=1
fi
rm -f "$INIT_SCRIPT"
sync
if [ "$ROOT_WAS_RO" -eq 1 ]; then
    mount -o remount,ro / 2>/dev/null || true
fi

echo "[openstation-midi] Uninstalled init script. Config preserved in /data/openstation."
