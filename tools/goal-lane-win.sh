#!/bin/bash
# The in-game test of one mode's robot objective (#71, aot/goal_<mode>.inc, tests/aot_<mode>_test.sp) on a Windows
# test VM with the CI TF2 server (C:\tf2ds-ci, or $GOAL_SERVER / $RENOWN_CI_SERVER). The Windows twin of the Linux
# tools/goal-<mode>-lane.sh lanes; run it through azrun-win.sh, which puts the commit on a free aotwin VM:
#   bash azrun-win.sh AOT <sha> 'GOAL_MODE=sd GOAL_MAPS=sd_doomsday,sd_doomsday_event SD_STOPS=1 bash tools/goal-lane-win.sh'
# GOAL_MODE is rd, pd, sd, pass, arena, vsh or zi; GOAL_MAPS a comma list (default <MODE>_MAPS, then the Linux lane's
# default map). Every other <MODE>_<KNOB> variable (SD_STOPS, SD_SECONDS, PASS_MAX, PASS_STOPS, ...) reaches the test
# plugin as the launch option -aot_<mode>_test_<knob>, with the Linux lanes' defaults; <MODE>_MISSION goes into aot.cfg
# as aot_default_mission instead (SD default mvm_mannhattan_advanced1). Each map runs once with the mode's varied knob
# at 0 and once at its value (rd/pd/pass <MODE>_MAX, sd SD_STOPS, vsh VSH_LOSE; GOAL_VARY=<KNOB> for another mode; 0
# or unset: one run; vsh plays mvm_coaltown and zi watches 1200 s, on vsh_distillery,vsh_skirmish / zi_atoll,zi_woods),
# one server at a time, each with a hard limit of <MODE>_SECONDS + GOAL_GRACE (sd 1500, others 900) seconds.
# It builds aot.smx and the test plugin with both pinned SourceMod compilers (GOAL_CI=full: all of tools/ci.ts),
# waits for the server's CI-LOCK.txt like Renown's ci-tf2-tests, installs the release and the test plugin alone (every
# other plugin moved aside; GOAL_ALONE=0 keeps them), and puts the server's own files back at the end, also on failure
# or Ctrl-C (a cut-off run: bun tools/host-check.ts --server C:/tf2ds-ci --restore). Bots only: sv_lan 1, 127.0.0.1,
# nothing joins. Output: the same [<MODE>TEST] / [AOT TRACE] / AOT: / error lines as the Linux lanes, the full
# console logs in dist/goal-<mode>/goal-logs.zip, and a last line GOAL-END. Exit 0 when every run printed its RESULT.
case "$(head -1 "$0")" in *$'\r') exec bash -c "$(tr -d '\r' < "$0")" "$0" "$@" ;; esac # a CRLF checkout (Git's autocrlf): run it without the CRs
set -u
cd "$(dirname "$0")/.."
mode=${GOAL_MODE:-}; M=$(echo "$mode" | tr a-z A-Z)
vary=; vdef=0; sdef=600; grace=900; every=6; mdef=; mission=
case "$mode" in
	rd) vary=MAX; vdef=40; mdef=rd_asteroid ;;
	pd) vary=MAX; vdef=4; mdef=pd_watergate ;;
	pass) vary=MAX; vdef=2; sdef=900; mdef=pass_brickyard; : "${PASS_STOPS:=1}"; export PASS_STOPS ;;
	sd) vary=STOPS; vdef=1; grace=1500; every=2; mdef=sd_doomsday; mission=mvm_mannhattan_advanced1 ;;
	vsh) vary=LOSE; vdef=1; mdef=vsh_distillery,vsh_skirmish; mission=mvm_coaltown ;;
	zi) sdef=1200; mdef=zi_atoll,zi_woods ;;
	arena) ;;
	*) echo "GOAL-ERROR GOAL_MODE must be rd, pd, sd, pass, arena, vsh or zi (got '$mode')"; echo "GOAL-END mode=$mode rc=64"; exit 64 ;;
