# Changelog

What changed in each Attack on Teufort release, for server owners. Each section is that release's notes on GitHub.

## 1.5.30

Small fixes for mission owners and for two bomb carriers at once.

### Fixed

- **A mission file changed and loaded again with `tf_mvm_popfile` has its Tanks read again.** With the same mission name AOT kept the old ones, and a renamed Tank did not start at the cart.
- **Two bomb carriers on BLU: RED's HUD keeps the level of the one still carrying** when the other drops the bomb.
- **Small ones.** A full disk no longer leaves half a mission on maps without a cart, and a part fixed to a place on a custom map's cart should go back onto it after a won wave.

## 1.5.29

AOT takes less time on the server. Nothing changes in how a game plays.

### Changed

- **The robots' search for a way to their goal costs about 60% less server time,** and all of AOT about 35% less. Measured against 1.5.28 on one map, `cp_badlands`; other maps can differ.

## 1.5.28

Payload gates open again in every wave, and a new mission on a map with stages starts on its first stage.

### Fixed

- **Payload: the setup gates open in every wave.** When a wave was won and the cart had never moved, the gates stayed shut in the next one, and humans attacking as BLU could not leave their spawn.

- **A new mission starts on the first stage.** After a won mission on a map with stages, such as `cp_dustbowl`, the next mission played its first wave on the last stage.

- **`aot_mode` leaves a normal match alone.** Changing it on a map without Mann vs. Machine moved the BLU players to RED.

- **Robot Engineers get new places at every map load.** After a new navigation mesh or another `aot_blu_role`, they built at the places of the load before.

- **Arena: the point's countdown runs to its end.** A robot that stood still could start the map's "point is open" actions too early.

- **Unloading or reloading AOT in a wave cleans up.** Players no longer keep a bomb carrier's crits or the spawn's protection, the cart is seen again, and `mp_capdeteriorate_time` goes back to its own value.

- **Small ones.** The mission menu names the right mission when you go back to the one before, an edited mission file's Tanks are read again, and an Engineer that builds at its nest is not taken for a stuck robot.

## 1.5.27

Robots walk out to the map's own flag instead of standing in their spawn, and votes, side switches and Robot Destruction have fewer surprises.

### Fixed

- **Robots on `ctf_crasher` and `cp_carrier` fetch the map's flag.** They were handed the flag in their own spawn. It went back home, no robot had a goal, and they stood there until AOT moved them out. Now, while the flag lies at home and robots can walk to it and bring it somewhere, they walk out and fetch it.

- **Robot Destruction: robots leave a shielded group alone.** They kept shooting robots that could not be hurt yet, so a wave could drag on and never end. Cores picked up between waves no longer count, and `aot_pd_rd_scoring` is read once per map, not in the middle of one.

- **A side switch keeps the mission.** When a switch had to load the map again, the map could start with another mission. An admin can now also take a switch back in the 5 seconds before the map loads, and a player that RED has no room for is told so.

- **Votes end when they should.** An old mission vote can no longer undo or announce a mission that somebody else started meanwhile. A side vote that an admin cancels does not count against the player who asked.

- **Zombie Infection: a player without a class is no survivor.** Somebody still in the class menu kept the round going.

- **Missions with an empty line or a comment after `Tank`** play on maps without a cart again.

- **The mission menu names the mission that runs,** also after `tf_mvm_popfile` on the server console.

- **The robots' search for a way to their goal looks towards the goal first.** It used to look at most of the map before it got there, which was the largest part of AOT's work on the server.

### For plugin and map makers

- `AOT_GetHumanTeam` is right from the start of a map, `AOT_IsMissionBot` is false outside Mann vs. Machine, and `AOT_GetMission` follows `tf_mvm_popfile`. `aot.inc` describes five more natives and forwards correctly.

- `mission_write`, `mission_survey` and `check` name a wave that can never end, a key without a value, and a `#base` file the server does not find. A map pack starts from the map file AOT ships instead of replacing it unseen.

- The zip now holds `LICENSE-CONTENT.md` and `THIRD_PARTY.md`.

## 1.5.26

A robot that spawns with the big flag gets its own size back. The change for this in 1.5.25 did not work.

### Fixed

- **A robot with the big flag keeps its size, also when it spawns with it.** On `ctf_crasher`, TF2 can hand the map's flag to a robot the moment it spawns, and the flag makes its carrier three times the size. 1.5.25 looked at the robot's size only when it touched a flag, and these robots never touch it. They stayed too big, up to 1.3 times their size. AOT now reads the size before the flag changes it and gives it back. The same goes for `cp_carrier`, and giants keep their own full size.

## 1.5.25

On maps that play in stages, robot Engineers build where the fight is.

### Fixed

- **Engineer robots follow the stage of the map.** On maps like Dustbowl, Gold Rush and Egypt, AOT picked the places where Engineer robots build once, for the first stage. From the second stage on they built far away from the fight. AOT now picks the places again for each stage.

- **A robot with the big flag keeps its size.** On `ctf_crasher` and `cp_carrier`, whoever takes the map's own flag grows to three times the size, and AOT gives a robot its size back. That failed for a robot that took the flag as it spawned: it stayed too big for the rest of its life.

- **Four missions.** The Sun-on-a-Stick Scouts of Dusty Dilemma, Dazed Disassembly and Generator Gambit have a picture on the wave panel. In Turbulence Tumult two Pyros and two giant Soldiers get the weapon changes their author gave them: the Pyros' fire is weaker, and the two giants do 20% more damage. Copy the new mission files with the plugin.

## 1.5.24

On King of the Hill maps the defenders' clock starts full in every wave and runs at full speed. There is no 1.5.23 release: its checks failed, so its changes are here.

### Fixed

- **The defenders' clock starts full in every wave.** On King of the Hill maps the defenders win a wave when they hold the hill for a whole clock. AOT did not fill that clock again for the next wave, so after one win on the clock every later wave of the mission ended as soon as the team took the hill. On `koth_lazarus` that made waves of about 40 seconds, with a clock of 3 minutes.

- **Holding the hill counts every second.** AOT stopped the defenders' clock about once a second and started it again a moment later, so it ran too slowly and the team had to hold the hill longer than the clock said. It now runs without a break while the team holds the hill.

- **An admin can take back a side switch.** After `sm_aot_side` or a passed vote during a wave, the humans switch sides when the wave ends. `sm_aot_side` with the side they play now takes that back. Before, it only said that the humans play that side already. Copy the new `translations` files with the plugin, so players read this in their own language.

- **A passed mission vote ends with its map.** When the map changed before the vote's mission was loaded, the vote could still switch the mission later, when the same map was played again.

## 1.5.22

Engineer robots only arrive where they have room to stand.

### Fixed

- **Engineer robots no longer arrive inside a wall.** On normal maps AOT picks the places where Engineer robots teleport in and build. It put the Engineer halfway between the sentry and the teleporter without looking at what is there. On `koth_slime` one of the eight places was inside something solid, so the Engineer stood stuck for 30 seconds and was then put back at the robots' spawn. AOT now looks for a place on the way between the two where the Engineer has room.

## 1.5.21

Robots of a group no longer wait for each other in the spawn room.

### Fixed

- **The leader of a group walks on when the group cannot line up.** Many missions send robots in groups (TF2 calls them Squads), and the leader waits until the others are in formation. In the narrow spawn rooms of normal maps they often cannot get there, so Scouts stood in the room for 30 seconds until AOT put them outside. On `koth_slime` that was up to five robots in the first wave. A robot that stands still for 6 seconds in the spawn room now leaves its group and goes on by itself. Medics stay with theirs.

## 1.5.20

Health kits no longer switch parts of MvM off, and ten missions send their robots as they should.

