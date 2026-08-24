#!/usr/bin/env bash
# OpenCPN config/chart-db snapshot and boot-time auto-heal for OpenPlotter.
#
# Defends against the known unclean-power-off failure mode:
#   - truncated/corrupted opencpn.conf (o-charts plugin gets disabled)
#   - empty chartlist.dat (42 bytes) which OpenCPN then rebuilds BEFORE
#     plugins load, producing a chart database with zero oeSENC charts
#     that self-perpetuates via the ChartDir fingerprint.
#
# Install on the Pi as /home/pi/opencpn-autoheal.sh, then:
#   crontab entries (crontab -e):
#     @reboot /home/pi/opencpn-autoheal.sh boot
#     15 3 * * * /home/pi/opencpn-autoheal.sh snapshot
#
# Commands:
#   snapshot  save conf+chartlist to backups/auto/<ts>/ if currently healthy
#   heal      restore any unhealthy file from the newest good snapshot
#   boot      heal, then snapshot (for @reboot)
#   status    print health check results
set -u

CONF="${CONF:-/home/pi/.opencpn/opencpn.conf}"
CHARTLIST="${CHARTLIST:-/home/pi/.opencpn/chartlist.dat}"
BACKUP_ROOT="${BACKUP_ROOT:-/home/pi/opencpn-backups/auto}"
LOG="${LOG:-/home/pi/opencpn-backups/autoheal.log}"
KEEP=14

log() {
    mkdir -p "$(dirname "$LOG")"
    echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$LOG"
}

conf_healthy() {
    [ -f "$CONF" ] || return 1
    [ "$(stat -c %s "$CONF")" -ge 4096 ] || return 1
    # o-charts plugin section must exist, be enabled, and list the chart set
    awk '
        /^\[PlugIns\/libo-charts_pi\.so\]/ { insec=1; next }
        /^\[/ { insec=0 }
        insec && /^bEnabled=1/ { enabled=1 }
        insec && /^installedChartListData=British Isles/ { listed=1 }
        END { exit (enabled && listed) ? 0 : 1 }
    ' "$CONF"
}

chartlist_healthy() {
    [ -f "$CHARTLIST" ] || return 1
    [ "$(stat -c %s "$CHARTLIST")" -gt 64 ] || return 1
}

newest_snapshot_with() {
    # $1 = filename to look for; prints dir or nothing
    local f="$1" d
    for d in $(ls -1dr "$BACKUP_ROOT"/*/ 2>/dev/null); do
        if [ -s "$d$f" ]; then
            echo "$d"
            return 0
        fi
    done
    return 1
}

do_snapshot() {
    if ! conf_healthy || ! chartlist_healthy; then
        log "snapshot: SKIPPED (current state unhealthy, refusing to snapshot bad state)"
        return 1
    fi
    local ts dir
    ts="$(date +%Y%m%d-%H%M%S)"
    dir="$BACKUP_ROOT/$ts"
    mkdir -p "$dir"
    cp "$CONF" "$dir/opencpn.conf"
    cp "$CHARTLIST" "$dir/chartlist.dat"
    log "snapshot: saved $dir"
    # prune: keep newest $KEEP
    ls -1dr "$BACKUP_ROOT"/*/ 2>/dev/null | tail -n "+$((KEEP + 1))" | while read -r old; do
        rm -rf "$old"
        log "snapshot: pruned $old"
    done
    return 0
}

do_heal() {
    local healed=0

    if pgrep -x opencpn >/dev/null; then
        if ! conf_healthy || ! chartlist_healthy; then
            log "heal: WARNING unhealthy state detected but OpenCPN is running; not restoring"
        fi
        return 0
    fi

    if ! conf_healthy; then
        local src
        if src="$(newest_snapshot_with opencpn.conf)"; then
            cp "$CONF" "$CONF.corrupt-$(date +%Y%m%d-%H%M%S)" 2>/dev/null
            cp "$src/opencpn.conf" "$CONF"
            log "heal: RESTORED opencpn.conf from $src"
            healed=1
        else
            log "heal: ERROR opencpn.conf unhealthy and no snapshot available"
        fi
    fi

    if ! chartlist_healthy; then
        local src
        if src="$(newest_snapshot_with chartlist.dat)"; then
            cp "$src/chartlist.dat" "$CHARTLIST"
            log "heal: RESTORED chartlist.dat from $src"
            healed=1
        else
            log "heal: ERROR chartlist.dat unhealthy and no snapshot available"
        fi
    fi

    [ "$healed" -eq 0 ] && log "heal: healthy, nothing to do"
    return 0
}

do_status() {
    if conf_healthy; then echo "opencpn.conf: OK"; else echo "opencpn.conf: UNHEALTHY"; fi
    if chartlist_healthy; then echo "chartlist.dat: OK"; else echo "chartlist.dat: UNHEALTHY"; fi
    echo "snapshots:"
    ls -1dr "$BACKUP_ROOT"/*/ 2>/dev/null | head -5 || echo "  (none)"
}

case "${1:-}" in
    snapshot) do_snapshot ;;
    heal)     do_heal ;;
    boot)     do_heal; do_snapshot ;;
    status)   do_status ;;
    *) echo "usage: $0 snapshot|heal|boot|status" >&2; exit 1 ;;
esac
