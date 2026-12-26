#!/bin/sh
# Started by start.sh next to the app; checks once a minute:
# - Wi-Fi: when it is down, wifid is asked to connect to the network chosen in
#   the settings (file wifi-ssid). wifid gives up on a network after failures
#   and then stays offline until told to try again.
# - The app: it writes the time to the alive file every 15 s. When the file
#   has not changed over three checks the app hangs and is killed; start.sh
#   runs it again.
state=${KT_STATE_DIR:-/var/local/kindle-telegram}
alive=${KT_ALIVE:-/var/run/kindle-telegram-alive}
log=${KT_LOG:-/var/tmp/kindle-telegram.log}
busy=${KT_WIFI_BUSY:-/var/run/kindle-telegram-wifi-busy}
asleep=${KT_ASLEEP:-/var/run/kindle-telegram-asleep}

last_beat=
silent=0
while :; do
    sleep 60
    # Not while wifi-apply.sh connects to a network someone just chose. Its
    # mark counts for two minutes: a killed script leaves it behind.
    setting_up=0
    if [ -r "$busy" ]; then
        IFS= read -r since < "$busy"
        age=$(( $(date +%s) - ${since:-0} ))
        [ "$age" -ge 0 ] && [ "$age" -lt 120 ] && setting_up=1
    fi
    # Not while the frame sleeps (power.sh): Wi-Fi is meant to be off then.
    [ -e "$asleep" ] && setting_up=1
    if [ "$setting_up" = 0 ] && [ "$(lipc-get-prop com.lab126.wifid cmState 2>/dev/null)" != CONNECTED ] &&
       [ -r "$state/wifi-ssid" ]; then
        IFS= read -r ssid < "$state/wifi-ssid"
        if [ -n "$ssid" ]; then
            lipc-set-prop -i com.lab126.cmd wirelessEnable 1 >/dev/null 2>&1
            lipc-set-prop com.lab126.wifid cmConnect "$ssid" >/dev/null 2>&1
            echo "watchdog: Wi-Fi down, asked wifid to connect" >> "$log"
        fi
    fi
    # The log lies in RAM: keep its end only (start.sh does the same when
    # the app starts, which may be weeks apart).
    if [ -f "$log" ] && [ "$(wc -c < "$log")" -gt 1000000 ]; then
        tail -c 200000 "$log" > "$log.tail" && cat "$log.tail" > "$log"
        rm -f "$log.tail"
    fi
    # The beat is compared with the one before, not with the clock: the
    # Kindle sets its time when it gets online, and a jump must not look
    # like a hang. Three checks without a new beat mean the app is stuck
    # (or never got as far as its first beat).
    beat=none
    [ -r "$alive" ] && IFS= read -r beat < "$alive"
    if [ "$beat" = "$last_beat" ]; then silent=$((silent + 1)); else silent=0; fi
    last_beat=$beat
    if [ "$silent" -ge 3 ]; then
        echo "watchdog: no sign of life for $silent minutes, killing the app" >> "$log"
        killall -9 kindle-telegram 2>/dev/null
        silent=0
    fi
done
