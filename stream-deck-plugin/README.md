# Light Bar Stream Deck plugin

Stream Deck plugin for the [ONWAY Light Bar Bridge](../README.md). To just install it, use the prebuilt **`release/com.gtunak.lightbar.streamDeckPlugin`** and see the main README for setup.

## Building from source

Requires Node.js 20 or later.

```sh
npm install
npm run build      # bundles src/ into com.gtunak.lightbar.sdPlugin/bin/plugin.js
npm run validate   # Elgato's manifest/plugin validator
npm run pack       # creates dist/com.gtunak.lightbar.streamDeckPlugin
```

- `src/bridge.ts`: the WebSocket connection to the bridge, with reconnect, heartbeat and HTTP fallback.
- `src/actions/`: the Brightness and Color Temperature dials, and the Power key.
- `com.gtunak.lightbar.sdPlugin/ui/settings.html`: the settings panel (bridge address, dial sensitivity, Test connection).
- `test/bridge-test.ts`: tests the bridge client against a fake bridge.
- `tools/make_icons.py`: regenerates the icons (needs Pillow).

Built on Elgato Stream Deck SDK v3, which needs Stream Deck app 7.1 or later.
