#!/bin/bash
# One pool lane of the in-game check of every mission on every map. Runs in the azrun container at /src (an AOT
# checkout), from the all-maps lane script, with what a mission run adds:
#   AM_MAPS     comma list of maps;  AM_INST  servers at once in this lane;  AM_TAG  lane label for the report
#   AM_MISSION  every map runs this mission instead of its own (host-check --mission)
#   AM_DEFAULT_MISSION  aot_default_mission for the lane, e.g. random (host-check --default-mission)
#   AM_SIDE     red, blu or random: the release's aot_team_start for this lane
#   AM_BLU_ROLE attack or defend: the release's aot_blu_role (defend: with humans on BLU every map loads reversed)
#   AM_SWEEP    1: after each map's check, load every mission of the catalogue the map offers (host-check --sweep);
#               a comma list: only these missions. Empty or 0: no sweep.
#   AM_OVERLAY  a tar laid out like tf/ (addons/, cfg/), unpacked over each server: another server's own extensions and
#               settings, such as Rafmod's (sigsegv-mvm), which a stock server does not have. Checked first: only plain
#               files and folders inside tf/, no links; anything else stops the lane before a server starts
#   AM_PLUGINS  1: the overlay's plugins stay loaded beside AOT (host-check --with-plugins)
# Needs /src/target/tf2base, staged by stage-vm.sh. Bots only, sv_lan 1, 127.0.0.1; nothing joins.
# Every lane's output goes to tools/mission-collect.ts, which makes the table of missions x maps.
set -u
cd /src
T=/src/target; O=/src/dist/am; rm -rf $O; mkdir -p $O
[ -x $T/tf2base/srcds_linux64 ] || { echo "AM-ERROR no staged TF2 in this lane"; exit 3; }
[ "${AM_INST:-0}" -ge 1 ] || { echo "AM-ERROR AM_INST is the number of servers, 1 or more"; exit 2; }
# Only the values the release knows: each one goes into aot.cfg as it is.
case "${AM_SIDE:-}" in "" | red | blu | random) ;; *) echo "AM-ERROR AM_SIDE is red, blu or random, not '$AM_SIDE'"; exit 2 ;; esac
case "${AM_BLU_ROLE:-}" in "" | attack | defend) ;; *) echo "AM-ERROR AM_BLU_ROLE is attack or defend, not '$AM_BLU_ROLE'"; exit 2 ;; esac
# The overlay is read before anything of it is unpacked: only plain files and folders, each inside tf/ (no absolute
# path, no ".."), so it cannot write outside the server or leave a link that points out of it.
if [ -n "${AM_OVERLAY:-}" ]; then
	[ -f "$AM_OVERLAY" ] || { echo "AM-ERROR no overlay $AM_OVERLAY"; exit 2; }
	entries=$(tar -tvf "$AM_OVERLAY") || { echo "AM-ERROR overlay $AM_OVERLAY is not a readable tar"; exit 2; }
	odd=$(printf '%s\n' "$entries" | grep -v '^[-d]' | head -3)
	[ -z "$odd" ] || { echo "AM-ERROR overlay has entries that are not plain files or folders (links, devices):"; echo "$odd"; exit 2; }
	odd=$(tar -tf "$AM_OVERLAY" | grep -E '^/|(^|/)\.\.(/|$)' | head -3)
	[ -z "$odd" ] || { echo "AM-ERROR overlay has entries outside tf/:"; echo "$odd"; exit 2; }
	echo "AM-OVERLAY $AM_OVERLAY: $(printf '%s\n' "$entries" | grep -c .) entries, all plain files and folders inside tf/"
fi
extra=()
[ -n "${AM_MISSION:-}" ] && extra+=(--mission "$AM_MISSION")
[ -n "${AM_DEFAULT_MISSION:-}" ] && extra+=(--default-mission "$AM_DEFAULT_MISSION")
[ "${AM_PLUGINS:-0}" = 1 ] && extra+=(--with-plugins)
sweep=${AM_SWEEP:-0}
if [ "$sweep" = 1 ]; then extra+=(--sweep); elif [ -n "$sweep" ] && [ "$sweep" != 0 ]; then extra+=(--sweep --sweep-missions "$sweep"); fi
echo "AM-LANE $AM_TAG: $(echo "$AM_MAPS" | tr , '\n' | grep -c .) maps on $AM_INST servers, $(nproc) cpus, mission=${AM_MISSION:-own} sweep=$sweep"
# 32-bit server: stock SourceMod has no 64-bit DHooks on Linux, and AOT needs DHooks. The container needs the 32-bit runtime.
(dpkg --add-architecture i386 && apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq lib32gcc-s1 lib32stdc++6 lib32z1 libcurl3t64-gnutls:i386 zip && mkdir -p /root/.steam/sdk32 && ln -sf $T/tf2base/bin/steamclient.so /root/.steam/sdk32/steamclient.so) > $O/apt.log 2>&1 || { echo "AM-ERROR 32-bit runtime install failed"; tail -5 $O/apt.log; exit 5; }
bun install --frozen-lockfile > $O/install.log 2>&1 || { tail -20 $O/install.log; exit 4; }
bun tools/ci.ts --out $O/ci > $O/ci.log 2>&1; circ=$?
tail -4 $O/ci.log
rel=$(ls -d $O/ci/aot-*/ 2>/dev/null | head -1); rel=${rel%/}
[ -n "$rel" ] || { echo "AM-ERROR the release did not build (ci rc=$circ)"; tail -40 $O/ci.log; exit 5; }
echo "AM-RELEASE $rel ci-rc=$circ"
if [ -n "${AM_SIDE:-}" ]; then
	sed -i "s/^aot_team_start .*/aot_team_start \"$AM_SIDE\"/" "$rel/cfg/sourcemod/aot.cfg"
	echo "AM-SIDE $(grep -a '^aot_team_start' "$rel/cfg/sourcemod/aot.cfg")"
