import { VUESP_CONFIG } from '@/generated/vuespConfig';
import { getBoardMap } from '@/generated/boardPins';
import { SCRIPT_LIMITS } from '@/generated/scriptManifest';

// Only the build-time values used by the UI. Everything else stays in
// vuesp.config.yaml and is generated for the firmware.
export const useProjectConfig = () => ({
  board: VUESP_CONFIG.project.board,
  pinMap: getBoardMap(VUESP_CONFIG.project.board),
  features: VUESP_CONFIG.features,
  maxSavedScripts: SCRIPT_LIMITS.maxSavedScripts,
  cacheSlots: SCRIPT_LIMITS.cacheSlots,
});
