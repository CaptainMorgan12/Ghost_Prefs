#!/bin/bash
# browser.sh <ghost-prefs> <firefox>: the whole way with a real browser and a new profile: check, override, start, check, revert, start, check. No network.
set -u; export GHOST_PREFS_RECLAIM=0 GHOST_PREFS_SYSTEMCTL=/bin/false; exe=$(realpath "$1") ff=$2 here=$(cd "$(dirname "$0")" && pwd); export GHOST_PREFS_DATA=${GHOST_PREFS_DATA:-$here/../data}
T=$(mktemp -d /tmp/gp-browser.XXXX); trap 'rm -rf "$T"' EXIT; export HOME=$T XDG_CONFIG_HOME=$T/.config XDG_DATA_HOME=$T/.local/share XDG_CACHE_HOME=$T/.cache; unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS
P=$T/.config/mozilla/firefox/t.default; mkdir -p "$P"; printf '[Profile0]\nName=test\nIsRelative=1\nPath=t.default\n' > "$P/../profiles.ini"
start() { timeout -s TERM "${1:-12}" "$ff" --headless --no-remote --profile "$P" > /dev/null 2>&1; }
start; cp "$P/prefs.js" "$T/before.js"; echo "profile made: $("$exe" --profiles)"
echo "== check of the untouched profile"; "$exe" --check | tail -4
S=$(ls "$XDG_DATA_HOME"/ghost-prefs/scan-*); grep -qP '^browser\.region\.network\.url\tstring\t"https' "$S" && ! grep -qP '^remote\.prefs\.recommended\.applied\tbool\ttrue' "$S" && echo "real defaults read: PASS" || echo "BAD: the defaults read are those of a controlled Firefox"
cp "$S" "$T/scan"; printf 'browser.madeup.telemetry.upload_enabled\tbool\ttrue\t\n' >> "$S"; a=$("$exe" --new | grep -c madeup); printf 'remote.prefs.recommended.applied\tbool\ttrue\t\n' >> "$S"; b=$("$exe" --new | grep -c madeup); mv "$T/scan" "$S"
[ "$a" -gt 0 ] && [ "$b" = 0 ] && echo "wrong reading is not used: PASS" || echo "BAD: a wrong reading is used ($a, $b)"
echo "== override"; "$exe" --override | tail -2; echo "state: $("$exe" --status | cut -f4 | sort | uniq -c | paste -sd,)"
start; echo "== after a start"; echo "state: $("$exe" --status | cut -f4 | sort | uniq -c | paste -sd,)"; "$exe" --check | grep -v '^new:'
echo "== revert"; "$exe" --revert | tail -3; start; "$exe" --status | cut -f4 | sort | uniq -c | paste -sd,
names=$(grep -v '^#' "$GHOST_PREFS_DATA/settings.tsv" | cut -f7 | sort); own() { grep -oE '^user_pref\("[^"]+", .*' "$1" | grep -F "$(sed 's/^/"/; s/$/"/' <<< "$names")" | sort; }
echo "our settings in prefs.js before and after:"; diff <(own "$T/before.js") <(own "$P/prefs.js") && echo same; ls "$P/user.js" 2>&1 | sed 's/.*No such.*/user.js: gone again/'
