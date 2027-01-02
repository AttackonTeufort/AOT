// Checks the tabs that slide on a phone (src/lib/tab-slide.ts) with a real
// finger in Chrome, by where things are and not only by picture:
//   node phone-tabs.mjs <address of the site> <folder for the pictures>
// Site image runs it on the built site before it is packed, and the Phone tabs
// workflow on the live one. playwright-core is installed by the workflow.
import { mkdirSync } from "node:fs";
import { join } from "node:path";

import { chromium } from "playwright-core";

const [url = "https://aot.titan.tf/", out = "phone-tabs"] = process.argv.slice(2);
mkdirSync(out, { recursive: true });

const PLACES = [
	{
		bar: ".aot-bp__tabs",
		frame: ".aot-bp__frame",
		mark: ".aot-bp__mark",
		name: "blueprint",
		open: () => undefined,
	},
	{
		bar: ".aot-agent__tabs",
		frame: ".aot-agent__frame",
		mark: ".aot-agent__mark",
		name: "agent",
		open: async (page) => {
			await page.evaluate(() => scrollTo(0, 0));
			await page.locator('button[commandfor="aot-agent"][command="show-modal"]').first().click();
			await page.waitForTimeout(600);
		},
	},
];

let failed = 0;
function check(name, ok, seen) {
	console.log(`${ok ? "ok  " : "FAIL"} ${name}${ok ? "" : ` ${JSON.stringify(seen)}`}`);
	if (!ok) {
		failed += 1;
	}
}

/** What the page itself is given of a place: no function can go there. */
const names = ({ bar, frame, mark }) => ({ bar, frame, mark });

const look = (page, place) =>
	page.evaluate(({ bar, frame, mark }) => {
		const row = document.querySelector(bar);
		const box = document.querySelector(frame);
		const track = box.firstElementChild;
		const middle = (el) => {
			const at = el.getBoundingClientRect();
			return Math.round(at.left + at.width / 2);
		};
		const tabs = [...row.querySelectorAll("[data-tab]")];
		const on = (el) =>
			el.getAttribute("aria-pressed") === "true" || el.getAttribute("aria-selected") === "true";
		const dialog = box.closest("dialog");
		return {
			active: tabs.findIndex(on),
			left: [box, track, ...track.children, ...tabs].filter((el) => el.getAttribute("style")).length,
			mark: middle(document.querySelector(mark)),
			panes: track.querySelectorAll("[data-pane]").length,
			scroll: Math.round(dialog ? dialog.scrollTop : scrollY),
			sliding: "sliding" in row.dataset,
			tabs: tabs.map(middle),
			wide: document.documentElement.scrollWidth - innerWidth,
			x: Math.round(new DOMMatrix(getComputedStyle(track).transform).m41),
		};
	}, names(place));

/** Scrolls content and tabs on screen, and gives the height for a finger on the
 * content. By where they are: a scroll margin moves scrollIntoView's middle. */
async function aim(page, place) {
	const scroll = () =>
		page.evaluate(({ bar, frame }) => {
			const box = document.querySelector(frame);
			const dialog = box.closest("dialog");
			const view = dialog?.getBoundingClientRect() ?? { bottom: innerHeight, top: 0 };
			const both = [box, document.querySelector(bar)].map((el) => el.getBoundingClientRect());
			const top = Math.min(...both.map((at) => at.top));
			const spare = view.bottom - view.top - (Math.max(...both.map((at) => at.bottom)) - top);
			const by = top - view.top - Math.max(16, spare / 2);
			(dialog ?? window).scrollBy({ behavior: "instant", top: by });
			const now = box.getBoundingClientRect();
			const from = Math.max(now.top, view.top);
			const to = Math.min(now.bottom, view.bottom, 780);
			const y = Math.round((from + to) / 2);
			return { on: box.contains(document.elementFromPoint(200, y)), y };
		}, names(place));
	await scroll();
	await page.waitForTimeout(150);
	const { on, y } = await scroll();
	if (!on) {
		throw new Error(`${place.name}: no content under the finger at ${y}`);
	}
	return y;
}

