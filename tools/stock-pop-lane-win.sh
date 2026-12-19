#!/bin/bash
# TF2's own MvM missions (stock Valve .pop files, from the game's VPKs) on normal maps through AOT's load-time
# adaptation (#16), on a Windows test VM with the CI TF2 server (C:\tf2ds-ci, or $STOCK_SERVER / $RENOWN_CI_SERVER).
# Run it through azrun-win.sh, which puts the commit on a free aotwin VM:
#   bash azrun-win.sh AOT <sha> 'STOCK_MAPS=pl_upward STOCK_POPS=mvm_decoy_advanced bash tools/stock-pop-lane-win.sh'
# STOCK_MAPS  comma list (default ctf_2fort,cp_badlands,cp_foundry,koth_viaduct,pl_upward)
# STOCK_POPS  comma list of TF2 missions (default mvm_decoy_advanced,mvm_coaltown_intermediate,mvm_mannworks_expert1,
#             mvm_bigrock_advanced1; tools/tf2-missions.json lists them all)
# STOCK_SIDES comma list of red and blu (default red). red: aot_team_start red; blu: aot_team_start blu with
#             aot_blu_role defend, the map loaded reversed (the robots attack as RED, the stand-in defends on BLU)
# STOCK_ROBOT_SECONDS  seconds of wave 1 the robots play alone (default 120); STOCK_TANKS=0 skips the Tank wave
# STOCK_SECONDS        hard limit of one server run (default 1500)
# Each map x mission x side is one server run of tests/aot_stockpop_test.sp with aot_popfile set to the mission in the
# installed aot.cfg (see that plugin for what it plays and checks). The build, the server lock, the install and the
# putting back are tools/goal-lane-win.ts's (as tools/goal-lane-win.sh uses them), plus what AOT writes for a mission
# with Tanks on a map without a cart: tf/scripts/population/aot_no_tank (mission_tanks.inc) is kept in
# <server>/_aot_stockpop_hold before the install and put back as it was at the end, also on failure or Ctrl-C, and by the
# next run of this lane when one was cut off. Bots only: sv_lan 1, 127.0.0.1, nothing joins. Output: per run the
# [STOCKTEST] / [AOT TRACE] / AOT: / error lines, then one STOCK-ROW line per run (the table), the console logs in
# dist/stock-pop/stock-logs.zip, and a last line STOCK-END. Exit 0 when every run passed.
case "$(head -1 "$0")" in *$'\r') exec bash -c "$(tr -d '\r' < "$0")" "$0" "$@" ;; esac # a CRLF checkout (Git's autocrlf): run it without the CRs
set -u
cd "$(dirname "$0")/.."
maps=${STOCK_MAPS:-ctf_2fort,cp_badlands,cp_foundry,koth_viaduct,pl_upward}
pops=${STOCK_POPS:-mvm_decoy_advanced,mvm_coaltown_intermediate,mvm_mannworks_expert1,mvm_bigrock_advanced1}
sides=${STOCK_SIDES:-red}
secs=${STOCK_SECONDS:-1500}; robots=${STOCK_ROBOT_SECONDS:-120}; tanks=${STOCK_TANKS:-1}
SRV=${STOCK_SERVER:-${RENOWN_CI_SERVER:-C:\\tf2ds-ci}}; SRVU=$(cygpath -u "$SRV"); SRVW=$(cygpath -m "$SRV")
LOCK=$SRVU/CI-LOCK.txt; PORT=${STOCK_PORT:-27235}
NT=$SRVU/tf/scripts/population/aot_no_tank; HOLD=$SRVU/_aot_stockpop_hold
O=dist/stock-pop; rm -rf "$O"; mkdir -p "$O"; OW=$(cygpath -m "$(pwd)/$O")
sha=$(git rev-parse --short HEAD 2>/dev/null)
for s in ${sides//,/ }; do case "$s" in red | blu) ;; *) echo "STOCK-ERROR STOCK_SIDES takes red and blu, not '$s'"; echo "STOCK-END rc=64"; exit 64 ;; esac; done
for p in ${pops//,/ }; do case "$p" in *[!a-zA-Z0-9_-]*) echo "STOCK-ERROR '$p' is not a mission name"; echo "STOCK-END rc=64"; exit 64 ;; esac; done
[ -f addons/sourcemod/scripting/tests/aot_stockpop_test.sp ] || { echo "STOCK-ERROR no tests/aot_stockpop_test.sp in $sha"; echo "STOCK-END rc=66"; exit 66; }
[ -f "$SRVU/srcds_win64.exe" ] || { echo "STOCK-ERROR no TF2 server (srcds_win64.exe) in $SRV"; echo "STOCK-END rc=3"; exit 3; }
echo "STOCK-START commit=$sha maps=$maps pops=$pops sides=$sides robots=$robots tanks=$tanks seconds=$secs server=$SRV $(date -u +%T)"

# tf/scripts/population/aot_no_tank as it was before the lane (had=0: it did not exist): kept in $HOLD until put back.
hold_no_tank() {
	mkdir -p "$HOLD" || return 1
	if [ -d "$NT" ]; then cp -a "$NT" "$HOLD/no_tank" && echo 1 > "$HOLD/had"; else echo 0 > "$HOLD/had"; fi
}
put_back_no_tank() {
	[ -f "$HOLD/had" ] || return 0
	rm -rf "$NT"
	if [ "$(cat "$HOLD/had")" = 1 ]; then cp -a "$HOLD/no_tank" "$NT" || { echo "STOCK-ERROR could not put $NT back from $HOLD"; return 1; }; fi
	rm -rf "$HOLD"
	echo "STOCK put back tf/scripts/population/aot_no_tank as it was"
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
		timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW" 2>&1 | sed 's/^/STOCK restore | /'
		[ -d "$SRVU/_aot_host_check_hold" ] && echo "STOCK-ERROR the server was not restored: run bun tools/host-check.ts --server $SRVW --restore"
		[ -d "$HOLD" ] && echo "STOCK-ERROR tf/scripts/population/aot_no_tank was not put back from $HOLD"
	fi
	[ -n "$locked" ] && [ "$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')" = "$mypid" ] && rm -f "$LOCK"
	(cd "$O" && timeout 120 tar -a -c -f stock-logs.zip --exclude stock-logs.zip --exclude build ./* 2>/dev/null)
	echo "===== STOCK table: side map mission verdict details"
	cat "$rows"
	echo "STOCK-END commit=$sha rc=$rc runs=$k passed=$passed $(date -u +%T)"
	exit $rc
}
trap cleanup EXIT
trap 'rc=130; exit 130' INT TERM HUP

timeout 1800 bun install --frozen-lockfile --ignore-scripts >"$O/install.log" 2>&1 || echo "STOCK-WARN bun install: $(tail -2 "$O/install.log" | tr '\n' ' ')"
timeout 1200 bun tools/goal-lane-win.ts build "$OW/build" stockpop > "$O/build.log" 2>&1 || { echo "STOCK-ERROR build failed"; tail -60 "$O/build.log"; rc=5; exit 5; }
grep -a -E "compile|release|aot-" "$O/build.log" | tail -6
rel=$O/build/release
grep -q '^aot_popfile ' "$rel/cfg/sourcemod/aot.cfg" || { echo "STOCK-ERROR the release's aot.cfg has no aot_popfile line"; rc=5; exit 5; }

# The server's lock, as tools/ci-tf2-lock.ts in Renown takes it: our pid, a label, the time; a dead holder's is stale.
waited=0
until (set -C; printf '%s\n%s\n%s\n' "$mypid" "aot stock-pop-lane-win $sha" "$(date -u +%FT%TZ)" > "$LOCK") 2>/dev/null; do
	holder=$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')
	if [ -n "$holder" ] && ! tasklist //FI "PID eq $holder" //NH 2>/dev/null | grep -q " $holder "; then
		echo "STOCK the server lock of process $holder is stale; taking it over"; rm -f "$LOCK"; continue
	fi
	[ $waited -ge $((${STOCK_LOCK_WAIT:-90} * 60)) ] && { echo "STOCK-ERROR $SRV still locked by $holder ($(sed -n 2p "$LOCK" | tr -d '\r')) after ${STOCK_LOCK_WAIT:-90} min"; rc=3; exit 3; }
	[ $waited = 0 ] && echo "STOCK waiting for the server lock of process $holder ($(sed -n 2p "$LOCK" | tr -d '\r'))"
	sleep 30; waited=$((waited + 30))
done
locked=1
if tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH 2>/dev/null | grep -qi srcds_win64; then
	echo "STOCK-ERROR a TF2 server is already running on this VM"; tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH; rc=3; exit 3
fi
# A cut-off earlier run of this lane: its aot_no_tank first, then its install.
[ -d "$HOLD" ] && { echo "STOCK a cut-off run left $HOLD"; put_back_no_tank || { rc=3; exit 3; }; }
timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW/leftover" 2>&1 | sed 's/^/STOCK leftover | /'
installed=1
hold_no_tank || { echo "STOCK-ERROR could not keep $NT in $HOLD"; rc=6; exit 6; }
timeout 300 bun tools/goal-lane-win.ts install "$SRVW" "$(cygpath -m "$(pwd)/$rel")" "$OW/build/aot_stockpop_test.smx" 2>&1 | tee "$O/install-server.log" | cut -c1-600
grep -q '^installed ' "$O/install-server.log" || { echo "STOCK-ERROR install on the server failed"; rc=6; exit 6; }
CFG=$SRVU/tf/cfg/sourcemod/aot.cfg
[ -f "$CFG" ] || { echo "STOCK-ERROR no aot.cfg on the server after the install"; rc=6; exit 6; }

IFS=, read -ra sidelist <<< "$sides"
IFS=, read -ra maplist <<< "$maps"
IFS=, read -ra poplist <<< "$pops"
for side in "${sidelist[@]}"; do
	role=attack; [ "$side" = blu ] && role=defend
	for map in "${maplist[@]}"; do
		for pop in "${poplist[@]}"; do
			tag=sp$k
			# The installed aot.cfg (an installed file: the restore takes it off or puts the server's own back).
			sed -i -e "s/^aot_popfile .*/aot_popfile \"$pop\"/" -e "s/^aot_team_start .*/aot_team_start \"$side\"/" -e "s/^aot_blu_role .*/aot_blu_role \"$role\"/" "$CFG"
			echo "STOCK-RUN $tag side=$side map=$map mission=$pop $(date -u +%T) cfg: $(grep -a -E '^aot_(popfile|team_start|blu_role) ' "$CFG" | tr -d '\r' | tr '\n' ' ')"
			timeout $((secs + 120)) bun tools/goal-lane-win.ts run "$SRVW" "$OW" "$tag" "$secs" "$PORT" "$map" \
				-aot_stockpop_test_mission "$pop" -aot_stockpop_test_robots "$robots" -aot_stockpop_test_tanks "$tanks" 2>&1
			c=$O/$tag.console.log
			echo "===== $tag side=$side map=$map mission=$pop"
			tr -d '\r' < "$c" 2>/dev/null | grep -a -E "\[STOCKTEST\]|\[AOT TRACE\] (robot_goal|aot_no_tank|aot_tank_(spawn|skip|cart|route|offtrack|deploy|health)|aot_objective|aot_wave_lost|mission_complete|side|map_mode)|AOT: |L .*error|Exception|\[SM\]|population|popfile" \
				| grep -a -v "STOCKTEST\] STATE" | cut -c1-500 | sed "s/^/SP $tag | /" | head -300
			tr -d '\r' < "$c" 2>/dev/null | grep -a "\[STOCKTEST\] STATE" | awk 'NR % 3 == 1' | cut -c1-400 | sed "s/^/SP $tag | /" | head -40
			errs=$(cat "$O/$tag-logs"/errors_*.log 2>/dev/null | tr -d '\r' | grep -a -c -v -E "log file session|^\s*$")
			cat "$O/$tag-logs"/*.log 2>/dev/null | tr -d '\r' | grep -a -E "AOT: |error|Error|Popfile" | cut -c1-300 | sed "s/^/SP $tag log | /" | head -80
			[ -f "$c" ] || echo "SP $tag | no console.log: the server did not start"
			res=$(tr -d '\r' < "$c" 2>/dev/null | grep -a "\[STOCKTEST\] RESULT" | tail -1 | sed 's/.*\[STOCKTEST\] RESULT //')
			verdict=FAIL
			if [ -n "$res" ] && echo "$res" | grep -q " pass=1 " && [ "${errs:-0}" = 0 ]; then verdict=PASS; passed=$((passed + 1)); fi
			[ -n "$res" ] || res="no RESULT line (server crashed or ran out of time; see $tag.console.log)"
			echo "STOCK-ROW $side $map $pop $verdict errors=${errs:-0} $res" | tee -a "$rows"
			k=$((k + 1))
		done
	done
done
[ $passed = $k ] && rc=0 || rc=1
exit $rc
