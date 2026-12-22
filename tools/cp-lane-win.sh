#!/bin/bash
# AOT's control point work in game (epic #90): the robots spread over every open point (#68) and the humans' slower
# captures without (#96) and with (#79) the lock behind a robot count, on a Windows test VM with the CI TF2 server (C:\tf2ds-ci, or $CP_SERVER / $RENOWN_CI_SERVER).
# Run it through azrun-win.sh, which puts the commit on a free aotwin VM:
#   bash azrun-win.sh AOT <sha> 'CP_MODE=spread bash tools/cp-lane-win.sh'
#   bash azrun-win.sh AOT <sha> 'CP_MODE=rules CP_MAPS=cp_dustbowl,cp_gravelpit bash tools/cp-lane-win.sh'
# CP_MODE     spread (#68: the humans on RED, the robots attack), rules (#96: the humans attack as BLU, AOT's default
#             aot_cp_* settings, no lock) or gate (#79: the same with the lock on, aot_cp_gate_share_max 0.6); default spread
# CP_MAPS     comma list (default spread: cp_steel,cp_degrootkeep,cp_yukon_final; rules and gate:
#             cp_dustbowl,cp_gravelpit,cp_badlands,cp_granary)
# CP_POP      the mission (aot_popfile; default mvm_decoy, TF2's normal Decoy)
# CP_WATCH    spread: seconds of waves watched at most (default 300)
# CP_SECONDS  hard limit of one server run (default 1500)
# Each map is one server run of tests/aot_cp_test.sp (see that plugin for what it plays and checks), with aot_team_start
# red (spread) or blu and aot_blu_role attack (rules, gate) in the installed aot.cfg. The build, the server lock, the install
# and the putting back are tools/goal-lane-win.ts's, as tools/blu-lane-win.sh uses them. Bots only: sv_lan 1, 127.0.0.1.
# Output: per run the [CPTEST] / [AOT TRACE] / AOT: / error lines, then one CP-ROW line per run, the console logs in
# dist/cp/cp-logs.zip, and a last line CP-END. Exit 0 when every run passed.
case "$(head -1 "$0")" in *$'\r') exec bash -c "$(tr -d '\r' < "$0")" "$0" "$@" ;; esac # a CRLF checkout (Git's autocrlf): run it without the CRs
set -u
cd "$(dirname "$0")/.."
mode=${CP_MODE:-spread}
case "$mode" in
	spread) maps=${CP_MAPS:-cp_steel,cp_degrootkeep,cp_yukon_final}; team=red ;;
	rules | gate) maps=${CP_MAPS:-cp_dustbowl,cp_gravelpit,cp_badlands,cp_granary}; team=blu ;;
	*) echo "CP-ERROR CP_MODE must be spread, rules or gate, not '$mode'"; echo "CP-END rc=64"; exit 64 ;;
esac
pop=${CP_POP:-mvm_decoy}; watch=${CP_WATCH:-300}; secs=${CP_SECONDS:-1500}
SRV=${CP_SERVER:-${RENOWN_CI_SERVER:-C:\\tf2ds-ci}}; SRVU=$(cygpath -u "$SRV"); SRVW=$(cygpath -m "$SRV")
LOCK=$SRVU/CI-LOCK.txt; PORT=${CP_PORT:-27235}
O=dist/cp; rm -rf "$O"; mkdir -p "$O"; OW=$(cygpath -m "$(pwd)/$O")
sha=$(git rev-parse --short HEAD 2>/dev/null)
for m in ${maps//,/ } $pop; do case "$m" in *[!a-zA-Z0-9_-]*) echo "CP-ERROR '$m' is not a map name"; echo "CP-END rc=64"; exit 64 ;; esac; done
case "$watch$secs" in *[!0-9]*) echo "CP-ERROR CP_WATCH and CP_SECONDS are whole seconds"; echo "CP-END rc=64"; exit 64 ;; esac
[ -f addons/sourcemod/scripting/tests/aot_cp_test.sp ] || { echo "CP-ERROR no tests/aot_cp_test.sp in $sha"; echo "CP-END rc=66"; exit 66; }
[ -f "$SRVU/srcds_win64.exe" ] || { echo "CP-ERROR no TF2 server (srcds_win64.exe) in $SRV"; echo "CP-END rc=3"; exit 3; }
echo "CP-START commit=$sha mode=$mode maps=$maps team=$team mission=$pop watch=$watch seconds=$secs server=$SRV $(date -u +%T)"

