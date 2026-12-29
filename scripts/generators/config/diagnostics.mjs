// Per-run diagnostics collector. Created by the CLI and passed explicitly;
// keep it local so normalization and rendering stay free of module state.
export const createDiagnostics = () => {
  const errors = [];
  const warnings = [];
  const notices = [];
  return {
    errors,
    warnings,
    notices,
    fail: (message) => errors.push(message),
    warn: (message) => warnings.push(message),
    // Console-only note that is not part of project.resolved.json warnings.
    notice: (message) => notices.push(message),
  };
};
