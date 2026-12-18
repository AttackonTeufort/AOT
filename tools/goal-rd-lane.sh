#!/bin/bash
# The in-game test of Robot Destruction (#71, aot/goal_rd.inc) on the build pool. Runs in the azrun container at /src
# (an AOT checkout) with TF2 staged at /src/target/tf2base (stage-vm.sh), like tools/mission-lane.sh:
#   RD_MAPS     comma list of rd_ maps (default rd_asteroid)
#   RD_MAX      the lowered win score of the second server of each map (default 40; 0: one server, the map's own)
#   RD_SECONDS  seconds of wave each server watches before it stops (default 600)
# Each map runs on two servers at once: one with the map's own win score, one with RD_MAX, so a short run sees a
# wave lost to the cores. Bots only (tests/aot_rd_test.sp), sv_lan 1, 127.0.0.1; nothing joins.
set -u
cd /src
T=/src/target; O=/src/dist/rd; rm -rf $O; mkdir -p $O
[ -x $T/tf2base/srcds_linux64 ] || { echo "RD-ERROR no staged TF2 in this lane"; exit 3; }
maps=${RD_MAPS:-rd_asteroid}; max=${RD_MAX:-40}; secs=${RD_SECONDS:-600}
(dpkg --add-architecture i386 && apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq lib32gcc-s1 lib32stdc++6 lib32z1 libcurl3t64-gnutls:i386 zip && mkdir -p /root/.steam/sdk32 && ln -sf $T/tf2base/bin/steamclient.so /root/.steam/sdk32/steamclient.so) > $O/apt.log 2>&1 || { echo "RD-ERROR 32-bit runtime install failed"; tail -5 $O/apt.log; exit 5; }
bun install --frozen-lockfile > $O/install.log 2>&1 || { tail -20 $O/install.log; exit 4; }
bun tools/ci.ts --out $O/ci > $O/ci.log 2>&1; circ=$?
tail -4 $O/ci.log
rel=$(ls -d $O/ci/aot-*/ 2>/dev/null | head -1); rel=${rel%/}
[ -n "$rel" ] || { echo "RD-ERROR the release did not build (ci rc=$circ)"; tail -40 $O/ci.log; exit 5; }
sed -i 's/^aot_team_start .*/aot_team_start "red"/' "$rel/cfg/sourcemod/aot.cfg"
SC=$(ls -d /src/tools/.sourcemod-ci/*/addons/sourcemod/scripting | head -1)
(cd /src/addons/sourcemod/scripting && $SC/spcomp tests/aot_rd_test.sp -E -i include -i $SC/include -o $O/aot_rd_test.smx) > $O/spcomp.log 2>&1 || { echo "RD-ERROR test plugin"; cat $O/spcomp.log; exit 6; }
echo "RD-RELEASE $rel ci-rc=$circ"

k=0; pids=()
IFS=, read -ra list <<< "$maps"
for map in "${list[@]}"; do
	sizes="0"; [ "$max" != 0 ] && sizes="0 $max"
	for m in $sizes; do
		S=$T/rd$k
		rm -rf $S && cp -al $T/tf2base $S
		rm -rf $S/tf/addons $S/tf/cfg && cp -a $T/tf2base/tf/addons $T/tf2base/tf/cfg $S/tf/
		cp -a --remove-destination "$rel/." $S/tf/
		cp $O/aot_rd_test.smx $S/tf/addons/sourcemod/plugins/
		echo "RD-START rd$k map=$map max=$m $(date -u +%T)"
		(cd $S && LD_LIBRARY_PATH="$S:$S/bin" timeout $((secs + 900)) ./srcds_linux -game tf -console -condebug -port $((27200 + k * 10)) \
			+ip 127.0.0.1 -aot_rd_test_max $m -aot_rd_test_seconds $secs +maxplayers 32 +sv_lan 1 +tf_allow_server_hibernation 0 \
			+map $map > $O/rd$k.out 2>&1; echo "RD-EXIT rd$k rc=$?" >> $O/rd$k.out) &
		pids+=($!); k=$((k + 1)); sleep 4
	done
done
wait "${pids[@]}"
pkill -9 srcds_linux 2>/dev/null
for i in $(seq 0 $((k - 1))); do
	S=$T/rd$i; c=$S/tf/console.log
	echo "===== rd$i $(grep -a RD-EXIT $O/rd$i.out)"
	grep -a -E "\[RDTEST\]|\[AOT TRACE\] (aot_rd|aot_objective|aot_wave_lost|aot_round_win|robot_goal|robot_marker)|AOT: |L .*error|SourceMod|Exception|\[SM\]" $c 2>/dev/null \
		| grep -a -v "aot_rd wave" | cut -c1-400 | sed "s/^/RD rd$i | /" | head -400
	grep -a "\[AOT TRACE\] aot_rd wave" $c 2>/dev/null | awk 'NR % 6 == 1' | cut -c1-300 | sed "s/^/RD rd$i | /" | head -80
	mkdir -p $O/rd$i-logs && cp $S/tf/addons/sourcemod/logs/*.log $O/rd$i-logs/ 2>/dev/null
	cat $O/rd$i-logs/*.log 2>/dev/null | grep -a -E "AOT: |error|Error" | cut -c1-300 | sed "s/^/RD rd$i log | /" | head -120
	[ -f $c ] || tail -30 $O/rd$i.out | sed "s/^/RD rd$i out | /"
done
for i in $(seq 0 $((k - 1))); do rm -rf $T/rd$i; done
echo "RD-END"
