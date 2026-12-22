#!/bin/bash
# One map, one side of the map sweep (#15) on a Linux machine with nothing installed: the GitHub-hosted runners of
# .github/workflows/map-sweep.yml. It installs a TF2 dedicated server with SteamCMD (app 232250), Metamod:Source 1.12
# and the SourceMod archive tools/sourcemod.ts pins (checked against its SHA-256), fetches the map from the Workshop
# when site/src/data/workshop-maps.json lists it, runs the in-game host check (tools/host-check.ts) on that map with
# the humans on the side asked (AOT_CHECK_TEAM) and writes the verdict:
#   MAP=pl_upward TEAM=red [MISSION=mvm_decoy_advanced] [TF2=/mnt/tf2] [OUT=dist/map-sweep/<map>-<team>] bash tools/map-sweep-lane.sh
# MISSION is the mission the map runs in place of its own, one of AOT's or TF2's own (#16); the map then also has to
# run that one to pass.
# The map passes when robots spawned and left their spawn room (the host check's RESULT line: wave 1 started and
# robots moved out or took an objective), AOT did not have to move 5 or more of them out (host-check-stands.ts) and
# SourceMod logged no error from aot.smx. The host check's other checks (wave panel, nests, map file and API, ...)
# are listed in the verdict but do not decide it. Output in $OUT: verdict.json, host-check.txt, console.log.
# Bots only: sv_lan 1, 127.0.0.1; nothing joins. Exit 0 when the map passes.
set -u
cd "$(dirname "$0")/.."
MAP=${MAP:?MAP=<map> is required}; TEAM=${TEAM:-red}; MISSION=${MISSION:-}
TF2=${TF2:-/mnt/tf2}; OUT=${OUT:-dist/map-sweep/$MAP-$TEAM${MISSION:+-$MISSION}}; STEAMCMD=${STEAMCMD:-$HOME/steamcmd}
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
note() { echo "SWEEP $MAP $TEAM${MISSION:+ $MISSION} | $*"; }
verdict() { # <pass|fail|error> <cause> [robots moved stands aotErrors hostRc]
	jq -n --arg map "$MAP" --arg team "$TEAM" --arg mission "$MISSION" --arg verdict "$1" --arg cause "$2" --argjson robots "${3:-0}" \
		--argjson moved "${4:-0}" --argjson stands "${5:-0}" --argjson aotErrors "${6:-0}" --argjson hostRc "${7:-0}" \
		--arg other "$(grep -a -E '^FAIL  ' "$OUT/host-check.txt" 2>/dev/null | grep -a -v -E "^FAIL  $MAP(:|, spawn room)" | cut -c1-200 | head -8)" \
		--arg to "$(grep -a -o "moved from .* to [-0-9]* [-0-9]* [-0-9]*" "$OUT/aot-log.txt" 2>/dev/null | sed 's/.* to //' | sort | uniq -c | sort -rn | head -5)" \
		'{map:$map, team:$team, mission:$mission, verdict:$verdict, cause:$cause, robots:$robots, moved:$moved, stands:$stands, aotErrors:$aotErrors, hostRc:$hostRc, otherFails:($other | split("\n") | map(select(. != ""))), movedTo:($to | split("\n") | map(select(. != "") | sub("^ +"; "")))}' \
		> "$OUT/verdict.json"
	note "$1: $2"
	[ "$1" = pass ]
}

# The server: SteamCMD's TF2, then Metamod:Source and SourceMod on top.
if [ ! -x "$TF2/srcds_run_64" ] && [ ! -x "$TF2/srcds_run" ]; then
	mkdir -p "$STEAMCMD" "$TF2"
	curl -fsSL https://steamcdn-a.akamaihd.net/client/installer/steamcmd_linux.tar.gz | tar -xz -C "$STEAMCMD" || { verdict error "SteamCMD did not download"; exit 2; }
	for try in 1 2 3; do
		"$STEAMCMD/steamcmd.sh" +force_install_dir "$TF2" +login anonymous +app_update 232250 validate +quit > "$OUT/steamcmd.log" 2>&1
		grep -q "Success! App '232250' fully installed" "$OUT/steamcmd.log" && break
		note "SteamCMD try $try: $(tail -2 "$OUT/steamcmd.log" | tr '\n' ' ')"
	done
	[ -x "$TF2/srcds_run_64" ] || [ -x "$TF2/srcds_run" ] || { verdict error "TF2's dedicated server did not install"; exit 2; }
	mkdir -p "$HOME/.steam/sdk64" "$HOME/.steam/sdk32"
	cp "$STEAMCMD/linux64/steamclient.so" "$HOME/.steam/sdk64/" 2>/dev/null
	cp "$STEAMCMD/linux32/steamclient.so" "$HOME/.steam/sdk32/" 2>/dev/null
