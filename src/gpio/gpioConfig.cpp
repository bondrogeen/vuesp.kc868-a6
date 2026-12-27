#include "./gpioInternal.h"

// Saved port entry: only persistent fields, no runtime state.
struct PortConfig {
  uint8_t gpio;
  uint16_t value;
  uint8_t mode;
  uint8_t interrupt;
  uint16_t list;
  uint8_t disabled;
  uint8_t isButton;
  uint8_t debounce;
  uint8_t role;
  uint8_t channel;
  uint8_t owner;
} __attribute__((packed));

struct PortsBlob {
  uint8_t count;
  PortConfig ports[PORTS_MAX];
} __attribute__((packed));

static_assert(sizeof(PortConfig) == 13, "PortConfig layout changed");
static_assert(sizeof(PortsBlob) == 1 + 13 * PORTS_MAX, "PortsBlob layout changed");

static PortsBlob portsBlob;

static PortConfig toPortConfig(const Port& port) {
  PortConfig config = {};
  config.gpio = port.gpio;
  config.value = port.value;
  config.mode = port.mode;
  config.interrupt = port.interrupt;
  config.list = port.list;
  config.disabled = port.disabled;
  config.isButton = port.isButton;
  config.debounce = port.gpio == GPIO_BOARD_IRQ_PIN ? 0 : port.debounce;
  config.role = port.role;
  config.channel = port.channel;
  config.owner = port.owner;
  return config;
}

static void applySavedPort(const PortConfig& saved) {
  for (int j = 0; j < ports_len; j++) {
    if (ports[j].gpio != saved.gpio) continue;
    if (isFixedGpio(ports[j].gpio)) break;
    sanitizePort(j);
    ports[j].value = saved.value;
    ports[j].mode = saved.mode;
    ports[j].interrupt = saved.interrupt;
    ports[j].list = saved.list;
    ports[j].disabled = saved.disabled;
    ports[j].isButton = saved.isButton;
    ports[j].debounce = saved.debounce;
    if (ports[j].gpio == GPIO_BOARD_IRQ_PIN) ports[j].debounce = 0;
    ports[j].role = saved.role;
    ports[j].channel = saved.channel;
    ports[j].owner = saved.owner;
    break;
  }
}

// Reads the saved blob and applies every entry; a short/garbled read or a
// count mismatch is reported as Corrupt instead of applying partial data.
bool loadSavedPorts(TConfigStatus& status) {
  size_t actual = 0;
  status = configStore.read("ports", &portsBlob, sizeof(portsBlob),
                            CONFIG_PORTS_VERSION, &actual);
  if (status != TConfigStatus::Ok) return false;
  if (actual != sizeof(portsBlob) || portsBlob.count != PORTS_MAX) {
    status = TConfigStatus::Corrupt;
    return false;
  }
  for (uint8_t i = 0; i < portsBlob.count; i++) {
    applySavedPort(portsBlob.ports[i]);
  }
  return true;
}

// Serializes the given source table (the pending draft on CMD.SAVE).
TConfigStatus savePorts(const Port* source) {
  portsBlob.count = (uint8_t)ports_len;
  for (int i = 0; i < ports_len; i++) {
    portsBlob.ports[i] = toPortConfig(source[i]);
  }
  return configStore.write("ports", &portsBlob, sizeof(portsBlob),
                           CONFIG_PORTS_VERSION);
}
