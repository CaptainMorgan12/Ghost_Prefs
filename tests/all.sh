#!/bin/bash
# all.sh [<firefox>]: builds and runs every test. ALL=<file with all settings of a browser> adds the test of the comparison. Pictures of the window in shots/.
cd "$(dirname "$0")/.." || exit 1; ff=${1:-$(ls /usr/lib/firefox-esr/firefox-esr /usr/lib*/firefox/firefox 2>/dev/null | head -n 1)}; T=$(mktemp -d /tmp/gp-all.XXXX); trap 'rm -rf "$T"' EXIT; mkdir -p shots; unset DISPLAY WAYLAND_DISPLAY; export GHOST_PREFS_RECLAIM=0 GHOST_PREFS_SYSTEMCTL=/bin/false QT_QPA_PLATFORM=offscreen   # no test may switch the service of the person who runs this, nothing may appear on the screen of the person who runs this
{ cmake -B build -G Ninja . && ninja -C build ghost-prefs shot; } > build.log 2>&1 || { echo "BUILD FAILED"; grep -E 'error' build.log | head; exit 1; }; echo "build: $(grep -c 'warning:' build.log) warnings"
echo "== files"; python3 tests/files.py build/ghost-prefs | grep -v '^ok'
echo "== search"; python3 tests/search.py build/ghost-prefs
[ -n "${ALL:-}" ] && { echo "== new settings"; python3 tests/new.py build/ghost-prefs "$ALL"; }
echo "== real browser"; tests/browser.sh build/ghost-prefs "$ff"
echo "== window, with a real check; five settings left out of the list on purpose"; P=$T/.config/mozilla/firefox/a.default; mkdir -p "$P" "$T/data"; cp data/* "$T/data"
for n in browser.newtabpage.activity-stream.showSponsored browser.ai.control.translations browser.region.network.url network.http.speculative-parallel-limit devtools.policy.disabled; do sed -i "/\t$n\t/d" "$T/data/settings.tsv"; sed -i "/^$n\t/d" "$T/data/known.tsv"; done
printf '[Profile0]\nName=default-esr\nIsRelative=1\nPath=a.default\n' > "$P/../profiles.ini"; printf '[Compatibility]\nLastVersion=153.8.0_1/1\nLastPlatformDir=%s\n' "$(dirname "$ff")" > "$P/compatibility.ini"; printf 'user_pref("services.sync.username", "x");\nuser_pref("media.eme.enabled", true);\n' > "$P/prefs.js"
HOME=$T XDG_CONFIG_HOME=$T/.config XDG_DATA_HOME=$T/.local/share GHOST_PREFS_DATA=$T/data QT_QPA_PLATFORM=offscreen timeout 300 build/shot shots check > "$T/shot.txt" 2>&1; r=$?; grep -v propagateSizeHints "$T/shot.txt"; [ $r = 0 ] || { echo "WINDOW FAILED ($r)"; exit 1; }
echo "== window again, the values of the browser are known now"; mkdir -p "$T/known"; HOME=$T XDG_CONFIG_HOME=$T/.config XDG_DATA_HOME=$T/.local/share GHOST_PREFS_DATA=$PWD/data QT_QPA_PLATFORM=offscreen timeout 200 build/shot "$T/known" known > "$T/known.txt" 2>&1; r=$?; grep -E 'BAD|check boxes|other settings' "$T/known.txt"; [ $r = 0 ] || echo "WINDOW FAILED ($r)"
echo "== restart of an open browser by the app: settings in use, open tab comes back"; R=$T/r; P=$R/.config/mozilla/firefox/r.default; mkdir -p "$P" "$R/web"; echo '<title>tab</title>tab' > "$R/web/t.html"; (cd "$R/web" && exec python3 -u -c 'import http.server as h
class H(h.SimpleHTTPRequestHandler):
    def end_headers(s): s.send_header("Cache-Control", "no-store"); super().end_headers()
h.HTTPServer(("127.0.0.1", 8197), H).serve_forever()') > "$R/log" 2>&1 & W=$!
printf '[Profile0]\nName=r\nIsRelative=1\nPath=r.default\n' > "$P/../profiles.ini"; printf 'user_pref("browser.shell.checkDefaultBrowser", false);\nuser_pref("remote.prefs.recommended", false);\nuser_pref("browser.aboutwelcome.enabled", false);\nuser_pref("datareporting.policy.dataSubmissionPolicyBypassNotification", true);\n' > "$P/prefs.js"
export HOME=$R XDG_CONFIG_HOME=$R/.config XDG_DATA_HOME=$R/.local/share XDG_CACHE_HOME=$R/.cache GHOST_PREFS_DATA=$PWD/data MOZ_HEADLESS=1; unset DBUS_SESSION_BUS_ADDRESS
"$ff" --marionette --no-remote --profile "$P" http://127.0.0.1:8197/t.html > /dev/null 2>&1 & sleep 14; a=$(grep -c 'GET /t.html' "$R/log"); timeout 90 build/shot "$R" restart > "$R/shot.txt" 2>&1 < /dev/null; grep -v propagateSizeHints "$R/shot.txt"; sleep 12
sleep 12; b=$(python3 tests/tabs.py "$P/sessionstore-backups/recovery.jsonlz4"); echo "$b"; [ "$a" -ge 1 ] && echo "$b" | grep -q 8197/t.html && echo "tab: PASS" || echo "tab: BAD"; build/ghost-prefs --status | cut -f4 | sort | uniq -c | paste -sd,; build/ghost-prefs --check | head -3
n=$(build/ghost-prefs --profiles | grep -c '  open  '); echo "open: $n"; p=$(python3 -c "import fcntl,struct,sys; f=open(sys.argv[1]); print(struct.unpack('hhqqi',fcntl.fcntl(f,fcntl.F_GETLK,struct.pack('hhqqi',1,0,0,0,0))[:struct.calcsize('hhqqi')])[4])" "$P/.parentlock"); [ "${p:-0}" -gt 1 ] && kill "$p"; kill $W; sleep 5; build/ghost-prefs --status | cut -f4 | grep -q "next start" && echo "BAD: closed after the restart, still shown as waiting"; build/ghost-prefs --revert | tail -1
echo "== reverted while a real browser is open, which is then started again"
holder() { python3 -c "import fcntl,struct,sys; f=open(sys.argv[1]); print(struct.unpack('hhqqi',fcntl.fcntl(f,fcntl.F_GETLK,struct.pack('hhqqi',1,0,0,0,0))[:struct.calcsize('hhqqi')])[4])" "$P/.parentlock"; }
turn() { "$ff" --no-remote --profile "$P" about:blank > /dev/null 2>&1 & sleep 12; "$@"; p=$(holder); [ "${p:-0}" -gt 1 ] && kill "$p"; sleep 6; }
build/ghost-prefs --override beacon telemetry webgl | tail -1; turn true; turn build/ghost-prefs --revert beacon telemetry; turn true
grep -qE 'beacon.enabled|healthreport.uploadEnabled|feeds.telemetry' "$P/prefs.js" && echo "BAD: still in prefs.js" || echo "reverted while open: PASS"; grep -q '"webgl.disabled", true' "$P/prefs.js" && echo "the other one stays: PASS" || echo "BAD: webgl"
build/ghost-prefs --status | grep -P '^(beacon|telemetry|webgl)\t' | cut -f1,4 | sort | uniq -c; build/ghost-prefs --revert | tail -1; [ ! -s "$P/user.js" ] || echo "BAD: user.js is still there"
