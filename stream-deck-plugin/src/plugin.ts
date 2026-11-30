import streamDeck from "@elgato/streamdeck";

import { BrightnessDial } from "./actions/brightness";
import { PowerKey } from "./actions/power";
import { TemperatureDial } from "./actions/temperature";
import { bridge, type GlobalSettings } from "./bridge";

streamDeck.logger.setLevel("info");

streamDeck.actions.registerAction(new BrightnessDial());
streamDeck.actions.registerAction(new TemperatureDial());
streamDeck.actions.registerAction(new PowerKey());

// Settings changed in the settings panel.
streamDeck.settings.onDidReceiveGlobalSettings<GlobalSettings>((ev) => {
	bridge.configure(ev.settings);
});

await streamDeck.connect();

const settings = await streamDeck.settings.getGlobalSettings<GlobalSettings>();
bridge.configure(settings);
bridge.start();
