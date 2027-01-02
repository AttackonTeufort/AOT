"use client";

import { type KeyboardEvent, useEffect, useRef, useState } from "react";

import { useTabSlide } from "@/lib/use-tab-slide";

import { AGENT_DIALOG, AGENT_MODES } from "./aot-agent-facts";

// "Onboard your agent": a dialog with two jobs to hand to an AI agent,
// "Install for me" and "Dev with it". Each is a prompt to copy and paste into
// the agent (the words are in aot-agent-facts.ts). The hero's button opens it
// with an invoker command (commandfor/command), and a click outside closes it
// (closedby="any"). Where a browser has neither yet, the effect below fills
// them in for this dialog only. On a phone the two jobs slide with the finger
// (lib/tab-slide.ts). Its look lives in styles/aot-site/agent.css.

/** The Close button's invoker command, as plain attributes. */
const CLOSE = { command: "close", commandfor: AGENT_DIALOG } as Record<string, string>;

const MODE_IDS = AGENT_MODES.map((item) => item.id);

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

type Copied = "no" | "yes" | "failed";

/** One job: the prompt, its copy button, what the agent does and the guide. */
function AgentPanel({ copied, mode, onCopy }: { copied: Copied; mode: (typeof AGENT_MODES)[number]; onCopy: () => void }) {
	return (
		<div
			aria-labelledby={`${AGENT_DIALOG}-tab-${mode.id}`}
			className="aot-agent__panel"
			data-pane={mode.id}
			id={`${AGENT_DIALOG}-panel-${mode.id}`}
			role="tabpanel"
		>
			<p className="aot-agent__lead">{mode.lead}</p>
			{/* The box scrolls, so it takes the keyboard too. */}
			<div aria-label={`The prompt: ${mode.tab}`} className="aot-agent__prompt" data-copyable role="group" tabIndex={0}>
				{mode.prompt}
			</div>
			<button className="aot-btn aot-btn--go aot-agent__copy" data-copied={copied} onClick={onCopy} type="button">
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
	);
}

export function AotAgentDialog() {
	const [modeId, setModeId] = useState(AGENT_MODES[0].id);
	const [copied, setCopied] = useState<Copied>("no");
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

	// Invoker commands and closedby="any" for browsers without them.
	useEffect(() => {
		const box = dialog.current;
		const hasCommands = "command" in HTMLButtonElement.prototype;
		const hasClosedBy = "closedBy" in HTMLDialogElement.prototype;
		if (!box || (hasCommands && hasClosedBy)) {
			return;
		}
		const onClick = (event: MouseEvent) => {
			const target = event.target instanceof Element ? event.target : null;
			const invoker = target?.closest<HTMLButtonElement>(`button[commandfor="${AGENT_DIALOG}"]`);
			if (invoker && !hasCommands) {
				const command = invoker.getAttribute("command");
				if (command === "show-modal" && !box.open) {
					box.showModal();
				} else if (command === "close") {
					box.close();
				}
				return;
			}
			// A click on the backdrop lands on the dialog itself, outside its box.
			if (!hasClosedBy && target === box) {
				const rect = box.getBoundingClientRect();
				const out =
					event.clientX < rect.left ||
					event.clientX > rect.right ||
					event.clientY < rect.top ||
					event.clientY > rect.bottom;
				if (out) {
					box.close();
				}
			}
		};
		document.addEventListener("click", onClick);
		return () => document.removeEventListener("click", onClick);
	}, []);

	const pick = (id: typeof modeId) => {
		setModeId(id);
		setCopied("no");
	};
	const slide = useTabSlide({ onTab: pick, tab: mode.id, tabs: MODE_IDS });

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
		slide.to(AGENT_MODES[to].id);
		tabs.current?.querySelectorAll<HTMLButtonElement>('[role="tab"]')[to]?.focus();
	};

	const copy = async () => {
		const host = dialog.current;
		setCopied(host && (await copyText(mode.prompt, host)) ? "yes" : "failed");
	};

	return (
		<dialog
			aria-labelledby={`${AGENT_DIALOG}-title`}
			className="aot-agent"
			closedby="any"
			id={AGENT_DIALOG}
			ref={dialog}
		>
			<h2 className="aot-agent__title" id={`${AGENT_DIALOG}-title`}>
				Onboard your agent
			</h2>
			<button className="aot-agent__close" type="button" {...CLOSE}>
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
						aria-controls={item.id === mode.id ? `${AGENT_DIALOG}-panel-${item.id}` : undefined}
						aria-selected={item.id === mode.id}
						className="aot-agent__tab"
						data-tab={item.id}
						id={`${AGENT_DIALOG}-tab-${item.id}`}
						key={item.id}
						onClick={() => slide.to(item.id)}
						role="tab"
						tabIndex={item.id === mode.id ? 0 : -1}
						type="button"
					>
						{item.tab}
					</button>
				))}
				<span aria-hidden className="aot-agent__mark" ref={slide.mark} />
			</div>

			<div className="aot-agent__frame" ref={slide.frame}>
				<div>
					{AGENT_MODES.filter((item) => slide.panes.includes(item.id)).map((item) => (
						<AgentPanel copied={item.id === mode.id ? copied : "no"} key={item.id} mode={item} onCopy={copy} />
					))}
				</div>
			</div>
		</dialog>
	);
}