/** Notes where content and mark are in every frame of the next slide. */
const record = (page, place) =>
	page.evaluate(({ frame, mark }) => {
		const track = document.querySelector(frame).firstElementChild;
		const until = performance.now() + 1500;
		window.slideFrames = [];
		const note = () => {
			const at = document.querySelector(mark).getBoundingClientRect();
			const x = Math.round(new DOMMatrix(getComputedStyle(track).transform).m41);
			if (x) {
				window.slideFrames.push({ mark: Math.round(at.left + at.width / 2), x });
			}
			if (performance.now() < until) {
				requestAnimationFrame(note);
			}
		};
		note();
	}, names(place));

/** Nothing of a slide is left on the page, and this tab is the open one. */
const rests = (seen, active) =>
	seen.active === active &&
	seen.left === 0 &&
	seen.panes === 1 &&
	!seen.sliding &&
	seen.x === 0 &&
	seen.wide <= 0;

const between = (value, a, b) => value > Math.min(a, b) + 2 && value < Math.max(a, b) - 2;

/** A finger that goes down, moves and stays until `up`. */
async function press(page, x, y) {
	const line = await page.context().newCDPSession(page);
	const send = (type, touchPoints) => line.send("Input.dispatchTouchEvent", { touchPoints, type });
	let at = { x, y };
	await send("touchStart", [at]);
	return {
		move: async (dx, dy, steps, wait) => {
			const from = at;
			for (let i = 1; i <= steps; i += 1) {
				at = { x: from.x + (dx * i) / steps, y: from.y + (dy * i) / steps };
				await send("touchMove", [at]);
				await page.waitForTimeout(wait);
			}
		},
		up: async () => {
			await send("touchEnd", []);
			await line.detach();
		},
	};
}

async function onPhone(browser, place, theme) {
	const name = (what) => `${place.name} ${theme}: ${what}`;
	const context = await browser.newContext({
		colorScheme: theme,
		deviceScaleFactor: 2,
		hasTouch: true,
		isMobile: true,
		viewport: { height: 844, width: 390 },
	});
	const page = await context.newPage();
	const errors = [];
	page.on("pageerror", (error) => errors.push(String(error)));
	await page.goto(url, { waitUntil: "load" });
	await page.waitForTimeout(2500);
	await place.open(page);
	const center = () => aim(page, place);
	const shot = (what) =>
		page.screenshot({ path: join(out, `${place.name}-390-${theme}-${what}.png`) });
	const settled = async () => {
		await page.waitForTimeout(700);
		return look(page, place);
	};
	const flick = async (dx, x = dx < 0 ? 300 : 90) => {
		const finger = await press(page, x, await center());
		await finger.move(dx, 0, 6, 12);
		await finger.up();
	};

	let seen = await look(page, place);
	const last = seen.tabs.length - 1;
	check(name("at rest"), rests(seen, 0), seen);
	await center();
	await shot("rest");

	let finger = await press(page, 320, await center());
	await finger.move(-180, 0, 20, 16);
	seen = await look(page, place);
	check(
		name("a slow drag moves content and mark, the next tab beside"),
		seen.sliding && seen.x < -120 && seen.panes === 2 && between(seen.mark, seen.tabs[0], seen.tabs[1]),
		seen,
	);
	await shot("drag");
	await finger.move(-70, 0, 8, 16);
	await page.waitForTimeout(150);
	await finger.up();
	seen = await settled();
	check(name("let go past half opens the next tab"), rests(seen, 1), seen);

	finger = await press(page, 90, await center());
	await finger.move(100, 0, 12, 16);
	await page.waitForTimeout(150);
	await finger.up();
	seen = await settled();
	check(name("let go too early springs back"), rests(seen, 1), seen);

	await flick(110);
	seen = await settled();
	check(name("a flick opens the tab before"), rests(seen, 0), seen);

	for (const [end, dx] of [
		[0, 200],
		[last, -200],
	]) {
		if (end) {
			await page.locator(`${place.bar} [data-tab]`).nth(end).tap();
			await settled();
		}
		finger = await press(page, dx > 0 ? 90 : 310, await center());
		await finger.move(dx, 0, 12, 16);
		seen = await look(page, place);
		const gives = Math.abs(seen.x);
		check(name(`the ${end ? "last" : "first"} tab gives way a little`), gives > 20 && gives < 70, seen);
		await shot(end ? "end-last" : "end-first");
		await finger.up();
		seen = await settled();
		check(name("and comes back"), rests(seen, end), seen);
	}

	const across = Math.max(0, last - 2);
	await record(page, place);
	await page.locator(`${place.bar} [data-tab]`).nth(across).tap();
	seen = await settled();
	const frames = await page.evaluate(() => window.slideFrames);
	check(
		name(`a tap slides across ${last - across} tabs`),
		frames.some(({ mark, x }) => x < -5 && between(mark, seen.tabs[across], seen.tabs[last])),
		frames,
	);
	check(name("and rests there"), rests(seen, across), seen);

	let y = await center();
	if (place.name === "agent") {
		await page.locator("dialog.aot-agent").evaluate((el) => el.scrollTo(0, 0));
		const lead = await page.locator(".aot-agent__lead").boundingBox();
		y = lead.y + lead.height / 2;
	}
	const before = (await look(page, place)).scroll;
	finger = await press(page, 200, y);
	await finger.move(6, -160, 16, 16);
	await finger.up();
	seen = await settled();
	check(name("a finger up or down still scrolls"), seen.scroll > before + 60 && rests(seen, across), {
		before,
		...seen,
	});

	if (place.name === "agent") {
		await page.locator("dialog.aot-agent").evaluate((el) => el.scrollTo(0, el.scrollHeight));
		await page.waitForTimeout(150);
		finger = await press(page, across ? 90 : 310, 700);
		await finger.move(across ? 110 : -110, 0, 6, 12);
		await finger.up();
		seen = await settled();
		const top = await page.evaluate(() => {
			const edge = document.querySelector("dialog.aot-agent").getBoundingClientRect().top;
			return [".aot-agent__tabs", ".aot-agent__lead"].map(
				(what) => document.querySelector(what).getBoundingClientRect().top - edge,
			);
		});
		check(
			name("from a scrolled page the new content starts on top, tabs on screen"),
			rests(seen, across ? 0 : 1) && top[0] >= 0 && top[1] > 0 && top[1] < 200,
			{ top, ...seen },
		);
		await shot("from-scrolled");
	}
	check(name("no errors"), errors.length === 0, errors);
	await context.close();
}

