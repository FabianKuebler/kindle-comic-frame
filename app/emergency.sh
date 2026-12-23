#!/bin/sh
# Boot hook: the jailbreak's /etc/upstart/kmc.conf runs /mnt/us/emergency.sh
# once Amazon's GUI is up. Starts the Telegram frame detached, so upstart
# cannot kill it. Kill switch: create /mnt/us/kindle-telegram-off (over USB).
[ -e /mnt/us/kindle-telegram-off ] && exit 0
# KT_HOOK: do not take the screen back after the frame has ended ("quit",
# or a binary that keeps failing) and Amazon's GUI came up for that reason.
KT_HOOK=1 /usr/bin/setsid /mnt/us/kindle-telegram/start.sh </dev/null >/dev/null 2>&1 &
exit 0
