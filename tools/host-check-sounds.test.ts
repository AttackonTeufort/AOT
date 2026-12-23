import { expect, test } from "bun:test";

import { reportSounds } from "./host-check-sounds";

const GOOD = "[HOSTCHECK] SOUNDS map=cp_outpost made=5 off=5 on=0 robot=1 played=0 ok=1";

test("passes a map whose sounds were all swapped", () => {
	expect(reportSounds(GOOD)).toBe(true);
	expect(reportSounds("")).toBe(true);
});

test("fails a human who sounds like a robot", () => {
	expect(reportSounds(`${GOOD}\r\n${GOOD.replace("on=0", "on=1").replace("ok=1", "ok=0")}`)).toBe(false);
});
