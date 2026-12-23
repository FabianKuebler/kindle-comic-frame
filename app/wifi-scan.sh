#!/bin/sh
# Lists the Wi-Fi networks in reach for the app's Wi-Fi page: one line per
# network name, "SIGNAL<tab>SECURED<tab>NAME", strongest first (signal in
# dBm, secured 1 or 0). The list appears when the scan is done.
out=${KT_WIFI_SCAN:-/var/run/kindle-telegram-wifi-scan}
tab=$(printf '\t')
lipc-set-prop -i com.lab126.cmd wirelessEnable 1 >/dev/null 2>&1
wpa_cli -i wlan0 scan >/dev/null 2>&1
sleep 5
wpa_cli -i wlan0 scan_results 2>/dev/null | awk -F"$tab" '
    NR > 1 && $5 != "" {
        signal = $3 + 0
        if (!($5 in best) || signal > best[$5]) {
            best[$5] = signal
            secured[$5] = ($4 ~ /WPA|WEP/) ? 1 : 0
        }
    }
    END { for (name in best) print best[name] "\t" secured[name] "\t" name }
' | sort -t"$tab" -k1,1nr > "$out.new"
mv "$out.new" "$out"
