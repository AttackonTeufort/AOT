"use client";

import Image from "next/image";
import { type CSSProperties, useEffect, useRef, useState } from "react";

import { RobotStage } from "@/components/robot-stage/robot-stage";

// A robot on the Attack on Teufort page, live: the game's own model playing
// its idle, breathing and looking about. Drag to turn it, click to spin it.
// The cut-out render of the same model, the stage's own picture of it at
// rest, holds its place until the visitor scrolls near, so three.js stays off
// the first load. The render also stays
// for good where the device has no WebGL. Styles: aot-site/robots.css.

/** How far ahead of the screen a robot wakes up. */
const WAKE_MARGIN = "500px 0px";

export function AotRobot({
	box,
	id,
	label,
	model,
	still,
	stillSize,
	voice,
}: {
	/** The box the robot stands in, as [width, height]. The live model is as
	 * tall as it and centred on it, and so is the robot in the render. */
	box: [number, number];
	id: string;
	/** Named in the canvas label, such as "Sentry Buster". */
	label: string;
	/** The robot's model, a .glb with its idle clip. */
	model: string;
	/** The cut-out render of the same model. */
	still: string;
	/** The render's pixel size, as [width, height]. */
	stillSize: [number, number];
	/** Whose lines it says when spun, with sound on. */
	voice?: string;
}) {
	const ref = useRef<HTMLSpanElement>(null);
	const [awake, setAwake] = useState(false);

	useEffect(() => {
		const box = ref.current;
		if (!box) {
			return;
		}
		const observer = new IntersectionObserver(
			([entry]) => {
				if (entry?.isIntersecting) {
					setAwake(true);
					observer.disconnect();
				}
			},
			{ rootMargin: WAKE_MARGIN }
		);
		observer.observe(box);
		return () => observer.disconnect();
	}, []);

	return (
		<span
			className="aot-robot"
			ref={ref}
			style={{ "--shape": `${box[0]} / ${box[1]}` } as CSSProperties}
		>
			<Image
				alt=""
				className="aot-robot__still"
				height={stillSize[1]}
				loading="lazy"
				sizes="(max-width: 860px) 250px, 330px"
				src={still}
				width={stillSize[0]}
			/>
			{awake ? (
				<RobotStage
					classId={id}
					className="aot-stage"
					fallbackSrc={still}
					label={label}
					modelUrl={model}
					voice={voice}
				/>
			) : null}
		</span>
	);
}
