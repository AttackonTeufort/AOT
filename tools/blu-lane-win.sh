#!/bin/bash
# The humans attacking as BLU (epic #91: the announcer #75, BLU keeps its place #76, the robots defend ahead of BLU #77,
# BLU's gates #78) in game, on a Windows test VM with the CI TF2 server (C:\tf2ds-ci, or $BLU_SERVER / $RENOWN_CI_SERVER).
# Run it through azrun-win.sh, which puts the commit on a free aotwin VM:
#   bash azrun-win.sh AOT <sha> 'BLU_MAPS=pl_upward,pl_badwater,cp_gravelpit bash tools/blu-lane-win.sh'
# BLU_MAPS     comma list (default pl_upward,pl_badwater,cp_gravelpit)
# BLU_POP      the mission (aot_popfile; default mvm_decoy, TF2's normal Decoy: a wave 1 the stand-ins can clear in time)
# BLU_WATCH    seconds of wave 1 the robots play alone before the stand-ins win it (default 45)
# BLU_SECONDS  hard limit of one server run (default 1500)
# Each map is one server run of tests/aot_blu_test.sp (see that plugin for what it plays and checks) with aot_team_start
# blu and aot_blu_role attack in the installed aot.cfg. The build, the server lock, the install and the putting back are
# tools/goal-lane-win.ts's, as tools/goal-lane-win.sh uses them. Bots only: sv_lan 1, 127.0.0.1, nothing joins.
# Output: per run the [BLUTEST] / [AOT TRACE] / AOT: / error lines, then one BLU-ROW line per run, the console logs in
# dist/blu/blu-logs.zip, and a last line BLU-END. Exit 0 when every run passed.
case "$(head -1 "$0")" in *$'\r') exec bash -c "$(tr -d '\r' < "$0")" "$0" "$@" ;; esac # a CRLF checkout (Git's autocrlf): run it without the CRs
set -u
cd "$(dirname "$0")/.."
maps=${BLU_MAPS:-pl_upward,pl_badwater,cp_gravelpit}
pop=${BLU_POP:-mvm_decoy}; watch=${BLU_WATCH:-45}; secs=${BLU_SECONDS:-1500}
SRV=${BLU_SERVER:-${RENOWN_CI_SERVER:-C:\\tf2ds-ci}}; SRVU=$(cygpath -u "$SRV"); SRVW=$(cygpath -m "$SRV")
LOCK=$SRVU/CI-LOCK.txt; PORT=${BLU_PORT:-27235}
O=dist/blu; rm -rf "$O"; mkdir -p "$O"; OW=$(cygpath -m "$(pwd)/$O")
sha=$(git rev-parse --short HEAD 2>/dev/null)
for m in ${maps//,/ } $pop; do case "$m" in *[!a-zA-Z0-9_-]*) echo "BLU-ERROR '$m' is not a map name"; echo "BLU-END rc=64"; exit 64 ;; esac; done
[ -f addons/sourcemod/scripting/tests/aot_blu_test.sp ] || { echo "BLU-ERROR no tests/aot_blu_test.sp in $sha"; echo "BLU-END rc=66"; exit 66; }
[ -f "$SRVU/srcds_win64.exe" ] || { echo "BLU-ERROR no TF2 server (srcds_win64.exe) in $SRV"; echo "BLU-END rc=3"; exit 3; }
echo "BLU-START commit=$sha maps=$maps mission=$pop watch=$watch seconds=$secs server=$SRV $(date -u +%T)"

mypid=$(cat /proc/$$/winpid 2>/dev/null || echo $$); locked=; installed=; rc=1; k=0; passed=0
rows=$O/rows.txt; : > "$rows"
cleanup() {
	trap - EXIT INT TERM HUP
	if [ -n "$installed" ]; then
		# Our own server only: the lock holder is us, so a srcds from this folder is ours.
		timeout 60 powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='srcds_win64.exe'\" | Where-Object { \$_.ExecutablePath -like '$SRVW/*'.Replace('/', '\\') } | ForEach-Object { taskkill /T /F /PID \$_.ProcessId | Out-Null }" 2>/dev/null
		sleep 3
		timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW" 2>&1 | sed 's/^/BLU restore | /'
		[ -d "$SRVU/_aot_host_check_hold" ] && echo "BLU-ERROR the server was not restored: run bun tools/host-check.ts --server $SRVW --restore"
	fi
	[ -n "$locked" ] && [ "$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')" = "$mypid" ] && rm -f "$LOCK"
	(cd "$O" && timeout 120 tar -a -c -f blu-logs.zip --exclude blu-logs.zip --exclude build ./* 2>/dev/null)
	echo "===== BLU table: map verdict details"
	cat "$rows"
	echo "BLU-END commit=$sha rc=$rc runs=$k passed=$passed $(date -u +%T)"
	exit $rc
}
trap cleanup EXIT
trap 'rc=130; exit 130' INT TERM HUP

timeout 1800 bun install --frozen-lockfile --ignore-scripts >"$O/install.log" 2>&1 || echo "BLU-WARN bun install: $(tail -2 "$O/install.log" | tr '\n' ' ')"
timeout 1200 bun tools/goal-lane-win.ts build "$OW/build" blu > "$O/build.log" 2>&1 || { echo "BLU-ERROR build failed"; tail -60 "$O/build.log"; rc=5; exit 5; }
grep -a -E "compile|release|aot-" "$O/build.log" | tail -6
rel=$O/build/release

# The server's lock, as tools/ci-tf2-lock.ts in Renown takes it: our pid, a label, the time; a dead holder's is stale.
waited=0
until (set -C; printf '%s\n%s\n%s\n' "$mypid" "aot blu-lane-win $sha" "$(date -u +%FT%TZ)" > "$LOCK") 2>/dev/null; do
	holder=$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')
	if [ -n "$holder" ] && ! tasklist //FI "PID eq $holder" //NH 2>/dev/null | grep -q " $holder "; then
		echo "BLU the server lock of process $holder is stale; taking it over"; rm -f "$LOCK"; continue
	fi
	[ $waited -ge $((${BLU_LOCK_WAIT:-90} * 60)) ] && { echo "BLU-ERROR $SRV still locked by $holder ($(sed -n 2p "$LOCK" | tr -d '\r')) after ${BLU_LOCK_WAIT:-90} min"; rc=3; exit 3; }
	[ $waited = 0 ] && echo "BLU waiting for the server lock of process $holder ($(sed -n 2p "$LOCK" | tr -d '\r'))"
	sleep 30; waited=$((waited + 30))
done
locked=1
if tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH 2>/dev/null | grep -qi srcds_win64; then
	echo "BLU-ERROR a TF2 server is already running on this VM"; tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH; rc=3; exit 3
fi
timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW/leftover" 2>&1 | sed 's/^/BLU leftover | /'
installed=1
timeout 300 bun tools/goal-lane-win.ts install "$SRVW" "$(cygpath -m "$(pwd)/$rel")" "$OW/build/aot_blu_test.smx" 2>&1 | tee "$O/install-server.log" | cut -c1-600
grep -q '^installed ' "$O/install-server.log" || { echo "BLU-ERROR install on the server failed"; rc=6; exit 6; }
CFG=$SRVU/tf/cfg/sourcemod/aot.cfg
[ -f "$CFG" ] || { echo "BLU-ERROR no aot.cfg on the server after the install"; rc=6; exit 6; }
# The installed aot.cfg (an installed file: the restore takes it off or puts the server's own back).
grep -q '^aot_popfile ' "$CFG" || { echo "BLU-ERROR the installed aot.cfg has no aot_popfile line"; rc=6; exit 6; }
sed -i -e "s/^aot_popfile .*/aot_popfile \"$pop\"/" -e 's/^aot_team_start .*/aot_team_start "blu"/' -e 's/^aot_blu_role .*/aot_blu_role "attack"/' "$CFG"
echo "BLU cfg: $(grep -a -E '^aot_(popfile|team_start|blu_role|mode) ' "$CFG" | tr -d '\r' | tr '\n' ' ')"

IFS=, read -ra maplist <<< "$maps"
for map in "${maplist[@]}"; do
	tag=blu$k
	echo "BLU-RUN $tag map=$map $(date -u +%T)"
	timeout $((secs + 120)) bun tools/goal-lane-win.ts run "$SRVW" "$OW" "$tag" "$secs" "$PORT" "$map" -aot_blu_test_watch "$watch" 2>&1
	c=$O/$tag.console.log
	echo "===== $tag map=$map"
	tr -d '\r' < "$c" 2>/dev/null | grep -a -E "\[BLUTEST\]|\[AOT TRACE\] (aot_blu_gates|aot_setup_gates|defend_spawn_wave|defend_spawn_areas|blu_respawn_wave|aot_announcer|aot_attack_won|side|map_mode)|AOT: |L .*error|Exception|\[SM\]" \
		| grep -a -v -E "BLUTEST\] audio|line=all_dead victim=" | sed -E 's/^L [0-9/]+ - [0-9:]+: //' | awk '!seen[$0]++' | cut -c1-500 | sed "s/^/BLU $tag | /" | head -300
	echo "BLU $tag | all-dead lines AOT kept from the humans (a robot died with fewer than 2 others alive): $(tr -d '\r' < "$c" 2>/dev/null | grep -a -c "line=all_dead victim=")"
	tr -d '\r' < "$c" 2>/dev/null | grep -a "\[BLUTEST\] audio" | sort | uniq -c | sort -rn | cut -c1-200 | sed "s/^/BLU $tag audio | /" | head -60
	tr -d '\r' < "$c" 2>/dev/null | grep -a "\[AOT TRACE\] defend_spawn client" | head -12 | cut -c1-300 | sed "s/^/BLU $tag | /"
	errs=$(cat "$O/$tag-logs"/errors_*.log 2>/dev/null | tr -d '\r' | grep -a -c -v -E "log file session|^\s*$")
	cat "$O/$tag-logs"/errors_*.log 2>/dev/null | tr -d '\r' | grep -a -v -E "log file session|^\s*$" | cut -c1-300 | sed "s/^/BLU $tag error | /" | head -40
	[ -f "$c" ] || echo "BLU $tag | no console.log: the server did not start"
	res=$(tr -d '\r' < "$c" 2>/dev/null | grep -a "\[BLUTEST\] RESULT" | tail -1 | sed 's/.*\[BLUTEST\] RESULT //')
	verdict=FAIL
	if [ -n "$res" ] && echo "$res" | grep -q " pass=1 " && [ "${errs:-0}" = 0 ]; then verdict=PASS; passed=$((passed + 1)); fi
	[ -n "$res" ] || res="no RESULT line (server crashed or ran out of time; see $tag.console.log)"
	echo "BLU-ROW $map $verdict errors=${errs:-0} $res" | tee -a "$rows"
	k=$((k + 1))
done
[ $passed = $k ] && rc=0 || rc=1
exit $rc
