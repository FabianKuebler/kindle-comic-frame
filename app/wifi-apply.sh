#!/bin/sh
# Hands a network to Kindle's wifid and connects: WPA2 with the password the
# app left in RAM (hashed here, deleted, never logged), or an open network
# when the file wifi-open exists. Reports in the file wifi-status with one
# word, which the app puts into the user's language.
set -u
umask 077
state=${KT_STATE_DIR:-/var/local/kindle-telegram}
passphrase=${KT_PASSPHRASE:-/var/run/kindle-telegram-wifi-passphrase}
# While this file is there the watchdog leaves the Wi-Fi alone.
busy=${KT_WIFI_BUSY:-/var/run/kindle-telegram-wifi-busy}
cd "$state" || exit 1
date +%s > "$busy" 2>/dev/null
trap 'rm -f "$busy"' EXIT

# The app leaves the chosen name in wifi-pending. It becomes the frame's
# network (wifi-ssid, which the watchdog reconnects to) only when the
# connection stands: a mistyped password must not cost the working network.
if [ ! -r wifi-pending ]; then rm -f "$passphrase"; echo no-name > wifi-status; exit 1; fi
IFS= read -r ssid < wifi-pending
if [ -z "$ssid" ]; then rm -f "$passphrase"; echo no-name > wifi-status; exit 1; fi

lipc-set-prop -i com.lab126.cmd wirelessEnable 1 >/dev/null 2>&1 || true
lipc-set-prop -i com.lab126.wifid enable 1 >/dev/null 2>&1 || true

if [ -r "$passphrase" ]; then
    IFS= read -r password < "$passphrase"
    psk=$(wpa_passphrase "$ssid" "$password" 2>/dev/null | sed -n 's/^[[:space:]]*psk=//p' | tail -n 1)
    unset password
    rm -f "$passphrase"
    case "$psk" in
        *[!0-9a-fA-F]*|'') echo bad-password > wifi-status; exit 1 ;;
    esac
    if [ "${#psk}" -ne 64 ]; then echo bad-password > wifi-status; exit 1; fi
    echo setting-up > wifi-status
    # A profile of that name from an earlier try (wrong password) goes first:
    # wifid refuses to create one it already has.
    lipc-set-prop com.lab126.wifid deleteProfile "$ssid" >/dev/null 2>&1 || true
    attempt=0
    created=0
    while [ "$attempt" -lt 5 ] && [ "$created" -eq 0 ]; do
        if printf '{essid="%s", smethod="wpa2", secured="yes", psk="%s"}\n' "$ssid" "$psk" |
           lipc-hash-prop com.lab126.wifid createProfile >/dev/null 2>&1; then
            created=1
        else
            attempt=$((attempt + 1))
            sleep 3
        fi
    done
    unset psk
    if [ "$created" -eq 0 ]; then echo create-failed > wifi-status; exit 1; fi
fi

if [ -e wifi-open ]; then
    rm -f wifi-open "$passphrase"
    # Fails harmlessly when the Kindle knows the network already.
    printf '{essid="%s", secured="no"}\n' "$ssid" |
        lipc-hash-prop com.lab126.wifid createProfile >/dev/null 2>&1 || true
fi

echo connecting > wifi-status
lipc-set-prop com.lab126.wifid cmConnect "$ssid" >/dev/null 2>&1 || true
# Up to 30 s: a slow access point must not count as a wrong password, and
# "connected" must mean this network: with a wrong password wifid stays on
# (or falls back to) one it knew before, and while it changes networks it
# still reports the old one.
case "$ssid" in
    *[!\ -~]*) plain=0 ;;      # wpa_cli may print other letters in its own way
    *) plain=1 ;;
esac
tries=0
result=failed
while [ "$tries" -lt 15 ]; do
    sleep 2
    tries=$((tries + 1))
    [ "$(lipc-get-prop com.lab126.wifid cmState 2>/dev/null || true)" = CONNECTED ] || continue
    now_on=$(wpa_cli -i wlan0 status 2>/dev/null | sed -n 's/^ssid=//p')
    if [ "$now_on" = "$ssid" ]; then result=connected; break; fi
    # A name that cannot be compared: believe a connection that lasts.
    if [ -z "$now_on" ] || [ "$plain" = 0 ]; then
        [ "$tries" -ge 6 ] && { result=connected; break; }
    fi
done
if [ "$result" = connected ]; then
    printf '%s\n' "$ssid" > wifi-ssid
    rm -f wifi-pending
fi
echo "$result" > wifi-status