### Fixed

- **A health kit no longer leaves MvM half off.** AOT switches MvM off for a moment when a player touches a health or ammo kit, so the kit works as on a normal map. When the kit was removed in that moment, as a dropped sandwich is, MvM stayed off until something else set it right. It is now back on at once.

- **Robots no longer come all at once in eight missions.** Some groups wait for another group to die or appear, but the mission named one that is not there, and TF2 then does not wait at all. In Regolith Rampage, Broken Parts, Mech Mutilation, Arboreal Assault, Tlacopan Tenacity, Raid Resort, Scrap Metal and Rodeotron these groups now come in their turn. Copy the new `scripts/population` files with the plugin.

- **Thriller Terror and Binary Breaker send all their robot types.** A few groups list two or three kinds of robot, and only the last kind came. In wave 3 of Thriller Terror all three now come together, and in wave 1 of Binary Breaker each robot is one of the kinds listed.

- **Workshop maps use the map's own walking mesh.** AOT looked for the file under a shortened name, so on Workshop maps, and on Linux when a map's name has capital letters, it did not find it. It then missed what it reads from there, such as where robots can get stuck and where an Engineer robot can build.

- **A map that starts again is read again.** When the same map ran twice in a row, AOT kept what it had read the first time, also when the map's files were new.

Waves no longer wait for robots nobody can see, and robots wear and carry what their missions name.

### Fixed

