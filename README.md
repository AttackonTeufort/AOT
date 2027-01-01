<p align="center">
  <a href="https://aot.titan.tf">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset=".github/banner-dark.png" />
      <img src=".github/banner.png" alt="Attack on Teufort: Mann vs. Machine on every map built into TF2" width="100%" />
    </picture>
  </a>
</p>

<h1 align="center">Attack on Teufort</h1>

<p align="center">
  Mann vs. Machine on every TF2 map. 2Fort, Badlands, Viaduct and more, as robot waves.
</p>

<p align="center">
  <a href="https://aot.titan.tf/docs/"><img src="https://shieldcn.dev/badge/Docs-aot.titan.tf%2Fdocs-E8853D.svg?logo=readthedocs&logoColor=white" alt="Docs" /></a>&nbsp;
  <a href="https://aot.titan.tf/docs/install/"><img src="https://shieldcn.dev/badge/SourceMod-1.12%2B-5B8F8A.svg" alt="SourceMod 1.12 or newer" /></a>&nbsp;
  <a href="https://aot.titan.tf/docs/maps/"><img src="https://shieldcn.dev/badge/Maps-232%20built--in-5885A2.svg" alt="232 built-in maps" /></a>&nbsp;
  <a href="https://renown.tf/play"><img src="https://shieldcn.dev/badge/Play%20it%20on-Renown-852A28.svg" alt="Play it on Renown" /></a>&nbsp;
  <a href="./LICENSE"><img src="https://shieldcn.dev/badge/License-GPL--3.0-C4433F.svg?logo=gnu&logoColor=white" alt="GPL-3.0 or later" /></a>
</p>

## Why AOT

Mann vs. Machine only runs on its own `mvm_` maps. AOT brings it to the maps players already know: robots come out of BLU's spawn, RED defends, and everyone buys upgrades at RED's resupply cabinets. Each kind of map gets its own way to lose a wave, so the intel, the last point, the hill or the cart are what the robots go for.

- **Every built-in map**: all 232 maps built into TF2 run a wave mission. 2Fort, Badlands, Foundry, Viaduct and Upward have missions written for them.
- **Workshop favourites**: 80 well-known community maps that are not in TF2 come listed, with one config line that downloads them. See [Workshop maps](https://aot.titan.tf/docs/maps/#workshop-maps).
- **One plugin**: `aot.smx`, on SourceMod 1.12 or newer.
- **Humans on BLU**: all players attack RED's robots together, or, in mixed mode, walk out with the robots and carry the bomb themselves.
- **Extend it**: a map is one small file, a mission is any MvM population file, and other plugins build on `aot.inc`.
- **Made for agents too**: an MCP server, a command line tool and skills let an AI agent add maps and missions by the plugin's own rules.

## Get started

You need a TF2 dedicated server (Windows or Linux, 32 or 64 bit) with Metamod:Source and SourceMod 1.12 or newer. Unzip the [latest release](https://github.com/AttackonTeufort/AOT/releases/latest) into the server's `tf/` folder:

```
tf/addons/sourcemod/plugins/aot.smx
tf/addons/sourcemod/gamedata/aot.games.txt
tf/addons/sourcemod/translations/aot.phrases.txt
tf/addons/sourcemod/translations/*/aot.phrases.txt
tf/addons/sourcemod/configs/aot/maps/*.ini
tf/addons/sourcemod/configs/aot/missions.cfg
tf/cfg/sourcemod/aot.cfg
tf/cfg/aot_workshop_maps.cfg
tf/cfg/mapcycle_aot_workshop.txt
tf/scripts/population/*.pop
```

Then change to any normal map, for example `changelevel ctf_2fort`. It picks a random mission, and the server log names it, for example:

```
AOT: ctf_2fort loads as Mann vs. Machine for mission ctf_2fort_adv_overclock
```

A map that ships without a navigation mesh gets one the first time it loads on an empty server, which takes a few minutes, once. Next steps: [install guide](https://aot.titan.tf/docs/install/) · [settings](https://aot.titan.tf/docs/settings/) · [how waves are won and lost](https://aot.titan.tf/docs/waves/) · [humans on BLU](https://aot.titan.tf/docs/blu/).

## Build on AOT

| To add | You write | Guide |
| --- | --- | --- |
| A map | `configs/aot/maps/<map>.ini`: its missions, hand-placed robot spawns, entities to remove | [Add a map](https://aot.titan.tf/docs/maps/) |
| A mission | a TF2 population file in `scripts/population/` | [Missions](https://aot.titan.tf/docs/missions/) |
| Rules, votes, rotations, rewards | a SourceMod plugin on `aot.inc` | [Plugin API](https://aot.titan.tf/docs/plugin-api/) |
| Any of these with an AI agent | nothing: point the agent at the tools | [With an AI agent](https://aot.titan.tf/docs/agents/) |

A set of map files and missions is a map pack, a folder laid out like `tf/` that a server copies in. `examples/map-pack` is one. Check a pack before it reaches a server:

```
bun tools/aot.ts check --root my-pack
```

For agents, the repo's `.mcp.json` starts the MCP server (`bun tools/mcp.ts`), `bun tools/aot.ts help` lists the same tools on the command line, and `skills/` holds the step-by-step guides. [AGENTS.md](https://github.com/AttackonTeufort/AOT/blob/master/AGENTS.md) has the short version.

## Repository map

- **The plugin**: `addons/sourcemod/scripting` (`aot.sp`, its parts in `aot/`, the API in `include/`), with the map files, settings and missions where a server keeps them.
- **The tools**: `tools/`, the build, the release, the map and mission checks, the in-game check, the agent tools.
- **The website**: `site/` is the landing page at [aot.titan.tf](https://aot.titan.tf) and `docs/` the docs. `bun tools/web.ts` builds both.
- **Extras**: `examples/` (a map pack and a plugin), `assets/_popfiles` (the original hand-made AOT missions) and `assets/_workshop-maps` (map files for old versions of Workshop maps).

## Build from source

With [Bun](https://bun.sh), one command downloads the SourceMod compilers AOT supports (1.12 and 1.13), builds with each, checks every map file and mission, runs the tests and writes the release zip to `dist/`:

```
bun tools/ci.ts
```

To check that waves run, point the in-game check at a stopped test server, never a live one: `bun tools/host-check.ts --server <srcds folder>`. More in [Build from source](https://aot.titan.tf/docs/build/).

## Built on AOT

[Renown](https://renown.tf) runs AOT in its Missions and Expeditions playlists, and adds matchmaking, progression and contracts through the plugin API.

## License

- **Code**: GNU General Public License v3.0 or later ([`LICENSE`](./LICENSE)). You may host, change and share AOT; a changed version you share stays under the same license, with its source.
- **Docs text and AOT's own art**: CC BY-SA 4.0 ([`LICENSE-CONTENT.md`](./LICENSE-CONTENT.md)).
- **Community missions, TF2 files and packages**: they keep their own owners and terms, listed in [`THIRD_PARTY.md`](./THIRD_PARTY.md).

Want to help? See [`CONTRIBUTING.md`](https://github.com/AttackonTeufort/AOT/blob/master/CONTRIBUTING.md).

Attack on Teufort is a fan project and is not affiliated with Valve Corporation. Team Fortress and its art are trademarks of Valve Corporation.
