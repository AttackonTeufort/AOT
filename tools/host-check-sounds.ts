// The host check's look at who sounds like a robot (#105): with the humans on
// BLU, TF2's robot sounds played from a human and human sounds from a robot
// on RED, with AOT's swap off and on (tests/aot_host_check/sounds.inc).

/** Prints each map with humans on BLU; whether the swap changed every sound. */
export function reportSounds(log: string): boolean {
	let fine = true;
	for (const match of log.matchAll(/\[HOSTCHECK\] SOUNDS map=(\S+) made=(\d+) off=(\d+) on=(\d+) robot=(\d) played=(\d+) ok=(\d)/g)) {
		const map = match[1] as string;
		const [made, off, on, robot, played, ok] = match.slice(2).map(Number) as [number, number, number, number, number, number];
		fine &&= ok === 1;
		const did = `${made} sounds played, ${off} came through as they were with the swap off and ${on} with it on; ${played} robot sounds of the human's own${robot ? "" : "; no robot was there"}`;
		console.log(`${ok === 1 ? "pass" : "FAIL"}  ${map}, sounds: ${did}`);
	}
	return fine;
}