- **A wave no longer waits for a robot nobody can see.** Some missions (Gambler's Gambit) start their next part with a tiny robot that is made to die as it appears. On normal maps it appeared in the spawn room, where nothing can hurt it, so the wave waited 30 seconds for each one. AOT now removes it after a second.

- **Robots in twelve mission files wear and carry what they should.** The mission files named some hats and weapons in a way TF2 does not know, so robots came without them, most of all in Frozen Freaks. Four bosses also had their normal weapon instead of their own: Mega Satan, Mr. Texas Hold'em, the Golden Demoman and the Leader Grapple Pyro. They now fight as their makers meant, so expect them to be harder. Copy the new `scripts/population` files with the plugin.

## 1.5.18

Robots no longer try to jump up where a ramp or a wall is in the way.

### Fixed

- **Robots no longer jump at a wall beside a way up.** On `cp_outpost` robots stood beside or under a ramp and tried to jump onto the platform it leads to, but the ramp itself was in the way. As a map starts, AOT now also checks whether a robot fits through each jump. Where it does not and there is another way near, the robots take that one. The map's files stay as they are, and the line in the log now counts these places too.

## 1.5.17

Robots no longer walk to walls that are a little too high for them.

### Fixed

- **Robots walk around what they cannot jump onto.** On `cp_outpost` one robot after another walked to the same crate, a finger's width too high for a robot's jump, until AOT moved it past. AOT now finds such places on every map as it starts, and where there is another way near, the robots take that one. The map's files stay as they are, and the log says how many places it found.

## 1.5.16

AOT speaks your players' languages, robots no longer stand at a wall for good, and cash above 30,000 stays.

### New

- **AOT speaks your language.** Chat, hints, menus, votes and the clock are in 14 languages, each player in the language of their own game. The texts are clearer and have room between their parts. An AI wrote the translations and no native speaker checked them, so corrections are welcome. If you copy files by hand, copy the new `addons/sourcemod/translations` folder too: without it everybody reads English.

### Fixed

- **Robots no longer stay at a wall for good.** AOT gave up on a robot after three tries, such as on `cp_degrootkeep`. It now keeps helping, and remembers the way past a bad spot for the next robots.

- **Robots get out of their spawn room sooner.** On `pl_enclosure_final` one robot after another stood at the same spot for 30 seconds. Once AOT knows such a spot, it takes the next robots out after 10 seconds.

- **Cash above 30,000 is no longer cut.** On servers where players can hold more than TF2's limit, they dropped to 30,000 when AOT paid the team, such as at a robot's capture, a won wave or a switch to BLU.

- **Wrong texts.** Some lines described old rules, or offered a `!side` vote on servers where it is off.

- **Space robots keep their picture.** Four missions (Stardust Crusade, Stellar Smash, Wormhole Wreck and Outworld Oppression) read their robots from `robot_space.pop`, a name that other MvM missions use too. The file is now `robot_aot_space.pop`. You can leave the old one where it is.

- **No more ERROR signs in Corroding Cadavers.** The pumpkins that one of its robots shoots use a model that TF2 has.

## 1.5.15

The server stutters less while robots are out, and robots no longer queue up at the same ledge.

### Fixed

- **No more short freezes while robots look for their way.** AOT searched the map in big steps that held the server up for 6 to 12 ms each. It now searches a little in every frame.

- **No more hitch when a point is taken or a gate moves.** TF2 then works out the whole map for its bots again, and the server stood still for about 65 ms on `cp_badlands`. AOT now spreads most of that work over a second and a half. Linux servers only (32-bit).

- **Robots get past a bad spot sooner.** On some maps, such as `pl_enclosure_final` and `cp_steel`, one robot after another walked into the same ledge and stood there for 5 seconds before AOT helped it. AOT now remembers such a spot, and from the third robot on it helps after 2 seconds.

## 1.5.14

Robot Snipers and Spies say all their lines, and the chat offers a side vote only where there is one.

### Fixed

- **Robot Snipers and Spies are no longer silent at times.** TF2 did not load some of their voice lines, such as a Sniper's about the cart or a Spy's laugh, so nobody heard them and the server log filled with `not precached`. AOT loads each of these lines when a robot first says it.

- **Six missions play the boss sounds they were missing.** Dead Space, Hell Overdrive, Icecold Insurgency, Peak Performance, Voltaic Outrage and Poker Pummel named sound files that TF2 does not have, so nothing played. They use TF2's own sounds now.

- **No more `!side` tip on `mvm_` maps.** The chat offered a vote for the other side there, and the vote was always refused.

- **`sm_aot_maps` and `sm_aot_check` say what the default mission is.** They called it "random" as if that were a mission's name.

## 1.5.13

Two missions play all their robots again.

### Fixed

- **Cliffside Clashing can be won.** In wave 5 two groups of robots waited for each other, so neither came and the wave never ended (`int_cliffside_clashing`).

- **Wave 6 of Endothermic Espionage sends all its robots.** The wave was won as soon as its first robot died, because the groups after it waited for each other (`adv_endothermic_espionage`).

- **The mission check finds groups that wait on each other.** `check` names the wave and the groups, in your own missions too.

## 1.5.12

Robots bank their points on every Player Destruction map, robots and humans on BLU can take reactor cores on Robot Destruction maps, and the gates of rd_asteroid open again.

### Changed

- **Player Destruction and Robot Destruction are scored TF2's own way.** On Player Destruction maps whoever carries points banks them by standing in the open capture zone, one at a time, and the map's own rules open and close that zone. On Robot Destruction maps BLU can pick up reactor cores, which Mann vs. Machine does not allow by itself. A wave is lost when the robots reach the map's score. When humans attack as BLU, the same score wins them the wave. This was in 1.5.11 as a test, switched off; it is on now. A server whose `aot.cfg` has `aot_pd_rd_scoring "0"` keeps the old way: set it to `1` and change the map.

### Fixed

- **Robots can bank on Player Destruction maps whose zone they cannot walk to.** On seven of TF2's twelve maps, such as pd_pit_of_death_event and pd_monster_bash, the zone lies in an underworld or on an island, so robots that had collected points could not bank them. When the robots attack, AOT puts the zone at the open teleporter, or on the nearest ground they can reach. The underworld of pd_mannsylvania opens during waves now.

- **Humans attacking on pd_mannsylvania have 8 minutes, not 30 seconds.** AOT took the map's countdown to the start for the time BLU has, so every wave was lost after half a minute. Every Player Destruction map now gives BLU the time of `aot_attack_time`.

- **The gates of rd_asteroid open again.** Since 1.5.11 they stayed shut after a wave began.

- **pl_frontier_final goes back to its start after a won wave.** Its round restart did not come when the cart had hardly moved, so the next wave began with the cart away from its start and a point still captured.

- **Robots go for the cart on pl_citadel.** The map's script changes the kind of its cart, and AOT did not find it: the robots went for the players instead.

- **cp_carrier plays as attack/defend.** AOT took it for Capture the Flag because of the flag that makes a player the Carrier. The objective is its two control points, and the attack/defend capture rules count there now.

- **Robots take the points of cp_carrier in every wave.** The map moves the place the Carrier walks to once its first point falls, and AOT did not move it back after a won wave: from wave 2 on the robots stood before the shut doors of the second point.

- **cp_cloak and cp_standin_final have an objective.** All their points start neutral, and AOT looked only for a point that starts as RED's: humans on BLU won nothing by capturing, and RED lost nothing. The side that attacks now completes the objective when it owns every point.

- **The cart decides the wave on Payload Race maps.** Their points start neutral too, so a cart at the end of its track changed nothing: RED lost no wave and humans on BLU won none. The attackers' own cart at the end of its track is the objective now, on every such map and in each stage of the ones with several.

- **The robots' cart moves again on plr_matterhorn after a won wave.** The map blows the cart up at the end of its track and tells its own logic to stop moving it. AOT made the cart again but did not undo the second part, so in the next wave the robots stood at a cart that never moved.

- **cp_sulfur plays as attack/defend.** AOT took it for King of the Hill because the map keeps time with a hill's two clocks. BLU takes its four points one after the other now, and has the time of `aot_attack_time` when humans attack.

- **BLU's spawn gates on cp_gravelpit_snowy stay shut until the wave starts.** The map opens every door itself at each round start in Mann vs. Machine; AOT shuts the gates again.

- **BLU's spawn gates stay shut after a won wave too.** On cp_gravelpit_snowy AOT shut them, and then opened them again as it put the map back for the next wave.

- **Robots find their way on tc_hydro after a round restart.** TF2 looked for shut walls before the map had opened them, so from the second round on the robots stopped in front of open ways. TF2 looks again now when the robots find no way to their goal, on every map.

- **A won wave no longer restarts the round on pl_humidity_rc5.** The map has a leftover part for a cart that does not exist, and AOT took that for a cart the map had removed.

- **Humans attacking on Zombie Infection and Versus Saxton Hale maps have no time limit.** They win by destroying every robot, but AOT took the map's own timer for their limit: on zi_woods every wave was lost after 160 seconds.

- **The cart goes back to its start after a won wave on plr_matterhorn and pl_citadel.** Both maps move their cart with their own script or relays, and AOT did not put those back: the next wave began with the cart partway along the track.

- **The robots of arena_lumberyard_event can win and lose a wave like on other Arena maps.** The map's script ended the wave as soon as the first robots were dead, because it saw a team with nobody left. AOT leaves that script out now, so the map no longer turns dead players into ghosts.

- **The intel of ctf_foundry is there when the next wave starts.** The map switches it off for 25 seconds after a capture, and that ran on into the next wave.

- **cp_cowerhouse plays as attack/defend.** AOT took it for Player Destruction because the map borrows that mode's score display. The robots go for its control points now.

- **A wave can be won on the point of arena_afterlife.** The map plays Arena with its own script, and AOT did not see that.

- **Doors go back to their start after a won wave on payload maps whose cart never moved.** They stayed as they were, such as the walkways of pl_rocketravine_b6.

## 1.5.11

Humans attacking as BLU no longer die at every respawn once the robots a wave needs are destroyed, a won wave no longer restarts the round in any mode, and BLU's spawn gates shut again before the next wave.

### Changed

- **Attack/defend points take twice the map's own time, not up to six times.** Humans attacking as BLU on maps such as cp_outpost, cp_dustbowl and cp_gravelpit race the clock, but their captures were slowed as much as on 5CP maps: with two players on a tf2x1000 server a 14 second point took 85 seconds. It takes about 37 now, every player on the point speeds it up, and it falls back at the map's own speed. Maps where the humans defend and 5CP maps such as cp_badlands stay as they were. New settings: `aot_cp_ad_cap_time` (2.0), `aot_cp_ad_cappers` (0: all) and `aot_cp_ad_decay` (0: the map's own). A server's own `aot.cfg` needs no change.

- **A won wave restarts nothing, in every mode.** On King of the Hill, Capture the Flag, Arena, Player Destruction, Robot Destruction, Special Delivery, PASS Time, VSH, Zombie Infection and payload race maps the wave used to end with a round win, which put everybody back in spawn. The wave ends as in Mann vs. Machine now, on control point and payload maps too: players keep their place, buildings, money and upgrades, and AOT puts the points, clocks, doors, carts and intel back for the next wave. A lost wave still restarts the round. So does a map that goes on to its next stage, and pl_frontier_final, whose cart cannot be put back. Where AOT cannot end a wave this way it restarts the round as before and says why in the log.

### Fixed

- **BLU's humans live on after the last robot a wave needs.** Once only support robots were left, TF2 killed every player on BLU, again at every respawn, until the time ran out. It does this to clear out the robots, which play RED when the humans attack. AOT keeps the humans alive now: they can destroy the robots that are left or take the objective until the clock runs out. A player's own `kill` and `explode` work as before. The release has a new file for this, `addons/sourcemod/gamedata/aot.games.txt`: copy it with the plugin.

- **BLU's spawn gates are shut again before every wave.** Some maps, such as cp_outpost, delete their setup gates once they have opened. After a won wave the gates were gone, and players were held in the spawn by something they could not see. AOT makes the gates again, shut, and they open as the next wave begins. A gate that shuts on a player moves the player out of it. Where a spawn has no gate of its own, players see blue beams across the exit until the wave begins.

- **BLU players who cannot move are freed.** A second after a wave begins, and after each respawn, AOT checks every human on BLU: one that is frozen or wedged in the map is freed at once. During the wave it frees one who tries to walk with nothing in the way and gets nowhere. The server log says for every wave how many can move, and for each player it frees what held them.

- **No control point can be captured before a wave begins.** Mann vs. Machine never shuts the points, so on 5CP maps such as cp_sunshine a player could walk to the middle and take it before wave 1, and between waves. Every point is locked now until the wave begins, for both teams and on every map with control points, and the HUD shows the lock. The points then open in the map's own order. The server log says when they are locked and when they open.

- **Maps with a point part and a cart part play both.** cppl_gavle starts with control points and goes on with a payload cart. AOT took it for a payload map in both, also in the first, which has no cart. It now looks at each part as its round starts: points in the first, the cart and its Tanks in the second. With humans defending, every wave is the map's first part. With humans attacking as BLU, the waves go through all parts.

- **Humans on BLU no longer sound like robots.** TF2 gives everyone on BLU robot footsteps, a robot voice and robot fall and death sounds in Mann vs. Machine. Humans on BLU get their normal ones now. As a server cannot see what floor a player walks on, their steps sound like concrete everywhere, or like water in water. Turn it off with `aot_blu_human_sounds 0`.

## 1.5.10

Shots hit the whole Tank on payload maps, the payload cart is solid and faces the right way when it comes back after the last Tank, and carts that a map turns on late are found.

### Fixed

- **Shots hit the whole Tank.** On payload maps, where a Tank is as big as the cart, TF2 shrank its solid box twice: at 35% of TF2's size the Tank stopped shots with only 12% of it, so rockets, arrows and bullets went through most of what players saw. The box is as big as the Tank now and turns with it.

- **The payload cart is solid and faces the right way when it comes back.** After the last Tank the cart could face backwards and let players and shots through until robots pushed it, and players could end up stuck inside. It comes back facing along its track, solid at once, a player in its place is put beside it, and it rolls back after the map's own time. A cart that was rolling back as a Tank came rolls back again after it.

- **A cart the map turns on late counts in that round.** pl_chilly and pl_terror_event turn their cart on 1 to 1.2 seconds into the round. AOT looked half a second to a second in, took the round for one without a cart, and skipped its Tanks. It now looks once more 1.5 seconds later for both the round and the Tank route.

- **The payload bar no longer stops and jumps with a Tank.** Since 1.5.9 it follows the Tank ten times a second, but where a map's track has points close together it jumped ahead and stood still for up to 0.9 seconds until the Tank caught up, and it waited up to 0.4 seconds at other points of the track. It moves on evenly now.

- **No more waves without robots on ctf_haarp.** With the humans on BLU, each wave is played on another stage. TF2's navigation mesh for ctf_haarp covers only the first stage, as the map has no way to walk from one to the next, so nearly no robots came in the second and third. AOT now leaves out a stage its robots cannot start in: on ctf_haarp every wave is the first stage. On other maps in stages AOT makes a mesh that misses a stage again, once, with the doors between the stages open, the next time the map runs on an empty server.

- **`aot_version` shows the version that runs.** After an update at a map change it kept showing the old version until TF2 restarted.

## 1.5.9

Control points are taken by holding them, not by a robot count, the payload bar moves smoothly with a Tank, and the mission menu shows each mission once. The crash after a round win, fixed in 1.5.8, stays fixed. Update every server on 1.5.8 or older.

### Changed

- **Control points are never locked behind a robot count.** On control point maps the humans' next point no longer waits until they destroy 40 to 60% of the wave's robots, and the lock messages in chat and on the point are gone with it. The map's own order of points stays. Taking a point is harder through its capture time instead: about four times the map's own time for that point (it was two), growing with more humans and on x10 and x1000 servers up to six times (it was three). A robot on the point still blocks the capture. The new defaults are `aot_cp_gate_share_max 0`, `aot_cp_cap_time 4.0` and `aot_cp_cap_time_max 6.0`; `aot_cp_gate_share_max 0.6` turns the lock and its messages back on. **Updater keeps your `cfg/sourcemod/aot.cfg`, so a server that has these three lines in it must change them there.**

- **The payload bar moves smoothly with a Tank.** It was brought up to the leading Tank once a second, so it moved in steps behind it. It is brought up ten times a second now.

- **The mission menu shows each mission once.** 18 missions were listed two or three times under one name: AOT's copy, TF2's own file and a copy made for one map. On payload maps the version with Tanks now says so, for example "Mech Mutilation [Tanks]", as does every other mission that sends Tanks there. On other maps, where a Tank comes as a giant, each mission is there once, and a map with its own copy shows only that one. The votes, chat and `sm_aot_missions` use the same names, and the random pick at map load counts each mission once. A version the menu leaves out still runs by its name, so votes by name, server settings and saved map lists keep working.

## 1.5.8

A TF2 server running Attack on Teufort no longer crashes after a round win on maps with a small nav mesh and many robot spawn points, seen on cp_orange_transport_alpha3. Update every server on 1.5.7 or older.

### Fixed

- **The server stays up after a round win.** AOT adds robot spawn points for every mission a map can switch to, and all of them were on at once. TF2 lists each exit of a spawn room once per spawn point in it that is on, and on cp_orange_transport_alpha3 that list got longer than the nav mesh (1674 entries for 1212 areas), so the server read past its end and crashed when the winning side's bots went looking for the losers. Only the spawn points the running mission uses are on now; the others come on when a mission that uses them loads, from a vote, the menu or the server console.

## 1.5.7

Robots keep the payload cart on maps that swap or stage their carts, giants stop shrinking at every narrow place, robots get out of the spawn rooms on ctf_thundermountain and pl_wutville_event, and the side vote counts the players there when it ends. Update every server on 1.5.6.

### Fixed

- **Giants shrink out on the map at most twice a life.** A giant that could not get past a narrow place was shrunk, grew back once past it and wedged again at the next one, so on cp_process_final one giant shrank at each of five places on the way to the middle point. A giant now grows back once a life; shrunk out on the map a second time, it keeps the smaller size until it dies, and the log line says which. Sizes in the log print rounded (1.30, not 1.29), and the spawn wedge line comes once per spawn spot and map, with its position and the robot's size.

- **Robots leave the spawn rooms their nav mesh cannot leave.** On ctf_thundermountain (RED) and pl_wutville_event (BLU) the robots' spawn room has no nav path out, so robots stood in it. They now start on the ground just outside it.

- **Robots keep the payload cart when a map hands its watcher another one.** pl_embargo switches its cart's watcher off and on again to put the bomb on its truck and back, some staged maps switch one stage's watcher off before the next one's comes on (pl_goldrush and pl_hoodoo_final 14.5 seconds later), and pl_corruption switches its watcher off while its cart waits; a look in that moment sent the robots after a player. They now stay on the last cart until another watcher comes on or the round starts again. A wave won while the truck carried the bomb no longer puts the truck on the bomb's rails for the next wave: each watcher gets back the cart it had at the round start. The round's log line also counts carts of no team, which most payload maps have, instead of reading 0 carts on.

- **A mode a host plugin sets before the map loads is kept.** `AOT_SetMode` called while plugins load, before the map has its gamerules, is now played once the map starts instead of `aot_mode` overwriting it. As since 1.5.4, setting the mode that early logs no error.

### Security

- **The side vote counts the players there when it ends.** A side vote's yes votes now count against the humans on RED and BLU when the vote ends, not against how many were there when it started: a player who left or went to spectate no longer holds the vote back, and one who joined a team meanwhile counts as a no. Only the votes of players still on a team count. The server log names both counts. The docs and `aot.cfg` now list `aot_team_vote_cooldown` (120 seconds) and `aot_team_vote_fail_cooldown` (300 seconds).

- **The release is built by a pinned pipeline.** Every action in the build and release workflows is pinned by its commit and Bun by its version, each SourceMod compiler archive is checked against a pinned SHA-256 before it is used, and the files Updater serves are built only from a previous release zip that matches its published `.sha256`.

## 1.5.6

pl_embargo and other maps with a large nav mesh now play their waves. Update every server on 1.5.5.

### Fixed

- **Big maps keep playing after the mission loads.** On pl_embargo, the plan for where robot Engineers build their nests ran past SourceMod's script time limit about 10 seconds into the mission, so the wave broke. AOT now reads each nav area's row in one go and skips areas already too far away.

## 1.5.5

Big maps such as pl_embargo load their mission again, control point maps are harder for the humans, and fixes for Tanks, BLU and Zombie Infection. Update every server on 1.5.4.

### Fixed

- **Big maps load their mission.** On a map with a large nav mesh, such as pl_embargo, AOT's check at map start ran past SourceMod's script time limit, so no mission loaded. AOT now reads the `.nav` file in blocks and tests each area once, so the check finishes and Tank routes, stuck checks and robot nests start faster on every map.
- **A Tank sent after the last one died starts where that one got the cart to,** even when the map rolled the cart back in between (the lift at the end of Hightower).
- **Attacking as BLU, a human who respawns as a wave is won** now waits in BLU's spawn room until the next wave, like one who spawned between waves.
- **Zombie Infection: the infected keep melee only.** The spawn could give them their loadout back, such as a Spy's sapper; they are now melee-only again right after it.

### New

- **Control point maps are harder for the humans.** In a wave, the humans' next point stays locked until they destroy a share of the wave's robots (40% in wave 1, a little more each wave, at most 60%), and again after each point they take. TF2's HUD shows the lock, and chat and a hint say how many robots are left. The humans' captures take twice the map's time (more with more humans and on x10 and x1000 servers, at most three times), only the first two humans on a point speed it up, and a capture nobody stands on falls back in 12 seconds. A few robots hold the humans' next point or go back for a point they lost. Every number is an `aot_cp_*` setting, and `aot_cp_rules 0` turns it all off.

## 1.5.4

Robots now play the objective of seven more kinds of maps, Tanks stay on payload maps, the humans can attack as BLU with their own clocks and gates, and a security fix for custom maps. Update every server that runs 1.5.0 to 1.5.3.

### Security

- **Custom maps can no longer reach server commands.** A name taken from a map or a file now reaches a server command only as one quoted plain word, and a population file can name only files in its own folder. Servers on 1.5.0 to 1.5.3 that load maps from outside sources should update.
- **The side vote needs a real majority.** It now counts yes votes against the players on the server, with a wait between votes, so one player can no longer pass it alone.
- **Nobody joins while the nav mesh is built.** Players wait until AOT has finished building a map's nav mesh.

### New

- **Robots play seven more map modes.** On Special Delivery maps the robots take the Australium and ride it to the rocket; on PASS Time they carry the JACK into RED's end zone and throw it through the goals; on Arena they capture the middle point once it unlocks; on Robot Destruction they go for RED's robots and the cores they drop; on Player Destruction they bank the points they pick up. Each wave is lost when the robots reach the map's own goal or win score. Versus Saxton Hale maps end each wave with a giant robot Hale boss, scaled to the players, that super jumps, slams the ground and stuns with its rage. On Zombie Infection maps a human who dies joins the robots with melee only until the wave ends, and the wave is lost when every human is infected.
- **Robots spread over every open control point.** On maps with several points open at once, robots no longer all run to the first one.

- **AOT reads more kinds of maps.** Territorial control, attack/defend and payload race maps in several stages, maps with both flags and points, Medieval, Mannpower, Versus Saxton Hale and Zombie Infection maps are now told apart by the map's own entities, and AOT checks again at every round start, so a stage that plays differently is followed. The server log says which mode each map and each round plays. Special Delivery still goes by the `sd_` name, and the log says whether the map's neutral Australium and capture zone confirm it.

- **Tanks scale with the players and the server.** A Tank's health and damage now follow the number of humans fighting it (six play a mission as it was made, fewer make it weaker, more give it more health) and the server's weapon mod (x11 with tf2x1000, so a Tank is no longer gone in seconds on an x1000 server). When players join or leave mid-wave the Tank keeps its share of health, and the chat shows its health each time. `aot_tank_scale` and `aot_tank_server_scale` set it.

- **Giants grow when they leave the spawn room.** Giant robots now spawn at normal size, so they fit through a normal map's spawn room doors, and grow to their full size, with the giant's entrance sound, the moment they step out. Their health, attributes and giant status stay the same, and they do not shrink back. `aot_giant_grow 0` turns it off.

- **BLU waits behind its gates.** When the humans attack on BLU, the spawn gates now stay shut through ready-up and open when the wave starts, as at the end of a normal setup. Before, Mann vs. Machine opened them at the round start. On maps without such gates, BLU players who spawned between waves stay in the spawn room until the wave starts. `aot_blu_spawn_hold 0` turns it off.
- **Robots defend ahead of BLU.** When the humans attack on BLU, normal robots now spawn at hidden spots near the next checkpoint or point, out of the humans' sight and never behind the cart, like defenders holding the point, instead of in a spawn room they often could not leave. A robot still in its spawn room after 10 seconds is moved there too. Giants and Tanks keep their usual spawn. `aot_defend_spawn 0` turns it off.

- **Other plugins can ask what a map is played for.** On an AOT map TF2 says Mann vs. Machine, but only `mvm_` maps have a bomb. The new `AOT_GetObjective` native, the `AOT_OnObjectiveChanged` forward and the read-only `aot_objective` cvar say whether the map is played for the bomb, a flag, a payload cart, control points or a hill, so quest and contract plugins offer only tasks the map can have. The plugin API is now at level 5.

### Fixed

- **Wave clocks you can see.** Mann vs. Machine draws its wave panel where TF2 draws its clocks, so the round timer of a map the humans attack sat on top of the wave bar, and both King of the Hill clocks were hidden behind it. AOT now also writes the clocks under the wave panel, in team colours, with any HUD. `aot_clock_hud 0` turns it off.
- **Both King of the Hill clocks run.** RED's clock stood still while RED's humans held the hill. Now each team's clock runs while that team holds the hill, in every team mode, and the team whose clock runs out wins the wave: RED's humans win a wave by holding the hill too, with robots left.
- **The announcer on BLU.** With the humans attacking as BLU, killing the last robots played "don't all die at once", meant for RED's humans. Now that line plays when every BLU human is dead, and the hatch alerts about the humans' own Tank and bomb stay silent. RED's humans hear what they always did. `aot_blu_announcer 0` turns it off.
- **BLU keeps its place between waves.** With the humans attacking as BLU, a new wave no longer sends living players back to their spawn room: only the dead respawn, and anyone in the robots' spawn room is sent home. The cart stays at its checkpoint.
- **Embargo and carts that change hands.** On Embargo the bomb is flown in during the setup, which never ran in Mann vs. Machine, so the robots found no cart. AOT now runs it, and the robots follow the bomb onto the truck and the crane to the end. On other maps where a stage moves the cart on a flatcar or a lift, the robots follow the cart that is in play.
- **Tanks only on payload maps.** On a map without a cart, a mission's Tanks are now a Giant Heavy each, for the same money, so the wave panel, wave bar and money no longer count a Tank that never comes.
- **Tanks follow the payload.** On payload maps the payload bar now shows where the leading Tank is and stays where the last Tank got to; the next Tank starts there instead of back at the first cart start. A Tank that takes a checkpoint plays TF2's own capture sound, announcer line and HUD flash, also on payload race maps. Only players can hurt a Tank, so map hazards and the end-of-map explosion no longer kill it.
- **Normal robots keep normal size.** A robot no longer keeps a giant's size from its player's last life, and a giant's growth stops when that life ends. Each wave logs how many robots had the wrong size.
- **Spawn rooms the nav mesh shuts in.** Robots now get out of spawn rooms that the map's nav mesh closes off.
- **Doors after a won wave.** A locked door the map had open is opened again after a won wave.
- **Helltrain.** A player who leaves on Helltrain no longer stops the server.
- **Setting `aot_mode` early.** Setting `aot_mode` before a map has loaded no longer throws "Gamerules lookup failed".
- **Safer files.** AOT writes its files whole or not at all, applies each change once, and retries with time limits. Capture rewards and collected leftover cash leave an `aot_trace` line saying who got how much and why.

## 1.5.3

Robots no longer stand in their spawn room on maps where they cannot walk to the objective, and more payload maps start the next wave without a round restart.

### Fixed

- **Robots that cannot reach the objective.** On about 20 maps the cart, point or hill stands on ground that robots cannot walk to, so they found no way and stood in their spawn room until AOT moved them out. AOT now looks for a way from a robot to the objective. When there is none, the robots go for the nearest ground they can reach, and back to the objective once the way opens. The server log says so once per objective.
- **Spawn rooms with no way out for robots.** TF2 keeps robots in a spawn room that counts as both teams' own, or behind a door it does not know will open (Undergrove, Watergate). AOT now opens those ways for them.
- **Arena maps.** Some arena maps open their spawn doors only when an arena round starts, which never happens in Mann vs. Machine. AOT now starts it, so the doors open.
- **The cart goes back on more payload maps.** A cart that the map blows up at the end of its track, moves before the wave, or lets roll on after the wave is now put back where the round started, with the parts that belong to it. On Vigil the cart no longer sinks into the ground, and on Hightower it can be pushed again in the next wave.

## 1.5.2

Fixes maps without robots on a server that was empty when the map loaded, and robots that stood in their spawn room on control point maps.

### Fixed

- **Missions on an empty server.** An empty TF2 server sleeps. With Rafmod (sigsegv-mvm) installed, a map that loaded on a sleeping server never got its mission, so the first player to join found no robots. AOT now keeps asking, and the mission loads about 10 seconds after that player joins. The server log says `TF2 has loaded <mission>.pop` when it does.
- **Gate robots on control point, King of the Hill and arena maps.** The Mannhattan-style gate robots had no capture zone to walk to on these maps, so about ten of them stood in their spawn room each wave until AOT moved them out. They now walk to AOT's marker on the point, keeping their hats and items.

## 1.5.1

A won wave on a payload map no longer restarts the round, the HUD shows the cart, and each map load picks a new mission.

### New

- **The cart goes back without a round restart.** After a won wave on a payload map, AOT puts the cart, its control points, doors, setup timer, respawn times and money back where a round start would, so the next wave starts at once. Maps that cannot be put back this way, such as Frontier, keep the round restart.
- **Random missions.** `aot_default_mission` is now `random`: each map load starts a mission the map can run, never the one it ran last. A map file with `fixed = yes`, or a mission name in `aot_default_mission`, still locks a map to one mission.

### Fixed

- **Payload HUD.** Payload maps show the cart's track and checkpoints instead of the control point row, and payload race maps show both carts.
- **Stages on payload race maps.** Both carts of each stage are placed and held, the attacking side's first. Stages come from any map's own rounds, with no list of maps.

## 1.5.0

Humans attacking on BLU now play by the map's own rules: its clock, its respawn times, its stages. Tanks are back, on BLU's side, and `!side` switches without loading the map again.

### New

- **The map's own round timer.** A wave on BLU runs on the timer the map brings, on TF2's own clock at the top of the screen: 4:30 on Dustbowl and Gold Rush, 9:00 on Thunder Mountain, with the time the map adds for each point or checkpoint, TF2's overtime and the announcer's countdown. King of the Hill keeps its two clocks. AOT's own `Time left` text is gone. Only a map without a timer, such as 2Fort, gets AOT's time (`aot_attack_time`, 8 minutes), on the same clock.
- **Stages.** Maps with stages (Dustbowl, Gold Rush, Hoodoo, Thunder Mountain and others) play them in order, one per wave, and start again at the first after the last. Win a wave and the next stage opens with its own doors, spawns, points and cart. A lost wave plays the same stage again. Before, BLU played stage 1 every wave.
- **Tanks on BLU's side.** On payload maps a wave's Tank is now BLU and drives the cart's track for you, and the robots go for it and shoot it. It has 35% of its mission health (`aot_blu_tank_health`), so the robots can stop a Tank nobody protects. A Tank that reaches the end wins the wave; if the robots destroy it, the wave goes on with the cart.
- **`!side` without a map reload.** Switching between RED and an attacking BLU keeps the map running: the round restarts at the same wave, everyone keeps their class, credits and upgrades, and the robots come out of the other base from then on. Only a switch to or from a defending BLU (`aot_blu_role defend`) still loads the map again. Tested with bots only so far.

### Changed

- **Tanks are the size of the payload cart.** TF2's Tank is far wider than a cart's track, so on payload maps it went through walls, gates and ceilings. The Tank and its collision box now shrink to the cart of the map it is on, for both sides. `aot_tank_size` sets one size for every map instead; `1` is TF2's own.
- **The map's own respawn times.** Humans attacking on BLU respawn as the map says, in TF2's respawn waves. `aot_blu_respawn_time` is now `-1`, which means just that (5 seconds when BLU does not attack). A server whose `aot.cfg` still has `5` keeps 5 seconds.

### Fixed

- **Picking up cash on BLU no longer risks a trip to the spectators.** For a moment after each pickup the game saw that player on RED, and a team change in that moment sent them to the spectators. Their team is right again at once, and the same cash is never paid twice.
- **Robots come on more maps.** Robots walk up to a spawn room with the defenders in it instead of standing in their own, go for a point whose middle is off the navigation mesh, and start on the ground on zi_woods and vsh_outburst. The gates of rd_asteroid open when a wave starts, Hydro starts at the point of its first round, and a map file can say where the robots start (`[starts]`, used for pd_circus, koth_krampus, vsh_distillery and vsh_maul). A Workshop map's own embedded mesh counts as its mesh.
- **A wave no longer stops because one robot has no room to spawn.** TF2 kept trying the same corner of a spawn room, so on Gold Rush the Tank never came. Each robot spawn point is now checked for room and moved if it has none.
- **No stray intelligence icon on hold-the-flag maps** such as htf_marshlands.
- **Robot Engineers build nests on more maps:** small and narrow ones, maps whose spawn rooms have no way out on the navigation mesh (koth_slime, pl_wutville_event), and maps with unfinished nests of their own (pl_breadspace).
- **A robot put outside its spawn room can walk on from there.** It was put on the nearest ground, which on cp_priderock_rc1 is a pit under the room. Now it only goes where the mesh has a way to the robots' goal.
- **Humans can buy upgrades on maps with no resupply cabinet.**
- **No more script error after a won wave on payload maps** (`WinAotRoundForBlu`), and the entity that restarts the round no longer stays on the map.
- **cp_freaky_fair** runs with TF2's own upgrades and no longer stops the server.
- **Robots leave their spawn room as soon as a wave starts.** On maps with setup gates, such as Upward, Badwater and Frostward, AOT opened the gates for the wave, but TF2 still counted the way out as closed. The robots stood in their spawn room for half a minute until AOT moved them. TF2 now looks at the gates again when they open.
- **Robots on payload maps go for the cart on servers with Rafmod.** Rafmod can save entity slots by creating some map entities without one, and AOT's orders to the robots were lost on those, so they ignored the cart. Tanks, stages and the cart's track had the same weakness.
- **The mission also loads on a fresh server with Rafmod.** Rafmod refuses every mission in a map's first ten seconds, and the map then had no robots. AOT now checks that TF2 runs the mission and asks again until it does.
- **`!missions` opens the mission menu,** the same as `!mission`. Only `!mission` worked, so typing `!missions` showed nothing. When the menu cannot open, chat says so.
- **Players hear the robots:** their footsteps, engines and the Sentry Buster are loaded on every map.

## 1.4.1

### Fixed

- **No intelligence icon over the payload cart.** On Payload, control point and King of the Hill maps, players saw a CTF intelligence icon over the cart or the point: the marker that tells the robots where to go. Only robots need it, and it is no longer sent to players.
- **No intelligence icon all game on CTF maps.** The icons and their compass arrows were on everyone's screen from start to end. Now RED's intelligence shows only while somebody carries it, and BLU's own never. A dropped one is switched off for one second, then robots can pick it up again. Players on BLU who have to find RED's intelligence still see it.
- **Robots come on more maps.** Maps whose navigation mesh misses the robots' spawn get a fitting mesh, and on maps with several rounds the robots start in the round the map plays first (cp_dustbowl, cp_frostwatch, plr_pipeline and others).
- **A won wave no longer says it failed** while the humans attack on BLU.

### New

- **Restart the running wave:** `sm_aot_restart_wave` for admins and `AOT_RestartWave` for other plugins. The wave starts again from its checkpoint, with credits, upgrades and the map put back.

## 1.4.0

Humans on BLU are now really BLU: they spawn in BLU's own base and attack, and the wave's robots play RED and defend RED's base. The map is no longer reversed.

### New

- **BLU attacks.** In team mode with the humans on BLU you play BLU's own objective from BLU's own spawn: push the cart on Payload maps, take the points on attack/defend and 5CP maps, carry RED's intelligence home on CTF maps, take the hill and hold it on King of the Hill. The robots come out of RED's base as RED and go for whatever BLU attacks next: the cart, the next point, the hill, or the BLU human carrying the intelligence.
- **Winning a wave.** Complete the objective, or destroy every robot of the wave, and BLU wins the wave: the cash still on the floor is paid to you and the next wave starts; after the last wave the mission is won.
- **A clock for each wave.** BLU has 8 minutes (`aot_attack_time`) per wave to complete the objective, shown at the bottom left above your money. When it runs out the wave is lost.
- **`aot_blu_role`** picks how humans on BLU play: `attack` (the default) or `defend`, the reversed map of 1.3.0, where the map loads with its teams swapped and the robots attack.

### Changed

- With the humans attacking on BLU there are no Tanks: they need a track the robots push, and the robots defend.
- The map loads again when the side changes, as in 1.3.0, since the robots' spawns move to RED's base as the map loads.

## 1.3.1

### New

- **BLU humans see their credits.** TF2 draws its credits panel for RED only, and no server setting changes that, so a BLU human could see their money only at the upgrade station. AOT now writes it where TF2's panel sits, at the bottom left: a green `$` and the amount, kept up to date within half a second. It stays up while you are dead, as TF2's panel does. `aot_blu_cash_hud 0` turns it off.

## 1.3.0

Humans on BLU now get the whole game reversed, on every map: the wave's robots play RED and attack, the humans defend as BLU, and there are no extra bots.

### New

- **The reversed map.** In team mode with the humans on BLU, the map loads with its two teams swapped. The robots come out of the attackers' spawn as RED and play the map's own objective: they push the cart on Payload maps, take the points in order on attack/defend maps such as Dustbowl and Gravel Pit, take BLU's intelligence on CTF maps, hold the hill on King of the Hill, and take your points on Badlands. Spawn rooms, doors, resupply cabinets, upgrade stations, control points and the map's gates change sides with the teams, with no map file of its own needed.
- **The robots keep their perks on RED:** endless ammo and metal, a full cloak, uber in their spawn room. Tanks and gate robots play RED with them. A dead robot goes to spectator, as on BLU.
- **The wave starts 10 seconds after every BLU human has pressed F4.**
- **BLU humans collect the cash** the robots drop, since TF2 gives none to bots; every BLU human gets each pickup.
- **`aot_team_start` is `random` again** by default, as in 1.2.0: each map picks RED or BLU for the humans. `red` keeps the humans on RED, `blu` reverses every map.
- **A Tank takes over from the cart** on payload maps: it starts where the robots have pushed the cart, not at the start of the track, and its health is cut to the share of the track still ahead, never below a quarter of its mission health. A wave's first Tank, with the cart not moved yet, keeps its full health.
- **Gate robots work as on Mannhattan.** On control point and King of the Hill maps the gate robots go for the points their team can take, beside the other robots. Once no point is left for them, and from the start on CTF and payload maps, every robot turns into an ordinary bomb robot, as Mannhattan's last gate does, so no gate robot waits in its spawn with nothing to do.
- **Robot Engineers build on normal maps.** TF2's robot Engineers build only where a map marks a nest, and only `mvm_` maps have them, so on other maps they stood with a wrench and built nothing. AOT now marks up to 8 nests, each a sentry and a teleporter, along the robots' way from their spawn to the humans', worked out from the map's navigation mesh. A map without a navigation mesh, and one whose defenders spawn close to the map's middle (Badwater), gets none: TF2 skips nests near the middle on a map without a bomb.

### Changed

- **Switching sides loads the map again,** and the mission starts from wave 1: the teams are swapped as the map loads. `!side` and `sm_aot_side` say so; a switch asked for during a wave waits for the end of that wave.
- `mvm_` maps keep the humans on RED: they are made for robots on BLU.

### Fixed

- **Attack/defend maps** (Dustbowl, Gravel Pit, Egypt and others): the robots stood in their spawn for the whole wave and never took a point. These maps mark the first point of each stage as needing only itself, which TF2 reads as free to take; AOT read it as a point still to take first, so the robots had no point to go for. AOT now reads it as TF2 does, and only aims at points of the stage being played. AOT also ends the setup clock that Mann vs. Machine keeps paused on such maps, so the map's own end-of-setup outputs run. It happened with the humans on either side.
- **Saxton Hale and Zombie Infection maps** (vsh_, zi_): the game mode's script took the teams and the round over, so the robots joined the wrong team and no wave could be won. AOT now leaves that script out, and the map plays as a normal map with waves. Hell of a Mann (Outburst) goes with Saxton Hale: it removed the robots' spawn points.
- **Maps whose spawn rooms change with each round** (Premuda, Mojave): AOT found no spawn for the robots and no robot came out. AOT now uses the spawns the map gives BLU in the round it plays first. It happened with the humans on either side.
- **Mannpower maps** (Hellfire, Thunder Mountain): AOT leaves Mannpower out, and turns it off when the map before was one, as its power-ups and grappling hooks are no part of Mann vs. Machine.
- **Tanks open the gates on payload maps:** a Tank now takes each checkpoint as it reaches it, as the cart would, so the map opens its gates further down the track and moves the attackers' spawn forward. The gates stayed shut in front of the Tank and the robots behind it.
- **A Tank stuck on a payload map** (pl_permafrost and others): a Tank that leaves the track or stops getting further is put on the next point of its track, past whatever held it, and one that sits at the end of the track gives the robots the round.

### Known limits with the humans on BLU

- A lost wave shows "BLU wins" on the scoreboard: TF2 ends a lost Mann vs. Machine wave with a win for its invaders' team, which is BLU.
- When the last robot of a wave dies TF2 kills everyone on BLU, as it does robots that are left; you respawn at once.
- RED's robots sound like human mercenaries, and Sentry Busters do not come for BLU's sentries.
- A map that runs its own VScript (other than Saxton Hale and Zombie Infection) keeps the script's own team checks; the server log names such maps. Painted props (a team-coloured door or sign) keep their colour.

### Upgrading from 1.2.1

Updater installs it on its own. Without Updater, unzip over your server's `tf/` folder and change map. If your `aot.cfg` sets `aot_team_start "red"` from 1.2.1, change it to `random` or `blu` to play reversed maps.

## 1.2.1

### Changed

- **Humans play RED in team mode, and AOT adds no bots to RED.** With the humans on BLU, 1.2.0 filled the empty RED team with TF2's own bots. That was not Mann vs. Machine, so it is gone. BLU opens in team mode again once the wave's robots can play RED themselves. `!side` and `sm_aot_side blu` say so, and `aot_team_start` other than `red` plays RED.
- **Every source file names its license**, GPL-3.0-or-later, and `!version` says so with a link to the source.

### Removed

- `aot_team_red_bots` and `aot_team_red_bot_skill`, with RED's bots. A server's `aot.cfg` that still sets them only logs an unknown-command line.

### Upgrading from 1.2.0

Updater installs it on its own. Without Updater, unzip over your server's `tf/` folder and change map.

## 1.2.0

All humans now play one side together: RED or BLU, never some of each.

### New

- **Team mode, the new default (`aot_mode team`).** Each map picks at random whether the humans defend on RED or attack with the robots on BLU. Every team a human picks (the team menu, `jointeam`, `!blu`, `!red`) puts them on that side; spectator stays open.
- **`!side` votes to switch sides** between waves (60% yes by default, `aot_team_vote_percent`). An admin's `!side`, or `sm_aot_side red|blu`, switches at once; asked for during a wave, the switch waits for the end of that wave. The mission carries on at its wave.
- **RED's bots.** With the humans on BLU, TF2's own bots defend RED (`aot_team_red_bots`, 6 by default, `aot_team_red_bot_skill` hard). They ready up once every BLU human has pressed F4, and leave when the humans go back to RED. On a server short of slots there are fewer of them, as the robots keep their own count.
- **Cash on BLU.** With the humans on BLU they collect the cash the robots drop, since TF2 gives none to bots; every BLU human gets each pickup.
- **`AOT_GetHumanTeam()`** in `include/aot.inc`: the humans' side in team mode, for plugins built on AOT.

### Fixed

- **A player who moved between BLU and RED kept the old team's portrait** on the ready panel (the cards above the F4 hint), most often on their own card. AOT now makes every client redraw that player's card in the new team's colours.
- **Giants stuck in a doorway while they fight** (players on ctf_2fort). A giant that turned to shoot did not count as stuck, so it was never shrunk. A giant that has got nowhere for 6 seconds with a wall or door frame right in front of it is now shrunk one size too, and grows back once it is well past.
- **Normal robots at a giant's size** (players). TF2 keeps a robot's bot from one life to the next, and AOT remembered a giant's full size on that bot after the giant died shrunk (in a doorway). The bot's next robot, a normal one, then grew to that size two seconds out of the spawn room. Each robot's life now starts with no size remembered.
- **A CTF flag icon on Payload, control point and King of the Hill maps.** The invisible marker the robots walk to is a flag, and TF2 showed it on every player's HUD (the intel icon at the bottom of the screen, a return clock over the cart). The marker is no longer sent to players; the robots still follow it.
- **RED's intel was visible on CTF maps** (players asked for the old look back). Before 1.0.0 AOT took the intels off a CTF map, so RED never saw one. RED's players no longer see their intel, its HUD icon or its return clock while nobody carries it; once a robot carries it everyone sees it, to know which robot to stop. Players on BLU still see it, to find it.
- **"Wave failed" after a won wave on Payload, and lost cash** (players on pl_upward). The restart that puts the cart back after a won wave (1.1.2) is a lost round to TF2, and its "wave failed" screen and message still reached players. Cash still on the ground was deleted by the restart. Neither reaches players now, and the cash on the ground is given to the team before the restart, with a chat line saying how much.

### Upgrading from 1.1.2

Updater installs it on its own, but never changes your `cfg/sourcemod/aot.cfg`. A server whose `aot.cfg` came with an earlier release still says `aot_mode "mixed"` there: change that line to `aot_mode "team"` to get the new default, or keep `mixed` to let each human pick. Without Updater, unzip over your server's `tf/` folder and change map.

## 1.1.2

Payload maps start every wave at the beginning of the track again, and robots follow BLU forward as the cart takes points.

### Fixed

- **The cart stayed where it was after a won wave.** On payload maps a won wave left the cart, the captured points and the moved spawn rooms as they were, so the next wave started part way along the track. A few seconds after a won wave AOT now restarts the round quietly, the same way a lost wave does: the cart, points and rooms go back to the start, and the wave number and RED's money stay. Money still lying on the ground counts towards RED's total, as it does after a lost wave. The last wave of a mission is left alone.
- **Robots did not follow BLU's forward spawn rooms.** When a captured point moves BLU's spawn forward on a payload map, the robots now spawn in BLU's new room, and go back to the first room when the round restarts. In 1.1.1 an error stopped this from running at all.

### Upgrading from 1.1.1

Updater installs it on its own. Without Updater, unzip over your server's `tf/` folder and change map.

## 1.1.1

AOT can now keep itself up to date through SourceMod's Updater plugin.

### New

- **Auto-update with Updater.** With [Updater](https://forums.alliedmods.net/showthread.php?p=1570806) installed, AOT checks for a new release when the server starts and once a day, downloads it and runs it from the next map. An empty server changes map at once. Updater never touches `cfg/sourcemod/aot.cfg`. The update list lives at `https://raw.githubusercontent.com/AttackonTeufort/AOT/updater/update.txt`. Without Updater AOT runs exactly as before.

### Upgrading from 1.1.0

Unzip over your server's `tf/` folder and change map. 1.1.0 cannot update itself, so this one install is by hand; from 1.1.1 on, Updater does it.

## 1.1.0

Every mission now runs on every map, and giants stop getting stuck on railings, in gaps and on slopes.

### New

- **Every mission on every map.** Any map can run any of 150 missions: 120 of AOT's and 30 of TF2's own Mann vs. Machine missions. 4 more are made for one map and run only there.
- **Pick the mission in game.** Players type `!mission` to open the list and vote between waves. Admins switch at once with `sm_aot_mission <name>`. Turn the vote off with `aot_mission_vote 0`.
- **More humans on BLU.** The cap of four is gone: BLU takes humans as long as at least one stays on RED. Set `aot_blu_humans_max` for a cap, `aot_red_humans_min` for more on RED.
- **For plugin authors.** `aot.inc` can now list the mission catalogue and check which missions a map can run.

### Fixed

- **Giants stuck out on the map.** A giant that keeps walking but gets nowhere for 3 seconds shrinks one size (1.75, then 1.3, then normal) and grows back once it is past that spot. This also works on slopes, where giants used to slide back and never count as stuck.
- **Robots stuck in their spawn room.** In our tests robots spent about half as long stuck in spawn as in 1.0.0.
- **Robots chasing a player they cannot reach.** On maps with nothing to capture, robots go for a RED player out on the map before one hiding in spawn.
- **No upgrade station at pl_upward's first RED spawn.** Resupply cabinets that serve both teams now get an upgrade station too.
- **11 broken mission files** fixed, including the seven `666_wrath` files, `adv_sketchy_swing`, `adv_gamblers_gambit` and `adv_aerial_stupidity`.

### Upgrading from 1.0.0

Unzip over your server's `tf/` folder and change map. If you edited `cfg/sourcemod/aot.cfg`, keep your copy: settings it does not list (the new `aot_mission_vote` and `aot_mission_vote_percent`) use their defaults. To keep BLU at four humans, add `aot_blu_humans_max "4"`.

## 1.0.0

The first release of Attack on Teufort as one standalone SourceMod plugin: Mann vs. Machine on normal TF2 maps.

- **Every built-in map.** All 232 maps built into TF2 run a wave mission. 2Fort, Badlands, Foundry, Viaduct and Upward have missions written for them.
- **Workshop favourites.** 80 well-known community maps come listed, with one config line that downloads them.
- **Each kind of map has its own way to lose a wave.** The robots go for the intel, the last point, the hill or the cart.
- **Tanks only on payload maps**, where they follow the cart's track.
- **Giants fit through spawn doors.** A giant stuck in its spawn room shrinks until it gets out, then grows back. Sentry Busters are made normal size so they fit too.
- **Humans on BLU.** Up to four players can walk out with the robots and carry the bomb.
- **Extend it.** A map is one small file, a mission is any MvM population file, and other plugins build on `aot.inc`. An MCP server, a command line tool and skills let an AI agent add maps and missions.

Needs a TF2 dedicated server with Metamod:Source and SourceMod 1.12 or newer.
