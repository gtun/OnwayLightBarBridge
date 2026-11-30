import {
	SingletonAction,
	type DialDownEvent,
	type DialRotateEvent,
	type TouchTapEvent,
	type WillAppearEvent,
	type WillDisappearEvent,
} from "@elgato/streamdeck";

import { bridge } from "../bridge";

const FEEDBACK_CLEAR_MS = 900;

/**
 * Shared behavior for the two dials:
 *  - turn right / left  -> `up` / `down` command
 *  - press the dial     -> power on/off (unless the dial is in a Dial Stack,
 *                          where Stream Deck uses the press to switch actions)
 *  - tap the touch strip -> power on/off
 * The bar can't report its level, so the touch strip just shows which way
 * you last turned.
 */
export abstract class LightDialAction extends SingletonAction {
	protected abstract readonly title: string;
	protected abstract readonly up: { command: string; label: string };
	protected abstract readonly down: { command: string; label: string };

	private clearTimers = new Map<string, NodeJS.Timeout>();

	override async onWillAppear(ev: WillAppearEvent): Promise<void> {
		if (ev.action.isDial()) {
			await ev.action.setFeedback({ title: this.title, value: "" });
		}
	}

	override onWillDisappear(ev: WillDisappearEvent): void {
		clearTimeout(this.clearTimers.get(ev.action.id));
		this.clearTimers.delete(ev.action.id);
	}

	override async onDialRotate(ev: DialRotateEvent): Promise<void> {
		const { ticks } = ev.payload;
		if (ticks === 0) return;
		const dir = ticks > 0 ? this.up : this.down;
		bridge.send(dir.command, Math.abs(ticks) * bridge.stepsPerTick);
		await this.flash(ev.action, dir.label);
	}

	override async onDialDown(ev: DialDownEvent): Promise<void> {
		bridge.send("power");
		await this.flash(ev.action, "Power");
	}

	override async onTouchTap(ev: TouchTapEvent): Promise<void> {
		bridge.send("power");
		await this.flash(ev.action, "Power");
	}

	/** Briefly shows what was sent, or "Offline" if the bridge isn't connected. */
	private async flash(action: DialRotateEvent["action"], label: string): Promise<void> {
		const text = bridge.connected ? label : "Offline";
		await action.setFeedback({ value: text });

		clearTimeout(this.clearTimers.get(action.id));
		this.clearTimers.set(
			action.id,
			setTimeout(() => {
				this.clearTimers.delete(action.id);
				action.setFeedback({ value: "" }).catch(() => undefined);
			}, FEEDBACK_CLEAR_MS),
		);
	}
}
