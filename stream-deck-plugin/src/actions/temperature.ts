import { action } from "@elgato/streamdeck";

import { LightDialAction } from "./dial-action";

/** Dial: turn right for cooler (bluer) light, left for warmer (yellower). */
@action({ UUID: "com.gtunak.lightbar.temperature" })
export class TemperatureDial extends LightDialAction {
	protected readonly title = "Color temp";
	protected readonly up = { command: "cooler", label: "Cooler" };
	protected readonly down = { command: "warmer", label: "Warmer" };
}
