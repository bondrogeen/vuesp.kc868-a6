// Primitive input validators bound to a per-run diagnostics collector.

export const parseVersion = (value) => {
  const match = /^(\d+)\.(\d+)\.(\d+)$/.exec(String(value));
  if (!match) return null;
  return [Number(match[1]), Number(match[2]), Number(match[3])];
};

export const createValidators = (diagnostics) => {
  const { fail } = diagnostics;

  const parseIpv4 = (value, label) => {
    if (Array.isArray(value)) {
      if (value.length !== 4 || value.some((item) => !Number.isInteger(item) || item < 0 || item > 255)) {
        fail(`${label}: expected four numbers 0..255`);
        return [0, 0, 0, 0];
      }
      return value;
    }
    const parts = String(value ?? '').split('.').map((item) => Number(item));
    if (parts.length !== 4 || parts.some((item) => !Number.isInteger(item) || item < 0 || item > 255)) {
      fail(`${label}: expected IPv4 string like 192.168.1.12`);
      return [0, 0, 0, 0];
    }
    return parts;
  };

  const integer = (value, fallback, label, min, max) => {
    if (value === undefined || value === null) return fallback;
    if (!Number.isInteger(value)) {
      fail(`${label}: expected integer`);
      return fallback;
    }
    if (value < min || value > max) {
      fail(`${label}: expected ${min}..${max}, got ${value}`);
      return fallback;
    }
    return value;
  };

  const boolean = (value, fallback, label) => {
    if (value === undefined || value === null) return fallback;
    if (typeof value !== 'boolean') {
      fail(`${label}: expected boolean`);
      return fallback;
    }
    return value;
  };

  const requiredString = (value, label) => {
    if (typeof value !== 'string' || value.length === 0) {
      fail(`${label}: expected non-empty string`);
      return '';
    }
    return value;
  };

  const optionalString = (value, fallback, label) => {
    if (value === undefined || value === null) return fallback;
    if (typeof value !== 'string') {
      fail(`${label}: expected string`);
      return fallback;
    }
    return value;
  };

  const unique = (items, key, label) => {
    const seen = new Set();
    for (const item of items) {
      if (seen.has(item[key])) fail(`${label}: duplicate ${key} "${item[key]}"`);
      seen.add(item[key]);
    }
  };

  return { parseIpv4, integer, boolean, requiredString, optionalString, unique };
};
