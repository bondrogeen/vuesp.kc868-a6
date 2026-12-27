import type { IStorageFile } from 'vuesp-components/storage';

// Selection is scoped to the current directory and stores file names.
export const toggleSelection = (selection: readonly string[], name: string, selected?: boolean): string[] => {
  const has = selection.includes(name);
  const next = selected ?? !has;
  if (next === has) return [...selection];
  return next ? [...selection, name] : selection.filter((item) => item !== name);
};

export const selectAllFiles = (files: readonly Pick<IStorageFile, 'name'>[]): string[] => files.map((file) => file.name);

export const reconcileSelection = (selection: readonly string[], files: readonly Pick<IStorageFile, 'name'>[]): string[] => {
  const names = new Set(files.map((file) => file.name));
  return selection.filter((name) => names.has(name));
};

export const storageArchiveName = (path: readonly string[], fallback: string): string => {
  const base = path.length > 1 ? path[path.length - 1] : fallback;
  const safe = base.replace(/[^a-zA-Z0-9._-]+/g, '-').replace(/^-+|-+$/g, '');
  return `${safe || fallback || 'files'}.zip`;
};
