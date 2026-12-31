#!/bin/bash
# One map, one side of the map sweep (#15) on a Linux machine with nothing installed: the GitHub-hosted runners of
# .github/workflows/map-sweep.yml. It installs a TF2 dedicated server with SteamCMD (app 232250), Metamod:Source 1.12
# and the SourceMod archive tools/sourcemod.ts pins (checked against its SHA-256), fetches the map from the Workshop
# when site/src/data/workshop-maps.json lists it, runs the in-game host check (tools/host-check.ts) on that map with
# the humans on the side asked (AOT_CHECK_TEAM) and writes the verdict:
#   MAP=pl_upward TEAM=red [MISSION=mvm_decoy_advanced] [TF2=/mnt/tf2] [OUT=dist/map-sweep/<map>-<team>] bash tools/map-sweep-lane.sh
# MISSION is the mission the map runs in place of its own, one of AOT's or TF2's own (#16); the map then also has to
# run that one to pass.
# AOT_VERSION=1.5.6 checks that release (its zip from GitHub, against its SHA-256) in place of the code checked out.
# AOT_BUILD=<folder> checks the release zip in that folder, against the .sha256 beside it: a release not out yet.
# WINS=1 also runs the win check (tools/win-check.ts, #94) with that AOT and once more without AOT: bots win round
# after round and the server has to stay up. A crash with AOT fails the map; win-check.txt holds both lines.
# TANK_HIT=1 runs the Tank hit check (tools/tank-hit-check.ts, #98) in place of the host check: tank-hit.txt.
# TANK_CART=1 runs the Tank cart check (tools/tank-cart-check.ts, #99) in its place: tank-hit.txt too.
# GOAL=1 runs the goal check (tools/goal-check.ts, #71) in its place on a pd_, rd_ or cp_ map, with GOAL_MAX as the
# win score (0: the map's own): tank-hit.txt too.
# AOT_CHECK_ENDS=1 with TEAM=blu also plays every wave of the mission (tools/host-check-ends.ts, about 30 minutes).
# FASTDL=<url> is where a map comes from that is neither in TF2 nor on the Workshop list (<url>/maps/<map>.bsp.bz2).
# The map passes when robots spawned and left their spawn room (the host check's RESULT line: wave 1 started and
# robots moved out or took an objective), AOT did not have to move 5 or more of them out (host-check-stands.ts) and
# SourceMod logged no error from aot.smx. The host check's other checks (wave panel, nests, map file and API, ...)
# are listed in the verdict but do not decide it. Output in $OUT: verdict.json, host-check.txt, console.log.
# Bots only: sv_lan 1, 127.0.0.1; nothing joins. Exit 0 when the map passes.
set -u
cd "$(dirname "$0")/.."
MAP=${MAP:?MAP=<map> is required}; TEAM=${TEAM:-red}; MISSION=${MISSION:-}
AOT_VERSION=${AOT_VERSION:-}; WINS=${WINS:-}; FASTDL=${FASTDL:-}
TF2=${TF2:-/mnt/tf2}; OUT=${OUT:-dist/map-sweep/$MAP-$TEAM${MISSION:+-$MISSION}${AOT_VERSION:+-$AOT_VERSION}}; STEAMCMD=${STEAMCMD:-$HOME/steamcmd}
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
note() { echo "SWEEP $MAP $TEAM${MISSION:+ $MISSION}${AOT_VERSION:+ $AOT_VERSION} | $*"; }
verdict() { # <pass|fail|error> <cause> [robots moved stands aotErrors hostRc]
	jq -n --arg map "$MAP" --arg team "$TEAM" --arg mission "$MISSION" --arg version "$AOT_VERSION" --arg verdict "$1" --arg cause "$2" --argjson robots "${3:-0}" \
		--argjson moved "${4:-0}" --argjson stands "${5:-0}" --argjson aotErrors "${6:-0}" --argjson hostRc "${7:-0}" \
		--arg other "$(grep -a -E '^FAIL  ' "$OUT/host-check.txt" 2>/dev/null | grep -a -v -E "^FAIL  $MAP(:|, spawn room)" | cut -c1-200 | head -8)" \
		--arg wins "$(cat "$OUT/win-check.txt" 2>/dev/null | cut -c1-400)" \
		--arg to "$(grep -a -o "moved from .* to [-0-9]* [-0-9]* [-0-9]*" "$OUT/aot-log.txt" 2>/dev/null | sed 's/.* to //' | sort | uniq -c | sort -rn | head -5)" \
		'{map:$map, team:$team, mission:$mission, version:$version, verdict:$verdict, cause:$cause, robots:$robots, moved:$moved, stands:$stands, aotErrors:$aotErrors, hostRc:$hostRc, otherFails:($other | split("\n") | map(select(. != ""))), wins:($wins | split("\n") | map(select(. != ""))), movedTo:($to | split("\n") | map(select(. != "") | sub("^ +"; "")))}' \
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
	if [ -z "$id" ] && [ -n "$FASTDL" ]; then
		curl -fsSL "${FASTDL%/}/maps/$MAP.bsp.bz2" | bunzip2 > "$TF2/tf/maps/$MAP.bsp"
		[ -s "$TF2/tf/maps/$MAP.bsp" ] || { rm -f "$TF2/tf/maps/$MAP.bsp"; verdict error "$MAP.bsp.bz2 did not download from the FASTDL address"; exit 2; }
	fi
fi
if [ ! -f "$TF2/tf/maps/$MAP.bsp" ]; then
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

# The release asked for, in place of the code checked out.
release=()
if [ -n "${AOT_BUILD:-}" ]; then
	zip=$(ls "$AOT_BUILD"/aot-*.zip 2>/dev/null | head -1)
	[ -n "$zip" ] && sum=$(cut -c1-64 "$zip.sha256") || { verdict error "no release zip with its .sha256 in AOT_BUILD"; exit 2; }
	echo "$sum  $zip" | sha256sum -c --quiet || { verdict error "${zip##*/} is not the file its SHA-256 names"; exit 2; }
	AOT_VERSION=$(basename "$zip" .zip); AOT_VERSION=${AOT_VERSION#aot-}
	release=(--release "$zip")
	note "the build of AOT $AOT_VERSION sha256 ${sum:0:16}"
elif [ -n "$AOT_VERSION" ]; then
	from=https://github.com/AttackonTeufort/AOT/releases/download/v$AOT_VERSION; zip=$OUT/aot-$AOT_VERSION.zip
	curl -fsSL "$from/aot-$AOT_VERSION.zip" -o "$zip" && sum=$(curl -fsSL "$from/aot-$AOT_VERSION.zip.sha256" | cut -c1-64) || { verdict error "AOT $AOT_VERSION has no release to download"; exit 2; }
	echo "$sum  $zip" | sha256sum -c --quiet || { verdict error "aot-$AOT_VERSION.zip is not the file its SHA-256 names"; exit 2; }
	release=(--release "$zip")
	note "AOT $AOT_VERSION sha256 ${sum:0:16}"
fi

if [ -n "${TANK_HIT:-}${TANK_CART:-}${GOAL:-}" ]; then
	check=tank-hit; [ -z "${TANK_CART:-}" ] || check=tank-cart
	goal=(); [ -z "${GOAL:-}" ] || { check=goal; goal=(--max "${GOAL_MAX:-0}" --seconds "${GOAL_SECONDS:-900}"); }
	timeout 2700 bun "tools/$check-check.ts" --server "$TF2" --map "$MAP" "${goal[@]}" "${release[@]}" --out "$OUT" 2>&1 | tee "$OUT/tank-hit.txt"
	exit "${PIPESTATUS[0]}"
fi

# The check. Its own limit is 35 minutes for one map (host-check.ts BOOT, MAP and NAV seconds).
AOT_CHECK_TEAM=$TEAM timeout $((${AOT_CHECK_ENDS:-0} ? 4800 : 2700)) bun tools/host-check.ts --server "$TF2" --maps "$MAP" ${MISSION:+--mission "$MISSION"} "${release[@]}" --out "$OUT" > "$OUT/host-check.txt" 2>&1
rc=$?
# Bots that win round after round, with this AOT and without any (#94). The kernel's line of a crash holds the
# address in the server's code, which tells one crash from another.
if [ -n "$WINS" ]; then
	[ ${#release[@]} -gt 0 ] || release=(--release "$OUT/release")
	for with in aot none; do
		if [ "$with" = aot ]; then what=("${release[@]}" --name "AOT${AOT_VERSION:+ $AOT_VERSION}"); else what=(--none --name "no AOT"); fi
		timeout 1200 bun tools/win-check.ts --server "$TF2" --map "$MAP" "${what[@]}" --nav "$OUT/navs/$MAP.nav" --out "$OUT" 2>&1 | tail -3 | tee -a "$OUT/win-check.txt" | sed "s/^/SWEEP $MAP $TEAM | /"
	done
	sudo -n dmesg 2>/dev/null | grep -a "srcds_linux.*segfault" | sed 's/^/kernel: /' | tee "$OUT/segfaults.txt"
fi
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
elif part=$(grep -a -m1 -E "^FAIL  $MAP, (map parts|sounds|robot sizes|wave ends|won wave|waves as BLU): " "$OUT/host-check.txt"); then
	verdict fail "$(echo "${part#*, }" | cut -c1-200)" "$robots" "$moved" "$stands" "$aot" "$rc"
elif grep -q "^FAIL" "$OUT/win-check.txt" 2>/dev/null; then
	verdict fail "win check: $(grep -m1 "^FAIL" "$OUT/win-check.txt" | sed 's/^FAIL  [^:]*: //' | cut -c1-200)" "$robots" "$moved" "$stands" "$aot" "$rc"
else
	verdict pass "$moved of $robots robots left their spawn" "$robots" "$moved" "$stands" "$aot" "$rc"
fi
