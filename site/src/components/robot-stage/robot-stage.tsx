"use client";

// A robot in 3D: the game's own model playing its idle, breathing and
// looking about. Drag to turn it, click to spin it once. three.js loads only
// here, once the stage is within a screen of the view. Until the model is ready, or when the
// device has no WebGL, the still render shows. The scene is
// robot-stage-scene.ts.

import Image from "next/image";
import { useEffect, useRef, useState } from "react";

import { robotSays } from "@/lib/aot-sound";
import { prefersReducedMotion } from "@/lib/reduced-motion";

import { hasWebGL } from "./robot-stage-kit";
import { createStage, type Stage } from "./robot-stage-scene";

export function RobotStage({
	classId,
	className = "aot-stage",
	label,
	fallbackSrc,
	modelUrl,
	voice,
}: {
	/** The robot's id, such as "sentry_buster". */
	classId: string;
	/** The block class of the stage, styled by the page. */
	className?: string;
	label: string;
	fallbackSrc: string;
	/** The robot's model, a .glb with its idle clip. */
	modelUrl: string;
	/** Whose lines it says when spun, with sound on (lib/aot-sound.ts). */
	voice?: string;
}) {
	const canvasRef = useRef<HTMLCanvasElement>(null);
	const stageRef = useRef<Stage | null>(null);
	const [state, setState] = useState<"loading" | "ready" | "failed">("loading");
	const [near, setNear] = useState(false);

	// three.js and the model cost seconds of a phone's time: start them only
	// when the stage comes within a screen of the view.
	useEffect(() => {
		const canvas = canvasRef.current;
		if (!canvas || near) {
			return;
		}
		if (typeof IntersectionObserver === "undefined") {
			setNear(true);
			return;
		}
		const observer = new IntersectionObserver(
			([entry]) => {
				if (entry?.isIntersecting) {
					setNear(true);
					observer.disconnect();
				}
			},
			{ rootMargin: "100% 0px" }
		);
		observer.observe(canvas);
		return () => observer.disconnect();
	}, [near]);

	useEffect(() => {
		const canvas = canvasRef.current;
		if (!canvas || !near) {
			return;
		}
		if (!hasWebGL()) {
			setState("failed");
			return;
		}
		setState("loading");
		let cancelled = false;
		createStage(canvas, {
			modelUrl,
			onFail: () => !cancelled && setState("failed"),
			onReady: () => !cancelled && setState("ready"),
			reducedMotion: prefersReducedMotion(),
		})
			.then((stage) => {
				if (cancelled) {
					stage.dispose();
				} else {
					stageRef.current = stage;
				}
			})
			.catch(() => !cancelled && setState("failed"));
		return () => {
			cancelled = true;
			stageRef.current?.dispose();
			stageRef.current = null;
		};
	}, [modelUrl, near]);

	return (
		<span className={`${className} is-${state}`}>
			<Image
				alt=""
				className={`${className}__fallback`}
				height={220}
				key={classId}
				src={fallbackSrc}
				width={220}
			/>
			<canvas
				aria-label={`${label} model. Drag to turn, click to spin.`}
				className={`${className}__canvas`}
				key={`canvas-${modelUrl}`}
				onClick={() => {
					stageRef.current?.spin();
					if (voice) {
						robotSays(voice, "spin");
					}
				}}
				ref={canvasRef}
				role="img"
			/>
		</span>
	);
}
