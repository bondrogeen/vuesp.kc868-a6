#!/usr/bin/env node
import { execFileSync } from 'node:child_process'
import { readFileSync } from 'node:fs'
import { dirname, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

const root = resolve(dirname(fileURLToPath(import.meta.url)), '..')

const requiredGitignorePatterns = [
  ['/build', (line) => line === '/build'],
  ['/firmware/', (line) => line === '/firmware/'],
  ['/data/', (line) => line === '/data/'],
  ['/demo-dist/', (line) => line === '/demo-dist/'],
  ['.vscode', (line) => line === '.vscode'],
  ['/AGENTS.md', (line) => line === '/AGENTS.md'],
  ['*.tsbuildinfo', (line) => line === '*.tsbuildinfo'],
  ['vue/.env.screen', (line) => line === 'vue/.env.screen'],
  ['src/tests/test_*', (line) => line.startsWith('src/tests/test_')],
  ['!src/tests/test_*.cpp', (line) => line.startsWith('!src/tests/test_')],
]

const forbiddenIndexMatchers = [
  ['build/', (file) => file.startsWith('build/')],
  ['firmware/', (file) => file.startsWith('firmware/')],
  ['data/', (file) => file.startsWith('data/')],
  ['demo-dist/', (file) => file.startsWith('demo-dist/')],
  ['.vscode/', (file) => file.startsWith('.vscode/')],
  ['AGENTS.md', (file) => file === 'AGENTS.md'],
  ['vue/.env.screen', (file) => file === 'vue/.env.screen'],
  ['*.tsbuildinfo', (file) => file.endsWith('.tsbuildinfo')],
  [
    'src/tests/test_* (binaries)',
    (file) => file.startsWith('src/tests/test_') && !file.endsWith('.cpp'),
  ],
]

const gitignorePath = resolve(root, '.gitignore')
const gitignoreLines = readFileSync(gitignorePath, 'utf8')
  .split(/\r?\n/)
  .map((line) => line.trim())
  .filter((line) => line !== '' && !line.startsWith('#'))

const missingPatterns = requiredGitignorePatterns
  .filter(([, matches]) => !gitignoreLines.some(matches))
  .map(([pattern]) => pattern)

if (missingPatterns.length > 0) {
  console.error(
    `Repo hygiene failed: root .gitignore is missing required patterns: ${missingPatterns.join(', ')}.\n` +
      'The .gitignore was probably overwritten (e.g. by `pio project init --ide vscode`). ' +
      'Restore the .gitignore from the vuesp repository.',
  )
  process.exit(1)
}

const trackedFiles = execFileSync('git', ['ls-files', '-z'], {
  cwd: root,
  encoding: 'utf8',
}).split('\0').filter(Boolean)

const forbiddenFiles = trackedFiles.filter((file) =>
  forbiddenIndexMatchers.some(([, matches]) => matches(file)),
)

if (forbiddenFiles.length > 0) {
  const preview = forbiddenFiles.slice(0, 50)
  const suffix = forbiddenFiles.length > preview.length ? `\n... and ${forbiddenFiles.length - preview.length} more` : ''
  console.error(
    `Repo hygiene failed: forbidden artifacts are tracked in the index (${forbiddenFiles.length}):\n` +
      preview.map((file) => `  ${file}`).join('\n') +
      suffix +
      '\nRemove them with `git rm --cached` (keep local files) and commit.',
  )
  process.exit(1)
}

console.log('OK')
