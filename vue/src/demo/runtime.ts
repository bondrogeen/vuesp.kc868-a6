import VuespStructModule from 'vuesp-struct';
import { CMD, ENUMS, KEY, PORT, SCRIPT, SCRIPTACT, SCRIPTRES, STRUCTS } from '@/generated/protocol';
import { DEFAULT_MANIFEST } from '@/scriptProfile';
import { API } from '@/utils/const';
import { decodeScriptFile } from '@/lib/script/scriptFile';
import { createDemoFileSystem } from './filesystem';
import { createDemoScripts, persistDemoScripts } from './scripts';
import { DemoTransport } from '@/device/transport/demo';
import type { IDemoSession, IDemoSessionSink, IDemoTransportBackend } from '@/device/transport/demo';
import { registerDeviceTransport } from '@/device/transport/registry';

const VuespStruct = (VuespStructModule as unknown as { default?: typeof VuespStructModule }).default ?? VuespStructModule;

type TDemoTimer = ReturnType<typeof setTimeout> | ReturnType<typeof setInterval>;

const encoder = new TextEncoder();
const decoder = new TextDecoder();
const TEXT_UPLOAD_PATTERN = /\.(json|log|md|txt|vsp|html|js|css)$/i;

const truncateUtf8 = (text: string, maxBytes: number): string => {
	if (encoder.encode(text).byteLength <= maxBytes) return text;
	let result = '';
	let size = 0;
	for (const char of text) {
		const charSize = encoder.encode(char).byteLength;
		if (size + charSize > maxBytes) break;
		result += char;
		size += charSize;
	}
	return result;
};

const LIST_ALL = 0xff;

const buildPort = (gpio: number, overrides: Record<string, unknown> = {}) => ({
	gpio,
	value: 0,
	mode: PORT.OUTPUT,
	interrupt: 0,
	list: LIST_ALL,
	disabled: 0,
	isButton: 0,
	command: 0,
	isPressed: 0,
	count: 0,
	debounce: 1,
	valueOld: 0,
	pressStart: 0,
	...overrides,
});

const jsonResponse = (body: unknown): Response =>
	new Response(JSON.stringify(body), {
		status: 200,
		headers: { 'Content-Type': 'application/json; charset=utf-8' },
	});

const textResponse = (body: string, contentType = 'text/plain; charset=utf-8'): Response =>
	new Response(body, { status: 200, headers: { 'Content-Type': contentType } });

const readRequestBody = async (body: BodyInit | null | undefined): Promise<ArrayBuffer> => {
	if (!body) return new ArrayBuffer(0);
	return new Response(body).arrayBuffer();
};


const installBadge = (firmwareVersion: string): void => {
	if (typeof document === 'undefined' || document.getElementById('vuesp-demo-badge')) return;

	const badge = document.createElement('div');
	badge.id = 'vuesp-demo-badge';
	badge.style.cssText = [
		'position:fixed',
		'right:16px',
		'bottom:16px',
		'z-index:2147483647',
		'display:flex',
		'align-items:center',
		'gap:10px',
		'padding:8px 10px',
		'border:1px solid rgba(255,255,255,.18)',
		'border-radius:8px',
		'background:rgba(6,11,40,.92)',
		'box-shadow:0 18px 50px -24px rgba(0,0,0,.9)',
		'backdrop-filter:blur(12px)',
		'color:var(--color-gray-light-30)',
		'font:12px/1.2 Roboto,system-ui,sans-serif',
	].join(';');

	const text = document.createElement('span');
	text.textContent = `Демо · Vuesp ${firmwareVersion}`;

	const reset = document.createElement('button');
	reset.type = 'button';
	reset.textContent = 'Сбросить';
	reset.style.cssText = 'border:1px solid rgba(255,255,255,.18);border-radius:6px;background:rgba(255,255,255,.08);color:inherit;font:inherit;padding:4px 8px;cursor:pointer';
	reset.onclick = () => window.location.reload();

	badge.append(text, reset);
	document.body.appendChild(badge);
};

