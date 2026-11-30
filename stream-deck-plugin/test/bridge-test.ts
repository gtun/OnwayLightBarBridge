// Exercises the bridge client against a fake ESP32 (WebSocket on :81, HTTP on :80).
import http from "node:http";
import { WebSocketServer } from "ws";
import { bridge, cleanHost } from "../src/bridge";

const got: string[] = [];
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));
let wss: WebSocketServer | undefined;

function startWs() {
	wss = new WebSocketServer({ port: 81, host: "127.0.0.1" });
	wss.on("connection", (s) => s.on("message", (m) => { got.push("ws " + m.toString()); s.send(m.toString()); }));
}
const httpServer = http.createServer((req, res) => { got.push("http " + req.url); res.end('{"ok":true}'); }).listen(80, "127.0.0.1");

function check(name: string, cond: boolean) { console.log(`${cond ? "PASS" : "FAIL"}  ${name}`); if (!cond) process.exitCode = 1; }

check("cleanHost strips URL", cleanHost(" http://192.168.1.52:80/status ") === "192.168.1.52");
check("cleanHost plain", cleanHost("lightbar.local") === "lightbar.local");

startWs();
bridge.configure({ host: "127.0.0.1", stepsPerTick: 3 });
check("stepsPerTick applied", bridge.stepsPerTick === 3);
bridge.configure({ host: "127.0.0.1", stepsPerTick: 0 });
check("bad stepsPerTick falls back to 2", bridge.stepsPerTick === 2);
bridge.start();
await sleep(500);
check("connects over WebSocket", bridge.connected);

bridge.send("brighter", 4); bridge.send("power");
await sleep(200);
check("sends over WebSocket", got.includes("ws brighter:4") && got.includes("ws power"));

// Bridge goes away: presses should fall back to HTTP
for (const c of wss!.clients) c.terminate();
wss!.close();
await sleep(300);
check("notices disconnect", !bridge.connected);
bridge.send("dimmer", 2);
await sleep(300);
check("falls back to HTTP", got.includes("http /dimmer?steps=2"));

// Bridge comes back: should reconnect by itself
startWs();
await sleep(2600);
check("reconnects automatically", bridge.connected);
bridge.send("cooler", 2);
await sleep(200);
check("WebSocket works after reconnect", got.includes("ws cooler:2"));

console.log(got.join(" | "));
process.exit(process.exitCode ?? 0);
