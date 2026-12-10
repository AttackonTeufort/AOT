"use client";

import { type KeyboardEvent, useEffect, useRef, useState } from "react";

import { AGENT_DIALOG, AGENT_MODES } from "./aot-agent-facts";

// "Onboard your agent": a dialog with two jobs to hand to an AI agent,
// "Install for me" and "Dev with it". Each is a prompt to copy and paste into
// the agent (the words are in aot-agent-facts.ts). The hero's button opens it
// with an invoker command, like the tour's photo dialogs (aot-tour.tsx), and
// aot-dialog-support.tsx fills in for browsers without them.

/** The Close button's invoker command, as plain attributes. */
const CLOSE = { command: "close", commandfor: AGENT_DIALOG } as Record<string, string>;

/** How long the copy button says "Copied". */
const COPIED_MS = 2600;

/**
 * Puts text on the clipboard. Where the page may not use the clipboard API,
 * it selects the text in a hidden field inside `host` (the open dialog: the
 * rest of the page cannot take focus under a modal) and copies that.
 */
async function copyText(text: string, host: HTMLElement): Promise<boolean> {
	try {
		await navigator.clipboard.writeText(text);
		return true;
	} catch {
		const field = document.createElement("textarea");
		field.value = text;
		field.readOnly = true;
		field.style.cssText = "position:fixed;top:0;left:0;width:1px;height:1px;opacity:0";
		host.append(field);
		field.select();
		let copied = false;
		try {
			copied = document.execCommand("copy");
		} catch {
			copied = false;
		}
		field.remove();
		return copied;
	}
}

export function AotAgentDialog() {
	const [modeId, setModeId] = useState(AGENT_MODES[0].id);
	const [copied, setCopied] = useState<"no" | "yes" | "failed">("no");
	const dialog = useRef<HTMLDialogElement>(null);
	const tabs = useRef<HTMLDivElement>(null);
	const mode = AGENT_MODES.find((item) => item.id === modeId) ?? AGENT_MODES[0];

	// The button goes back to "Copy prompt" after a moment.
	useEffect(() => {
		if (copied === "no") {
			return;
		}
		const timer = window.setTimeout(() => setCopied("no"), COPIED_MS);
		return () => window.clearTimeout(timer);
	}, [copied]);

	const pick = (id: typeof modeId) => {
		setModeId(id);
		setCopied("no");
	};

	// Arrow keys, Home and End move between the two tabs.
	const onTabKey = (event: KeyboardEvent<HTMLDivElement>) => {
		const at = AGENT_MODES.findIndex((item) => item.id === modeId);
		const last = AGENT_MODES.length - 1;
		const to =
			event.key === "ArrowRight" || event.key === "ArrowDown"
				? (at + 1) % AGENT_MODES.length
				: event.key === "ArrowLeft" || event.key === "ArrowUp"
					? (at + last) % AGENT_MODES.length
					: event.key === "Home"
						? 0
						: event.key === "End"
							? last
							: -1;
		if (to < 0) {
			return;
		}
		event.preventDefault();
		pick(AGENT_MODES[to].id);
		tabs.current?.querySelectorAll<HTMLButtonElement>('[role="tab"]')[to]?.focus();
	};

	const copy = async () => {
		const host = dialog.current;
		setCopied(host && (await copyText(mode.prompt, host)) ? "yes" : "failed");
	};

	return (
		<dialog
			aria-labelledby={`${AGENT_DIALOG}-title`}
			className="aot-pop aot-agent"
			closedby="any"
			id={AGENT_DIALOG}
			ref={dialog}
		>
			<h2 className="aot-pop__title" id={`${AGENT_DIALOG}-title`}>
				Onboard your agent
			</h2>
			<button className="aot-pop__close" type="button" {...CLOSE}>
				Close
			</button>
			<p className="aot-agent__lede">Pick a job, copy the prompt and paste it into your AI agent.</p>

			<div
				aria-label="What your agent should do"
				className="aot-agent__tabs"
				onKeyDown={onTabKey}
				ref={tabs}
				role="tablist"
			>
				{AGENT_MODES.map((item) => (
					<button
						aria-controls={`${AGENT_DIALOG}-panel`}
						aria-selected={item.id === mode.id}
						className="aot-agent__tab"
						id={`${AGENT_DIALOG}-tab-${item.id}`}
						key={item.id}
						onClick={() => pick(item.id)}
						role="tab"
						tabIndex={item.id === mode.id ? 0 : -1}
						type="button"
					>
						{item.tab}
					</button>
				))}
			</div>

			<div
				aria-labelledby={`${AGENT_DIALOG}-tab-${mode.id}`}
				className="aot-agent__panel"
				id={`${AGENT_DIALOG}-panel`}
				role="tabpanel"
			>
				<p className="aot-agent__lead">{mode.lead}</p>
				{/* The box scrolls, so it takes the keyboard too. */}
				<div aria-label={`The prompt: ${mode.tab}`} className="aot-agent__prompt" key={mode.id} role="group" tabIndex={0}>
					{mode.prompt}
				</div>
				<button className="aot-btn aot-btn--go aot-agent__copy" data-copied={copied} onClick={copy} type="button">
					<span aria-live="polite">
						{copied === "yes"
							? "Copied. Paste it into your agent"
							: copied === "failed"
								? "Could not copy. Select the text above"
								: "Copy prompt"}
					</span>
				</button>
				<ul className="aot-agent__does">
					{mode.does.map((line) => (
						<li key={line}>{line}</li>
					))}
				</ul>
				<a className="aot-agent__guide" href={mode.guide.href}>
					{mode.guide.label}
				</a>
			</div>
		</dialog>
	);
}
