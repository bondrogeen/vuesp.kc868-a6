# Генераторы

Здесь собраны генераторы, которые создают общие для прошивки и веба файлы.
Запускать их вручную не нужно: они вызываются из `npm run build-web`,
`npm run scripts` и CI.

| Файл | Вход | Выход |
|---|---|---|
| `config.mjs` + `config/*` | `vuesp.config.yaml`, `config/modules/*.yaml` | `src/generated/vuespConfig.h`, `src/generated/moduleLifecycle.h`, `src/generated/scriptManifest.h`, `src/generated/scriptEventsText.h`, веб-конфиг, меню, локали |
| `board-pins.mjs` | `config/boards/*.yaml` | `src/generated/boardPins.h`, `vue/src/generated/boardPins.ts`, `github/docs/boards/pins.md` |
| `modbus-map.mjs` | `config/modbus/map.yaml` | `src/generated/modbusMap.h`, `src/generated/modbusMapConfig.h`, `vue/src/generated/modbusMap.json` |
| `script-manifest.mjs` + `script_manifest_gen.cpp` | `src/generated/scriptManifest.h` | `vue/src/generated/scriptManifest.ts` |
| `data-schema.mjs` + `data_schema_gen.cpp` | `src/data/DataSchema.h` | `vue/src/generated/scriptData.ts` |
| `opcodes.mjs` | `src/runner/bytecode/opcodes.yaml` | `src/runner/bytecode/Opcode.h` |
| `bytecode-vectors.mjs` | `vuesp-components/script/core` | `src/tests/fixtures/bytecode_vectors.h` |
| `default-scripts.mjs` | `scripts/defaults/*.js` | `data/scripts/*.bc`, `scripts/defaults/files.generated.json` |

`config.mjs` — CLI, логика разбита по `config/*` (`load`, `normalize`, `validate`,
`resolve`, `render/*`, `output`). Он поддерживает `--check` (проверка актуальности
без записи), `--preview` (печать итогового resolved JSON без записи) и переменную
`VUESP_CONFIG_ROOT` (подмена корня проекта для фикстур/тестов).

Генераторы, подключённые к `npm run ...:check` (`config`, `board-pins`,
`manifest`, `data-schema`, `default-scripts`, `modbus-map`, `bytecode-vectors`),
поддерживают `--check`: он не пишет файл, а проверяет, что сгенерированный
артефакт актуален. Это используется в CI.

## Где что запускается

```bash
cd vue
npm run config            # config.mjs + modbus-map.mjs
npm run board-pins        # board-pins.mjs
npm run manifest          # script-manifest.mjs
npm run data-schema       # data-schema.mjs
npm run default-scripts   # default-scripts.mjs
```

```bash
node scripts/generators/opcodes.mjs
node scripts/generators/bytecode-vectors.mjs
```

## Что осталось в других местах

Веб-специфичные генераторы живут в `vue/scripts/`, потому что зависят от
`vuesp-struct` и структуры веб-проекта:

- `protocol-and-json.js` — `protocol.h` → `protocol.ts`, `protocol.generated.h`, JSON;
- `increment.js` — версия сборки;
- `recovery.js` — встроенная страница восстановления.

`scripts/compile-script.mjs` — утилита компиляции одного скрипта, не генератор.
