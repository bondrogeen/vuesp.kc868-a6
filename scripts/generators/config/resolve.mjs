// Resolved model stage: normalized model -> public summaries consumed by
// renderers and JSON artifacts. Pure function.

export const resolveConfig = (model) => {
  const {
    version,
    project,
    features,
    modules,
    moduleIds,
    storage,
    network,
    logging,
    scriptLimits,
    events,
    functions,
    usb,
    web,
    pages,
    menu,
    locales,
    dashboardCards,
    enabledServicePages,
    disabledPages,
    droppedLocaleSections,
    disabledSrcExcludes,
    warnings,
  } = model;

  const configSnapshot = {
    version,
    project: {
      name: project.name,
      board: project.board,
      buildProfile: project.buildProfile,
      firmwareVersion: project.firmwareVersion,
      deviceName: project.deviceName,
    },
    features,
    network: {
      wifi: network.wifi,
      ethernet: network.ethernet,
      auth: network.auth,
      discovery: network.discovery,
    },
    logging,
    storage,
    usb,
    script: {
      maxCodeBytes: scriptLimits.maxCodeBytes,
      cacheSlots: scriptLimits.cacheSlots,
      maxSavedScripts: scriptLimits.maxSavedScripts,
      maxScripts: scriptLimits.maxScripts,
      maxContexts: scriptLimits.maxContexts,
      stackSize: scriptLimits.stackSize,
      scratchBytes: scriptLimits.scratchBytes,
      maxCallDepth: scriptLimits.maxCallDepth,
      vars: scriptLimits.vars,
      maxStringLen: scriptLimits.maxStringLen,
      maxArrayLen: scriptLimits.maxArrayLen,
      maxPwmValue: scriptLimits.maxPwmValue,
      maxExternalFunctions: scriptLimits.maxExternalFunctions,
      maxFunctionParams: scriptLimits.maxFunctionParams,
      maxCallParams: scriptLimits.maxCallParams,
      maxEventParams: scriptLimits.maxEventParams,
      varPoolBytes: scriptLimits.varPoolBytes,
      instrPerTick: scriptLimits.instrPerTick,
      usPerTick: scriptLimits.usPerTick,
      updateBudgetUs: scriptLimits.updateBudgetUs,
      events,
      functions,
    },
    web: {
      pages,
      dashboard: web.dashboard,
      locales,
      menu,
    },
  };

  const resolved = {
    version,
    project: {
      name: project.name,
      board: project.board,
      buildProfile: project.buildProfile,
      firmwareVersion: project.firmwareVersion,
      deviceName: project.deviceName,
      defaultEnv: project.board,
    },
    features,
    usb,
    enabledModules: moduleIds.filter((id) => features[id]),
    firmware: {
      files: moduleIds.filter((id) => features[id]).flatMap((id) => modules[id]?.firmware?.files ?? []),
      srcFilter: ['+<*>', '-<tests/*>', ...disabledSrcExcludes.map((pattern) => `-<${pattern}>`)].join(' '),
    },
    web: {
      pages,
      menu,
      servicePages: enabledServicePages.map(([id]) => id),
      dashboardCards,
      locales,
      disabledPages,
      droppedLocaleSections,
    },
    warnings,
  };

  return { resolved, configSnapshot };
};
