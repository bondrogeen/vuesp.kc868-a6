// Write/check boundary: the only module that writes generated artifacts.

import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';

export const findStaleArtifacts = (root, artifacts) =>
  artifacts
    .filter(({ path, content }) => {
      const absolute = join(root, path);
      return !existsSync(absolute) || readFileSync(absolute, 'utf8') !== content;
    })
    .map(({ path }) => path);

export const writeArtifacts = (root, artifacts) => {
  for (const { path, content } of artifacts) {
    const absolute = join(root, path);
    mkdirSync(dirname(absolute), { recursive: true });
    writeFileSync(absolute, content);
  }
};