esac
vary=${GOAL_VARY:-$vary}; grace=${GOAL_GRACE:-$grace}
mapsvar=${M}_MAPS; maps=${GOAL_MAPS:-${!mapsvar:-$mdef}}
secvar=${M}_SECONDS; export "$secvar=${!secvar:-$sdef}"; secs=${!secvar}
if [ -n "$vary" ]; then vvar=${M}_$vary; export "$vvar=${!vvar:-$vdef}"; vval=${!vvar}; else vvar=; vval=0; fi
misvar=${M}_MISSION; mission=${!misvar:-$mission}
SRV=${GOAL_SERVER:-${RENOWN_CI_SERVER:-C:\\tf2ds-ci}}; SRVU=$(cygpath -u "$SRV"); SRVW=$(cygpath -m "$SRV")
LOCK=$SRVU/CI-LOCK.txt; PORT=${GOAL_PORT:-27235}
O=dist/goal-$mode; rm -rf "$O"; mkdir -p "$O"; OW=$(cygpath -m "$(pwd)/$O")
sha=$(git rev-parse --short HEAD 2>/dev/null)
[ -n "$maps" ] || { echo "GOAL-ERROR no maps: set GOAL_MAPS"; echo "GOAL-END mode=$mode rc=64"; exit 64; }
[ -f "addons/sourcemod/scripting/tests/aot_${mode}_test.sp" ] || { echo "GOAL-ERROR no tests/aot_${mode}_test.sp in $sha"; echo "GOAL-END mode=$mode rc=66"; exit 66; }
[ -f "$SRVU/srcds_win64.exe" ] || { echo "GOAL-ERROR no TF2 server (srcds_win64.exe) in $SRV"; echo "GOAL-END mode=$mode rc=3"; exit 3; }
# The knobs, as the test plugin's launch options: every exported <MODE>_<KNOB> but the maps and the mission.
knobs=()
for v in $(compgen -e | grep -E "^${M}_[A-Z0-9_]+$" | sort); do
	case "$v" in "$mapsvar"|"$misvar"|"$vvar") continue ;; esac
	knobs+=("-aot_${mode}_test_$(echo "${v#"${M}"_}" | tr A-Z a-z)" "${!v}")
done
echo "GOAL-START mode=$mode commit=$sha maps=$maps ${vvar:+$vvar=$vval }seconds=$secs grace=$grace mission=${mission:-aot.cfg} server=$SRV knobs=${knobs[*]} $(date -u +%T)"

mypid=$(cat /proc/$$/winpid 2>/dev/null || echo $$); locked=; installed=; rc=1; k=0; done_runs=0
cleanup() {
	trap - EXIT INT TERM HUP
	if [ -n "$installed" ]; then
		# Our own server only: the lock holder is us, so a srcds from this folder is ours.
		timeout 60 powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='srcds_win64.exe'\" | Where-Object { \$_.ExecutablePath -like '$SRVW/*'.Replace('/', '\\') } | ForEach-Object { taskkill /T /F /PID \$_.ProcessId | Out-Null }" 2>/dev/null
		sleep 3
		timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW" 2>&1 | sed 's/^/GOAL restore | /'
		[ -d "$SRVU/_aot_host_check_hold" ] && echo "GOAL-ERROR the server was not restored: run bun tools/host-check.ts --server $SRVW --restore"
	fi
	[ -n "$locked" ] && [ "$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')" = "$mypid" ] && rm -f "$LOCK"
	(cd "$O" && timeout 120 tar -a -c -f goal-logs.zip --exclude goal-logs.zip --exclude build --exclude ci ./* 2>/dev/null)
	echo "GOAL-END mode=$mode commit=$sha rc=$rc runs=$k results=$done_runs $(date -u +%T)"
	exit $rc
}
trap cleanup EXIT
trap 'rc=130; exit 130' INT TERM HUP

timeout 1800 bun install --frozen-lockfile > "$O/install.log" 2>&1 || echo "GOAL-WARN bun install: $(tail -2 "$O/install.log" | tr '\n' ' ')"
if [ "${GOAL_CI:-}" = full ]; then
	timeout 3600 bun tools/ci.ts --out "$O/ci" > "$O/ci.log" 2>&1; circ=$?; tail -12 "$O/ci.log"
	[ $circ = 0 ] || { echo "GOAL-ERROR tools/ci.ts rc=$circ"; tail -40 "$O/ci.log"; rc=5; exit 5; }
fi
timeout 1200 bun tools/goal-lane-win.ts build "$OW/build" "$mode" > "$O/build.log" 2>&1 || { echo "GOAL-ERROR build failed"; tail -60 "$O/build.log"; rc=5; exit 5; }
grep -a -E "compile|release|aot-" "$O/build.log" | tail -6
rel=$O/build/release
sed -i 's/^aot_team_start .*/aot_team_start "red"/' "$rel/cfg/sourcemod/aot.cfg"
[ -n "$mission" ] && sed -i "s/^aot_default_mission .*/aot_default_mission \"$mission\"/" "$rel/cfg/sourcemod/aot.cfg"

# The server's lock, as tools/ci-tf2-lock.ts in Renown takes it: our pid, a label, the time; a dead holder's is stale.
waited=0
until (set -C; printf '%s\n%s\n%s\n' "$mypid" "aot goal-lane-win $mode $sha" "$(date -u +%FT%TZ)" > "$LOCK") 2>/dev/null; do
	holder=$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')
	if [ -n "$holder" ] && ! tasklist //FI "PID eq $holder" //NH 2>/dev/null | grep -q " $holder "; then
		echo "GOAL the server lock of process $holder is stale; taking it over"; rm -f "$LOCK"; continue
	fi
	[ $waited -ge $((${GOAL_LOCK_WAIT:-90} * 60)) ] && { echo "GOAL-ERROR $SRV still locked by $holder ($(sed -n 2p "$LOCK" | tr -d '\r')) after ${GOAL_LOCK_WAIT:-90} min"; rc=3; exit 3; }
	[ $waited = 0 ] && echo "GOAL waiting for the server lock of process $holder ($(sed -n 2p "$LOCK" | tr -d '\r'))"
	sleep 30; waited=$((waited + 30))
done
locked=1
if tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH 2>/dev/null | grep -qi srcds_win64; then
	echo "GOAL-ERROR a TF2 server is already running on this VM"; tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH; rc=3; exit 3
fi
timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW/leftover" 2>&1 | sed 's/^/GOAL leftover | /'
installed=1
timeout 300 bun tools/goal-lane-win.ts install "$SRVW" "$(cygpath -m "$(pwd)/$rel")" "$OW/build/aot_${mode}_test.smx" 2>&1 | tee "$O/install-server.log" | cut -c1-600
grep -q '^installed ' "$O/install-server.log" || { echo "GOAL-ERROR install on the server failed"; rc=6; exit 6; }

IFS=, read -ra list <<< "$maps"
for map in "${list[@]}"; do
	runs=0; [ -n "$vvar" ] && [ "$vval" != 0 ] && runs="0 $vval"
	for v in $runs; do
		tag=$mode$k; opts=("${knobs[@]}"); [ -n "$vvar" ] && opts+=("-aot_${mode}_test_$(echo "$vary" | tr A-Z a-z)" "$v")
		echo "GOAL-RUN $tag map=$map ${vvar:+$vvar=$v} $(date -u +%T)"
		timeout $((secs + grace + 120)) bun tools/goal-lane-win.ts run "$SRVW" "$OW" "$tag" $((secs + grace)) "$PORT" "$map" "${opts[@]}" 2>&1
		c=$O/$tag.console.log
		echo "===== $tag map=$map ${vvar:+$vvar=$v}"
		tr -d '\r' < "$c" 2>/dev/null | grep -a -E "\[${M}TEST\]|\[AOT TRACE\] (aot_${mode}|aot_objective|aot_wave_lost|aot_round_win|robot_goal|robot_marker)|AOT: |L .*error|SourceMod|Exception|\[SM\]" \
			| grep -a -v "aot_${mode} wave" | cut -c1-400 | sed "s/^/$M $tag | /" | head -500
		tr -d '\r' < "$c" 2>/dev/null | grep -a "\[AOT TRACE\] aot_${mode} wave" | awk "NR % $every == 1" | cut -c1-300 | sed "s/^/$M $tag | /" | head -120
		cat "$O/$tag-logs"/*.log 2>/dev/null | tr -d '\r' | grep -a -E "AOT: |error|Error" | cut -c1-300 | sed "s/^/$M $tag log | /" | head -120
		[ -f "$c" ] || echo "$M $tag | no console.log: the server did not start"
		grep -a -q "\[${M}TEST\] RESULT" "$c" 2>/dev/null && done_runs=$((done_runs + 1))
		k=$((k + 1))
	done
done
[ $done_runs = $k ] && rc=0 || rc=1
exit $rc
