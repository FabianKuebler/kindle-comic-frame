#!/bin/sh
# Tap this file in the Kindle library to start the Telegram frame.
# "Beenden" in the frame's settings returns to the Kindle.
/var/local/kmc/bin/su -c '/usr/bin/setsid /mnt/us/kindle-telegram/start.sh </dev/null >/dev/null 2>&1 &'
