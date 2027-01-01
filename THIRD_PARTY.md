# Third-party credits and licenses

Attack on Teufort's own code is under the GNU General Public License v3.0 or later ([`LICENSE`](./LICENSE)). AOT's own docs text and art are under CC BY-SA 4.0 ([`LICENSE-CONTENT.md`](./LICENSE-CONTENT.md)). Everything listed below keeps its own owners and terms.

## SourceMod and build tools

| What | Owner | License | How AOT uses it |
|---|---|---|---|
| [SourceMod](https://www.sourcemod.net) and its includes (`sourcemod`, `sdkhooks`, `sdktools`, `tf2`, `tf2_stocks`) | AlliedModders | GPL-3.0 with the SourceMod exception | AOT is a SourceMod plugin. The build downloads the compiler and includes from [SourceMod releases](https://github.com/alliedmodders/sourcemod/releases) (1.12.0.7264 and 1.13.0.7498); none are stored in this repo. |
| [Bun](https://bun.sh) | Oven | MIT | Runs the build, check and release tools in `tools/`. Not stored in this repo. |
| [actions/checkout](https://github.com/actions/checkout), [actions/upload-artifact](https://github.com/actions/upload-artifact) | GitHub | MIT | CI steps in `.github/workflows`. |
| [oven-sh/setup-bun](https://github.com/oven-sh/setup-bun) | Oven | MIT | CI step in `.github/workflows`. |

## Bundled or reimplemented code

| File | What it is |
|---|---|
| `addons/sourcemod/scripting/include/updater.inc` | Declares the natives and forwards of [Updater](https://forums.alliedmods.net/showthread.php?p=1570806) by GoD-Tony, so AOT can use Updater when a server has it. The comments are AOT's own; no Updater code is included, and Updater itself is not shipped. Updater's source states no license. |
| `addons/sourcemod/scripting/include/navfile.inc` | Reads TF2 `.nav` files. Written from the file layout in Valve's Source SDK (`CNavArea::Load` in `nav_file.cpp`, `CTFNavArea::Load`); no SDK code is copied. |
| `addons/sourcemod/scripting/aot/bomb_deploy_copy.inc` | Copies a robot's bomb-deploy animation onto a BLU player, an idea from [PopExtensionsPlus](https://github.com/potato-tf/PopExtensionsPlus) by Potato.tf (MIT, `ReverseMVM` `DeployBombStart`). No code is copied. Other comments that name PopExtensions or Potato's MvM plugins describe matching behavior, not copied code. |

Older AOT versions, now only in git history, carried Stripper:Source binaries, TF2 gamedata and Wolvan's Revive Markers API (`ReviveMarkers.inc`). The current tree has none of them. [AllClassReviveMarker](https://github.com/tsuza/AllClassReviveMarker) by tsuza is not bundled: its repo states no license.

## Community missions

Mission files written by TF2 community members, most of them for [Potato.tf](https://potato.tf) mission contests: Operation Titanium Tank (TT), Operation Canteen Crasher (CC) and the Madness vs Machines charity event (MvM). Each stays its author's work. AOT ships the files in `scripts/population` with its release; the files in `assets/_popfiles/popfiles` are kept in the repo and not shipped. Some files also carry fixes by the Canteen Crasher Team, Potato.tf's event team.

Authors are named as each file credits them. Where a file has no credit line, the name comes from the Team Fortress Wiki pages for [Canteen Crasher](https://wiki.teamfortress.com/wiki/Operation_Canteen_Crasher), [Titanium Tank](https://wiki.teamfortress.com/wiki/Operation_Titanium_Tank) and [Madness vs Machines](https://wiki.teamfortress.com/wiki/Madness_vs_Machines), marked with `*`. Some authors use more than one name: Tindall Berry is Literally A Moth on the wiki, HeRp-A-dErP-a-NErp.eXe is Slimeakku, Crinitus is Mizutsune Enthusiast, Gian is Boss coffee enjoyer, PluzorMinuz is minuz--, and Remilia and AddictedGamer appear as Scarlet Burger and ÆKÿscrra.

Files generated with the [mvm.tf](http://mvm.tf) popfile editor that carry no author, and that no contest page lists, are marked "credit being traced".

These files are not covered by AOT's GPL or CC license; they are shipped with thanks to their authors. An author who wants a different credit, or a file removed, can [open an issue](https://github.com/AttackOnTeufort/AOT/issues) and it is done in the next release.

`robot_aot_overclock.pop` is AOT's own (GPL): stand-ins for the ten robots that Overclock, Mannstorm and Turbulence Tumult take from Remilia and AddictedGamer's template file, which is not in this repo.

### Shipped: `scripts/population`

| File | Mission | Author(s) | Source |
|---|---|---|---|
| `666_wrath_of_the_gods.pop` | Wrath of the Gods | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `666_wrath_of_the_kings.pop` | Wrath of the Kings | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `666_wrath_of_the_lamb.pop` | Wrath of the Lamb | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `666_wrath_of_the_robotic_gods.pop` | Wrath of the Robotic Gods | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `666_wrath_of_the_robotic_kings.pop` | Wrath of the Robotic Kings | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `666_wrath_of_the_robotic_lamb.pop` | Wrath of the Robotic Lamb | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `666_wrath_of_the_robotic_mega_lamb.pop` | Wrath of the Robotic Mega Lamb | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `exp_magnetic_rage.pop` | Magnetic Rage | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `666_wrath_of_the_pharaoh.pop` | Wrath of the Pharaoh | Slimeakku* | CC |
| `adv_666_corroding_cadavers.pop` | Corroding Cadavers | theAgamer11 | CC |
| `adv_666_dead_space.pop` | Dead Space | Crinitus | CC |
| `adv_666_hell_overdrive.pop` | Hell Overdrive | Delta* | CC |
| `adv_666_one_down.pop` | One Down | Tindall Berry | CC |
| `adv_aerial_stupidity.pop` | Aerial Stupidity | PenolAkushari, eosl* | MvM |
| `adv_arboreal_assault.pop` | Arboreal Assault | theAgamer11 | CC |
| `adv_binary_breaker.pop` | Binary Breaker | ChaoticAngel | MvM |
| `adv_brushfire.pop` | Brushfire | Hell-met | MvM |
| `adv_cash_out_crash_out.pop` | Cash Out Crash Out | Skin King* | MvM |
| `adv_cashgrab_chaos.pop` | Cashgrab Chaos | BigfootBeto (wiki: Dayal) | CC |
| `adv_clanker_carnage.pop` | Clanker Carnage | botrot | MvM |
| `adv_cold_shoulder.pop` | Cold Shoulder | Sergeant Crwhips* | CC |
| `adv_crucial_revenge.pop` | Crucial Revenge | Super Somario; Vaccinator Medic templates by HeRp-A-dErP-a-NErp.eXe | MvM |
| `adv_doubletrouble.pop` | Doubletrouble | Sergeant Crwhips* | CC |
| `adv_dusty_dilemma.pop` | Dusty Dilemma | theAgamer11* | CC |
| `adv_endothermic_espionage.pop` | Endothermic Espionage | Tindall Berry | MvM |
| `adv_evil_eye.pop` | Evil Eye | Nuq* | TT, then CC |
| `adv_fabrication_plan.pop` | Fabrication Plan | littleoinky* | MvM |
| `adv_fiber-ops.pop` | Fiber-Ops | Dayal* | CC |
| `adv_force_restart.pop` | Force Restart | Blade x64 | CC |
| `adv_frosted_furnace.pop` | Frosted Furnace | Clickin | CC |
| `adv_frozen_freaks.pop` | Frozen Freaks | dexc34 (wiki adds Waugh101) | MvM |
| `adv_gamblers_gambit.pop` | Gambler's Gambit | Jakapoa | MvM |
| `adv_icecold_insurgency.pop` | Icecold Insurgency | Mizutsune Enthusiast (Crinitus)* | CC |
| `adv_interstellar_intervention.pop` | Interstellar Intervention | theAgamer11 | CC |
| `adv_mannstorm.pop` | Mannstorm | Remilia, Addicted Gamer | CC |
| `adv_mannure.pop` | Mannure | Hell-met | MvM |
| `adv_mineral_masher.pop` | Mineral Masher | Seelpit; templates by Seelpit, Swordstone, ATG Jakapoa | CC |
| `adv_onsen_onslaught.pop` | Onsen Onslaught | Dayal* | CC |
| `adv_outdated_processing.pop` | Outdated Processing | JugadorXEI | MvM |
| `adv_overclock.pop` | Overclock | Scarlet Burger, ÆKÿscrra (Remilia, AddictedGamer)* | MvM |
| `ctf_2fort_adv_overclock.pop` | Overclock, set on 2Fort by AOT | Scarlet Burger, ÆKÿscrra (Remilia, AddictedGamer)* | MvM |
| `adv_peak_performance.pop` | Peak Performance | Dayal* | TT |
| `adv_permafrost_panic.pop` | Permafrost Panic | Gian; boss by UltimentM | CC |
| `adv_platinum_parade.pop` | Platinum Parade | Crinitus | MvM |
| `adv_power_palliative.pop` | Power Palliative | flo* (with edits by Hydrogen) | TT |
| `adv_program_seppuku.pop` | Program Seppuku | Quenquent "The Babysitter" | Potato.tf contest |
| `adv_regolith_rampage.pop` | Regolith Rampage | Literally A Moth (Tindall Berry)* | CC |
| `adv_robotic_landscape.pop` | Robotic Landscape | Remilia, AddictedGamer | CC |
| `adv_rodeotron.pop` | Rodeotron | Hell-met (wiki adds Sntr) | MvM |
| `adv_ruins_rumble.pop` | Ruins Rumble | HeRp-A-dErP-a-NErp.eXe; timed bomb by Jakapoa | CC |
| `adv_scabby_subordination.pop` | Scabby Subordination | Poot | CC |
| `adv_shattered_iceshard.pop` | Shattered Iceshard | CreatorForce | MvM |
| `adv_sketchy_swing.pop` | Sketchy Swing | Nuq, Delta* | MvM |
| `adv_slaughter_screamhouse.pop` | Slaughter Screamhouse | A+drew | MvM |
| `adv_smissmas_slay.pop` | Smissmas Slay | Mmmmmmmmmmmmmmmm* | CC |
| `adv_spiral_slaughter.pop` | Spiral Slaughter | colonel barrage* | MvM |
| `adv_symphony_of_space_machines.pop` | Symphony of Space Machines | Clickin | CC |
| `adv_systematic_swarm.pop` | Systematic Swarm | HeRp-A-dErP-a-NErp.eXe; ambush relays by ATG Jakapoa | CC |
| `adv_tlacopan_tenacity.pop` | Tlacopan Tenacity | Sntr* | CC |
| `adv_ultra_uplink.pop` | Ultra Uplink | Hell-met | TT, then CC |
| `adv_unholy_undead.pop` | Unholy Undead | HeRp-A-dErP-a-NErp.eXe | CC |
| `adv_unusual_onslaught.pop` | Unusual Onslaught | UltimentM | TT, then CC |
| `adv_uproot_upgrade.pop` | Uproot Upgrade | UltimentM | CC |
| `adv_vindicated_vices.pop` | Vindicated Vices | IDGCaptainRussia94 | MvM |
| `adv_voltaic_outrage.pop` | Voltaic Outrage | Delta | MvM |
| `adv_waterway_wringout.pop` | Waterway Wringout | Seelpit; templates by Jakapoa, Swordstone, Seelpit; icons by Jakapoa, Wonders, Seelpit | MvM |
| `adv_whirly_wallop.pop` | Whirly Wallop | Hell-met | CC |
| `adv_wormhole_wreck.pop` | Wormhole Wreck | Star Bright | community release |
| `exp_disruption.pop` | Disruption | Dayal* | MvM |
| `exp_entertainers_entourage.pop` | Entertainer's Entourage | Star Bright* | TT |
| `exp_forest_catastrophe.pop` | Forest Catastrophe | Scarlet Burger, ÆKÿscrra (Remilia, AddictedGamer)* | MvM |
| `exp_northern_lights.pop` | Northern Lights | Braindawg, dexc34, Waugh101* | MvM |
| `exp_nuclear_winter.pop` | Nuclear Winter | Gian | MvM |
| `exp_outworld_oppression.pop` | Outworld Oppression | Star Bright | community release |
| `exp_pier_pressure.pop` | Pier Pressure | Tindall Berry | MvM |
| `exp_raid_resort.pop` | Raid Resort | zombie (anti-robot AI) | MvM |
| `exp_scrap_metal.pop` | Scrap Metal | HeRp-A-dErP-a-NErp.eXe | MvM |
| `exp_treacherous_waters.pop` | Treacherous Waters | Delta* | MvM |
| `exp_unoptimized_output.pop` | Unoptimized Output | Clickin | MvM |
| `int_alpine_assault.pop` | Alpine Assault | Gian | CC |
| `int_cliffside_clashing.pop` | Cliffside Clashing | Slimeakku* | CC |
| `int_collapsing_cores.pop` | Collapsing Cores | Seelpit; icons by NotYourSagittarius | MvM |
| `int_covert_compromise.pop` | Covert Compromise | botrot | MvM |
| `int_dazed_disassembly.pop` | Dazed Disassembly | botrot | MvM |
| `int_flu_fight.pop` | Flu Fight | Sergeant Crwhips* | CC |
| `int_gatebot_apocalypse.pop` | Gatebot Apocalypse | HeRp-A-dErP-a-NErp.eXe | MvM |
| `int_generator_gambit.pop` | Generator Gambit | theAgamer11* | CC |
| `int_haphazard_routine.pop` | Haphazard Routine | Enigmus* | MvM |
| `int_midnight_gambling.pop` | Midnight Gambling | Force (CreatorForce) | MvM |
| `int_mining_machines.pop` | Mining Machines | Sir Metaladon | CC |
| `int_oaxaca_offense.pop` | Oaxaca Offense | Mmmmmmmmmmmmmmmmm | CC |
| `int_offcoast_invasion.pop` | Offcoast Invasion | Slimeakku* | CC |
| `int_poker_pummel.pop` | Poker Pummel | BigfootBeto (wiki: Dayal) | CC |
| `int_short_circuit.pop` | Short Circuit | Slimeakku* | CC |
| `int_shortwave.pop` | Shortwave | Blade x64* | CC |
| `int_snowy_slaughter.pop` | Snowy Slaughter | Asd417 | CC |
| `int_sparkbag_subroutine.pop` | Sparkbag Subroutine | Bot Rot (wiki adds Startacker!, Dayal) | MvM |
| `int_stardust_crusade.pop` | Stardust Crusade | Star Bright | community release |
| `int_steel_skyline.pop` | Steel Skyline | Sir Metaladon | CC |
| `int_sunset_sacrilege.pop` | Sunset Sacrilege | Sergeant Crwhips* | CC |
| `int_thriller_terror.pop` | Thriller Terror | HeRp-A-dErP-a-NErp.eXe | CC |
| `int_turbulence_tumult.pop` | Turbulence Tumult | Remilia, Addicted (sections marked in the file) | CC |
| `norm_stellar_smash.pop` | Stellar Smash | Star Bright | community release |
| `robot_aot_space.pop` | robot templates for Star Bright's missions | Star Bright | community release |

### Kept in the repo, not shipped: `assets/_popfiles/popfiles`

| File | Mission | Author(s) | Source |
|---|---|---|---|
| `_tank/pl_upward_tank_endurance.pop` | Tank Endurance on Upward | unknown (mvm.tf file), credit being traced | in AOT since 2020 |
| `adv_blastaway.pop` | Blastaway | Tindall Berry | MvM |
| `adv_coastal_calamity.pop` | Coastal Calamity | Jakapoa | CC |
| `adv_downgrading_system.pop` | Downgrading System | Clickin | CC |
| `adv_empire_excavation.pop` | Empire Excavation | Braindawg, Skin King | MvM |
| `adv_extraterrestrial_epidemic.pop` | Extraterrestrial Epidemic | Jakapoa | CC |
| `adv_fallout_frenzy.pop` | Fallout Frenzy | Jakapoa | CC |
| `adv_funeral_toll.pop` | Funeral Toll | Startacker! (wiki adds Dayal) | MvM |
| `adv_glowing_money.pop` | Glowing Money | Mikroscopic | CC (listed as Hideout Advanced) |
| `adv_ice_breaker.pop` | Ice Breaker | [AMvM]The One Of Wonders (wiki adds Sntr) | CC |
| `adv_midnight_mutiny.pop` | Midnight Mutiny | Tindall Berry | CC |
| `adv_mountainous_malware.pop` | Mountainous Malware | Jakapoa | CC |
| `adv_pirate_domination.pop` | Pirate Domination | zombie (anti-robot AI) | MvM |
| `adv_pyramid_peril.pop` | Pyramid Peril | Sntr* | CC |
| `adv_railroad_ravage.pop` | Railroad Ravage | Remilia, AddictedGamer | CC |
| `adv_roadblock_retaliation.pop` | Roadblock Retaliation | Sntr* | MvM |
| `adv_robocentralization.pop` | Robocentralization | Scarlet Burger, ÆKÿscrra (Remilia, AddictedGamer)* | CC |
| `adv_rocky_ravage.pop` | Rocky Ravage | PluzorMinuz | CC |
| `adv_subterranean_skirmish.pop` | Subterranean Skirmish | Poot | CC |
| `adv_tech_mechs.pop` | Tech Mechs | Sir Metaladon | CC |
| `adv_watershed_waylay.pop` | Watershed Waylay | Swordstone; map by Signalmax | TT |
| `exp_alluvion.pop` | Alluvion | Crinitus | MvM |
| `exp_autonomous_annilhilation.pop` | Autonomous Annihilation | Braindawg | MvM |
| `exp_out_of_options.pop` | Out of Options | Tindall Berry | MvM |
| `exp_shudder.pop` | Shudder | Sntr* | MvM |
| `exp_winters_bite.pop` | Winter's Bite | gettysburg (wiki: skg) | MvM |
| `int_backwoods_blockade.pop` | Backwoods Blockade | Tindall Berry | CC |
| `int_coldfront_coalition.pop` | Coldfront Coalition | Sntr* | CC |
| `int_coral_crusher.pop` | Coral Crusher | Chipbeam* | CC |
| `int_driving_training.pop` | Driving Training | Remilia, AddictedGamer | CC |
| `int_drop_zone.pop` | Drop Zone | Tindall Berry | MvM |
| `int_flemish_feud.pop` | Flemish Feud | Startacker! (wiki adds Dayal) | MvM |
| `int_greenhouse_roughhousing.pop` | Greenhouse Roughhousing | gettysburg (wiki: skg) | MvM |
| `int_hidden_investment.pop` | Hidden Investment | Mikroscopic | CC (listed as Hideout Intermediate) |
| `int_recruits_recognition.pop` | Recruits Recognition | PluzorMinuz | CC |
| `int_restless_robotics.pop` | Restless Robotics | Sntr* | MvM |
| `int_rusty_sound_wave.pop` | Rusty Sound Wave | Scarlet Burger, ÆKÿscrra (Remilia, AddictedGamer)* | MvM |

Community maps the missions were made for (Barren, Casino City, Oxidize, Doppler and others) are not in this repo; servers get them from their makers.

## Valve game files

Team Fortress 2 and everything below are owned by Valve Corporation. AOT is a fan project and uses them as such; they are not covered by AOT's GPL or CC license.

- **Official mission files** in `assets/_popfiles/popfiles/_tank`, copied from TF2: `mvm_bigrock`, `mvm_bigrock_advanced1`, `mvm_bigrock_advanced2`, `mvm_coaltown`, `mvm_coaltown_advanced`, `mvm_coaltown_advanced2`, `mvm_coaltown_expert1`, `mvm_coaltown_intermediate`, `mvm_coaltown_intermediate2`, `mvm_decoy`, `mvm_decoy_advanced`, `mvm_decoy_advanced2`, `mvm_decoy_advanced3`, `mvm_decoy_expert1`, `mvm_decoy_intermediate`, `mvm_decoy_intermediate2`, `mvm_ghost_town`, `mvm_ghost_town_666`, `mvm_mannhattan`, `mvm_mannhattan_advanced1`, `mvm_mannhattan_advanced2`, `mvm_mannworks`, `mvm_mannworks_advanced`, `mvm_mannworks_expert1`, `mvm_mannworks_intermediate`, `mvm_mannworks_intermediate2`, `mvm_mannworks_ironman`, `mvm_rottenburg`, `mvm_rottenburg_advanced1`, `mvm_rottenburg_advanced2` (30 files).
- **Robot templates**: `robot_giant.pop`, `robot_standard.pop` and `robot_gatebot.pop` in the same folder. Nearly every mission in this repo builds on them through `#base`.
- **Official missions adapted by AOT** in `scripts/population` (shipped). Each keeps Valve's waves, with AOT's changes to run on other maps:

| File | Valve mission |
|---|---|
| `666_nightmare.pop` | Wave 666 (`mvm_ghost_town_666`) |
| `adv_bavarian_botbash.pop` | Bavarian Botbash (`mvm_rottenburg_advanced2`) |
| `adv_bone_shaker.pop`, `cp_foundry_adv_bone_shaker.pop` | Bone Shaker (`mvm_bigrock_advanced2`) |
| `adv_broken_parts.pop` | Broken Parts (`mvm_bigrock_advanced1`) |
| `adv_cpu_slaughter.pop` | CPU Slaughter (`mvm_coaltown_advanced2`) |
| `adv_ctrl_alt_destruction.pop` | Ctrl+Alt+Destruction (`mvm_coaltown_advanced`) |
| `adv_data_demolition.pop` | Data Demolition (`mvm_decoy_advanced2`) |
| `adv_disintegration.pop` | Disintegration (`mvm_decoy_advanced3`) |
| `adv_disk_deletion.pop` | Disk Deletion (`mvm_decoy_advanced`) |
| `adv_empire_escalation.pop` | Empire Escalation (`mvm_mannhattan_advanced1`) |
| `adv_hamlet_hostility.pop` | Hamlet Hostility (`mvm_rottenburg_advanced1`) |
| `adv_machine_massacre.pop`, `cp_badlands_adv_machine_massacre.pop` | Machine Massacre (`mvm_mannworks_advanced`) |
| `adv_mech_mutilation.pop` | Mech Mutilation (`mvm_mannworks_ironman`) |
| `adv_metro_malice.pop` | Metro Malice (`mvm_mannhattan_advanced2`) |
| `exp_cataclysm.pop`, `koth_viaduct_exp_cataclysm.pop` | Cataclysm (`mvm_coaltown_expert1`) |
| `exp_desperation.pop` | Desperation (`mvm_decoy_expert1`) |
| `exp_mannslaughter.pop` | Mannslaughter (`mvm_mannworks_expert1`) |
| `int_big_apple_barricade.pop` | Big Apple Barricade (`mvm_mannhattan`) |

  `assets/_popfiles/popfiles/_tank/pl_upward_666_nightmare_tanks.pop` is another AOT adaptation of Wave 666.
- **Robot and class icons**: `site/public/assets/robots/*.png` (13 files).
- **Robot models and renders**: `site/public/assets/robots/models/*.glb` (16, converted from TF2 models and animations), and `site/public/assets/robots/march/*.webp` (12) and `site/public/assets/robots/renders/*.webp` (4) rendered from them.
- **Game art**: `site/public/assets/tf2/modes/*.webp` (5 game-mode images, each with a smaller copy) and `site/public/assets/tf2/art/gray-horde.webp` (Mann vs. Machine promotional art).
- **HUD images**: `docs/public/assets/hud/*.webp` (5), drawn from TF2's HUD files, fonts and textures.
- **Map pictures**: `site/public/maps/*.webp` (232), `site/public/assets/maps` (10), `site/public/assets/aot` (`badlands`, `foundry`, `viaduct` and their `-card` and `-mid` versions) and `docs/public/assets/maps` (6). Screenshots of maps that ship with TF2, taken from the [Team Fortress Wiki](https://wiki.teamfortress.com/wiki/List_of_maps), which the site credits beside each picture. Some of these maps were made by community mappers and bought or shipped by Valve. The wiki's content falls under Valve's terms for its community sites.
- **Banner**: `.github/banner.png` and `.github/banner-dark.png` set the AOT logo over TF2 map screenshots.
- **Workshop map names**: `site/src/data/workshop-maps.json` and `addons/sourcemod/configs/aot/` name 80 Steam Workshop maps by their Workshop IDs. The maps belong to their makers and are not in this repo; AOT ships only its own spawn settings for them.

Team Fortress, the Team Fortress logo and Mann vs. Machine are trademarks of Valve Corporation.

## Website and docs packages

Installed from npm when `site/` or `docs/` is built; none are stored in this repo. Versions are those in the lockfiles.

| Package | Used by | License |
|---|---|---|
| `@ramka/react` 0.1.1 | site, docs | MIT |
| `next` 16.4.6 | site, docs | MIT |
| `react`, `react-dom` 19.3.1 | site, docs | MIT |
| `three` 0.181.2 | site | MIT |
| `sharp` 0.35.5 | site (build only) | Apache-2.0; its prebuilt `@img/sharp-*` binaries include libvips under LGPL-3.0-or-later |
| `typescript` 6.0.3 | site, docs (build only) | Apache-2.0 |
| `@types/bun`, `@types/node`, `@types/react`, `@types/react-dom` | site, docs (build only) | MIT |
| `@types/three` | site (build only) | MIT |
| `@types/mdx` | docs (build only) | MIT |
| `fumadocs-core` 16.15.1, `fumadocs-ui` 16.15.1 | docs | MIT |
| `fumadocs-mdx` 15.3.1 | docs | MIT |
| `fumadocs-openapi` 12.5.4 | docs | MIT |
| `lucide-react` 1.80.0 | docs | ISC |
| `mermaid` 11.17.2 | docs | MIT |
| `next-themes` 0.4.6 | docs | MIT |
| `tailwindcss` 4.3.5, `@tailwindcss/postcss` 4.3.5 | docs (build only) | MIT |
| `postcss` 8.5.33 | docs (build only) | MIT |

The site and the docs count page views with a self-hosted [Plausible Analytics](https://github.com/plausible/analytics) (AGPL-3.0, no cookies). Its script loads from that server and is not stored in this repo.

Their own dependencies are mostly MIT, ISC, Apache-2.0 and BSD. The others: `lightningcss` (MPL-2.0, build only), `caniuse-lite` (CC-BY-4.0, browser data used at build time) and `khroma` (MIT, in its license file).

## Fonts and other assets

| Files | What it is | Owner and terms |
|---|---|---|
| `site/public/assets/tf2/tf2-build.*`, `tf2-secondary.*`, and the same files in `docs/public/assets/tf2/` | TF2 Build and TF2 Secondary fonts, used for headings on the site, the docs and the docs' share images | Designed by Andrea Wiklund for Valve Corporation, extended by Jakadak. The font files state: "Free for non-commercial use." |
| `site/public/assets/logos/claude.svg`, `cursor.svg`, `gemini.svg`, `openai.svg` | Logos of the AI tools the site names | SVG files from [svgl](https://svgl.app). The marks belong to Anthropic, Anysphere, Google and OpenAI. |
| GitHub mark in `web/github.ts` | Link icon | SVG from [svgl](https://svgl.app). The mark belongs to GitHub. |
| `site/public/assets/renown/rosette-round-128.png`, `site/public/assets/medals/*.webp` (18) | Renown's rosette and medal art | Owned by [Renown](https://renown.tf). Not shown on any page. |
