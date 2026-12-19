#!/bin/bash
# The in-game test of PASS Time (#71, aot/goal_pass.inc) on the build pool. Runs in the azrun container at /src
# (an AOT checkout) with TF2 staged at /src/target/tf2base (stage-vm.sh), like tools/mission-lane.sh:
#   PASS_MAPS     comma list of pass_ maps (default pass_brickyard)
#   PASS_MAX      the lowered win score of the second server of each map (default 2; 0: one server, the map's own)
#   PASS_SECONDS  seconds of wave each server watches before it stops (default 900)
#   PASS_STOPS    robot carriers the stand-in kills on each server, to see them stopped (default 1)
# Each map runs on two servers at once: one with the map's own win score, one with PASS_MAX, so a short run sees a
# wave lost to the robots' goals. Bots only (tests/aot_pass_test.sp), sv_lan 1, 127.0.0.1; nothing joins.
set -u
cd /src
T=/src/target; O=/src/dist/pass; rm -rf $O; mkdir -p $O
[ -x $T/tf2base/srcds_linux64 ] || { echo "PASS-ERROR no staged TF2 in this lane"; exit 3; }
maps=${PASS_MAPS:-pass_brickyard}; max=${PASS_MAX:-2}; secs=${PASS_SECONDS:-900}; stops=${PASS_STOPS:-1}
(dpkg --add-architecture i386 && apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq lib32gcc-s1 lib32stdc++6 lib32z1 libcurl3t64-gnutls:i386 zip && mkdir -p /root/.steam/sdk32 && ln -sf $T/tf2base/bin/steamclient.so /root/.steam/sdk32/steamclient.so) > $O/apt.log 2>&1 || { echo "PASS-ERROR 32-bit runtime install failed"; tail -5 $O/apt.log; exit 5; }
bun install --frozen-lockfile > $O/install.log 2>&1 || { tail -20 $O/install.log; exit 4; }
bun tools/ci.ts --out $O/ci > $O/ci.log 2>&1; circ=$?
tail -4 $O/ci.log
rel=$(ls -d $O/ci/aot-*/ 2>/dev/null | head -1); rel=${rel%/}
[ -n "$rel" ] || { echo "PASS-ERROR the release did not build (ci rc=$circ)"; tail -40 $O/ci.log; exit 5; }
sed -i 's/^aot_team_start .*/aot_team_start "red"/' "$rel/cfg/sourcemod/aot.cfg"
SC=$(ls -d /src/tools/.sourcemod-ci/*/addons/sourcemod/scripting | head -1)
(cd /src/addons/sourcemod/scripting && $SC/spcomp tests/aot_pass_test.sp -E -i include -i $SC/include -o $O/aot_pass_test.smx) > $O/spcomp.log 2>&1 || { echo "PASS-ERROR test plugin"; cat $O/spcomp.log; exit 6; }
echo "PASS-RELEASE $rel ci-rc=$circ"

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
	grep -a -E "\[PASSTEST\]|\[AOT TRACE\] (aot_pass|aot_objective|aot_wave_lost|aot_round_win|robot_goal|robot_marker)|AOT: |L .*error|SourceMod|Exception|\[SM\]" $c 2>/dev/null \
		| grep -a -v "aot_pass wave=" | cut -c1-400 | sed "s/^/PASS pass$i | /" | head -500
	grep -a "\[AOT TRACE\] aot_pass wave=" $c 2>/dev/null | awk 'NR % 6 == 1' | cut -c1-300 | sed "s/^/PASS pass$i | /" | head -80
	mkdir -p $O/pass$i-logs && cp $S/tf/addons/sourcemod/logs/*.log $O/pass$i-logs/ 2>/dev/null
	cat $O/pass$i-logs/*.log 2>/dev/null | grep -a -E "AOT: |error|Error" | cut -c1-300 | sed "s/^/PASS pass$i log | /" | head -120
	[ -f $c ] || tail -30 $O/pass$i.out | sed "s/^/PASS pass$i out | /"
done
for i in $(seq 0 $((k - 1))); do rm -rf $T/pass$i; done
echo "PASS-END"
