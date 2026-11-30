import { action, SingletonAction, type KeyDownEvent } from "@elgato/streamdeck";

import { bridge } from "../bridge";

/** Key: toggles the light bar on/off. */
@action({ UUID: "com.gtunak.lightbar.power" })
export class PowerKey extends SingletonAction {
	override async onKeyDown(ev: KeyDownEvent): Promise<void> {
		bridge.send("power");
		if (!bridge.connected && ev.action.isKey()) {
			await ev.action.showAlert();
		}
	}
}
