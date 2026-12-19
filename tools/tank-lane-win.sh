#!/bin/bash
# AOT's Tanks on payload maps (#80, #81, #14, #49), on a Windows test VM with the CI TF2 server (C:\tf2ds-ci, or
# $TANK_SERVER / $RENOWN_CI_SERVER). Run it through azrun-win.sh, which puts the commit on a free aotwin VM:
#   bash azrun-win.sh AOT <sha> 'TANK_MAPS=pl_upward,plr_hightower bash tools/tank-lane-win.sh'
# TANK_MAPS    comma list of payload maps (default pl_upward,pl_badwater,plr_hightower)
# TANK_POP     the mission (default adv_wormhole_wreck); TANK_WAVE its wave with three Tanks one after the other (default 4)
# TANK_SECONDS hard limit of one server run (default 1500)
# Each map is one server run of tests/aot_tank_test.sp with aot_popfile set to the mission in the installed aot.cfg
# (see that plugin for what it plays and checks). The build, the server lock, the install and the putting back are
# tools/goal-lane-win.ts's, as in tools/stock-pop-lane-win.sh, which this lane follows, including keeping
# tf/scripts/population/aot_no_tank in <server>/_aot_tank_hold and putting it back. Bots only: sv_lan 1, 127.0.0.1,
# nothing joins. Output: per run the [TANKTEST] / [AOT TRACE] aot_tank_* / AOT: / error lines, then one TANK-ROW line
# per run, the console logs in dist/tank-lane/tank-logs.zip, and a last line TANK-END. Exit 0 when every run passed.
case "$(head -1 "$0")" in *$'\r') exec bash -c "$(tr -d '\r' < "$0")" "$0" "$@" ;; esac # a CRLF checkout (Git's autocrlf): run it without the CRs
set -u
cd "$(dirname "$0")/.."
maps=${TANK_MAPS:-pl_upward,pl_badwater,plr_hightower}
pop=${TANK_POP:-adv_wormhole_wreck}; wave=${TANK_WAVE:-4}
secs=${TANK_SECONDS:-1500}
SRV=${TANK_SERVER:-${RENOWN_CI_SERVER:-C:\\tf2ds-ci}}; SRVU=$(cygpath -u "$SRV"); SRVW=$(cygpath -m "$SRV")
LOCK=$SRVU/CI-LOCK.txt; PORT=${TANK_PORT:-27235}
NT=$SRVU/tf/scripts/population/aot_no_tank; HOLD=$SRVU/_aot_tank_hold
O=dist/tank-lane; rm -rf "$O"; mkdir -p "$O"; OW=$(cygpath -m "$(pwd)/$O")
sha=$(git rev-parse --short HEAD 2>/dev/null)
case "$pop" in *[!a-zA-Z0-9_-]*) echo "TANK-ERROR '$pop' is not a mission name"; echo "TANK-END rc=64"; exit 64 ;; esac
case "$wave" in *[!0-9]* | '') echo "TANK-ERROR TANK_WAVE '$wave' is not a wave number"; echo "TANK-END rc=64"; exit 64 ;; esac
for m in ${maps//,/ }; do case "$m" in *[!a-zA-Z0-9_-]*) echo "TANK-ERROR '$m' is not a map name"; echo "TANK-END rc=64"; exit 64 ;; esac; done
[ -f addons/sourcemod/scripting/tests/aot_tank_test.sp ] || { echo "TANK-ERROR no tests/aot_tank_test.sp in $sha"; echo "TANK-END rc=66"; exit 66; }
[ -f "$SRVU/srcds_win64.exe" ] || { echo "TANK-ERROR no TF2 server (srcds_win64.exe) in $SRV"; echo "TANK-END rc=3"; exit 3; }
echo "TANK-START commit=$sha maps=$maps mission=$pop wave=$wave seconds=$secs server=$SRV $(date -u +%T)"

# tf/scripts/population/aot_no_tank as it was before the lane (had=0: it did not exist): kept in $HOLD until put back.
hold_no_tank() {
	mkdir -p "$HOLD" || return 1
	if [ -d "$NT" ]; then cp -a "$NT" "$HOLD/no_tank" && echo 1 > "$HOLD/had"; else echo 0 > "$HOLD/had"; fi
}
put_back_no_tank() {
	[ -f "$HOLD/had" ] || return 0
	rm -rf "$NT"
	if [ "$(cat "$HOLD/had")" = 1 ]; then cp -a "$HOLD/no_tank" "$NT" || { echo "TANK-ERROR could not put $NT back from $HOLD"; return 1; }; fi
	rm -rf "$HOLD"
	echo "TANK put back tf/scripts/population/aot_no_tank as it was"
}

mypid=$(cat /proc/$$/winpid 2>/dev/null || echo $$); locked=; installed=; rc=1; k=0; passed=0
rows=$O/rows.txt; : > "$rows"
cleanup() {
	trap - EXIT INT TERM HUP
	if [ -n "$installed" ]; then
		# Our own server only: the lock holder is us, so a srcds from this folder is ours.
		timeout 60 powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='srcds_win64.exe'\" | Where-Object { \$_.ExecutablePath -like '$SRVW/*'.Replace('/', '\\') } | ForEach-Object { taskkill /T /F /PID \$_.ProcessId | Out-Null }" 2>/dev/null
		sleep 3
		# Before the install comes off: the install may have made tf/scripts/population, which then goes.
		put_back_no_tank
		timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW" 2>&1 | sed 's/^/TANK restore | /'
		[ -d "$SRVU/_aot_host_check_hold" ] && echo "TANK-ERROR the server was not restored: run bun tools/host-check.ts --server $SRVW --restore"
		[ -d "$HOLD" ] && echo "TANK-ERROR tf/scripts/population/aot_no_tank was not put back from $HOLD"
	fi
	[ -n "$locked" ] && [ "$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')" = "$mypid" ] && rm -f "$LOCK"
	(cd "$O" && timeout 120 tar -a -c -f tank-logs.zip --exclude tank-logs.zip --exclude build ./* 2>/dev/null)
	echo "===== TANK table: map mission verdict details"
	cat "$rows"
	echo "TANK-END commit=$sha rc=$rc runs=$k passed=$passed $(date -u +%T)"
	exit $rc
}
trap cleanup EXIT
trap 'rc=130; exit 130' INT TERM HUP

timeout 1800 bun install --frozen-lockfile --ignore-scripts >"$O/install.log" 2>&1 || echo "TANK-WARN bun install: $(tail -2 "$O/install.log" | tr '\n' ' ')"
timeout 1200 bun tools/goal-lane-win.ts build "$OW/build" tank > "$O/build.log" 2>&1 || { echo "TANK-ERROR build failed"; tail -60 "$O/build.log"; rc=5; exit 5; }
grep -a -E "compile|release|aot-" "$O/build.log" | tail -6
rel=$O/build/release
grep -q '^aot_popfile ' "$rel/cfg/sourcemod/aot.cfg" || { echo "TANK-ERROR the release's aot.cfg has no aot_popfile line"; rc=5; exit 5; }

# The server's lock, as tools/ci-tf2-lock.ts in Renown takes it: our pid, a label, the time; a dead holder's is stale.
waited=0
until (set -C; printf '%s\n%s\n%s\n' "$mypid" "aot tank-lane-win $sha" "$(date -u +%FT%TZ)" > "$LOCK") 2>/dev/null; do
	holder=$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')
	if [ -n "$holder" ] && ! tasklist //FI "PID eq $holder" //NH 2>/dev/null | grep -q " $holder "; then
		echo "TANK the server lock of process $holder is stale; taking it over"; rm -f "$LOCK"; continue
	fi
	[ $waited -ge $((${TANK_LOCK_WAIT:-90} * 60)) ] && { echo "TANK-ERROR $SRV still locked by $holder ($(sed -n 2p "$LOCK" | tr -d '\r')) after ${TANK_LOCK_WAIT:-90} min"; rc=3; exit 3; }
	[ $waited = 0 ] && echo "TANK waiting for the server lock of process $holder ($(sed -n 2p "$LOCK" | tr -d '\r'))"
	sleep 30; waited=$((waited + 30))
done
locked=1
if tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH 2>/dev/null | grep -qi srcds_win64; then
	echo "TANK-ERROR a TF2 server is already running on this VM"; tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH; rc=3; exit 3
fi
# A cut-off earlier run of this lane: its aot_no_tank first, then its install.
[ -d "$HOLD" ] && { echo "TANK a cut-off run left $HOLD"; put_back_no_tank || { rc=3; exit 3; }; }
timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW/leftover" 2>&1 | sed 's/^/TANK leftover | /'
installed=1
hold_no_tank || { echo "TANK-ERROR could not keep $NT in $HOLD"; rc=6; exit 6; }
timeout 300 bun tools/goal-lane-win.ts install "$SRVW" "$(cygpath -m "$(pwd)/$rel")" "$OW/build/aot_tank_test.smx" 2>&1 | tee "$O/install-server.log" | cut -c1-600
grep -q '^installed ' "$O/install-server.log" || { echo "TANK-ERROR install on the server failed"; rc=6; exit 6; }
CFG=$SRVU/tf/cfg/sourcemod/aot.cfg
[ -f "$CFG" ] || { echo "TANK-ERROR no aot.cfg on the server after the install"; rc=6; exit 6; }

IFS=, read -ra maplist <<< "$maps"
for map in "${maplist[@]}"; do
	tag=tk$k
	# The installed aot.cfg (an installed file: the restore takes it off or puts the server's own back).
	sed -i -e "s/^aot_popfile .*/aot_popfile \"$pop\"/" -e "s/^aot_team_start .*/aot_team_start \"red\"/" -e "s/^aot_blu_role .*/aot_blu_role \"attack\"/" "$CFG"
	echo "TANK-RUN $tag map=$map mission=$pop wave=$wave $(date -u +%T) cfg: $(grep -a -E '^aot_(popfile|team_start|blu_role) ' "$CFG" | tr -d '\r' | tr '\n' ' ')"
	timeout $((secs + 120)) bun tools/goal-lane-win.ts run "$SRVW" "$OW" "$tag" "$secs" "$PORT" "$map" -aot_tank_test_wave "$wave" 2>&1
	c=$O/$tag.console.log
	echo "===== $tag map=$map mission=$pop"
	tr -d '\r' < "$c" 2>/dev/null | grep -a -E "\[TANKTEST\]|\[AOT TRACE\] (aot_tank_|aot_payload_hud|aot_objective|aot_wave_lost|map_mode)|AOT: |L .*error|Exception|\[SM\]" \
		| grep -a -v -E "TANKTEST\] STATE|aot_tank_(node|scale)" | cut -c1-500 | sed "s/^/TK $tag | /" | head -400
	tr -d '\r' < "$c" 2>/dev/null | grep -a "\[TANKTEST\] STATE" | awk 'NR % 4 == 1' | cut -c1-300 | sed "s/^/TK $tag | /" | head -40
	errs=$(cat "$O/$tag-logs"/errors_*.log 2>/dev/null | tr -d '\r' | grep -a -c -v -E "log file session|^\s*$")
	cat "$O/$tag-logs"/errors_*.log 2>/dev/null | tr -d '\r' | grep -a -v "log file session" | cut -c1-300 | sed "s/^/TK $tag error log | /" | head -40
	[ -f "$c" ] || echo "TK $tag | no console.log: the server did not start"
	res=$(tr -d '\r' < "$c" 2>/dev/null | grep -a "\[TANKTEST\] RESULT" | tail -1 | sed 's/.*\[TANKTEST\] RESULT //')
	verdict=FAIL
	if [ -n "$res" ] && echo "$res" | grep -q " pass=1 " && [ "${errs:-0}" = 0 ]; then verdict=PASS; passed=$((passed + 1)); fi
	[ -n "$res" ] || res="no RESULT line (server crashed or ran out of time; see $tag.console.log)"
	echo "TANK-ROW $map $pop $verdict errors=${errs:-0} $res" | tee -a "$rows"
	k=$((k + 1))
done
[ $passed = $k ] && rc=0 || rc=1
exit $rc