fi
# The 32-bit server, as the Azure test servers run it (mission-lane.sh): stock SourceMod has no 64-bit DHooks on
# Linux, so on srcds_linux64 aot.smx does not load ("dhooks.ext not running"). host-check.ts starts srcds_run_64
# first, so that name becomes a wrapper that runs srcds_linux itself (a crash ends the check, a kill reaches it).
[ -x "$TF2/srcds_linux" ] || { verdict error "no 32-bit srcds_linux in TF2's dedicated server"; exit 2; }
rm -f "$TF2/srcds_run_64"
printf '#!/bin/bash\ncd "$(dirname "$0")"\nexport LD_LIBRARY_PATH="$PWD:$PWD/bin:${LD_LIBRARY_PATH:-}"\nexec ./srcds_linux "$@"\n' > "$TF2/srcds_run_64"
chmod +x "$TF2/srcds_run_64"
[ -f "$HOME/.steam/sdk32/steamclient.so" ] || { mkdir -p "$HOME/.steam/sdk32"; cp "$TF2/bin/steamclient.so" "$HOME/.steam/sdk32/" 2>/dev/null; }
if [ ! -f "$TF2/tf/addons/sourcemod/bin/sourcemod_mm_i486.so" ] && [ ! -d "$TF2/tf/addons/sourcemod/bin/x64" ]; then
	mms=$(curl -fsSL https://mms.alliedmods.net/mmsdrop/1.12/mmsource-latest-linux) || { verdict error "Metamod:Source: no latest build"; exit 2; }
	curl -fsSL "https://mms.alliedmods.net/mmsdrop/1.12/$mms" -o "$OUT/mms.tar.gz" && tar -xzf "$OUT/mms.tar.gz" -C "$TF2/tf" || { verdict error "Metamod:Source $mms did not install"; exit 2; }
	note "Metamod:Source $mms sha256 $(sha256sum "$OUT/mms.tar.gz" | cut -c1-16)"
	# The newest pinned SourceMod, the one the test servers run: 1.12's has no 64-bit DHooks, which aot.smx needs.
	read -r smv smver smsha < <(bun -e 'const { COMPILERS } = await import("./tools/sourcemod.ts"); const c = COMPILERS.at(-1); console.log(c.file, c.version, c.sha256.linux)')
	curl -fsSL "https://github.com/alliedmodders/sourcemod/releases/download/$smver/sourcemod-$smv-linux.tar.gz" -o "$OUT/sm.tar.gz" || { verdict error "SourceMod $smv did not download"; exit 2; }
	echo "$smsha  $OUT/sm.tar.gz" | sha256sum -c --quiet || { verdict error "SourceMod $smv is not the archive tools/sourcemod.ts pins"; exit 2; }
	tar -xzf "$OUT/sm.tar.gz" -C "$TF2/tf"
	rm -f "$OUT/mms.tar.gz" "$OUT/sm.tar.gz"
	note "SourceMod $smv"
fi

# A Workshop map: its file from Steam's public API (no key) into tf/maps.
if [ ! -f "$TF2/tf/maps/$MAP.bsp" ]; then
	id=$(jq -r --arg m "$MAP" '.[] | select(.map == $m) | .workshopId' site/src/data/workshop-maps.json)
	[ -n "$id" ] || { verdict error "no $MAP.bsp in TF2 and not on the Workshop list"; exit 2; }
	url=$(curl -fsS -d itemcount=1 -d "publishedfileids[0]=$id" https://api.steampowered.com/ISteamRemoteStorage/GetPublishedFileDetails/v1/ | jq -r '.response.publishedfiledetails[0].file_url // empty')
	if [ -n "$url" ]; then
		curl -fsSL "$url" -o "$TF2/tf/maps/$MAP.bsp"
	else # SteamPipe content (no file_url): SteamCMD fetches it.
		"$STEAMCMD/steamcmd.sh" +force_install_dir "$OUT/ws" +login anonymous +workshop_download_item 440 "$id" validate +quit > "$OUT/workshop.log" 2>&1
		bsp=$(find "$OUT/ws" "$STEAMCMD" -path "*workshop/content/440/$id/*" -name "*.bsp" 2>/dev/null | head -1)
		[ -n "$bsp" ] && cp "$bsp" "$TF2/tf/maps/$MAP.bsp"
		rm -rf "$OUT/ws"
	fi
	[ -s "$TF2/tf/maps/$MAP.bsp" ] || { verdict error "Workshop item $id ($MAP) did not download: $(grep -a -m1 -i 'error\|fail' "$OUT/workshop.log" 2>/dev/null)"; exit 2; }
	note "Workshop $id: $(du -h "$TF2/tf/maps/$MAP.bsp" | cut -f1)"
fi

# The check. Its own limit is 35 minutes for one map (host-check.ts BOOT, MAP and NAV seconds).
AOT_CHECK_TEAM=$TEAM timeout 2700 bun tools/host-check.ts --server "$TF2" --maps "$MAP" ${MISSION:+--mission "$MISSION"} --out "$OUT" > "$OUT/host-check.txt" 2>&1
rc=$?
# AOT's own log lines (SourceMod's L*.log): where it moved robots that stood in their spawn room, joins, nav builds.
cat "$TF2"/tf/addons/sourcemod/logs/L*.log 2>/dev/null | grep -a "AOT: " | cut -c1-300 > "$OUT/aot-log.txt"
grep -a -o "moved from .* to [-0-9]* [-0-9]* [-0-9]*" "$OUT/aot-log.txt" | sed 's/.* to //' | sort | uniq -c | sort -rn | head -5 | sed "s/^/SWEEP $MAP $TEAM | moved robots to /"
grep -a -E "^(pass|FAIL|note|nav)  ?" "$OUT/host-check.txt" | cut -c1-240 | sed "s/^/SWEEP $MAP $TEAM | /"
line=$(grep -a -m1 -E "^(pass|FAIL)  $MAP: " "$OUT/host-check.txt" | grep -a -v ": no result$")
robots=$(echo "$line" | sed -n 's/.* of \([0-9]*\) robots.*/\1/p'); moved=$(echo "$line" | sed -n 's/.*, \([0-9]*\) of [0-9]* robots.*/\1/p')
stands=$(grep -a -m1 -E "^(FAIL|note)  $MAP, spawn room" "$OUT/host-check.txt" | sed -n 's/.*move \([0-9]*\) robots.*/\1/p')
aot=$(grep -a -m1 -o "([0-9]* from AOT)" "$OUT/host-check.txt" | tr -dc 0-9)
robots=${robots:-0}; moved=${moved:-0}; stands=${stands:-0}; aot=${aot:-0}
grep -a "aot\.smx" "$OUT/host-check.txt" | head -5 | cut -c1-240 | sed "s/^/SWEEP $MAP $TEAM | error /"
if [ -z "$line" ]; then
	cause=$(grep -a -m1 -E "^FAIL  (the server|the check|$MAP: no result)" "$OUT/host-check.txt" | cut -c7-200)
	verdict fail "no result: ${cause:-$(tail -1 "$OUT/host-check.txt" | cut -c1-200)}" 0 0 "$stands" "$aot" "$rc"
elif [ -n "$MISSION" ] && ! echo "$line" | grep -q -i -F ": mission $MISSION,"; then
	verdict fail "mission: the map ran another one: $(echo "$line" | sed 's/.*: mission \([^,]*\),.*/\1/')" "$robots" "$moved" "$stands" "$aot" "$rc"
elif [ "${line:0:4}" != pass ]; then
	verdict fail "robots: ${line#*: }" "$robots" "$moved" "$stands" "$aot" "$rc"
elif [ "$stands" -ge 5 ]; then
	verdict fail "spawn room: AOT had to move $stands robots out" "$robots" "$moved" "$stands" "$aot" "$rc"
elif [ "$aot" -gt 0 ]; then
	verdict fail "$aot error lines from aot.smx" "$robots" "$moved" "$stands" "$aot" "$rc"
else
	verdict pass "$moved of $robots robots left their spawn" "$robots" "$moved" "$stands" "$aot" "$rc"
fi
