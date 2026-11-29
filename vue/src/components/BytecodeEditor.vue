<!--
  Специализированный редактор кода: нативный textarea и собственная геометрия
  выделения/подсказок. Аналога в vuesp-components нет, поэтому контролы UI-кита
  здесь не применяются — это зафиксированное исключение из правила §5.
-->
<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from 'vue';

import { useLocale } from '@/composables/useLocale';
import type { CapabilityManifest, CompileError } from '@/lib/script';
import { computeErrorRanges, getCompletions, highlightBytecode } from '@/lib/script/editor';
import type { CompletionItem, ErrorRange, IArgumentCompletion } from '@/lib/script/editor';
import { DEFAULT_SUGGESTIONS, VIcon } from 'vuesp-components/components';
import type { ISuggestion } from 'vuesp-components/types';

const { $t } = useLocale();

const MIN_HEIGHT = 240;
const HEIGHT_STORAGE_KEY = 'vuesp:bytecode-editor:height';

const props = withDefaults(
  defineProps<{
    modelValue: string;
    manifest: CapabilityManifest;
    scriptNames?: readonly string[];
    errors?: readonly CompileError[];
    deviceSuggestions?: readonly ISuggestion[];
    argumentCompletions?: readonly IArgumentCompletion[];
    lineCount: number;
    byteCount: number;
    stackMax: number | null;
  }>(),
  {
    scriptNames: () => [],
    errors: () => [],
    deviceSuggestions: () => [],
    argumentCompletions: () => [],
  }
);

const emit = defineEmits<{
  'update:modelValue': [value: string];
  save: [];
  run: [];
}>();

const root = ref<HTMLDivElement | null>(null);
const content = ref<HTMLDivElement | null>(null);
const textarea = ref<HTMLTextAreaElement | null>(null);
const highlight = ref<HTMLPreElement | null>(null);
const gutter = ref<HTMLPreElement | null>(null);
const measure = ref<HTMLSpanElement | null>(null);
const height = ref(MIN_HEIGHT);
const resizing = ref(false);

const suggestions = ref<readonly CompletionItem[]>([]);
const suggestOpen = ref(false);
const suggestStart = ref(0);
const suggestEnd = ref(0);
const selected = ref(0);
const menuLeft = ref(0);
const menuTop = ref(0);
const hoverError = ref<{
  message: string;
  line: number;
  column: number;
  x: number;
  y: number;
} | null>(null);

let charWidth = 7.2;
let blurTimer: ReturnType<typeof setTimeout> | null = null;
let resizeStartY = 0;
let resizeStartHeight = 0;
let editorLineHeight = 24;
let editorPadLeft = 12;
let editorPadTop = 12;

const errorRanges = computed<ErrorRange[]>(() => computeErrorRanges(props.modelValue, props.errors));
const allSuggestions = computed<readonly ISuggestion[]>(() => [
  // `http` was removed from the firmware; filtered until vuesp-components is released.
  ...DEFAULT_SUGGESTIONS.filter(
    (item) => item.type === 'func' && item.label !== 'on' && item.label !== 'http',
  ),
  ...props.deviceSuggestions,
]);
const selectedItem = computed(() => suggestions.value[selected.value]);
const highlighted = computed(() => highlightBytecode(props.modelValue, props.manifest, errorRanges.value, allSuggestions.value));
const lineStarts = computed(() => {
  const starts = [0];
  for (let i = 0; i < props.modelValue.length; i++) {
    if (props.modelValue[i] === '\n') starts.push(i + 1);
  }
  return starts;
});
const editorLineCount = computed(() => props.modelValue.split('\n').length);
const gutterHtml = computed(() => {
  const errors = new Set(props.errors.map((error) => error.pos.line));
  let html = '';
  for (let line = 1; line <= editorLineCount.value; line++) {
    const cls = errors.has(line) ? 'text-red-500 font-semibold' : 'text-gray-dark-25 dark:text-gray-main';
    html += `<span class="${cls}">${line}</span>\n`;
  }
  return html;
});