export const installDemoRuntime = (): void => {
	const demoWindow = window as unknown as { __VUESP_DEMO__?: boolean };
	if (demoWindow.__VUESP_DEMO__) return;
	demoWindow.__VUESP_DEMO__ = true;

	try {
		localStorage.setItem('isShow', 'true');
		if (!localStorage.getItem('theme')) localStorage.setItem('theme', 'dark');
		if (!localStorage.getItem('locale')) localStorage.setItem('locale', 'ru');
	} catch {
	}

	const data = __DEMO_DATA__;
	const dashboardJson = data.dashboardJson;
	let blocksJson = sessionStorage.getItem('vuesp.demo.blocks') ?? JSON.stringify({ v: 1, b: [] });
	const filesystem = createDemoFileSystem({
		'/tmp/dashboard.json': dashboardJson,
		'/tmp/blocks.json': blocksJson,
	});
	const firmwareVersion = data.firmwareVersion;
	const versionLabel = firmwareVersion.join('.');
	const scripts = createDemoScripts();

	const sessions = new Set<DemoSession>();
	const scriptTimers = new Map<string, TDemoTimer[]>();

	const struct = new VuespStruct();
	struct.init({ enums: ENUMS, structs: STRUCTS });

	const now = Math.floor(Date.now() / 1000);
	const deviceFields: ReadonlyArray<{ name: string }> = STRUCTS.Device;
	const names = new Set(deviceFields.map((field) => field.name));

	const deviceState = {
		info: {
			firmware: firmwareVersion,
			totalBytes: filesystem.totalBytes,
			usedBytes: filesystem.usedBytes(),
			id: 0xda129b,
			uptime: 4 * 3600 + 45 * 60 + 19,
			date: Math.floor(Date.now() / 1000),
			name: 'VUESP-DEMO',
			board: 1,
			freeHeap: 148 * 1024,
			minFreeHeap: 96 * 1024,
			maxBlock: 110 * 1024,
			stackFree: 2560,
			fragmentation: 3,
			loopLastUs: 850,
			loopMaxUs: 12400,
			loopP95Us: 2100,
			loopCount: 128400,
			clients: 1,
			scripts: scripts.size,
			peers: 1,
			wifi: 1,
			diagnostics: 0,
			ethernet: 0,
			ethSpeed: 0,
			ethIp: [0, 0, 0, 0],
		},
		settings: {
			wifiDhcp: 1,
			wifiMode: 1,
			authMode: 0,
			version: 1,
			device: 0,
			discovery: 0,
			discoveryInterval: 5,
			discoveryPort: 0,
			wifiIp: [192, 168, 1, 100],
			wifiSubnet: [255, 255, 255, 0],
			wifiGateway: [192, 168, 1, 1],
			wifiDns: [192, 168, 1, 1],
			wifiSsid: 'Vuesp Demo',
			wifiPass: '',
			authLogin: 'admin',
			authPass: '',
			ethEnabled: 0,
			ethDhcp: 1,
			ethIp: [192, 168, 1, 13],
			ethSubnet: [255, 255, 255, 0],
			ethGateway: [192, 168, 1, 1],
			ethDns: [8, 8, 8, 8],
		},
		device: {
			key: 0,
			command: 0,
			analog: 512,
			now,
			list: 2,
			message: 'text',
			...(names.has('pwm') ? { pwm: 128 } : {}),
		} as Record<string, unknown>,
		buffer: {
			empty: 0,
			head: 0,
			tail: 0,
			count: 128,
			data: Array.from({ length: 256 }, (_, index) => Math.round(24 + 4 * Math.sin(index / 9))),
		},
		dallas: [
			{ command: 0, index: 0, gpio: 32, address: [0x28, 0xaa, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66], temp: 23.4 },
			{ command: 1, index: 1, gpio: 32, address: [0x28, 0xbb, 0x11, 0x22, 0x33, 0x44, 0x55, 0x77], temp: 18.7 },
		],
		ports: new Map<number, Record<string, unknown>>([
			[2, buildPort(2, { mode: PORT.INPUT_PULLUP, value: 1, interrupt: 2, isButton: 1 })],
			[4, buildPort(4, { value: 1 })],
			[5, buildPort(5, { value: 1 })],
			[12, buildPort(12, { value: 0 })],
			[13, buildPort(13, { value: 0 })],
			[14, buildPort(14, { mode: PORT.PWM, value: 128 })],
			[15, buildPort(15, { mode: PORT.INPUT, value: 1, interrupt: 3, isButton: 1 })],
			[16, buildPort(16, { mode: PORT.ADC, value: 512 })],
			[17, buildPort(17, { mode: PORT.ADC, value: 23 })],
			[18, buildPort(18, { mode: PORT.DAC, value: 128 })],
			[19, buildPort(19, { mode: PORT.ONEWIRE, value: 0 })],
		]),
		scanList: [
			{ id: 0, isHidden: 0, encryptionType: 4, channel: 1, rssi: -42, ssid: 'Vuesp Demo' },
			{ id: 1, isHidden: 0, encryptionType: 4, channel: 6, rssi: -61, ssid: 'Home-2.4G' },
			{ id: 2, isHidden: 1, encryptionType: 0, channel: 11, rssi: -78, ssid: '' },
		],
	};

	const encode = (key: string, payload?: Record<string, unknown>) => {
		try {
			const buffer = payload ? struct.set(key, payload as never) : struct.set(key);
			return buffer ? new Uint8Array(buffer as ArrayBuffer) : null;
		} catch {
			return null;
		}
	};

	const send = (session: DemoSession, key: string, payload?: Record<string, unknown>) => {
		const bytes = encode(key, payload);
		if (!bytes || !session.isOpen) return;
		try {
			session.sink.emitFrame(bytes.buffer as ArrayBuffer);
		} catch {
			/* keep the demo session alive on malformed payloads */
		}
	};

	const sendPorts = (session: DemoSession, ports: Array<Record<string, unknown>>) => {
		for (const port of ports) send(session, 'PORT', port);
	};

	const updateFilesInfo = (): void => {
		deviceState.info.usedBytes = filesystem.usedBytes();
		deviceState.info.totalBytes = filesystem.totalBytes;
		for (const session of sessions) send(session, 'INFO', deviceState.info);
	};

	const startSession = (session: DemoSession) => {
		send(session, 'INFO', deviceState.info);
		send(session, 'SETTINGS', deviceState.settings);
		deviceState.device.now = Math.floor(Date.now() / 1000);
		send(session, 'DEVICE', deviceState.device);
		send(session, 'BUFFER', deviceState.buffer);
		sendPorts(session, [...deviceState.ports.values()]);
		for (const sensor of deviceState.dallas) send(session, 'DALLAS', sensor);
		if (session.keepAlive) clearInterval(session.keepAlive);
		session.keepAlive = setInterval(() => send(session, 'PING'), 2000);
	};

	const scheduleTimeout = (name: string, fn: () => void, ms: number): void => {
		const timer = setTimeout(fn, ms);
		const timers = scriptTimers.get(name) ?? [];
		timers.push(timer);
		scriptTimers.set(name, timers);
	};

	const scheduleInterval = (name: string, fn: () => void, ms: number): void => {
		const timer = setInterval(fn, ms);
		const timers = scriptTimers.get(name) ?? [];
		timers.push(timer);
		scriptTimers.set(name, timers);
	};

	const clearScriptTimers = (name: string): void => {
		const timers = scriptTimers.get(name);
		if (!timers) return;
		for (const timer of timers) {
			clearTimeout(timer);
			clearInterval(timer);
		}
		scriptTimers.delete(name);
	};

	const stopAllScripts = (): void => {
		for (const name of [...scriptTimers.keys()]) clearScriptTimers(name);
		for (const [name, script] of scripts) {
			script.state = SCRIPT.STATE_LOADED | (name === 'boot' ? SCRIPT.STATE_BOOT : 0);
		}
	};

	const emitScriptStatus = (session: DemoSession, result: number, state: number, requestId: number, name: string): void => {
		send(session, 'SCRIPTSTATUS', {
			result,
			state,
			requestId,
			error: 0,
			errorPc: 0,
			name: truncateUtf8(name, 15),
		});
	};

	const broadcastScriptStatus = (result: number, state: number, requestId: number, name: string): void => {
		for (const session of sessions) emitScriptStatus(session, result, state, requestId, name);
	};

	const updateScriptInfo = (): void => {
		deviceState.info.scripts = scripts.size;
		for (const session of sessions) send(session, 'INFO', deviceState.info);
	};

	const emitLog = (session: DemoSession, text: string): void => {
		const clamped = truncateUtf8(text, 255);
		send(session, 'MESSAGE', {
			type: 0,
			id: 0,
			active: 1,
			handler: 0,
			index: 0,
			len: encoder.encode(clamped).byteLength,
			date: Math.floor(Date.now() / 1000),
			text: clamped,
		});
	};

	const setPortValue = (session: DemoSession, gpio: number, value: number): void => {
		const port = deviceState.ports.get(gpio);
		if (!port) return;
		port.value = value;
		port.valueOld = value;
		send(session, 'PORT', port);
	};

	const finishScript = (session: DemoSession, name: string): void => {
		clearScriptTimers(name);
		const script = scripts.get(name);
		if (!script) return;
		script.state = SCRIPT.STATE_LOADED;
		updateScriptInfo();
		emitScriptStatus(session, SCRIPTRES.OK, script.state, 0, name);
	};

	const pulseButton = (session: DemoSession, name: string): void => {
		setPortValue(session, 2, 1);
		scheduleTimeout(name, () => setPortValue(session, 2, 0), 120);
	};

	const runInfoBehavior = (session: DemoSession): void => {
		emitLog(session, `info ${firmwareVersion.join('.')} ${Math.floor(Date.now() / 1000)}`);
	};

	const runBlink = (session: DemoSession, name: string): void => {
		let phase = 0;
		let cycles = 0;
		scheduleInterval(name, () => {
			if (phase === 0) {
				setPortValue(session, 13, 255);
				emitLog(session, 'blink 13 255');
				phase = 1;
				return;
			}
			setPortValue(session, 13, 0);
			emitLog(session, 'blink 13 0');
			phase = 0;
			cycles += 1;
			if (cycles >= 5) finishScript(session, name);
		}, 500);
	};

	const startScript = (session: DemoSession, name: string): void => {
		clearScriptTimers(name);
		switch (name) {
			case 'blink':
				runBlink(session, name);
				break;
			case 'heartbeat': {
				let beat = 0;
				let value = 0;
				scheduleInterval(name, () => {
					beat += 1;
					value = value ? 0 : 255;
					setPortValue(session, 14, value);
					emitLog(session, `beat ${beat}`);
				}, 1000);
				break;
			}
			case 'counter': {
				let count = 1;
				scheduleInterval(name, () => {
					if (count <= 5) {
						emitLog(session, `counter ${count}`);
						count += 1;
						return;
					}
					emitLog(session, 'done');
					finishScript(session, name);
				}, 1000);
				break;
			}
			case 'thermo_fan': {
				const adcValues = [600, 700, 800, 900, 950, 850, 700, 620];
				let index = 0;
				let p13 = 0;
				scheduleInterval(name, () => {
					const adc = adcValues[index % adcValues.length] ?? 600;
					index += 1;
					const temp = (adc * 330) / 1023;
					if (temp > 30) p13 = 255;
					if (temp < 27) p13 = 0;
					setPortValue(session, 17, adc);
					setPortValue(session, 13, p13);
					emitLog(session, `temp ${temp.toFixed(1)} ${adc} ${p13}`);
				}, 2000);
				break;
			}
			case 'adc_alarm': {
				const adcValues = [450, 550, 650, 720, 760, 690, 520, 470];
				let index = 0;
				let p12 = 0;
				scheduleInterval(name, () => {
					const adc = adcValues[index % adcValues.length] ?? 450;
					index += 1;
					if (adc > 700) p12 = 1;
					if (adc < 500) p12 = 0;
					setPortValue(session, 17, adc);
					setPortValue(session, 12, p12);
					emitLog(session, `adc ${adc} ${p12}`);
				}, 500);
				break;
			}
			case 'button_toggle': {
				let value = 0;
				scheduleInterval(name, () => {
					pulseButton(session, name);
					value = value ? 0 : 1;
					setPortValue(session, 12, value);
					emitLog(session, `relay 2 ${value}`);
				}, 5000);
				break;
			}
			case 'button_long': {
				let count = 0;
				let value = 0;
				scheduleInterval(name, () => {
					count += 1;
					pulseButton(session, name);
					value = value ? 0 : 255;
					setPortValue(session, 13, value);
					emitLog(session, `click 2 ${count} ${value}`);
				}, 5000);
				break;
			}
			case 'pwm_dimmer': {
				let value = 64;
				scheduleInterval(name, () => {
					value = (value + 64) % 256;
					pulseButton(session, name);
					setPortValue(session, 13, value);
					emitLog(session, `brightness 2 ${value}`);
				}, 5000);
				break;
			}
			case 'boot':
				emitLog(session, `boot ${firmwareVersion.join('.')}`);
				setPortValue(session, 13, 128);
				scheduleTimeout(name, () => {
					setPortValue(session, 13, 0);
					finishScript(session, name);
				}, 500);
				break;
			case 'time': {
				const emitTime = () => {
					const date = new Date();
					emitLog(session, `time ${date.getHours()} ${date.getMinutes()}`);
				};
				emitTime();
				scheduleInterval(name, emitTime, 30000);
				break;
			}
			case 'expressions':
				emitLog(session, 'sum 10 mul 21 mod 1');
				emitLog(session, 'text Vuesp len 5');
				finishScript(session, name);
				break;
			case 'array':
				emitLog(session, 'len 3 first 1');
				emitLog(session, 'new 10');
				finishScript(session, name);
				break;
			case 'info':
				runInfoBehavior(session);
				finishScript(session, name);
				break;
			case 'chain':
				emitLog(session, 'call info');
				runInfoBehavior(session);
				emitLog(session, 'call blink');
				runBlink(session, name);
				break;
			default:
				emitLog(session, `script ${name} started`);
				break;
		}
	};

	const decodeFrame = (bytes: Uint8Array): { key?: number; object?: Record<string, unknown> } | null => {
		try {
			return struct.get(bytes.buffer as ArrayBuffer) as { key?: number; object?: Record<string, unknown> } | null;
		} catch {
			return typeof bytes[0] === 'number' ? { key: bytes[0], object: {} } : null;
		}
	};

	const processFrame = (session: DemoSession, bytes: Uint8Array) => {
		const message = decodeFrame(bytes);
		if (!message || typeof message.key !== 'number') return;

		switch (message.key) {
			case KEY.INFO:
				deviceState.info.diagnostics = (message.object as { diagnostics?: number } | undefined)?.diagnostics ? 1 : 0;
				send(session, 'INFO', deviceState.info);
				break;
			case KEY.SETTINGS:
				send(session, 'SETTINGS', deviceState.settings);
				break;
			case KEY.DEVICE:
				deviceState.device.now = Math.floor(Date.now() / 1000);
				send(session, 'DEVICE', deviceState.device);
				break;
			case KEY.PORT: {
				const object = (message.object ?? {}) as { command?: number; gpio?: number; value?: number; mode?: number; interrupt?: number; isButton?: number };
				const command = object.command ?? 0;
				if (command === CMD.GET_ALL) {
					sendPorts(session, [...deviceState.ports.values()]);
					break;
				}
				const port = deviceState.ports.get(object.gpio ?? -1);
				if (!port) break;
				if (command === CMD.SET || command === CMD.CHANGE) {
					Object.assign(port, {
						value: object.value ?? port.value,
						mode: object.mode ?? port.mode,
						interrupt: object.interrupt ?? port.interrupt,
						isButton: object.isButton ?? port.isButton,
					});
				}
				if (command !== CMD.SAVE) send(session, 'PORT', port);
				break;
			}
			case KEY.SCRIPTCMD: {
				const object = (message.object ?? {}) as { action?: number; requestId?: number; name?: string };
				const action = object.action ?? SCRIPTACT.STATUS;
				const requestId = object.requestId ?? 0;
				const requestName = truncateUtf8(object.name ?? '', 15);
				switch (action) {
					case SCRIPTACT.STATUS: {
						const script = requestName ? scripts.get(requestName) : undefined;
						emitScriptStatus(session, SCRIPTRES.OK, script?.state ?? 0, requestId, script ? requestName : '');
						break;
					}
					case SCRIPTACT.RUN: {
						const script = scripts.get(requestName);
						if (!script) {
							emitScriptStatus(session, SCRIPTRES.NOT_FOUND, 0, requestId, requestName);
							break;
						}
						clearScriptTimers(requestName);
						script.state = SCRIPT.STATE_LOADED | SCRIPT.STATE_ACTIVE;
						emitScriptStatus(session, SCRIPTRES.OK, script.state, requestId, requestName);
						startScript(session, requestName);
						updateScriptInfo();
						break;
					}
					case SCRIPTACT.STOP: {
						const script = scripts.get(requestName);
						if (!script) {
							emitScriptStatus(session, SCRIPTRES.NOT_FOUND, 0, requestId, requestName);
							break;
						}
						clearScriptTimers(requestName);
						script.state = SCRIPT.STATE_LOADED;
						emitScriptStatus(session, SCRIPTRES.OK, script.state, requestId, requestName);
						updateScriptInfo();
						break;
					}
					case SCRIPTACT.STOP_ALL:
						stopAllScripts();
						emitScriptStatus(session, SCRIPTRES.OK, 0, requestId, '');
						updateScriptInfo();
						break;
					case SCRIPTACT.REMOVE: {
						const script = scripts.get(requestName);
						if (!script) {
							emitScriptStatus(session, SCRIPTRES.NOT_FOUND, 0, requestId, requestName);
							break;
						}
						clearScriptTimers(requestName);
						scripts.delete(requestName);
						persistDemoScripts(scripts);
						emitScriptStatus(session, SCRIPTRES.OK, 0, requestId, requestName);
						updateScriptInfo();
						break;
					}
					default:
						emitScriptStatus(session, SCRIPTRES.INVALID, 0, requestId, requestName);
						break;
				}
				break;
			}
			case KEY.BUFFER:
				send(session, 'BUFFER', deviceState.buffer);
				break;
			case KEY.DALLAS:
				for (const sensor of deviceState.dallas) send(session, 'DALLAS', sensor);
				break;
			case KEY.DISCOVERY:
				break;
			case KEY.FILES: {
				const object = (message.object ?? {}) as { command?: number; name?: string };
				const command = object.command ?? CMD.NONE;
				if (command !== CMD.GET && command !== CMD.NONE) break;
				const path = filesystem.normalize(object.name ?? '/');
				for (const entry of filesystem.list(path)) send(session, 'FILES', { command: CMD.NONE, ...entry });
				break;
			}
			case KEY.SCAN:
				for (const network of deviceState.scanList) send(session, 'SCAN', network);
				break;
			case KEY.REBOOT:
				break;
			case KEY.PING:
				send(session, 'PING');
				break;
			default:
				break;
		}
	};

	const nativeFetch = window.fetch.bind(window);
	window.fetch = async (input: RequestInfo | URL, init?: RequestInit): Promise<Response> => {
		const raw = typeof input === 'string' ? input : input instanceof URL ? input.toString() : input.url;
		const url = new URL(raw, window.location.href);
		const path = url.pathname;

		if (path.endsWith(`${API}/vm/capabilities`)) return jsonResponse(DEFAULT_MANIFEST);
		if (path.endsWith(`${API}/vm/list`)) {
			return jsonResponse([...scripts].map(([name, script]) => ({ name, state: script.state })));
		}
		if (path.endsWith(`${API}/vm/bytecode`)) {
			const method = (init?.method ?? 'GET').toUpperCase();
			const name = url.searchParams.get('name') ?? '';
			if (method !== 'POST') {
				const script = scripts.get(name);
				if (!script) return new Response('Not found', { status: 404 });
				const bytes = new Uint8Array(script.file);
				return new Response(bytes.buffer, {
					status: 200,
					headers: { 'Content-Type': 'application/octet-stream' },
				});
			}
			const request = Number(url.searchParams.get('request') ?? '0');
			const requestId = Number.isFinite(request) ? request : 0;
			const run = url.searchParams.get('run') === '1';
			const scriptName = name.trim();
			if (!/^[a-z_][a-z0-9_-]{0,14}$/.test(scriptName)) {
				return jsonResponse({ state: false, request: requestId });
			}
			const existing = scripts.get(scriptName);
			if (!existing && scripts.size >= (DEFAULT_MANIFEST.maxScripts ?? 15)) {
				setTimeout(() => broadcastScriptStatus(SCRIPTRES.NO_SPACE, 0, requestId, scriptName), 0);
				return jsonResponse({ state: false, request: requestId });
			}
			const file = new Uint8Array(await readRequestBody(init?.body));
			try {
				decodeScriptFile(file, DEFAULT_MANIFEST.maxCodeBytes);
			} catch {
				return new Response('Invalid script file', { status: 400 });
			}
			clearScriptTimers(scriptName);
			const state = SCRIPT.STATE_LOADED | (run ? SCRIPT.STATE_ACTIVE : 0);
			scripts.set(scriptName, {
				file,
				state,
			});
			persistDemoScripts(scripts);
			updateScriptInfo();
			if (run) {
				const target = [...sessions].find((session) => session.isOpen);
				if (target) startScript(target, scriptName);
			}
			setTimeout(() => broadcastScriptStatus(SCRIPTRES.OK, state, requestId, scriptName), 0);
			return jsonResponse({ state: true, request: requestId });
		}
		if (path.endsWith('/default.json')) return textResponse(data.defaultJson, 'application/json; charset=utf-8');
		if (path.endsWith(`${API}/fs`)) {
			const method = (init?.method ?? 'GET').toUpperCase();
			const file = url.searchParams.get('file') ?? '';
			if (method === 'GET') {
				const content = filesystem.read(file);
				if (content === null) return new Response('Not found', { status: 404 });
				const body: BodyInit = typeof content === 'string' ? content : new Uint8Array(content).buffer;
				return new Response(body, {
					status: 200,
					headers: { 'Content-Type': filesystem.contentType(file) },
				});
			}
			if (method === 'POST' && url.searchParams.get('format') === 'true') {
				filesystem.format();
				const restored = filesystem.read('/tmp/blocks.json');
				blocksJson = typeof restored === 'string' ? restored : `${JSON.stringify({ v: 1, b: [] }, null, 2)}\n`;
				sessionStorage.setItem('vuesp.demo.blocks', blocksJson);
				updateFilesInfo();
				return jsonResponse({ state: 1 });
			}
			if (method === 'DELETE') {
				const result = filesystem.remove(file);
				if (result === 'ok') updateFilesInfo();
				return jsonResponse({ state: result === 'ok' ? 1 : 0 });
			}
			const body = init?.body;
			if (body instanceof FormData) {
				for (const value of body.values()) {
					if (!(value instanceof File)) continue;
					const data = TEXT_UPLOAD_PATTERN.test(value.name)
						? await value.text()
						: new Uint8Array(await value.arrayBuffer());
					if (!filesystem.write(value.name, data, value.size)) {
						return jsonResponse({ state: 0 });
					}
					if (value.name === '/tmp/blocks.json') {
						blocksJson = typeof data === 'string' ? data : decoder.decode(data);
						sessionStorage.setItem('vuesp.demo.blocks', blocksJson);
					}
				}
				updateFilesInfo();
				return jsonResponse({ state: 1 });
			}
			return jsonResponse({ state: 1 });
		}
		if (path.endsWith(`${API}/update`)) return jsonResponse({ state: 1 });
		return nativeFetch(input, init);
	};

	class DemoSession implements IDemoSession {
		readonly sink: IDemoSessionSink;
		isOpen = true;
		keepAlive: ReturnType<typeof setInterval> | null = null;

		constructor(sink: IDemoSessionSink) {
			this.sink = sink;
		}

		handleFrame(frame: ArrayBuffer): void {
			processFrame(this, new Uint8Array(frame));
		}

		close(): void {
			if (!this.isOpen) return;
			if (this.keepAlive) clearInterval(this.keepAlive);
			this.keepAlive = null;
			this.isOpen = false;
			sessions.delete(this);
			stopAllScripts();
		}
	}

	const backend: IDemoTransportBackend = {
		open(sink) {
			const session = new DemoSession(sink);
			sessions.add(session);
			startSession(session);
			return session;
		},
	};

	registerDeviceTransport(() => new DemoTransport(backend));

	installBadge(versionLabel);
};

export {};
