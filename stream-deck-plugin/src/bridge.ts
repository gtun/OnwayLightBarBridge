import streamDeck from "@elgato/streamdeck";
import WebSocket from "ws";

/** Plugin-wide settings, edited in the action settings panel. */
export type GlobalSettings = {
	host?: string;
	stepsPerTick?: number;
};

export const DEFAULT_HOST = "lightbar.local";
export const DEFAULT_STEPS_PER_TICK = 2; // 2 steps = one click of the real remote's dial

const RECONNECT_MS = 2000;
const HEARTBEAT_MS = 10000;

const log = streamDeck.logger.createScope("Bridge");

/**
 * Keeps one WebSocket connection open to the ESP32 bridge (port 81) and sends
 * commands like "brighter:4". If the socket is down, it falls back to a plain
 * HTTP request so a press is never silently lost, and keeps trying to reconnect.
 */
class Bridge {
	private host = DEFAULT_HOST;
	private socket?: WebSocket;
	private reconnectTimer?: NodeJS.Timeout;
	private heartbeatTimer?: NodeJS.Timeout;
	private alive = false;
	private started = false;

	stepsPerTick = DEFAULT_STEPS_PER_TICK;

	get connected(): boolean {
		return this.socket?.readyState === WebSocket.OPEN;
	}

	/** Applies settings; reconnects if the address changed. */
	configure(settings: GlobalSettings): void {
		const steps = Math.round(Number(settings.stepsPerTick));
		this.stepsPerTick = Number.isFinite(steps) && steps >= 1 ? Math.min(steps, 20) : DEFAULT_STEPS_PER_TICK;

		const host = cleanHost(settings.host) || DEFAULT_HOST;
		if (host !== this.host) {
			log.info(`Bridge address changed to ${host}`);
			this.host = host;
			if (this.started) this.reconnectNow();
		}
	}

	start(): void {
		this.started = true;
		this.open();
		this.heartbeatTimer = setInterval(() => this.heartbeat(), HEARTBEAT_MS);
	}

	/** Sends an action, e.g. send("brighter", 4) or send("power"). */
	send(action: string, steps?: number): void {
		const message = steps ? `${action}:${steps}` : action;
		if (this.connected) {
			this.socket!.send(message);
			return;
		}
		// Socket is down: use HTTP for this press, and make sure we're reconnecting.
		const url = `http://${this.host}/${action}${steps ? `?steps=${steps}` : ""}`;
		fetch(url, { signal: AbortSignal.timeout(3000) }).catch((err) => log.warn(`HTTP fallback failed: ${err}`));
		if (!this.reconnectTimer && this.socket?.readyState !== WebSocket.CONNECTING) this.open();
	}

	private open(): void {
		clearTimeout(this.reconnectTimer);
		this.reconnectTimer = undefined;

		const url = `ws://${this.host}:81/`;
		log.debug(`Connecting to ${url}`);
		const socket = new WebSocket(url, { handshakeTimeout: 4000 });
		this.socket = socket;

		socket.on("open", () => {
			this.alive = true;
			log.info(`Connected to ${url}`);
		});
		socket.on("pong", () => {
			this.alive = true;
		});
		socket.on("error", (err) => {
			log.debug(`Socket error: ${err.message}`);
		});
		socket.on("close", () => {
			if (this.socket !== socket) return; // replaced by a newer socket
			this.scheduleReconnect();
		});
	}

	private scheduleReconnect(): void {
		if (this.reconnectTimer) return;
		this.reconnectTimer = setTimeout(() => {
			this.reconnectTimer = undefined;
			this.open();
		}, RECONNECT_MS);
	}

	private reconnectNow(): void {
		const old = this.socket;
		this.socket = undefined;
		old?.terminate();
		this.open();
	}

	/** Detects a bridge that vanished without closing the connection (e.g. unplugged). */
	private heartbeat(): void {
		if (!this.connected) return;
		if (!this.alive) {
			log.info("Bridge stopped answering; reconnecting");
			this.reconnectNow();
			return;
		}
		this.alive = false;
		this.socket!.ping();
	}
}

/** Accepts "192.168.1.52", "lightbar.local", or a pasted URL like "http://192.168.1.52/". */
export function cleanHost(value: unknown): string {
	if (typeof value !== "string") return "";
	return value
		.trim()
		.replace(/^[a-z]+:\/\//i, "")
		.replace(/\/.*$/, "")
		.replace(/:\d+$/, "");
}

export const bridge = new Bridge();
