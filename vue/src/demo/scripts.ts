import { BYTECODE_EXAMPLES, compile, configureScriptCore } from 'vuesp-components/script/core';

import { encodeScriptFile } from '@/lib/script/scriptFile';
import { decodeScriptStore, encodeScriptStore } from '@/lib/script/scriptStore';
import { DEFAULT_MANIFEST, EVENT_ARG_NAMES } from '@/scriptProfile';
import { SCRIPT } from '@/generated/protocol';

export interface IDemoScript {
	file: Uint8Array;
	state: number;
}

export const DEMO_SCRIPTS_KEY = 'vuesp.demo.scripts';

const DEMO_SCRIPT_NAMES = new Set([
	'boot',
	'blink',
	'button_toggle',
	'button_long',
	'thermo_fan',
	'adc_alarm',
	'pwm_dimmer',
	'heartbeat',
	'counter',
	'time',
]);

const scriptState = (name: string): number =>
	SCRIPT.STATE_LOADED | (name === 'boot' ? SCRIPT.STATE_BOOT : 0);

export const persistDemoScripts = (scripts: Map<string, IDemoScript>): void => {
	if (typeof localStorage === 'undefined') return;
	try {
		const entries = [...scripts].map(([name, script]) => ({ name, file: script.file }));
		localStorage.setItem(DEMO_SCRIPTS_KEY, encodeScriptStore(entries));
	} catch {
		/* storage is optional in the demo */
	}
};

export const createDemoScripts = (): Map<string, IDemoScript> => {
	configureScriptCore({ manifest: DEFAULT_MANIFEST, eventArgNames: EVENT_ARG_NAMES });

	if (typeof localStorage !== 'undefined') {
		let raw: string | null = null;
		try {
			raw = localStorage.getItem(DEMO_SCRIPTS_KEY);
			if (raw !== null) {
				const restored = new Map<string, IDemoScript>();
				for (const entry of decodeScriptStore(raw, DEFAULT_MANIFEST.maxCodeBytes)) {
					restored.set(entry.name, {
						file: entry.file,
						state: scriptState(entry.name),
					});
				}
				return restored;
			}
		} catch {
			try {
				localStorage.removeItem(DEMO_SCRIPTS_KEY);
			} catch {
				/* storage is unavailable */
			}
		}
	}

	const scripts = new Map<string, IDemoScript>();

	for (const example of BYTECODE_EXAMPLES) {
		if (!DEMO_SCRIPT_NAMES.has(example.name)) continue;
		const result = compile(example.source, { manifest: DEFAULT_MANIFEST });
		if (!result.ok || !result.bytecode) {
			console.warn(`[demo] failed to compile script "${example.name}"`, result.errors);
			continue;
		}
		scripts.set(example.name, {
			file: encodeScriptFile(new Uint8Array(result.bytecode), example.source, DEFAULT_MANIFEST.maxCodeBytes),
			state: scriptState(example.name),
		});
	}

	return scripts;
};
