#!/bin/bash
# The in-game test of PASS Time (#71, aot/goal_pass.inc). Two places it runs:
#   - the Linux build pool (azrun): in the container at /src with TF2 staged at /src/target/tf2base (stage-vm.sh),
#     like tools/mission-lane.sh; each map runs on two servers at once.
#   - a Windows CI server (azrun-win.sh, RENOWN_CI_SERVER set, e.g. C:\tf2ds-ci): one server at a time on that
#     install. Every file the run adds, overwrites or moves aside is held in <server>/_aot_pass_hold and put back
#     at the end (also after a cut-off run, at the start of the next one); the run checks the server is as it was.
#   PASS_MAPS     comma list of pass_ maps (default pass_brickyard)
#   PASS_MAX      the lowered win score of the second server of each map (default 2; 0: one server, the map's own)
#   PASS_SECONDS  seconds of wave each server watches before it stops (default 900)
#   PASS_STOPS    robot carriers the stand-in kills on each server, to see them stopped (default 1)
# Bots only (tests/aot_pass_test.sp), sv_lan 1, 127.0.0.1; nothing joins.
set -u
maps=${PASS_MAPS:-pass_brickyard}; max=${PASS_MAX:-2}; secs=${PASS_SECONDS:-900}; stops=${PASS_STOPS:-1}
FILTER="\[PASSTEST\]|\[AOT TRACE\] (aot_pass|aot_objective|aot_wave_lost|aot_round_win|robot_goal|robot_marker)|AOT: |L .*error|SourceMod|Exception|\[SM\]"

