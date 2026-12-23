#!/bin/sh
# OpenStation Midi (YNDX-00054 / cucumber / Amlogic A5 / Buildroot Linux 5.4) installer
# Safe, idempotent, NEVER touches misc/bootloader/odm partitions.
set -eu

DATA_DIR="/data/openstation"
BIN_SRC="${1:-/tmp/openstationd}"
INIT_SCRIPT="/etc/init.d/S99openstation"
FORCE=0

if [ "${2:-}" = "--force" ] || [ "${1:-}" = "--force" ]; then
    FORCE=1
fi

say() { echo "[openstation-midi] $*"; }
die() { echo "[openstation-midi][ERROR] $*" >&2; exit 1; }

[ "$(id -u)" -eq 0 ] || die "Run as root"
[ -f "$BIN_SRC" ] || die "Missing daemon binary: $BIN_SRC"

# Verify target hardware unless --force is explicitly passed.
COMP="$(tr '\0' ' ' < /proc/device-tree/compatible 2>/dev/null || true)"
DTID="$(tr '\0' ' ' < /proc/device-tree/amlogic-dt-id 2>/dev/null || true)"
case "$COMP $DTID" in
    *cucumber*|*amlogic,a5*|*a5_*)
        say "Detected Yandex Station Midi (cucumber / Amlogic A5)"
        ;;
    *)
        if [ "$FORCE" -ne 1 ]; then
            die "Unsupported device-tree ($COMP / $DTID). Expected Yandex Station Midi (cucumber). Pass --force to override."
        fi
        say "[WARN] Overriding device-tree check (--force)"
        ;;
esac

mkdir -p "$DATA_DIR" "$DATA_DIR/backup" "$DATA_DIR/logs"

# Stop any running instance cleanly
if [ -x "$INIT_SCRIPT" ]; then
    "$INIT_SCRIPT" stop 2>/dev/null || true
fi
killall openstationd 2>/dev/null || true
sleep 1

# Atomic binary install
cp -f "$BIN_SRC" "$DATA_DIR/openstationd.new"
chmod 0755 "$DATA_DIR/openstationd.new"
mv -f "$DATA_DIR/openstationd.new" "$DATA_DIR/openstationd"
sync

# Write default Midi config if absent (never overwrite user config on reinstall)
if [ ! -f "$DATA_DIR/config.json" ]; then
    cat > "$DATA_DIR/config.json" <<'EOF'
{
  "device": "cucumber",
  "web": {
    "port": 8080,
    "bind": "0.0.0.0"
  },
  "zigbee": {
    "enabled": true,
    "channel": 15
  },
  "audio": {
    "startupVolume": 40
  },
  "assistant": {
    "model": "gemini-4-live"
  }
}
EOF
    chmod 0600 "$DATA_DIR/config.json"
    say "Created default config at $DATA_DIR/config.json"
fi

# Remount rootfs rw only if needed to install /etc/init.d/S99openstation
ROOT_WAS_RO=0
if mount | grep -q ' on / .*[(,]ro[,)]'; then
    mount -o remount,rw / 2>/dev/null || die "Cannot remount / read-write for init script"
    ROOT_WAS_RO=1
fi

cat > "$INIT_SCRIPT" <<'EOF'
#!/bin/sh
# OpenStation Midi init script (Buildroot BusyBox SysV init)
DAEMON=/data/openstation/openstationd
CONFIG=/data/openstation/config.json
LOG=/data/openstation/logs/openstationd.log
PIDFILE=/var/run/openstationd.pid
WRAP_PIDFILE=/var/run/openstationd-wrap.pid

start() {
    if [ -f "$WRAP_PIDFILE" ] && kill -0 "$(cat "$WRAP_PIDFILE")" 2>/dev/null; then
        echo "openstationd watchdog already running"
        return 0
    fi
    [ -x "$DAEMON" ] || { echo "openstationd not executable"; return 1; }
    mkdir -p /data/openstation/logs
    (
        while true; do
            "$DAEMON" --config "$CONFIG" >> "$LOG" 2>&1 &
            dpid=$!
            echo "$dpid" > "$PIDFILE"
            wait "$dpid" || true
            [ -f /var/run/openstationd.stop ] && break
            sleep 3
        done
    ) </dev/null >/dev/null 2>&1 &
    echo $! > "$WRAP_PIDFILE"
    rm -f /var/run/openstationd.stop
    echo "openstationd started"
}

stop() {
    touch /var/run/openstationd.stop
    if [ -f "$WRAP_PIDFILE" ]; then
        kill "$(cat "$WRAP_PIDFILE")" 2>/dev/null || true
        rm -f "$WRAP_PIDFILE"
    fi
    if [ -f "$PIDFILE" ]; then
        kill "$(cat "$PIDFILE")" 2>/dev/null || true
        rm -f "$PIDFILE"
    fi
    killall openstationd 2>/dev/null || true
    echo "openstationd stopped"
}

case "${1:-start}" in
    start) start ;;
    stop) stop ;;
    restart) stop; sleep 1; start ;;
    status)
        if pidof openstationd >/dev/null 2>&1; then
            echo "openstationd is running (pid $(pidof openstationd))"
            exit 0
        fi
        echo "openstationd is stopped"
        exit 1
        ;;
    *) echo "Usage: $0 {start|stop|restart|status}"; exit 2 ;;
esac
EOF
chmod 0755 "$INIT_SCRIPT"
sync

if [ "$ROOT_WAS_RO" -eq 1 ]; then
    mount -o remount,ro / 2>/dev/null || true
fi

# Start daemon and verify it stays alive
"$INIT_SCRIPT" start
sleep 2
if pidof openstationd >/dev/null 2>&1; then
    say "SUCCESS: openstationd running (pid $(pidof openstationd))"
    say "Web UI: http://<station-ip>:8080/"
else
    die "openstationd failed to stay running; inspect $DATA_DIR/logs/openstationd.log"
fi
