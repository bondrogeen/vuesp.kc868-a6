// Builds the compile-time published event catalog (scriptEventsText.h).
//
// Events are formatted as `+name:arg1,arg2,...` (or `+name` without args) and
// pre-sliced into pages of at most SCRIPT_EVENTS_PAGE_SIZE bytes. Every line
// is terminated with `\n`, so pages can be served and concatenated as-is.

export const SCRIPT_EVENTS_PAGE_SIZE = 480;

const EXCLUDED_EVENT_NAMES = new Set(['udp', 'remote']);

export const formatEventLine = (event) => {
  const name = String(event?.name ?? '');
  const args = Array.isArray(event?.args) ? event.args : [];
  return args.length > 0 ? `+${name}:${args.join(',')}` : `+${name}`;
};

export const formatPublishedEventLines = (events) =>
  (Array.isArray(events) ? events : [])
    .filter((event) => !EXCLUDED_EVENT_NAMES.has(event?.name))
    .map(formatEventLine);

export const sliceEventPages = (lines, pageSize = SCRIPT_EVENTS_PAGE_SIZE) => {
  if (!Number.isInteger(pageSize) || pageSize <= 0) {
    throw new Error(`page size must be a positive integer, got ${pageSize}`);
  }
  const pages = [];
  let current = '';
  let currentBytes = 0;
  for (const rawLine of lines) {
    const line = String(rawLine);
    const lineBytes = Buffer.byteLength(line, 'utf8') + 1;  // trailing '\n'
    if (lineBytes > pageSize) {
      throw new Error(
        `event line "${line}" is ${lineBytes} bytes including newline, exceeds page size ${pageSize}`,
      );
    }
    if (currentBytes + lineBytes > pageSize) {
      pages.push(current);
      current = '';
      currentBytes = 0;
    }
    current += `${line}\n`;
    currentBytes += lineBytes;
  }
  if (currentBytes > 0) pages.push(current);
  return pages;
};
