import type { IStorageFile } from 'vuesp-components/storage';

type TFileRef = Pick<IStorageFile, 'name'>;

export type TMoveTargetState = 'move' | 'same' | 'invalid';

// The browser path starts with the adapter root, the rest are real segments.
export const dirPath = (path: string[]): string => {
  const sub = path.slice(1).join('/');
  return sub ? `/${sub}/` : '/';
};

export const filePath = (path: string[], file: TFileRef): string => `${dirPath(path)}${file.name}`;

export const isPathInside = (base: readonly string[], target: readonly string[]): boolean => base.length <= target.length && base.every((segment, index) => target[index] === segment);

export const isSamePath = (a: readonly string[], b: readonly string[]): boolean => a.length === b.length && a.every((segment, index) => b[index] === segment);

// A move stays inside one storage root. Moving into the current directory is a
// no-op, and a folder cannot be moved into itself or one of its descendants.
export const resolveMoveTarget = (fromPath: readonly string[], targetPath: readonly string[], isDir: boolean): TMoveTargetState => {
  if (!fromPath.length || !targetPath.length) return 'invalid';
  if (fromPath[0] !== targetPath[0]) return 'invalid';

  const sourceDir = fromPath.slice(0, -1);
  if (isSamePath(sourceDir, targetPath)) return 'same';
  if (isDir && isPathInside(fromPath, targetPath)) return 'invalid';
  return 'move';
};
