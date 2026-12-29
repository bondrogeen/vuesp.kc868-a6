import { decodeScriptFile } from './scriptFile.ts';

export const SCRIPT_STORE_VERSION = 1;

export interface IScriptStoreEntry {
	name: string;
	file: Uint8Array;
}

export interface IDecodedScriptStoreEntry {
	name: string;
	file: Uint8Array;
}

const BASE64_ALPHABET = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
const SCRIPT_NAME_PATTERN = /^[a-z_][a-z0-9_-]{0,14}$/;

function failStore(): never {
	throw new Error('invalid script store');
}

const encodeBase64 = (bytes: Uint8Array): string => {
	let result = '';
	for (let i = 0; i < bytes.length; i += 3) {
		const a = bytes[i] ?? 0;
		const b = bytes[i + 1] ?? 0;
		const c = bytes[i + 2] ?? 0;
		const triple = (a << 16) | (b << 8) | c;
		result += BASE64_ALPHABET.charAt((triple >> 18) & 63);
		result += BASE64_ALPHABET.charAt((triple >> 12) & 63);
		result += i + 1 < bytes.length ? BASE64_ALPHABET.charAt((triple >> 6) & 63) : '=';
		result += i + 2 < bytes.length ? BASE64_ALPHABET.charAt(triple & 63) : '=';
	}
	return result;
};

const decodeBase64 = (raw: string): Uint8Array => {
	if (raw.length % 4 !== 0) failStore();
	if (raw.length === 0) return new Uint8Array(0);
	const padding = raw.endsWith('==') ? 2 : raw.endsWith('=') ? 1 : 0;
	const output = new Uint8Array((raw.length / 4) * 3 - padding);
	let offset = 0;
	for (let i = 0; i < raw.length; i += 4) {
		let value = 0;
		for (let j = 0; j < 4; j += 1) {
			const char = raw.charAt(i + j);
			if (char === '=') {
				if (i + 4 !== raw.length || j < 4 - padding) failStore();
				value <<= 6;
				continue;
			}
			const index = BASE64_ALPHABET.indexOf(char);
			if (index < 0) failStore();
			value = (value << 6) | index;
		}
		const b0 = (value >> 16) & 0xff;
		const b1 = (value >> 8) & 0xff;
		const b2 = value & 0xff;
		output[offset] = b0;
		offset += 1;
		if (offset < output.length) {
			output[offset] = b1;
			offset += 1;
		}
		if (offset < output.length) {
			output[offset] = b2;
			offset += 1;
		}
	}
	return output;
};

export const encodeScriptStore = (entries: readonly IScriptStoreEntry[]): string => {
	const sorted = [...entries].sort((a, b) => (a.name < b.name ? -1 : a.name > b.name ? 1 : 0));
	return JSON.stringify({
		v: SCRIPT_STORE_VERSION,
		scripts: sorted.map((entry) => ({ name: entry.name, file: encodeBase64(entry.file) })),
	});
};

export const decodeScriptStore = (raw: string, maxCodeBytes: number): IDecodedScriptStoreEntry[] => {
	let parsed: unknown;
	try {
		parsed = JSON.parse(raw);
	} catch {
		failStore();
	}
	if (typeof parsed !== 'object' || parsed === null || Array.isArray(parsed)) failStore();
	const record = parsed as Record<string, unknown>;
	if (record.v !== SCRIPT_STORE_VERSION) failStore();
	const rawScripts = record.scripts;
	if (!Array.isArray(rawScripts)) failStore();
	const entries: IDecodedScriptStoreEntry[] = [];
	for (const item of rawScripts) {
		if (typeof item !== 'object' || item === null || Array.isArray(item)) failStore();
		const rawEntry = item as Record<string, unknown>;
		const name = rawEntry.name;
		const fileRaw = rawEntry.file;
		if (typeof name !== 'string' || !SCRIPT_NAME_PATTERN.test(name)) failStore();
		if (typeof fileRaw !== 'string') failStore();
		const file = decodeBase64(fileRaw);
		decodeScriptFile(file, maxCodeBytes);
		entries.push({ name, file });
	}
	return entries;
};
