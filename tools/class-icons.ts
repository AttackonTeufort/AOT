// The wave panel's robot icons. TF2 draws a ClassIcon from
// materials/hud/leaderboard_class_<name>.vmt; a name TF2 does not ship shows
// as the missing-texture checkerboard. AOT ships no icon art, so every
// ClassIcon in its popfiles must be one of these.
//
// Listed from tf2_misc_dir.vpk and tf2_textures_dir.vpk of a TF2 dedicated
// server, 9 Dec 2026. The *_d names (the dead-robot greyed icons) and
// "critical" are left out: they are HUD states, not robot icons.

import { blocks } from "./popfile-items";
import { get, lower, parseKv, str, tokenize } from "./popfile-kv";

export const STOCK_CLASS_ICONS: ReadonlySet<string> = new Set([
	"demo", "demo_bomber", "demo_burst", "demo_burst_crit", "demo_burst_giant", "demo_giant",
	"demoknight", "demoknight_giant", "demoknight_samurai",
	"engineer",
	"heavy", "heavy_champ", "heavy_champ_giant", "heavy_chief", "heavy_crit", "heavy_deflector",
	"heavy_deflector_healonkill", "heavy_deflector_healonkill_crit", "heavy_deflector_push", "heavy_giant",
	"heavy_gru", "heavy_gru_giant", "heavy_heater", "heavy_heater_giant", "heavy_mittens", "heavy_shotgun",
	"heavy_shotgun_giant", "heavy_steelfist", "heavy_urgent",
	"medic", "medic_giant", "medic_uber",
	"pyro", "pyro_flare", "pyro_flare_giant", "pyro_giant",
	"scout", "scout_bat", "scout_bonk", "scout_bonk_giant", "scout_fan", "scout_fan_giant", "scout_giant",
	"scout_giant_fast", "scout_jumping", "scout_jumping_g", "scout_shortstop", "scout_stun", "scout_stun_armored",
	"scout_stun_giant", "scout_stun_giant_armored",
	"sentry_buster",
	"sniper", "sniper_bow", "sniper_bow_multi", "sniper_jarate", "sniper_sydneysleeper",
	"soldier", "soldier_backup", "soldier_backup_giant", "soldier_barrage", "soldier_blackbox",
	"soldier_blackbox_giant", "soldier_buff", "soldier_buff_giant", "soldier_burstfire", "soldier_conch",
	"soldier_conch_giant", "soldier_crit", "soldier_giant", "soldier_libertylauncher",
	"soldier_libertylauncher_giant", "soldier_major_crits", "soldier_sergeant_crits", "soldier_spammer",
	"soldier_spammer_crit",
	"special_blimp", "spy", "tank", "teleporter",
]);

/**
 * The robot templates of TF2 itself (robot_standard.pop, robot_giant.pop,
 * robot_gatebot.pop) whose icon TF2 does not ship, with that icon.
 */
export const STOCK_TEMPLATES_WITHOUT_ICON: ReadonlyMap<string, string> = new Map([["t_tfbot_scout_sunstick", "scout_sunstick"]]);

/** The icons a popfile's robots take from such a template, because they name none of their own. */
export function templateIconsMissing(text: string): string[] {
	const icons: string[] = [];
	for (const [, robot] of blocks(parseKv(text).root)) {
		const icon = STOCK_TEMPLATES_WITHOUT_ICON.get(lower(str(get(robot, "Template")) ?? ""));
		if (icon !== undefined && get(robot, "ClassIcon") === undefined) {
			icons.push(icon);
		}
	}
	return icons;
}

/** Every ClassIcon value in a popfile that TF2 does not ship, in file order. */
export function nonStockClassIcons(text: string): string[] {
	const tokens = tokenize(text);
	const icons: string[] = [];
	for (let i = 0; i < tokens.length - 1; i += 1) {
		if (tokens[i]?.toLowerCase() !== "classicon") {
			continue;
		}
		const icon = (tokens[i + 1] as string).toLowerCase();
		if (!STOCK_CLASS_ICONS.has(icon)) {
			icons.push(icon);
		}
	}
	return icons;
}
