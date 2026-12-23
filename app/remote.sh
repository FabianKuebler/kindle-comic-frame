#!/bin/sh
# Remote maintenance, started by start.sh next to the app. While the switch
# in the settings is on (file remote = 1):
# - an SSH server of its own runs on the Kindle's loopback only (a current
#   Dropbear; the old one of the jailbreak is left alone and never offered
#   to the outside), and
# - every five minutes the frame tries to reach the maintenance server and
#   to open a port there that leads to that SSH server. The maintenance
#   server is usually not there at all: the attempt then ends at once.
# Prepared once per frame (tools/remote-prepare, tools/remote-install), kept
# over a reset, in the state directory:
#   remote-server   three lines: user@host, the server's SSH port, the port
#                   to open on the server (on its loopback only)
#   remote-key      this frame's key for the maintenance server
#   remote-home/.ssh/known_hosts      the maintenance server's host key; any
#                   other server is refused, whoever owns the name by then
#   remote-host-key                   host key of the Kindle's SSH server
#   remote-home/.ssh/authorized_keys  who may log in to the Kindle (copied
#                   to root's home for the server, see below)
state=${KT_STATE_DIR:-/var/local/kindle-telegram}
log=${KT_LOG:-/var/tmp/kindle-telegram.log}
client=${KT_SSH_CLIENT:-/mnt/us/kindle-telegram/dbclient}
server=${KT_SSH_SERVER:-/mnt/us/kindle-telegram/dropbear}
local_port=${KT_SSH_PORT:-2222}
export HOME="$state/remote-home"

on() {
    [ -r "$state/remote" ] && IFS= read -r value < "$state/remote" && [ "$value" = 1 ]
}

# Dropbear refuses an authorized_keys file below a directory that others may
# write or that is not root's, checked up to root's home. /var/local belongs
# to Amazon's "framework" user, so the list of keys is copied into root's
# home (in RAM on the Kindle) whenever the server starts.
keys=${KT_SSH_KEYS:-$(awk -F: '$1 == "root" { print $6 }' /etc/passwd)/.kindle-frame}
serving=
serve() {
    [ -n "$serving" ] && kill -0 "$serving" 2>/dev/null && return
    mkdir -p "$keys" && chmod 700 "$keys" &&
        cp "$state/remote-home/.ssh/authorized_keys" "$keys/authorized_keys" && chmod 600 "$keys/authorized_keys"
    # In the foreground (-F), keys only (-s), no forwarding through the
    # Kindle into its owner's network (-j -k).
    "$server" -F -s -j -k -p "127.0.0.1:$local_port" -r "$state/remote-host-key" \
        -D "$keys" -P "/var/run/kindle-telegram-sshd.pid" </dev/null >/dev/null 2>&1 &
    serving=$!
}
stop_serving() {
    [ -n "$serving" ] && kill "$serving" 2>/dev/null
    serving=
}

child=
trap '[ -n "$child" ] && kill "$child" 2>/dev/null; stop_serving; exit 0' TERM INT
while :; do
    if on && [ -r "$state/remote-server" ] && [ -r "$state/remote-key" ]; then
        { IFS= read -r target; IFS= read -r port; IFS= read -r listen; } < "$state/remote-server"
        if [ -n "$target" ] && [ -n "$port" ] && [ -n "$listen" ]; then
            serve
            started=$(date +%s)
            "$client" -i "$state/remote-key" -N -T -K 30 -p "$port" \
                -o BatchMode=yes -o StrictHostKeyChecking=yes -o ExitOnForwardFailure=yes \
                -R "127.0.0.1:$listen:127.0.0.1:$local_port" "$target" </dev/null >/dev/null 2>&1 &
            child=$!
            # Switched off in the settings: the connection ends within seconds.
            while kill -0 "$child" 2>/dev/null; do
                on || kill "$child" 2>/dev/null
                sleep 5
            done
            wait "$child" 2>/dev/null
            child=
            lasted=$(( $(date +%s) - started ))
            [ "$lasted" -ge 30 ] && echo "remote: connection to the server ended after $lasted s" >> "$log"
        fi
        # Five minutes until the next attempt, unless the switch goes off.
        i=0
        while [ $i -lt 15 ] && on; do
            sleep 20
            i=$((i + 1))
        done
    else
        stop_serving
        sleep 20
    fi
done
