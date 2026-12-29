// Web (Vue/TypeScript/JSON) renderers. Pure functions over the normalized model.

export const renderTsConfig = (configSnapshot) => `// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/config.mjs

export const VUESP_CONFIG = ${JSON.stringify(configSnapshot, null, 2)} as const;

export const VUESP_FEATURES = VUESP_CONFIG.features;
export const VUESP_STORAGE = VUESP_CONFIG.storage;
export const VUESP_PAGES = VUESP_CONFIG.web.pages;
export const VUESP_MENU = VUESP_CONFIG.web.menu;
`;

export const renderModulesTs = (model) => {
  const { moduleIds, features, menu, pages, dashboardCards } = model;
  const enabled = moduleIds.filter((key) => features[key]);
  return `// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/config.mjs

export const ENABLED_MODULES = ${JSON.stringify(enabled)} as const;

export const VUESP_MENU = ${JSON.stringify(menu, null, 2)} as const;

export const VUESP_PAGES = ${JSON.stringify(pages, null, 2)} as const;

export const VUESP_DASHBOARD_CARDS = ${JSON.stringify(dashboardCards)} as const;
`;
};

export const renderServicePages = (model) => {
  const { enabledServicePages } = model;
  const lines = [
    '// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.',
    '// Run: node scripts/generators/config.mjs',
    '',
  ];
  for (const [, meta] of enabledServicePages) {
    lines.push(`import ${meta.name} from '${meta.from}';`);
  }
  if (enabledServicePages.length > 0) lines.push('');
  lines.push('export const SERVICE_PAGES = {');
  for (const [id, meta] of enabledServicePages) {
    lines.push(`  ${id}: ${meta.name},`);
  }
  lines.push('} as const;');
  return `${lines.join('\n')}\n`;
};

export const renderDashboardCards = (model) => {
  const { enabledDashboardCards } = model;
  const lines = [
    '// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.',
    '// Run: node scripts/generators/config.mjs',
    '',
  ];
  const builtins = enabledDashboardCards.filter(([, meta]) => meta.from === 'vuesp-components/components');
  const locals = enabledDashboardCards.filter(([, meta]) => meta.default);
  if (builtins.length > 0) {
    lines.push(`import { ${builtins.map(([, meta]) => meta.name).join(', ')} } from 'vuesp-components/components';`);
  }
  for (const [, meta] of locals) {
    lines.push(`import ${meta.name} from '${meta.from}';`);
  }
  if (builtins.length > 0 || locals.length > 0) lines.push('');
  lines.push('export const DASHBOARD_CARDS = {');
  for (const [id, meta] of enabledDashboardCards) {
    lines.push(`  ${id}: ${meta.name},`);
  }
  lines.push('} as const;');
  lines.push('');
  lines.push(`export const DASHBOARD_CARD_TYPES = ${JSON.stringify(enabledDashboardCards.map(([id]) => id))} as const;`);
  return `${lines.join('\n')}\n`;
};

export const renderPagesJson = (model) => `${JSON.stringify({ disabled: model.disabledPages }, null, 2)}\n`;

export const renderLocaleSections = (model) => `${JSON.stringify({ drop: model.droppedLocaleSections }, null, 2)}\n`;

export const renderDashboardTypes = (model) => `${JSON.stringify({ types: model.dashboardCards }, null, 2)}\n`;
