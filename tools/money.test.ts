/**
 * The money AOT pays goes through TF2's own AddCurrency (PayAotMoney in
 * scripting/aot/blu_cash.inc). A payout that wrote the sum itself, capped at
 * 30,000, took the rest from players on a server that lifts TF2's cap
 * (github.com/AttackonTeufort/AOT/issues/138).
 */
import { expect, test } from "bun:test";
import { readdirSync, readFileSync } from "node:fs";
import { join } from "node:path";

import { repoRoot } from "./aot-files";

const AOT = join(repoRoot, "addons/sourcemod/scripting/aot");
const sources = readdirSync(AOT)
	.filter((name) => name.endsWith(".inc"))
	.map((name) => ({ name, text: readFileSync(join(AOT, name), "utf8").replaceAll("\r\n", "\n") }));
const source = (name: string) => sources.find((entry) => entry.name === name)?.text ?? "";

test("a payout is TF2's AddCurrency, with the cap the server has", () => {
	expect(source("blu_cash.inc")).toContain('void PayAotMoney(int client, int amount)\n{\n    RunAotScript(client, "self.AddCurrency(%d)", amount);\n}');
	expect(source("blu_cash.inc")).toContain("PayAotMoney(client, change);");
	expect(source("bomb_capture.inc")).toContain("PayAotMoney(client, AOT_CAPTURE_REWARD);");
	expect(source("payload_reset.inc")).toContain("PayAotMoney(client, cash);");
	expect(source("putback_money.inc")).toContain("PayAotMoney(client, due - money);");
});

test("no file writes a player's money, but the pickup that puts it back", () => {
	const writers = sources.filter((entry) => /SetEntProp\([^;]*"m_nCurrency"/.test(entry.text)).map((entry) => entry.name);
	expect(writers).toEqual(["blu_pickups.inc"]);
});
