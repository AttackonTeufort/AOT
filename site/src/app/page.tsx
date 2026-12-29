import { AotBehind } from "@/components/aot-site/aot-behind";
import { AotBlu } from "@/components/aot-site/aot-blu";
import { AotBoard } from "@/components/aot-site/aot-board";
import { AotLose } from "@/components/aot-site/aot-lose";
import { AotMore } from "@/components/aot-site/aot-more";
import { AotBuild } from "@/components/aot-site/aot-build";
import {
	AotFinePrint,
	AotFooter,
	AotJoin,
} from "@/components/aot-site/aot-extras";
import { AotHero } from "@/components/aot-site/aot-hero";
import { AotHeroLook } from "@/components/aot-site/aot-hero-look";
import { AotLocals } from "@/components/aot-site/aot-locals";
import { AotMotionGate } from "@/components/aot-site/aot-motion-gate";
import { AotNoDrag } from "@/components/aot-site/aot-no-drag";
import { AotNoSelect } from "@/components/aot-site/aot-no-select";
import { AotSound } from "@/components/aot-site/aot-sound";
import { AotTour } from "@/components/aot-site/aot-tour";
import { AotWave } from "@/components/aot-site/aot-wave";

import "../styles/aot-site.css";

// The Attack on Teufort landing page, in the shape of Valve's update
// minisites: a postcard title, a visitor's guide with numbered stops down a
// route, "watch out for" panels, the robots' line-up, the ways to lose a wave, how a map becomes
// Mann vs. Machine, mercs on BLU, the board of maps waiting to join, the kit
// for building on AOT and where to play. Only what AOT itself does. Parts live in
// components/aot-site; words and facts in aot-facts.ts; mission numbers in
// lib/aot-data.ts.

export default function AttackOnTeufortPage() {
	return (
		<div className="aot">
			<a className="aot-skip" href="#tour">
				Skip to the tour
			</a>
			<header>
				<AotHero />
			</header>
			<main>
				<AotWave />
				<AotTour />
				<AotLocals />
				<AotLose />
				<AotBehind />
				<AotBlu />
				<AotMore />
				<AotBoard />
				<AotBuild />
				<AotFinePrint />
				<AotJoin />
			</main>
			<AotFooter />
			<AotNoDrag />
			<AotNoSelect />
			<AotSound />
			<AotMotionGate />
			<AotHeroLook />
		</div>
	);
}
