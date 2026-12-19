#!/bin/bash
# The in-game test of Special Delivery (#71, aot/goal_sd.inc) on the build pool. Runs in the azrun container at /src
# (an AOT checkout) with TF2 staged at /src/target/tf2base (stage-vm.sh), like tools/mission-lane.sh:
#   SD_MAPS     comma list of sd_ maps (default sd_doomsday)
#   SD_STOPS    carriers RED's stand-in kills on the second server of each map (default 1; 0: one server, no stops)
#   SD_SECONDS  seconds of wave each server watches before it stops (default 600)
#   SD_MISSION  the mission every server runs (default TF2's mvm_mannhattan_advanced1; "random": AOT's pick)
# Each map runs on two servers at once: one where nobody stops the robots, so a short run sees a wave lost to the
# delivery, and one where RED's stand-in kills the first SD_STOPS carriers, so it sees the Australium dropped and
# sent home. Special Delivery has no score: the delivery is the whole objective. sd_ maps ship no navigation mesh,
# so AOT makes one first (aot_nav_generate) and loads the map again. Bots only (tests/aot_sd_test.sp), sv_lan 1,
# 127.0.0.1; nothing joins.
set -u
cd /src
T=/src/target; O=/src/dist/sd; rm -rf $O; mkdir -p $O
[ -x $T/tf2base/srcds_linux64 ] || { echo "SD-ERROR no staged TF2 in this lane"; exit 3; }
maps=${SD_MAPS:-sd_doomsday}; stops=${SD_STOPS:-1}; secs=${SD_SECONDS:-600}; mission=${SD_MISSION:-mvm_mannhattan_advanced1}
(dpkg --add-architecture i386 && apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq lib32gcc-s1 lib32stdc++6 lib32z1 libcurl3t64-gnutls:i386 zip && mkdir -p /root/.steam/sdk32 && ln -sf $T/tf2base/bin/steamclient.so /root/.steam/sdk32/steamclient.so) > $O/apt.log 2>&1 || { echo "SD-ERROR 32-bit runtime install failed"; tail -5 $O/apt.log; exit 5; }
bun install --frozen-lockfile > $O/install.log 2>&1 || { tail -20 $O/install.log; exit 4; }
bun tools/ci.ts --out $O/ci > $O/ci.log 2>&1; circ=$?
tail -12 $O/ci.log
rel=$(ls -d $O/ci/aot-*/ 2>/dev/null | head -1); rel=${rel%/}
[ -n "$rel" ] || { echo "SD-ERROR the release did not build (ci rc=$circ)"; tail -40 $O/ci.log; exit 5; }
sed -i 's/^aot_team_start .*/aot_team_start "red"/' "$rel/cfg/sourcemod/aot.cfg"
sed -i "s/^aot_default_mission .*/aot_default_mission \"$mission\"/" "$rel/cfg/sourcemod/aot.cfg"
SC=$(ls -d /src/tools/.sourcemod-ci/*/addons/sourcemod/scripting | head -1)
(cd /src/addons/sourcemod/scripting && $SC/spcomp tests/aot_sd_test.sp -E -i include -i $SC/include -o $O/aot_sd_test.smx) > $O/spcomp.log 2>&1 || { echo "SD-ERROR test plugin"; cat $O/spcomp.log; exit 6; }
echo "SD-RELEASE $rel ci-rc=$circ"

k=0; pids=()
IFS=, read -ra list <<< "$maps"
for map in "${list[@]}"; do
	runs="0"; [ "$stops" != 0 ] && runs="0 $stops"
	for s in $runs; do
		S=$T/sd$k
		rm -rf $S && cp -al $T/tf2base $S
		rm -rf $S/tf/addons $S/tf/cfg && cp -a $T/tf2base/tf/addons $T/tf2base/tf/cfg $S/tf/
		cp -a --remove-destination "$rel/." $S/tf/
		cp $O/aot_sd_test.smx $S/tf/addons/sourcemod/plugins/
		echo "SD-START sd$k map=$map stops=$s $(date -u +%T)"
		(cd $S && LD_LIBRARY_PATH="$S:$S/bin" timeout $((secs + 1500)) ./srcds_linux -game tf -console -condebug -port $((27200 + k * 10)) \
			+ip 127.0.0.1 -aot_sd_test_stops $s -aot_sd_test_seconds $secs +maxplayers 32 +sv_lan 1 +tf_allow_server_hibernation 0 \
			+map $map > $O/sd$k.out 2>&1; echo "SD-EXIT sd$k rc=$?" >> $O/sd$k.out) &
		pids+=($!); k=$((k + 1)); sleep 4
	done
done
wait "${pids[@]}"
pkill -9 srcds_linux 2>/dev/null
for i in $(seq 0 $((k - 1))); do
	S=$T/sd$i; c=$S/tf/console.log
	echo "===== sd$i $(grep -a SD-EXIT $O/sd$i.out)"
	grep -a -E "\[SDTEST\]|\[AOT TRACE\] (aot_sd|aot_objective|aot_wave_lost|aot_round_win|robot_goal|robot_marker)|AOT: |L .*error|SourceMod|Exception|\[SM\]" $c 2>/dev/null \
		| grep -a -v "aot_sd wave" | cut -c1-400 | sed "s/^/SD sd$i | /" | head -500
	grep -a "\[AOT TRACE\] aot_sd wave" $c 2>/dev/null | awk 'NR % 2 == 1' | cut -c1-300 | sed "s/^/SD sd$i | /" | head -120
	mkdir -p $O/sd$i-logs && cp $S/tf/addons/sourcemod/logs/*.log $O/sd$i-logs/ 2>/dev/null
	cat $O/sd$i-logs/*.log 2>/dev/null | grep -a -E "AOT: |error|Error" | cut -c1-300 | sed "s/^/SD sd$i log | /" | head -120
	[ -f $c ] || tail -30 $O/sd$i.out | sed "s/^/SD sd$i out | /"
done
for i in $(seq 0 $((k - 1))); do rm -rf $T/sd$i; done
echo "SD-END"
