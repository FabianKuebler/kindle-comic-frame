#!/bin/sh
# The power button and the sleep it starts. Started by start.sh.
# Checked against powerd of firmware 5.12.2.1.1 and its kernel:
# - A short press (it counts on release; a second one within two seconds is
#   ignored) puts the Kindle to sleep or wakes it. start.sh removes what makes
#   powerd ignore the button; the app keeps the Kindle awake by renewing
#   powerd's ten minutes.
# - A press held for four seconds is only announced ("PowerButtonHeld");
#   Amazon's dialog would come from its GUI. Here it switches the Kindle off.
# - Asleep, powerd waits a minute, announces "readyToSuspend" for five
#   seconds and suspends. Only in these seconds does it accept a wake-up time
#   (rtcWakeup) or a delay (deferSuspend). While the battery is charging it
#   does not suspend: messages then simply keep coming in. With a full
#   battery it does, also on the cable.
# - Woken by its clock the Kindle is still "asleep" for the frame: it gets on
#   the Wi-Fi, the frame fetches messages, and a minute later powerd is ready
#   to suspend again. The time between is the file sleep-check (minutes,
#   default 60, 0 = never).
state=${KT_STATE_DIR:-/var/local/kindle-telegram}
control=${KT_CONTROL:-/var/run/kindle-telegram-control}
asleep=${KT_ASLEEP:-/var/run/kindle-telegram-asleep}
fetching=${asleep}-fetching
going_off=${KT_GOING_OFF:-/var/run/kindle-telegram-going-off}
showimage=${KT_SHOWIMAGE:-/etc/upstart/shutdown_showimage}
log=${KT_LOG:-/var/tmp/kindle-telegram.log}

tell() {
    # Only into the app's FIFO: a plain file of that name would fill up.
    [ -p "$control" ] && echo "$1" > "$control"
}

minutes() {
    value=
    [ -r "$state/telegram" ] && IFS= read -r value < "$state/telegram"
    [ "$value" = 0 ] && { echo 0; return; }      # comics only: nothing to fetch
    value=
    [ -r "$state/sleep-check" ] && IFS= read -r value < "$state/sleep-check"
    case "$value" in ''|*[!0-9]*) value=60 ;; esac
    echo "$value"
}

online() {
    [ "$(lipc-get-prop com.lab126.wifid cmState 2>/dev/null)" = CONNECTED ]
}

# After a sleep: wait for the Wi-Fi, then have the app open new connections.
# Runs in the background, so that no announcement of powerd is missed.
reconnect() {
    ssid=
    [ -r "$state/wifi-ssid" ] && IFS= read -r ssid < "$state/wifi-ssid"
    lipc-set-prop -i com.lab126.cmd wirelessEnable 1 >/dev/null 2>&1
    i=0
    while [ $i -lt 45 ] && ! online; do
        [ $((i % 20)) = 5 ] && [ -n "$ssid" ] && lipc-set-prop com.lab126.wifid cmConnect "$ssid" >/dev/null 2>&1
        sleep 1
        i=$((i + 1))
    done
    if online; then
        tell online
        # Time for the messages and a photo to arrive.
        [ -e "$asleep" ] && sleep 30
        echo "power: online after a sleep" >> "$log"
    else
        echo "power: no Wi-Fi after a sleep" >> "$log"
    fi
    rm -f "$fetching"
}

# The picture on the screen stays: at every shutdown the Kindle would draw its
# own, so the script that does it is covered (in RAM, gone with the power).
switch_off() {
    : > "$going_off"
    tell off
    sleep 2
    echo '#!/bin/sh' > "$going_off.sh"
    chmod 755 "$going_off.sh"
    mount -o bind "$going_off.sh" "$showimage" 2>> "$log"
    echo "power: switching off" >> "$log"
    sync
    poweroff
}

PATH=$PATH:/sbin:/usr/sbin
rm -f "$asleep" "$fetching" "$going_off"
while :; do
    lipc-wait-event -m -s 0 com.lab126.powerd \
        goingToScreenSaver,outOfScreenSaver,readyToSuspend,wakeupFromSuspend,PowerButtonHeld 2>/dev/null |
    while read -r event rest; do
        case "$event" in
        goingToScreenSaver)
            : > "$asleep"
            tell sleep
            ;;
        outOfScreenSaver)
            rm -f "$asleep"
            tell wake
            [ -e "$fetching" ] || { : > "$fetching"; reconnect & }
            ;;
        readyToSuspend)
            every=$(minutes)
            [ "$every" -gt 0 ] && lipc-set-prop -i com.lab126.powerd rtcWakeup $((every * 60))
            [ -e "$fetching" ] && lipc-set-prop -i com.lab126.powerd deferSuspend 60
            ;;
        wakeupFromSuspend)
            # Also announced when the button woke the Kindle: then
            # outOfScreenSaver follows and finds the work under way.
            [ "$(minutes)" -gt 0 ] && [ ! -e "$fetching" ] && { : > "$fetching"; reconnect & }
            ;;
        PowerButtonHeld)
            switch_off
            ;;
        esac
    done
    [ -n "$KT_ONCE" ] && { wait; exit 0; }
    sleep 5
done
