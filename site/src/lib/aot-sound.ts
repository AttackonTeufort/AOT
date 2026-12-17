// The landing page's sound: TF2's own Mann vs. Machine music and the robots'
// voice lines, off until the visitor turns it on (components/aot-site/
// aot-sound.tsx). On, the wave-start theme plays once, then the class-menu
// music loops quietly under the page. Picking a robot plays its battle cry,
// spinning one plays another of its lines, and the music dips under the
// voice. Nothing downloads until sound is on, and every visit starts with it
// off: no choice is remembered, so nothing can play before the visitor
// presses the switch. Files: public/assets/sound, taken from the game's files
// as the TF2 wiki hosts them.

const ROOT = "/assets/sound";
const WAVE_START = `${ROOT}/music/mvm-wave-start.mp3`;
const SETUP_LOOP = `${ROOT}/music/mvm-setup-loop.mp3`;

/** How many lines each robot has: robots/<id>-1.mp3 to -<n>.mp3. Line 1 is
 * what it says when picked; a spin plays one of the rest. */
const LINES: Record<string, number> = {
	demo: 4,
	demo_giant: 4,
	engineer: 4,
	heavy: 4,
	heavy_giant: 4,
	medic: 4,
	pyro: 3,
	pyro_giant: 3,
	scout: 4,
	scout_giant: 4,
	sentry_buster: 2,
	sniper: 4,
	soldier: 4,
	soldier_giant: 4,
	spy: 4,
	tank: 3,
};

/** TF2 gives the giant Medic the Medic's own voice. */
const SAME_VOICE: Record<string, string> = { medic_giant: "medic" };

const MUSIC_LEVEL = 0.45;
const DUCKED_LEVEL = 0.12;
const VOICE_LEVEL = 0.9;

let on = false;
const listeners = new Set<() => void>();

let waveStart: HTMLAudioElement | null = null;
let setupLoop: HTMLAudioElement | null = null;
let music: HTMLAudioElement | null = null;
let voice: HTMLAudioElement | null = null;
let lastLine = "";
let fade = 0;

function emit() {
	for (const listener of listeners) {
		listener();
	}
}

export function subscribeSound(listener: () => void): () => void {
	listeners.add(listener);
	return () => listeners.delete(listener);
}

export function soundIsOn(): boolean {
	return on;
}

/** Glides the music to a level over a fifth of a second. Phones that fix
 * the volume (iOS) skip it. */
function glide(to: number) {
	window.clearInterval(fade);
	const track = music;
	if (!track) {
		return;
	}
	const from = track.volume;
	let step = 0;
	fade = window.setInterval(() => {
		step += 1;
		track.volume = from + ((to - from) * step) / 10;
		if (step >= 10) {
			window.clearInterval(fade);
		}
	}, 20);
}

function musicLevel(): number {
	return voice && !voice.paused ? DUCKED_LEVEL : MUSIC_LEVEL;
}

/** Plays a track, or waits for the visitor's next click or key when the
 * browser wants one first (sound left on from an earlier visit). */
function play(track: HTMLAudioElement) {
	music = track;
	track.volume = musicLevel();
	track.play().catch(() => {
		const retry = () => {
			window.removeEventListener("pointerdown", retry);
			window.removeEventListener("keydown", retry);
			if (on && music === track) {
				track.play().catch(() => {});
			}
		};
		window.addEventListener("pointerdown", retry, { once: true });
		window.addEventListener("keydown", retry, { once: true });
	});
}

function startMusic() {
	if (!waveStart || !setupLoop) {
		waveStart = new Audio(WAVE_START);
		setupLoop = new Audio(SETUP_LOOP);
		setupLoop.loop = true;
		setupLoop.preload = "auto";
		const loop = setupLoop;
		waveStart.addEventListener("ended", () => {
			if (on) {
				play(loop);
			}
		});
		// iOS Safari lets a track play later, from its own "ended" event, only
		// if it was started once in the visitor's press: start it muted here
		// and stop it at once.
		loop.muted = true;
		loop
			.play()
			.then(() => {
				if (music !== loop) {
					loop.pause();
					loop.currentTime = 0;
				}
			})
			.catch(() => {})
			.finally(() => {
				loop.muted = false;
			});
	}
	waveStart.currentTime = 0;
	play(waveStart);
}

function stopAll() {
	window.clearInterval(fade);
	for (const track of [waveStart, setupLoop, voice]) {
		track?.pause();
	}
	music = null;
}

function onVisibility() {
	if (!on || !music) {
		return;
	}
	if (document.hidden) {
		music.pause();
		voice?.pause();
	} else {
		music.play().catch(() => {});
	}
}

/** Pauses the sound while the tab is hidden. Run once, on the page. */
export function initSound(): () => void {
	document.addEventListener("visibilitychange", onVisibility);
	return () => document.removeEventListener("visibilitychange", onVisibility);
}

/** Turns the sound on or off. Call it only from the visitor's press. */
export function setSound(next: boolean) {
	on = next;
	if (next) {
		startMusic();
	} else {
		stopAll();
	}
	emit();
}

/** A robot speaks: "pick" plays its first line, "spin" one of the others,
 * never the same twice in a row. Silent while sound is off. */
export function robotSays(id: string, moment: "pick" | "spin") {
	if (!on) {
		return;
	}
	const robot = SAME_VOICE[id] ?? id;
	const count = LINES[robot];
	if (!count) {
		return;
	}
	let line = 1;
	if (moment === "spin" && count > 1) {
		do {
			line = 2 + Math.floor(Math.random() * (count - 1));
		} while (count > 2 && `${robot}-${line}` === lastLine);
	}
	lastLine = `${robot}-${line}`;
	voice?.pause();
	const said = new Audio(`${ROOT}/robots/${robot}-${line}.mp3`);
	said.volume = VOICE_LEVEL;
	voice = said;
	glide(DUCKED_LEVEL);
	const done = () => {
		if (voice === said) {
			glide(MUSIC_LEVEL);
		}
	};
	said.addEventListener("ended", done);
	said.play().catch(done);
}
