// PlatformIO configuration renderer.

export const renderPlatformioIni = (model) => {
  const { features, project, disabledSrcExcludes } = model;
  const filters = ['+<*>', '-<tests/*>', ...disabledSrcExcludes.map((pattern) => `-<${pattern}>`)];
  const usbFlags = features.usb
    ? { mode: 0, cdc: 0, msc: 0, dfu: 0 }
    : { mode: 1, cdc: 1, msc: 0, dfu: 0 };
  // PlatformIO build_unflags removes every matching CPPDEFINES entry, including
  // a generated -DARDUINO_USB_MODE=1. With USB off the board default already
  // provides =1, so only the OTG mode passes the define and removes the default.
  const usbModeFlag = usbFlags.mode === 0 ? `-D ARDUINO_USB_MODE=${usbFlags.mode}` : '';
  const usbUnflags = usbFlags.mode === 0 ? '-DARDUINO_USB_MODE=1' : '';
  const usbUnflagsLine = usbUnflags ? `usb_unflags = ${usbUnflags}` : 'usb_unflags =';
  const usbModeFlagLine = usbModeFlag ? `usb_mode_flag = ${usbModeFlag}` : 'usb_mode_flag =';
  return `; AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.\n; Run: node scripts/generators/config.mjs\n\n[common]\nfirmware_version = '{${project.firmwareMajor}, ${project.firmwareMinor}, ${project.firmwarePatch}}'\ndevice_name = '${JSON.stringify(project.deviceName)}'\nusb_mode = ${usbFlags.mode}\nusb_cdc_on_boot = ${usbFlags.cdc}\nusb_msc_on_boot = ${usbFlags.msc}\nusb_dfu_on_boot = ${usbFlags.dfu}\n${usbUnflagsLine}\n${usbModeFlagLine}\n\n[platformio]\ndefault_envs = ${project.board}\n\n[env]\nbuild_src_filter = ${filters.join(' ')}\n`;
};