fi
if [ -n "${AM_BLU_ROLE:-}" ]; then
	sed -i "s/^aot_blu_role .*/aot_blu_role \"$AM_BLU_ROLE\"/" "$rel/cfg/sourcemod/aot.cfg"
	echo "AM-BLU-ROLE $(grep -a '^aot_blu_role' "$rel/cfg/sourcemod/aot.cfg")"
fi

# Whether a map got through: its result, and in a sweep the end of its sweep too.
map_done() {
	grep -aq "\[HOSTCHECK\] RESULT map=$1 " "$2" 2>/dev/null || return 1
	[ "$sweep" = 0 ] || [ -z "$sweep" ] || grep -aq "\[HOSTCHECK\] SWEEP-DONE map=$1 " "$2"
}

# Runs a group of maps on one server. A server that stops (a crash) or runs out of time is started again on the
# maps it had not reached; the map it stopped on is reported as CRASH, with the mission the sweep was loading if
# any, and not run again.
run_group() {
	local S=$1 k=$2 port=$3; shift 3
	local left=("$@") n=0 rc=0
	while [ ${#left[@]} -gt 0 ] && [ $n -lt 8 ]; do
		local out=$O/i$k-r$n list started=$SECONDS
		list=$(IFS=,; echo "${left[*]}")
		bun tools/host-check.ts --server "$S" --maps "$list" --release "$rel" --pack /src/assets/_workshop-maps \
			--port "$port" --out "$out" ${extra[@]+"${extra[@]}"} > "$out.out" 2>&1
		local r=$?
		[ $r = 0 ] || rc=1
		{ echo "run r$n rc=$r seconds=$((SECONDS - started)) maps=$list"; cat "$out.out"; } >> $O/i$k.out
		grep -q -e "the server stopped" -e "ran out of time" "$out.out" || break
		local next=() hit=0 m mission
		for m in "${left[@]}"; do
			map_done "$m" "$out/console.log" && continue
			if [ $hit = 0 ]; then
				mission=$(grep -a "\[HOSTCHECK\] SWEEP-BEGIN map=$m " "$out/console.log" 2>/dev/null | tail -1 | sed 's/.*mission=//' | tr -d '\r')
				echo "CRASH $m${mission:+ mission=$mission}: the server stopped or hung on this map" >> $O/i$k.out
				hit=1; rc=1; continue
			fi
			next+=("$m")
		done
		left=("${next[@]}")
		n=$((n + 1))
		sleep 2
	done
	echo "rc=$rc" >> $O/i$k.out
}

IFS=, read -ra maps <<< "$AM_MAPS"
pids=()
for k in $(seq 0 $((AM_INST - 1))); do
	group=()
	for i in "${!maps[@]}"; do [ $((i % AM_INST)) = "$k" ] && group+=("${maps[$i]}"); done
	[ ${#group[@]} = 0 ] && continue
	S=$T/i$k
	rm -rf $S && cp -al $T/tf2base $S
	rm -rf $S/tf/addons $S/tf/cfg && cp -a $T/tf2base/tf/addons $T/tf2base/tf/cfg $S/tf/
	[ -n "${AM_OVERLAY:-}" ] && tar -xf "$AM_OVERLAY" -C $S/tf --no-same-owner
	# The server itself, not srcds_run: a crash ends the check instead of a silent restart, and a kill reaches it.
	rm -f $S/srcds_run_64
	printf '#!/bin/bash\ncd "$(dirname "$0")"\nexport LD_LIBRARY_PATH="$PWD:$PWD/bin:${LD_LIBRARY_PATH:-}"\nexec ./srcds_linux "$@"\n' > $S/srcds_run_64
	chmod +x $S/srcds_run_64
	run_group $S $k $((27100 + k * 10)) "${group[@]}" &
	pids+=($!)
	echo "AM-START i$k $(date -u +%T): ${group[*]}"
	sleep 4
done
wait "${pids[@]}"
pkill -9 srcds_linux 2>/dev/null
bad=0
for k in $(seq 0 $((AM_INST - 1))); do
	f=$O/i$k.out
	[ -f $f ] || continue
	grep -a -E "^(pass|FAIL|nav|CRASH|SWEEP|sweep) |^sweep[ :]|^run r|^rc=|SourceMod logged|^  L " $f | sed "s/^/AM $AM_TAG i$k | /"
	cat $O/i$k-r*/console.log 2>/dev/null | grep -a -E "\[HOSTCHECK\] (RESULT|NAV|SWEEP)" | cut -c1-300 | sed "s/^/AM $AM_TAG i$k | /"
	for r in $O/i$k-r*/; do
		r=${r%/}
		if grep -q -e "the server stopped" -e "ran out of time" $r.out 2>/dev/null; then
			echo "AM $AM_TAG i$k | --- last console lines of $(basename $r) ---"
			tail -25 $r/console.log 2>/dev/null | cut -c1-200 | sed "s/^/AM $AM_TAG i$k | /"
		fi
	done
	grep -q "^rc=0" $f || bad=$((bad + 1))
done
# SourceMod's own logs of each server (AOT's LogMessage lines), kept before the servers go.
for k in $(seq 0 $((AM_INST - 1))); do mkdir -p $O/i$k-logs && cp $T/i$k/tf/addons/sourcemod/logs/L*.log $O/i$k-logs/ 2>/dev/null; done
for k in $(seq 0 $((AM_INST - 1))); do rm -rf $T/i$k; done
echo "AM-END $AM_TAG: $bad of $AM_INST servers had a failure"
[ $bad = 0 ]
