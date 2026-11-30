import { action } from "@elgato/streamdeck";

import { LightDialAction } from "./dial-action";

/** Dial: turn for brighter / dimmer. */
@action({ UUID: "com.gtunak.lightbar.brightness" })
export class BrightnessDial extends LightDialAction {
	protected readonly title = "Brightness";
	protected readonly up = { command: "brighter", label: "Brighter" };
	protected readonly down = { command: "dimmer", label: "Dimmer" };
}
