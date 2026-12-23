#!/bin/sh
# Part of the frame's reset: the Kindle forgets every Wi-Fi network it knows.
tab=$(printf '\t')
wpa_cli -i wlan0 list_networks 2>/dev/null | awk -F"$tab" 'NR > 1 { print $2 }' |
while IFS= read -r name; do
    # wifid's wpa_cli shows the names in square brackets.
    name=${name#[}
    name=${name%]}
    [ -n "$name" ] && lipc-set-prop com.lab126.wifid deleteProfile "$name" >/dev/null 2>&1
done
exit 0