function kindClass(kind: CompletionItem['kind']): string {
  switch (kind) {
    case 'function':
      return 'text-blue-600 dark:text-blue-400';
    case 'builtin':
      return 'text-yellow-600 dark:text-yellow-400';
    case 'event':
      return 'text-amber-dark-75 dark:text-amber-light-45';
    case 'slot':
    case 'data':
      return 'text-cyan-dark-30 dark:text-cyan-light-40';
    case 'script':
    case 'peer':
    case 'sensor':
    case 'constant':
      return 'text-green-dark-55 dark:text-green-light-25';
    case 'keyword':
      return 'text-purple-main dark:text-purple-light-30';
    default:
      return 'text-gray-dark-30 dark:text-white/70';
  }
}

function measureChar() {
  const element = measure.value;
  if (!element) return;
  const width = element.getBoundingClientRect().width / 10;
  if (width > 0) charWidth = width;

  const input = textarea.value;
  if (input) {
    const style = getComputedStyle(input);
    editorLineHeight = parseFloat(style.lineHeight) || 24;
    editorPadLeft = parseFloat(style.paddingLeft) || 12;
    editorPadTop = parseFloat(style.paddingTop) || 12;
  }
}

function hideErrorTooltip() {
  hoverError.value = null;
}

function onMouseMove(event: MouseEvent) {
  if (errorRanges.value.length === 0) {
    hideErrorTooltip();
    return;
  }
  const input = textarea.value;
  if (!input) return;

  const rect = input.getBoundingClientRect();
  const x = event.clientX - rect.left - editorPadLeft + input.scrollLeft;
  const y = event.clientY - rect.top - editorPadTop + input.scrollTop;
  if (x < 0 || y < 0) {
    hideErrorTooltip();
    return;
  }

  const line = Math.floor(y / editorLineHeight);
  const starts = lineStarts.value;
  if (line < 0 || line >= starts.length) {
    hideErrorTooltip();
    return;
  }

  const lineStart = starts[line];
  const lineEnd = starts[line + 1] ?? props.modelValue.length;
  const column = Math.floor(x / charWidth);
  const offset = Math.min(lineStart + Math.max(0, column), Math.max(lineStart, lineEnd - (lineEnd > lineStart ? 1 : 0)));
  const range = errorRanges.value.find((item) => offset >= item.start && offset < item.end);
  if (!range) {
    hideErrorTooltip();
    return;
  }

  hoverError.value = {
    message: range.message,
    line: range.line,
    column: range.column,
    x: Math.min(event.clientX + 12, window.innerWidth - 300),
    y: Math.min(event.clientY + 16, window.innerHeight - 80),
  };
}

function syncScroll() {
  const input = textarea.value;
  if (!input) return;
  if (gutter.value) gutter.value.scrollTop = input.scrollTop;
  if (highlight.value) {
    highlight.value.scrollTop = input.scrollTop;
    highlight.value.scrollLeft = input.scrollLeft;
  }
}

function closeSuggestions() {
  suggestOpen.value = false;
  suggestions.value = [];
  selected.value = 0;
}

function updateMenuPosition() {
  const input = textarea.value;
  const contentEl = content.value;
  const rootEl = root.value;
  if (!input || !contentEl || !rootEl) return;

  const caret = input.selectionStart;
  const before = props.modelValue.slice(0, caret);
  const line = (before.match(/\n/g) ?? []).length;
  const lineStart = before.lastIndexOf('\n') + 1;
  const column = caret - lineStart;

  const style = getComputedStyle(input);
  const lineHeight = parseFloat(style.lineHeight) || 20;
  const paddingLeft = parseFloat(style.paddingLeft) || 12;
  const paddingTop = parseFloat(style.paddingTop) || 12;
  const contentRect = contentEl.getBoundingClientRect();
  const rootRect = rootEl.getBoundingClientRect();

  const x = contentRect.left - rootRect.left + paddingLeft + column * charWidth - input.scrollLeft;
  const y = contentRect.top - rootRect.top + paddingTop + line * lineHeight - input.scrollTop + lineHeight;

  menuLeft.value = Math.max(4, Math.min(x, Math.max(4, rootEl.clientWidth - 420)));
  menuTop.value = y + 4;
}