# Prints what one server's console and SourceMod logs say about the run.
report() { # <label> <console.log> <logs folder>
	grep -a -E "$FILTER" "$2" 2>/dev/null | grep -a -v "aot_pass wave=" | cut -c1-400 | sed "s/^/PASS $1 | /" | head -500
	grep -a "\[AOT TRACE\] aot_pass wave=" "$2" 2>/dev/null | awk 'NR % 6 == 1' | cut -c1-300 | sed "s/^/PASS $1 | /" | head -80
	cat "$3"/*.log 2>/dev/null | grep -a -E "AOT: |error|Error" | cut -c1-300 | sed "s/^/PASS $1 log | /" | head -120
}

# Builds the release (full ci.ts) and the test plugin into $O; sets $rel.
build() { # [bun install flags]
	bun install --frozen-lockfile "$@" > $O/install.log 2>&1 || { tail -20 $O/install.log; exit 4; }
	bun tools/ci.ts --out $O/ci > $O/ci.log 2>&1; circ=$?
	tail -4 $O/ci.log
	rel=$(ls -d $O/ci/aot-*/ 2>/dev/null | head -1); rel=${rel%/}
	[ -n "$rel" ] || { echo "PASS-ERROR the release did not build (ci rc=$circ)"; tail -40 $O/ci.log; exit 5; }
	sed -i 's/^aot_team_start .*/aot_team_start "red"/' "$rel/cfg/sourcemod/aot.cfg"
	SC=$(ls -d tools/.sourcemod-ci/*/addons/sourcemod/scripting | head -1)
	for sp in spcomp64.exe spcomp.exe spcomp; do [ -f $SC/$sp ] && break; done
	(cd addons/sourcemod/scripting && ../../../$SC/$sp tests/aot_pass_test.sp -E -i include -i ../../../$SC/include -o $O/aot_pass_test.smx) > $O/spcomp.log 2>&1 || { echo "PASS-ERROR test plugin"; cat $O/spcomp.log; exit 6; }
	echo "PASS-RELEASE $rel ci-rc=$circ"
}

listed() { (cd $TF && find maps cfg addons "$@" 2>/dev/null) | sort; }

# Puts the Windows server back from the hold folder and checks nothing the run did is left.
restore() {
	taskkill //F //IM srcds_win64.exe > /dev/null 2>&1
	[ -f $H/before.txt ] || { rm -rf $H; return 0; }
	comm -13 $H/before.txt <(listed -type f) | while IFS= read -r f; do rm -f "$TF/$f"; done
	for part in over aside; do
		[ -d $H/$part ] && (cd $H/$part && find . -type f | sed 's|^\./||') | while IFS= read -r f; do
			mkdir -p "$TF/$(dirname "$f")" && cp -p "$H/$part/$f" "$TF/$f"
		done
	done
	comm -13 $H/dirs.txt <(listed -type d) | sort -r | while IFS= read -r d; do rmdir "$TF/$d" 2> /dev/null; done
	if [ -f $H/console.log ]; then cp -p $H/console.log $TF/console.log; else rm -f $TF/console.log; fi
	if diff -q $H/before.txt <(listed -type f) > /dev/null && diff -q $H/dirs.txt <(listed -type d) > /dev/null; then
		echo "PASS-RESTORED the server's files are as they were"; rm -rf $H
	else
		echo "PASS-ERROR the server's files differ from before the run; the hold folder $H is kept"
	fi
}

if [ -n "${RENOWN_CI_SERVER:-}" ]; then
	cd "$(dirname "$0")/.."
	S=$(cygpath -u "$RENOWN_CI_SERVER"); WS=$(cygpath -w "$S"); TF=$S/tf; H=$S/_aot_pass_hold; O=$PWD/dist/pass
	[ -f $S/srcds_win64.exe ] || { echo "PASS-ERROR no srcds_win64.exe in $S"; exit 3; }
	tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH | grep -qi srcds_win64 && { echo "PASS-ERROR a TF2 server is running in $S"; exit 3; }
	rm -rf $O; mkdir -p $O
	[ -d $H ] && { echo "PASS-NOTE a cut-off run left $H; putting it back first"; restore; [ -d $H ] && exit 3; }
	build --ignore-scripts # its prepare script (git hooks) does not parse in Windows bun
	trap restore EXIT
	mkdir -p $H/over $H/aside; listed -type f > $H/before.txt; listed -type d > $H/dirs.txt
	[ -f $TF/console.log ] && cp -p $TF/console.log $H/console.log
	# Folders the server writes to while it runs are held whole, so files it changes come back as they were.
	for d in cfg addons/sourcemod/logs addons/sourcemod/data addons/sourcemod/configs; do
		[ -d $TF/$d ] && mkdir -p "$H/over/$(dirname $d)" && cp -a $TF/$d "$H/over/$(dirname $d)/"
	done
	P=addons/sourcemod/plugins; mkdir -p $H/aside/$P
	for p in $TF/$P/*.smx; do [ -f "$p" ] && mv "$p" $H/aside/$P/; done
	(cd "$rel" && find . -type f | sed 's|^\./||'; echo $P/aot_pass_test.smx) | while IFS= read -r f; do
		[ -f "$TF/$f" ] && mkdir -p "$H/over/$(dirname "$f")" && cp -p "$TF/$f" "$H/over/$f"
	done
	cp -a "$rel/." $TF/ && cp $O/aot_pass_test.smx $TF/$P/
	k=0
	IFS=, read -ra list <<< "$maps"
	for map in "${list[@]}"; do
		sizes="0"; [ "$max" != 0 ] && sizes="$max 0"
		for m in $sizes; do
			rm -f $TF/console.log; touch $H/stamp
			echo "PASS-START pass$k map=$map max=$m $(date -u +%T)"
			powershell.exe -NoProfile -Command "Start-Process -FilePath '$WS\\srcds_win64.exe' -WorkingDirectory '$WS' -WindowStyle Minimized -ArgumentList '-game tf -console -condebug -port 27215 +ip 127.0.0.1 -aot_pass_test_max $m -aot_pass_test_seconds $secs -aot_pass_test_stops $stops +maxplayers 32 +sv_lan 1 +tf_allow_server_hibernation 0 +map $map'"
			start=$(date +%s); sleep 20
			while tasklist //FI "IMAGENAME eq srcds_win64.exe" //NH | grep -qi srcds_win64; do
				[ $(($(date +%s) - start)) -ge $((secs + 900)) ] && { echo "PASS-TIMEOUT pass$k"; taskkill //F //IM srcds_win64.exe > /dev/null 2>&1; break; }
				sleep 15
			done
			echo "===== pass$k PASS-EXIT after $(($(date +%s) - start)) s"
			cp $TF/console.log $O/pass$k-console.log 2> /dev/null
			mkdir -p $O/pass$k-logs && find $TF/addons/sourcemod/logs -name '*.log' -newer $H/stamp -exec cp {} $O/pass$k-logs/ \;
			report pass$k $O/pass$k-console.log $O/pass$k-logs
			k=$((k + 1))
		done
	done
	restore; trap - EXIT
	echo "PASS-END"
	exit 0
fi

cd /src
T=/src/target; O=/src/dist/pass; rm -rf $O; mkdir -p $O
[ -x $T/tf2base/srcds_linux64 ] || { echo "PASS-ERROR no staged TF2 in this lane"; exit 3; }
(dpkg --add-architecture i386 && apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq lib32gcc-s1 lib32stdc++6 lib32z1 libcurl3t64-gnutls:i386 zip && mkdir -p /root/.steam/sdk32 && ln -sf $T/tf2base/bin/steamclient.so /root/.steam/sdk32/steamclient.so) > $O/apt.log 2>&1 || { echo "PASS-ERROR 32-bit runtime install failed"; tail -5 $O/apt.log; exit 5; }
build

k=0; pids=()
IFS=, read -ra list <<< "$maps"
for map in "${list[@]}"; do
	sizes="0"; [ "$max" != 0 ] && sizes="0 $max"
	for m in $sizes; do
		S=$T/pass$k
		rm -rf $S && cp -al $T/tf2base $S
		rm -rf $S/tf/addons $S/tf/cfg && cp -a $T/tf2base/tf/addons $T/tf2base/tf/cfg $S/tf/
		cp -a --remove-destination "$rel/." $S/tf/
		cp $O/aot_pass_test.smx $S/tf/addons/sourcemod/plugins/
		echo "PASS-START pass$k map=$map max=$m $(date -u +%T)"
		(cd $S && LD_LIBRARY_PATH="$S:$S/bin" timeout $((secs + 900)) ./srcds_linux -game tf -console -condebug -port $((27200 + k * 10)) \
			+ip 127.0.0.1 -aot_pass_test_max $m -aot_pass_test_seconds $secs -aot_pass_test_stops $stops +maxplayers 32 +sv_lan 1 \
			+tf_allow_server_hibernation 0 +map $map > $O/pass$k.out 2>&1; echo "PASS-EXIT pass$k rc=$?" >> $O/pass$k.out) &
		pids+=($!); k=$((k + 1)); sleep 4
	done
done
wait "${pids[@]}"
pkill -9 srcds_linux 2>/dev/null
for i in $(seq 0 $((k - 1))); do
	S=$T/pass$i; c=$S/tf/console.log
	echo "===== pass$i $(grep -a PASS-EXIT $O/pass$i.out)"
	mkdir -p $O/pass$i-logs && cp $S/tf/addons/sourcemod/logs/*.log $O/pass$i-logs/ 2>/dev/null
	report pass$i $c $O/pass$i-logs
	[ -f $c ] || tail -30 $O/pass$i.out | sed "s/^/PASS pass$i out | /"
done
for i in $(seq 0 $((k - 1))); do rm -rf $T/pass$i; done
echo "PASS-END"
