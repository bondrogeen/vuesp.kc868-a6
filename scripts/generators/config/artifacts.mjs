// Artifact assembly: turns the resolved model into the ordered list of
// generated files. Keep the order stable; output paths are a public contract.

import {
  renderConfigHeader,
  renderGpioConfig,
  renderModuleLifecycle,
  renderProtocolModulesHeader,
  renderScriptEventsText,
  renderScriptManifest,
} from './render/firmware.mjs';
import { renderPlatformioIni } from './render/platformio.mjs';
import { renderSchema } from './render/schema.mjs';
import {
  renderDashboardCards,
  renderDashboardTypes,
  renderLocaleSections,
  renderModulesTs,
  renderPagesJson,
  renderServicePages,
  renderTsConfig,
} from './render/web.mjs';

const renderModulesJson = (model) => {
  const { moduleIds, modules } = model;
  return `${JSON.stringify({
    version: 1,
    modules: moduleIds.map((id) => ({
      id,
      label: modules[id].label,
      description: modules[id].description ?? {},
      category: modules[id].category,
      default: modules[id].default === true,
      removable: modules[id].removable !== false,
      requires: modules[id].requires ?? {},
      conflicts: modules[id].conflicts ?? {},
      firmware: modules[id].firmware ?? {},
      web: modules[id].web ?? {},
    })),
  }, null, 2)}\n`;
};

export const buildArtifacts = ({ model, resolved, configSnapshot }) => [
  { path: 'src/generated/vuespConfig.h', content: renderConfigHeader(model) },
  { path: 'src/generated/moduleLifecycle.h', content: renderModuleLifecycle(model) },
  { path: 'src/generated/scriptManifest.h', content: renderScriptManifest(model) },
  { path: 'src/generated/scriptEventsText.h', content: renderScriptEventsText(model) },
  { path: 'vue/src/generated/vuespConfig.ts', content: renderTsConfig(configSnapshot) },
  { path: 'vue/src/generated/modules.ts', content: renderModulesTs(model) },
  { path: 'vue/src/generated/servicePages.ts', content: renderServicePages(model) },
  { path: 'vue/src/generated/dashboardCards.ts', content: renderDashboardCards(model) },
  { path: 'vue/src/generated/pages.json', content: renderPagesJson(model) },
  { path: 'vue/src/generated/localeSections.json', content: renderLocaleSections(model) },
  { path: 'vue/src/generated/dashboardTypes.json', content: renderDashboardTypes(model) },
  { path: 'src/generated/gpioConfig.h', content: renderGpioConfig(model) },
  { path: 'src/generated/protocol.modules.h', content: renderProtocolModulesHeader(model) },
  { path: 'platformio.generated.ini', content: renderPlatformioIni(model) },
  { path: 'config/project.resolved.json', content: `${JSON.stringify(resolved, null, 2)}\n` },
  { path: 'config/modules.generated.json', content: renderModulesJson(model) },
  { path: 'vue/json/menu.json', content: `${JSON.stringify(model.menu, null, 2)}\n` },
  { path: 'vuesp.config.schema.json', content: renderSchema(model) },
];