function updateSuggestions(force = false) {
  const input = textarea.value;
  if (!input) {
    closeSuggestions();
    return;
  }
  const result = getCompletions(
    props.modelValue,
    input.selectionStart,
    props.manifest,
    props.scriptNames,
    force,
    allSuggestions.value,
    props.argumentCompletions,
  );
  if (!result) {
    closeSuggestions();
    return;
  }
  suggestions.value = result.items;
  suggestStart.value = result.start;
  suggestEnd.value = result.end;
  selected.value = 0;
  suggestOpen.value = true;
  void nextTick(updateMenuPosition);
}

function onInput(event: Event) {
  const target = event.target as HTMLTextAreaElement;
  emit('update:modelValue', target.value);
  hideErrorTooltip();
  void nextTick(() => {
    syncScroll();
    updateSuggestions();
  });
}

function insertRange(start: number, end: number, text: string, caretOffset?: number) {
  const input = textarea.value;
  if (!input) return;
  const next = `${props.modelValue.slice(0, start)}${text}${props.modelValue.slice(end)}`;
  emit('update:modelValue', next);
  void nextTick(() => {
    input.focus();
    const position = start + (caretOffset ?? text.length);
    input.setSelectionRange(position, position);
    syncScroll();
    updateSuggestions();
  });
}

function insertAtCursor(text: string, caretOffset?: number) {
  const input = textarea.value;
  if (!input) return;
  insertRange(input.selectionStart, input.selectionEnd, text, caretOffset);
}

function acceptSuggestion(index: number) {
  const item = suggestions.value[index];
  const input = textarea.value;
  if (!item || !input) return;
  insertRange(suggestStart.value, suggestEnd.value, item.insert, item.caret);
  closeSuggestions();
}

function selectedLineRange(): { start: number; end: number } {
  const input = textarea.value;
  const text = props.modelValue;
  if (!input) return { start: 0, end: 0 };
  const selStart = input.selectionStart;
  const selEnd = input.selectionEnd;
  const start = text.lastIndexOf('\n', Math.max(0, selStart - 1)) + 1;
  let end = text.indexOf('\n', Math.max(selEnd, selStart));
  end = end < 0 ? text.length : end + 1;
  if (selEnd > selStart && text[selEnd - 1] === '\n') end = selEnd;
  return { start, end };
}

function replaceRange(next: string, selectionStart: number, selectionEnd: number): void {
  emit('update:modelValue', next);
  void nextTick(() => {
    const input = textarea.value;
    if (!input) return;
    input.focus();
    input.setSelectionRange(selectionStart, selectionEnd);
    syncScroll();
    updateSuggestions();
  });
}

function moveSelectedLines(direction: -1 | 1): boolean {
  const text = props.modelValue;
  const { start, end } = selectedLineRange();
  if (end <= start) return false;

  if (direction < 0) {
    if (start === 0) return false;
    const prevStart = text.lastIndexOf('\n', start - 2) + 1;
    const prev = text.slice(prevStart, start);
    const block = text.slice(start, end);
    replaceRange(text.slice(0, prevStart) + block + prev + text.slice(end), prevStart, prevStart + block.length);
    return true;
  }

  if (end >= text.length) return false;
  const nextEndRaw = text.indexOf('\n', end);
  if (nextEndRaw < 0) return false;
  const nextEnd = nextEndRaw + 1;
  const next = text.slice(end, nextEnd);
  const block = text.slice(start, end);
  replaceRange(text.slice(0, start) + next + block + text.slice(nextEnd), start + next.length, start + next.length + block.length);
  return true;
}

function duplicateSelectedLines(): boolean {
  const text = props.modelValue;
  const { start, end } = selectedLineRange();
  const block = text.slice(start, end);
  if (!block) return false;
  const needsNewline = !block.endsWith('\n');
  const insert = needsNewline ? `${block}\n` : block;
  const next = text.slice(0, start) + block + insert + text.slice(end);
  const secondStart = start + block.length + (needsNewline ? 1 : 0);
  replaceRange(next, secondStart, secondStart + block.length);
  return true;
}