async function withoutMotion(browser, place) {
	const context = await browser.newContext({
		hasTouch: true,
		isMobile: true,
		reducedMotion: "reduce",
		viewport: { height: 844, width: 390 },
	});
	const page = await context.newPage();
	await page.goto(url, { waitUntil: "load" });
	await page.waitForTimeout(1500);
	await place.open(page);
	const finger = await press(page, 300, await aim(page, place));
	await finger.move(-60, 0, 5, 12);
	const during = await look(page, place);
	await finger.move(-60, 0, 5, 12);
	await finger.up();
	const after = await look(page, place);
	check(`${place.name}: reduced motion has no slide`, during.x === 0 && !during.sliding && rests(after, 1), {
		after,
		during,
	});
	await context.close();
}

async function onDesktop(browser, place) {
	const page = await browser.newPage({ viewport: { height: 900, width: 1440 } });
	await page.goto(url, { waitUntil: "load" });
	await page.waitForTimeout(1500);
	await place.open(page);
	await page.locator(place.bar).scrollIntoViewIfNeeded();
	await page.locator(`${place.bar} [data-tab]`).nth(1).click();
	const seen = await look(page, place);
	check(`${place.name}: 1440 wide changes at once`, rests(seen, 1), seen);
	await page.waitForTimeout(500);
	await page.screenshot({ path: join(out, `${place.name}-1440.png`) });
	await page.close();
}

const browser = await chromium.launch({ channel: "chrome" });
for (const place of PLACES) {
	for (const theme of ["light", "dark"]) {
		await onPhone(browser, place, theme);
	}
	await withoutMotion(browser, place);
	await onDesktop(browser, place);
}
await browser.close();
console.log(failed ? `${failed} failed` : "all good");
process.exit(failed ? 1 : 0);
