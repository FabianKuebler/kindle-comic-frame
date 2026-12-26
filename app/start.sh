#!/bin/sh
# Starts the Telegram frame on the Kindle: stops Amazon's GUI, runs the app
# and brings the GUI back when the app ends ("Beenden" in its settings).
# Kill switch: a file /mnt/us/kindle-telegram-off keeps it from starting.
dir=/mnt/us/kindle-telegram
state=/var/local/kindle-telegram
log=/var/tmp/kindle-telegram.log

[ -e /mnt/us/kindle-telegram-off ] && exit 0
[ -r "$state/env" ] || { echo "missing $state/env" >> "$log"; exit 1; }
pidof kindle-telegram >/dev/null && exit 0
# Set when this script hands the screen back to Amazon's GUI: the boot job
# and emergency.sh then leave the GUI alone until the next boot.
ended=/var/run/kindle-telegram-ended
[ -n "$KT_BOOT$KT_HOOK" ] && [ -e "$ended" ] && exit 0
# One loop only: between two runs of the app (a restart, an update) pidof
# finds nothing, and a second start.sh would end with Amazon's GUI on top.
lock=/var/run/kindle-telegram-lock
if ! mkdir "$lock" 2>/dev/null; then
    other=$(cat "$lock/pid" 2>/dev/null)
    # The pid of a killed start.sh may belong to something else by now.
    [ -n "$other" ] && grep -q start.sh "/proc/$other/cmdline" 2>/dev/null && exit 0
fi
echo $$ > "$lock/pid"
trap 'rm -rf "$lock"' EXIT
rm -f "$ended"
. "$state/env"
export TG_API_ID TG_API_HASH
export TG_DB_DIR="$state/db" TG_FILES_DIR=/var/tmp/kindle-telegram-files
export KT_STATE_DIR="$state" KT_APP_DIR="$dir" KT_FONT_DIR="$dir/fonts"
export KT_COMICS_DIR="$dir/comics"
export KT_CONTROL=/var/run/kindle-telegram-control
export KT_ALIVE=/var/run/kindle-telegram-alive
export TZ=CET-1CEST,M3.5.0,M10.5.0/3

# Started by the boot job (KT_BOOT=1, see kindle-telegram.conf) Amazon's GUI
# is not up yet and waits for this script to end: nothing to stop or start.
[ -n "$KT_BOOT" ] || /sbin/initctl stop lab126_gui >> "$log" 2>&1
if [ -n "$KT_BOOT" ]; then
    # This early in the boot powerd may not answer yet.
    i=0
    while [ $i -lt 30 ] && ! lipc-get-prop com.lab126.powerd state >/dev/null 2>&1; do
        sleep 1
        i=$((i + 1))
    done
    echo "boot start at $(cut -d' ' -f1 /proc/uptime) s, waited $i s for powerd" >> "$log"
fi
# Only the power button puts the Kindle to sleep (power.sh); the app keeps it
# awake otherwise. powerd ignores the button while preventScreenSaver is set,
# while the GUI has not reported itself started (gui-standin does that), and
# while the splash module is loaded, which only the GUI would unload.
# Without the screensaver module the picture stays when the Kindle sleeps.
killall gui-standin 2>/dev/null
"$dir/gui-standin" >> "$log" 2>&1 &
lipc-set-prop -i com.lab126.powerd preventScreenSaver 0
for module in splash screensaver; do
    lipc-set-prop com.lab126.blanket unload -s "$module" >> "$log" 2>&1
done
lipc-set-prop -i com.lab126.powerd wakeUp 1
cd "$dir" || exit 1
# The watchdog reconnects Wi-Fi and kills a hanging app.
rm -f "$KT_ALIVE"
/bin/sh "$dir/watchdog.sh" &
watchdog=$!
# Remote maintenance: does nothing unless it is switched on in the settings.
/bin/sh "$dir/remote.sh" &
remote=$!
# The power button: sleep and wake.
/bin/sh "$dir/power.sh" &
power=$!
# The frame uses Wi-Fi only: the mobile radio (3G, with Amazon's SIM) is
# switched off while it runs. Stopping the service powers the modem down;
# a mere "stopWan" comes back on its own after half a minute.
/sbin/initctl stop wand >/dev/null 2>&1
# The app runs again after "restart" on the control FIFO (status 75, without
# bringing Amazon's GUI back; a binary uploaded as kindle-telegram.new is
# taken over first) and after a crash or a kill by the watchdog. Status 0 is
# "quit". Five failures in a row that each came within a minute end the loop.
failures=0
while :; do
    [ -f kindle-telegram.new ] && mv kindle-telegram.new kindle-telegram
    # The log lies in RAM next to the photos: keep its end only.
    if [ -f "$log" ] && [ "$(wc -c < "$log")" -gt 1000000 ]; then
        tail -c 200000 "$log" > "$log.tail" && cat "$log.tail" > "$log"
        rm -f "$log.tail"
    fi
    started=$(date +%s)
    ./kindle-telegram >> "$log" 2>&1
    code=$?
    echo "app ended with $code" >> "$log"
    # The Kindle is being switched off (power.sh): leave the picture alone.
    [ -e /var/run/kindle-telegram-going-off ] && sleep 120
    [ "$code" = 0 ] && break
    if [ "$code" != 75 ]; then
        if [ $(($(date +%s) - started)) -lt 60 ]; then failures=$((failures + 1)); else failures=0; fi
        if [ "$failures" -ge 5 ]; then echo "giving up after $failures quick failures" >> "$log"; break; fi
        sleep 3
    fi
done
kill "$watchdog" "$remote" "$power" 2>/dev/null
# power.sh's listener, not those of Amazon's own scripts. The stand-in has to
# be gone before the real GUI takes its name.
for pid in $(pidof lipc-wait-event); do
    grep -q PowerButtonHeld "/proc/$pid/cmdline" 2>/dev/null && kill "$pid"
done
killall gui-standin 2>/dev/null
rm -f /var/run/kindle-telegram-asleep
lipc-set-prop com.lab126.blanket load -s screensaver >> "$log" 2>&1
: > "$ended"
/sbin/initctl start wand >/dev/null 2>&1
[ -n "$KT_BOOT" ] || /sbin/initctl start lab126_gui >> "$log" 2>&1