mypid=$(cat /proc/$$/winpid 2>/dev/null || echo $$); locked=; installed=; rc=1; k=0; passed=0
rows=$O/rows.txt; : > "$rows"
cleanup() {
	trap - EXIT INT TERM HUP
	if [ -n "$installed" ]; then
		# Our own server only: the lock holder is us, so a srcds from this folder is ours.
		timeout 60 powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='srcds_win64.exe'\" | Where-Object { \$_.ExecutablePath -like '$SRVW/*'.Replace('/', '\\') } | ForEach-Object { taskkill /T /F /PID \$_.ProcessId | Out-Null }" 2>/dev/null
		sleep 3
		timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW" 2>&1 | sed 's/^/CP restore | /'
		[ -d "$SRVU/_aot_host_check_hold" ] && echo "CP-ERROR the server was not restored: run bun tools/host-check.ts --server $SRVW --restore"
	fi
	[ -n "$locked" ] && [ "$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')" = "$mypid" ] && rm -f "$LOCK"
	(cd "$O" && timeout 120 tar -a -c -f cp-logs.zip --exclude cp-logs.zip --exclude build ./* 2>/dev/null)
	echo "===== CP table: map verdict details"
	cat "$rows"
	echo "CP-END commit=$sha mode=$mode rc=$rc runs=$k passed=$passed $(date -u +%T)"
	exit $rc
}
trap cleanup EXIT
trap 'rc=130; exit 130' INT TERM HUP

timeout 1800 bun install --frozen-lockfile --ignore-scripts >"$O/install.log" 2>&1 || echo "CP-WARN bun install: $(tail -2 "$O/install.log" | tr '\n' ' ')"
timeout 1200 bun tools/goal-lane-win.ts build "$OW/build" cp > "$O/build.log" 2>&1 || { echo "CP-ERROR build failed"; tail -60 "$O/build.log"; rc=5; exit 5; }
grep -a -E "compile|release|aot-" "$O/build.log" | tail -6
rel=$O/build/release

# The server's lock, as tools/ci-tf2-lock.ts in Renown takes it: our pid, a label, the time; a dead holder's is stale.
waited=0
until (set -C; printf '%s\n%s\n%s\n' "$mypid" "aot cp-lane-win $sha" "$(date -u +%FT%TZ)" > "$LOCK") 2>/dev/null; do
	holder=$(head -1 "$LOCK" 2>/dev/null | tr -d '\r')
	if [ -n "$holder" ] && ! tasklist //FI "PID eq $holder" //NH 2>/dev/null | grep -q " $holder "; then
		echo "CP the server lock of process $holder is stale; taking it over"; rm -f "$LOCK"; continue
	fi
	[ $waited -ge $((${CP_LOCK_WAIT:-90} * 60)) ] && { echo "CP-ERROR $SRV still locked by $holder ($(sed -n 2p "$LOCK" | tr -d '\r')) after ${CP_LOCK_WAIT:-90} min"; rc=3; exit 3; }
	[ $waited = 0 ] && echo "CP waiting for the server lock of process $holder ($(sed -n 2p "$LOCK" | tr -d '\r'))"
	sleep 30; waited=$((waited + 30))
done
locked=1
if tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH 2>/dev/null | grep -qi srcds_win64; then
	echo "CP-ERROR a TF2 server is already running on this VM"; tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH; rc=3; exit 3
fi
timeout 300 bun tools/goal-lane-win.ts restore "$SRVW" "$OW/leftover" 2>&1 | sed 's/^/CP leftover | /'
installed=1
timeout 300 bun tools/goal-lane-win.ts install "$SRVW" "$(cygpath -m "$(pwd)/$rel")" "$OW/build/aot_cp_test.smx" 2>&1 | tee "$O/install-server.log" | cut -c1-600
grep -q '^installed ' "$O/install-server.log" || { echo "CP-ERROR install on the server failed"; rc=6; exit 6; }
CFG=$SRVU/tf/cfg/sourcemod/aot.cfg
[ -f "$CFG" ] || { echo "CP-ERROR no aot.cfg on the server after the install"; rc=6; exit 6; }
# The installed aot.cfg (an installed file: the restore takes it off or puts the server's own back).
grep -q '^aot_popfile ' "$CFG" || { echo "CP-ERROR the installed aot.cfg has no aot_popfile line"; rc=6; exit 6; }
sed -i -e "s/^aot_popfile .*/aot_popfile \"$pop\"/" -e "s/^aot_team_start .*/aot_team_start \"$team\"/" -e 's/^aot_blu_role .*/aot_blu_role "attack"/' -e 's/^aot_mode .*/aot_mode "team"/' "$CFG"
# The lock behind a robot count is off by default (#96); the gate mode turns it on.
[ "$mode" = gate ] && sed -i 's/^aot_cp_gate_share_max .*/aot_cp_gate_share_max "0.6"/' "$CFG"
echo "CP cfg: $(grep -a -E '^aot_(popfile|team_start|blu_role|mode|cp_[a-z_]+) ' "$CFG" | tr -d '\r' | tr '\n' ' ')"

IFS=, read -ra maplist <<< "$maps"
for map in "${maplist[@]}"; do
	tag=cp$k
	echo "CP-RUN $tag map=$map $(date -u +%T)"
	timeout $((secs + 120)) bun tools/goal-lane-win.ts run "$SRVW" "$OW" "$tag" "$secs" "$PORT" "$map" -aot_cp_test_mode "$mode" -aot_cp_test_watch "$watch" -aot_cp_test_seconds "$((secs - 60))" 2>&1
	c=$O/$tag.console.log
	echo "===== $tag map=$map"
	tr -d '\r' < "$c" 2>/dev/null | grep -a -E "\[CPTEST\]|\[AOT TRACE\] (cp_gate|cp_hold|cp_release|cp_cap_time|cp_capper|cp_decay|robot_spread|map_mode|side)|AOT: |L .*error|Exception|\[SM\]" \
		| sed -E 's/^L [0-9/]+ - [0-9:]+: //' | awk '!seen[$0]++' | cut -c1-500 | sed "s/^/CP $tag | /" | head -300
	errs=$(cat "$O/$tag-logs"/errors_*.log 2>/dev/null | tr -d '\r' | grep -a -c -v -E "log file session|^\s*$")
	cat "$O/$tag-logs"/errors_*.log 2>/dev/null | tr -d '\r' | grep -a -v -E "log file session|^\s*$" | cut -c1-300 | sed "s/^/CP $tag error | /" | head -40
	[ -f "$c" ] || echo "CP $tag | no console.log: the server did not start"
	res=$(tr -d '\r' < "$c" 2>/dev/null | grep -a "\[CPTEST\] RESULT" | tail -1 | sed 's/.*\[CPTEST\] RESULT //')
	verdict=FAIL
	if [ -n "$res" ] && echo "$res" | grep -q " pass=1 " && [ "${errs:-0}" = 0 ]; then verdict=PASS; passed=$((passed + 1)); fi
	[ -n "$res" ] || res="no RESULT line (server crashed or ran out of time; see $tag.console.log)"
	echo "CP-ROW $map $verdict errors=${errs:-0} $res" | tee -a "$rows"
	k=$((k + 1))
done
[ $passed = $k ] && rc=0 || rc=1
exit $rc