function toggleSelectedComment(): boolean {
  const text = props.modelValue;
  const { start, end } = selectedLineRange();
  const block = text.slice(start, end);
  if (!block) return false;
  const lines = block.split('\n');
  const content = lines.filter((line) => line.trim().length > 0);
  const commented = content.length > 0 && content.every((line) => /^\s*\/\//.test(line));
  const nextLines = lines.map((line) => {
    if (!line.trim()) return line;
    if (commented) return line.replace(/^(\s*)\/\/ ?/, '$1');
    return line.replace(/^(\s*)/, '$1// ');
  });
  const replacement = nextLines.join('\n');
  replaceRange(text.slice(0, start) + replacement + text.slice(end), start, start + replacement.length);
  return true;
}

function indentSelectedLines(): boolean {
  const text = props.modelValue;
  const { start, end } = selectedLineRange();
  const block = text.slice(start, end);
  if (!block) return false;
  const replacement = block
    .split('\n')
    .map((line) => (line.trim() ? `  ${line}` : line))
    .join('\n');
  replaceRange(text.slice(0, start) + replacement + text.slice(end), start, start + replacement.length);
  return true;
}

function outdentSelectedLines(): boolean {
  const text = props.modelValue;
  const { start, end } = selectedLineRange();
  const block = text.slice(start, end);
  if (!block) return false;
  const replacement = block
    .split('\n')
    .map((line) => (line.startsWith('  ') ? line.slice(2) : line.startsWith('\t') ? line.slice(1) : line))
    .join('\n');
  replaceRange(text.slice(0, start) + replacement + text.slice(end), start, start + replacement.length);
  return true;
}

function deleteSelectedLines(): boolean {
  const text = props.modelValue;
  const { start, end } = selectedLineRange();
  if (end <= start) return false;

  let next = text.slice(0, start) + text.slice(end);
  let caret = start;
  if (end === text.length && start > 0 && text[start - 1] === '\n') {
    next = text.slice(0, start - 1) + text.slice(end);
    caret = start - 1;
  }
  replaceRange(next, caret, caret);
  return true;
}

function goToLine(): void {
  const input = textarea.value;
  if (!input) return;
  const total = props.modelValue.split('\n').length;
  const answer = window.prompt('Перейти к строке', '1');
  if (answer === null) return;
  const line = Math.max(1, Math.min(total, Number.parseInt(answer, 10) || 1));
  const lines = props.modelValue.split('\n');
  let offset = 0;
  for (let i = 0; i < line - 1; i++) offset += lines[i].length + 1;
  input.focus();
  input.setSelectionRange(offset, offset);
  syncScroll();
}

function formatSource(): string {
  const lines = props.modelValue.split('\n');
  const result: string[] = [];
  let depth = 0;
  let inBlockComment = false;

  for (const raw of lines) {
    const line = raw.replace(/\s+$/, '');
    if (!line.trim()) {
      result.push('');
      continue;
    }

    const trimmed = line.trimStart();
    let opens = 0;
    let closes = 0;
    let leadingCloses = 0;
    let seenContent = false;
    let quote = '';

    for (let i = 0; i < line.length; i++) {
      const ch = line[i];
      const next = line[i + 1];

      if (inBlockComment) {
        if (ch === '*' && next === '/') {
          inBlockComment = false;
          i++;
        }
        continue;
      }
      if (quote) {
        if (ch === '\\') {
          i++;
          continue;
        }
        if (ch === quote) quote = '';
        continue;
      }
      if (ch === '/' && next === '/') break;
      if (ch === '/' && next === '*') {
        inBlockComment = true;
        i++;
        continue;
      }
      if (ch === "'" || ch === '"') {
        quote = ch;
        seenContent = true;
        continue;
      }
      if (ch === '{') {
        opens++;
        seenContent = true;
        continue;
      }
      if (ch === '}') {
        closes++;
        if (!seenContent) leadingCloses++;
        seenContent = true;
        continue;
      }
      if (!/\s/.test(ch)) seenContent = true;
    }

    result.push(`${'  '.repeat(Math.max(0, depth - leadingCloses))}${trimmed}`);
    depth = Math.max(0, depth + opens - closes);
  }

  return result.join('\n');
}

interface IFormatPosition {
  line: number;
  column: number;
  indent: number;
}

function capturePosition(offset: number): IFormatPosition {
  const text = props.modelValue;
  const safe = Math.max(0, Math.min(offset, text.length));
  const before = text.slice(0, safe);
  const line = (before.match(/\n/g) ?? []).length;
  const lineStart = before.lastIndexOf('\n') + 1;
  const lineEnd = text.indexOf('\n', lineStart);
  const lineText = text.slice(lineStart, lineEnd < 0 ? text.length : lineEnd);
  return {
    line,
    column: safe - lineStart,
    indent: /^\s*/.exec(lineText)?.[0].length ?? 0,
  };
}

function restorePosition(position: IFormatPosition, lines: readonly string[]): number {
  const lineIndex = Math.max(0, Math.min(position.line, lines.length - 1));
  const line = lines[lineIndex] ?? '';
  const indent = /^\s*/.exec(line)?.[0].length ?? 0;
  const column = Math.max(
    indent,
    Math.min(line.length, indent + position.column - position.indent),
  );
  let offset = 0;
  for (let i = 0; i < lineIndex; i++) offset += (lines[i]?.length ?? 0) + 1;
  return offset + column;
}

function formatDocument(): void {
  const input = textarea.value;
  if (!input) return;
  const start = capturePosition(input.selectionStart);
  const end = capturePosition(input.selectionEnd);
  const next = formatSource();
  if (next === props.modelValue) return;
  const lines = next.split('\n');
  replaceRange(next, restorePosition(start, lines), restorePosition(end, lines));
}

function onKeydown(event: KeyboardEvent) {
  const mod = event.ctrlKey || event.metaKey;

  if (mod && event.code === 'KeyS') {
    event.preventDefault();
    emit('save');
    return;
  }

  if (mod && event.key === 'Enter') {
    event.preventDefault();
    emit('run');
    return;
  }

  if (mod && event.code === 'KeyD') {
    event.preventDefault();
    duplicateSelectedLines();
    return;
  }

  if (mod && event.code === 'Slash') {
    event.preventDefault();
    toggleSelectedComment();
    return;
  }

  if (event.altKey && !mod && (event.key === 'ArrowUp' || event.key === 'ArrowDown')) {
    event.preventDefault();
    moveSelectedLines(event.key === 'ArrowUp' ? -1 : 1);
    return;
  }

  if (event.key === 'Tab' && event.shiftKey) {
    event.preventDefault();
    outdentSelectedLines();
    return;
  }

  if (mod && event.shiftKey && event.code === 'KeyK') {
    event.preventDefault();
    deleteSelectedLines();
    return;
  }

  if (mod && event.code === 'KeyG') {
    event.preventDefault();
    goToLine();
    return;
  }

  if (event.shiftKey && event.altKey && event.code === 'KeyF') {
    event.preventDefault();
    formatDocument();
    return;
  }

  if (event.ctrlKey && event.key === ' ') {
    event.preventDefault();
    updateSuggestions(true);
    return;
  }

  if (suggestOpen.value && suggestions.value.length > 0) {
    if (event.key === 'ArrowDown') {
      event.preventDefault();
      selected.value = (selected.value + 1) % suggestions.value.length;
      return;
    }
    if (event.key === 'ArrowUp') {
      event.preventDefault();
      selected.value = (selected.value - 1 + suggestions.value.length) % suggestions.value.length;
      return;
    }
    if (event.key === 'Enter' || event.key === 'Tab') {
      event.preventDefault();
      acceptSuggestion(selected.value);
      return;
    }
    if (event.key === 'Escape') {
      event.preventDefault();
      closeSuggestions();
      return;
    }
  }

  if (event.key === 'Enter' && !event.shiftKey && !event.ctrlKey && !event.metaKey && !event.altKey) {
    const input = textarea.value;
    if (input && input.selectionStart === input.selectionEnd) {
      event.preventDefault();
      const caret = input.selectionStart;
      const lineStart = props.modelValue.lastIndexOf('\n', Math.max(0, caret - 1)) + 1;
      const beforeLine = props.modelValue.slice(lineStart, caret);
      const indent = /^\s*/.exec(beforeLine)?.[0] ?? '';
      const extra = beforeLine.trimEnd().endsWith('{') ? '  ' : '';
      insertAtCursor(`\n${indent}${extra}`);
      return;
    }
  }

  if (event.key === 'Tab' && !event.shiftKey) {
    const input = textarea.value;
    if (input && input.selectionStart !== input.selectionEnd) {
      event.preventDefault();
      indentSelectedLines();
      return;
    }
    event.preventDefault();
    insertAtCursor('  ');
  }
}

function onKeyup(event: KeyboardEvent) {
  if (event.key === 'Escape') {
    closeSuggestions();
    return;
  }
  if (['ArrowLeft', 'ArrowRight', 'Home', 'End'].includes(event.key)) {
    updateSuggestions();
  }
}

function onScroll() {
  syncScroll();
  closeSuggestions();
  hideErrorTooltip();
}

function onBlur() {
  hideErrorTooltip();
  if (blurTimer) clearTimeout(blurTimer);
  blurTimer = setTimeout(closeSuggestions, 120);
}

function onFocus() {
  void nextTick(measureChar);
}

function maxEditorHeight(): number {
  return Math.max(MIN_HEIGHT, window.innerHeight - 220);
}

function defaultEditorHeight(): number {
  return Math.max(MIN_HEIGHT, Math.min(Math.round(window.innerHeight * 0.68), 736));
}

function loadEditorHeight(): number {
  const stored = Number(localStorage.getItem(HEIGHT_STORAGE_KEY));
  if (!Number.isFinite(stored) || stored < MIN_HEIGHT) return defaultEditorHeight();
  return Math.min(stored, maxEditorHeight());
}

function onResizeMove(event: PointerEvent) {
  if (!resizing.value) return;
  height.value = Math.max(MIN_HEIGHT, Math.min(resizeStartHeight + event.clientY - resizeStartY, maxEditorHeight()));
}

function stopResize() {
  if (!resizing.value) return;
  resizing.value = false;
  localStorage.setItem(HEIGHT_STORAGE_KEY, String(height.value));
  window.removeEventListener('pointermove', onResizeMove);
  window.removeEventListener('pointerup', stopResize);
  window.removeEventListener('pointercancel', stopResize);
  document.body.style.userSelect = '';
  document.body.style.cursor = '';
}

function startResize(event: PointerEvent) {
  if (event.button !== 0) return;
  event.preventDefault();
  resizing.value = true;
  resizeStartY = event.clientY;
  resizeStartHeight = height.value;
  document.body.style.userSelect = 'none';
  document.body.style.cursor = 'ns-resize';
  window.addEventListener('pointermove', onResizeMove);
  window.addEventListener('pointerup', stopResize);
  window.addEventListener('pointercancel', stopResize);
}

watch(
  () => props.argumentCompletions,
  () => {
    if (suggestOpen.value) void updateSuggestions();
  },
);

onMounted(() => {
  height.value = loadEditorHeight();
  measureChar();
  document.fonts?.ready.then(measureChar).catch(() => undefined);
});

onBeforeUnmount(() => {
  if (blurTimer) clearTimeout(blurTimer);
  stopResize();
});

defineExpose({
  focus: () => textarea.value?.focus(),
  insertAtCursor,
});
</script>

<template>
  <div ref="root" class="relative w-full" :class="{ 'select-none': resizing }">
    <div class="flex overflow-hidden bg-gray-dark-40/[0.05] dark:bg-black/35" :style="{ height: `${height}px` }">
      <div class="relative w-9 shrink-0 border-r border-gray-light-10/70 bg-black/5 dark:border-white/10 dark:bg-white/5">
        <pre ref="gutter" class="m-0 h-full overflow-hidden py-4 pl-2 pr-2 text-right font-mono text-xs leading-6" v-html="gutterHtml"></pre>
      </div>

      <div ref="content" class="relative min-w-0 flex-1">
        <pre
          ref="highlight"
          aria-hidden="true"
          class="pointer-events-none absolute inset-0 m-0 overflow-hidden whitespace-pre p-4 font-mono text-xs leading-6 text-gray-dark-30 [tab-size:2] dark:text-white/70"
          v-html="highlighted"
        ></pre>
        <textarea
          ref="textarea"
          :value="modelValue"
          wrap="off"
          spellcheck="false"
          autocapitalize="off"
          autocomplete="off"
          autocorrect="off"
          class="scrollbar absolute inset-0 h-full w-full resize-none overflow-auto whitespace-pre bg-transparent p-4 font-mono text-xs leading-6 text-transparent caret-gray-dark-40 outline-none selection:bg-blue-main/30 [-webkit-text-fill-color:transparent] [tab-size:2] dark:caret-gray-light-10"
          @input="onInput"
          @keydown="onKeydown"
          @keyup="onKeyup"
          @click="updateSuggestions()"
          @mousemove="onMouseMove"
          @mouseleave="hideErrorTooltip"
          @scroll="onScroll"
          @blur="onBlur"
          @focus="onFocus"
        ></textarea>
      </div>
    </div>

    <div
      class="group flex h-2 cursor-ns-resize touch-none select-none items-center justify-center border-t border-gray-light-10/70 bg-black/[0.02] transition hover:bg-black/5 dark:border-white/10 dark:bg-white/[0.02] dark:hover:bg-white/5"
      role="separator"
      aria-orientation="horizontal"
      :aria-label="$t('scriptStudio.resize')"
      :title="$t('scriptStudio.resize')"
      @pointerdown="startResize"
    >
      <span class="flex gap-1 opacity-50 transition group-hover:opacity-100">
        <VIcon name="more" class="size-5" />
      </span>
    </div>

    <div class="pointer-events-none absolute bottom-3 right-3 z-10 rounded-md bg-white/80 px-2 py-1 font-mono text-xs text-gray-dark-25 shadow-sm backdrop-blur dark:bg-gray-dark-40/80 dark:text-gray-main">
      {{ props.lineCount }} {{ $t('scriptStudio.lines') }} · {{ props.byteCount }} {{ $t('scriptStudio.bytes') }} · {{ $t('scriptStudio.stack') }} {{ props.stackMax ?? '—' }}
    </div>

    <span ref="measure" aria-hidden="true" class="invisible absolute left-0 top-0 font-mono text-xs">MMMMMMMMMM</span>

    <div
      v-if="hoverError"
      class="pointer-events-none fixed z-50 max-w-xs rounded-md border border-red-main/40 bg-white px-2.5 py-1.5 text-xs shadow-lg dark:border-red-main/30 dark:bg-gray-dark-40 dark:text-white"
      :style="{ left: `${hoverError.x}px`, top: `${hoverError.y}px` }"
    >
      <div class="font-mono text-xs text-red-main">{{ hoverError.line }}:{{ hoverError.column }}</div>
      <div class="mt-0.5 whitespace-pre-wrap">{{ hoverError.message }}</div>
    </div>

    <div
      v-if="suggestOpen && suggestions.length > 0"
      class="glass-popover absolute z-50 flex w-[min(92vw,26rem)] max-w-full flex-col rounded-lg text-xs"
      :style="{ left: `${menuLeft}px`, top: `${menuTop}px` }"
    >
      <div class="scrollbar max-h-60 overflow-y-auto p-1">
        <button
          v-for="(item, index) in suggestions"
          :key="`${item.kind}-${item.label}`"
          type="button"
          class="flex w-full flex-col gap-1 rounded px-2 py-2 text-left"
          :class="index === selected ? 'bg-blue-50 dark:bg-blue-900/30' : 'hover:bg-gray-light-30 dark:hover:bg-gray-dark-30'"
          @mousedown.prevent="acceptSuggestion(index)"
          @mouseenter="selected = index"
        >
          <span class="w-full break-all font-mono text-xs" :class="kindClass(item.kind)">{{ item.label }}</span>
          <span v-if="item.signature && item.signature !== item.label" class="w-full break-all font-mono text-xs text-gray-dark-25 dark:text-gray-main">
            {{ item.signature }}
          </span>
        </button>
      </div>

      <div v-if="selectedItem" class="shrink-0 border-t border-gray-light-10/70 p-2 dark:border-white/10">
        <div class="break-all font-mono text-xs text-gray-dark-40 dark:text-gray-light-10">
          {{ selectedItem.signature || selectedItem.detail || selectedItem.label }}
        </div>
        <div v-if="selectedItem.params?.length" class="mt-1 flex flex-wrap gap-1">
          <span
            v-for="param in selectedItem.params"
            :key="param"
            class="rounded bg-gray-dark-40/5 px-2 py-1 font-mono text-xs text-gray-dark-25 dark:bg-white/10 dark:text-gray-main"
          >{{ param }}</span>
        </div>
        <p v-if="selectedItem.description" class="mt-1 whitespace-pre-wrap text-xs leading-snug text-gray-dark-30 dark:text-gray-main">
          {{ selectedItem.description }}
        </p>
      </div>
    </div>
  </div>
</template>

