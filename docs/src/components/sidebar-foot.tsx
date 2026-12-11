"use client";

import { SidebarCollapseTrigger } from "fumadocs-ui/components/sidebar/base";
import { PanelLeftClose } from "lucide-react";

/**
 * The foot of the floating sidebar: the button that tucks the sidebar away,
 * at the bottom of the panel instead of Fumadocs' spot at the top. While it
 * is tucked away, Fumadocs' small "open" panel sits at the bottom left too
 * (styles/sidebar.css). The phone's drawer has its own close button, so the
 * foot is hidden there.
 */
export function SidebarFoot() {
	return (
		<div className="aot-side-foot">
			<SidebarCollapseTrigger aria-label="Hide the sidebar" className="aot-side-toggle" title="Hide the sidebar">
				<PanelLeftClose aria-hidden size={18} />
			</SidebarCollapseTrigger>
		</div>
	);
}
