#include "./gpioInternal.h"

#include "../tasks/tasks.h"
#include "../utils/log.h"
#include "./servicePins.h"

// Pin runtime I/O: hardware initialization, level reads/writes, ADC polling
// and the port value commands (CMD.SET / CMD.GET_ALL).
static uint32_t lastTimeADC = 0;
static uint32_t isADC = 0;

void initGPIO() {
  clearOneWireBuses();
  gpioInterruptReset();
  resetPortDraft();

  for (uint8_t i = 0; i < ports_len; i++) {
    if (servicePinIsService(ports[i]) || isFixedGpio(ports[i].gpio)) continue;
    if (ports[i].mode == PORT_NONE) continue;
    if (ports[i].mode == PORT_ONEWIRE) {
      if (!addOneWireBus(ports[i].gpio)) {
#if VUESP_LOG_LEVEL >= 1
        VUESP_LOG(1, "[onewire] too many buses, skip gpio %u\n", (unsigned)ports[i].gpio);
#endif
      }
      continue;
    }
    if (ports[i].mode == PORT_PWM) {
      pinMode(ports[i].gpio, OUTPUT);
      analogWrite(ports[i].gpio, ports[i].value);
    } else if (ports[i].mode == PORT_ADC) {
      pinMode(ports[i].gpio, INPUT);
      ports[i].value = analogRead(ports[i].gpio);
      isADC = 1;
    } else if (ports[i].mode == PORT_DAC) {
#if defined(ESP32) && !defined(ARDUINO_ESP32C3_DEV) && !defined(ARDUINO_ESP32S3_DEV)
      dacWrite(ports[i].gpio, ports[i].value);
#endif
    } else {
      if (isInputMode(ports[i]) && ports[i].isButton) {
        ports[i].interrupt = GPIO_INTERRUPT_CHANGE;
      }
      if (isInterruptInput(ports[i])) {
        setupInterruptInput(i);
      } else {
        pinMode(ports[i].gpio, pinModeOf(ports[i].mode));
        if (ports[i].mode == PORT_OUTPUT || ports[i].mode == PORT_OUTPUT_OPEN_DRAIN) {
          digitalWrite(ports[i].gpio, ports[i].value);
        }
        ports[i].value = digitalRead(ports[i].gpio);
        ports[i].valueOld = ports[i].value;
      }
    }
  }
}

void getAll() {
  for (int i = 0; i < ports_len; i++) {
    if (isFixedGpio(ports[i].gpio) || ports[i].mode == PORT_NONE || usesChangeInterrupt(ports[i])) {
      sendPortState(i);
      continue;
    }
    if (ports[i].mode == PORT_PWM || ports[i].mode == PORT_ONEWIRE || ports[i].mode == PORT_DAC) {
    } else if (ports[i].mode == PORT_ADC) {
      ports[i].value = analogRead(ports[i].gpio);
    } else {
      ports[i].value = digitalRead(ports[i].gpio);
    }
    sendPortState(i);
  }
}

void getADC() {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].mode == PORT_ADC) {
      ports[i].value = analogRead(ports[i].gpio);
      sendPortState(i);
    }
  }
}

// Writes a level to the pin according to its mode; inputs, ADC and OneWire
// pins are never written. Returns false for modes with no writable output.
static bool writePortValue(uint8_t gpio, uint16_t value, uint8_t mode) {
  switch (mode) {
    case PORT_PWM:
      analogWrite(gpio, value);
      return true;
    case PORT_OUTPUT:
    case PORT_OUTPUT_OPEN_DRAIN:
      digitalWrite(gpio, value);
      return true;
    case PORT_DAC:
#if defined(ESP32) && !defined(ARDUINO_ESP32C3_DEV) && !defined(ARDUINO_ESP32S3_DEV)
      dacWrite(gpio, value);
#endif
      return true;
    default:
      return false;
  }
}

void setValue(uint8_t gpio, uint16_t value, uint8_t mode) {
  Port* target = findPortByGpio(gpio);
  if (!target || servicePinIsService(*target) || isFixedGpio(gpio)) return;
  writePortValue(gpio, value, mode);
}

void setValue(uint8_t gpio, uint16_t value) {
  Port* target = findPortByGpio(gpio);
  if (!target || servicePinIsService(*target) || isFixedGpio(gpio)) return;
  writePortValue(gpio, value, target->mode);
}

uint16_t getValue(uint8_t gpio, uint16_t& value) {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio == gpio) {
      if (servicePinIsService(ports[i]) || isFixedGpio(gpio)) return false;
      if (isInterruptInput(ports[i]) && ports[i].interrupt != GPIO_INTERRUPT_CHANGE) {
        // One-sided edges are delivered as events; report the actual level.
        value = digitalRead(ports[i].gpio);
      } else {
        value = ports[i].value;
      }
      return true;
    }
  }
  return false;
}

void setValueUpdate() {
  const int i = findPortIndex(port.gpio);
  if (i < 0 || isFixedGpio(port.gpio) || servicePinIsService(port)) {
    if (i >= 0) sendPortState((uint8_t)i);
    return;
  }
  Port* target = &ports[i];
  Port* draft = isPortEdited((uint8_t)i) ? draftPort((uint8_t)i) : nullptr;
  if (draft &&
      (draft->mode != target->mode || draft->role != target->role)) {
    // Edited mode/role differs from what runs on hardware: only stage the
    // proposed value for output-capable nonservice drafts; applied after
    // save + reboot.
    if (!servicePinIsService(*draft) &&
        (draft->mode == PORT_OUTPUT || draft->mode == PORT_OUTPUT_OPEN_DRAIN ||
         draft->mode == PORT_PWM || draft->mode == PORT_DAC)) {
      draft->value = port.value;
    }
    sendPortState((uint8_t)i);
    return;
  }
  if (servicePinIsService(*target)) {
    sendPortState((uint8_t)i);
    return;
  }
  writePortValue(target->gpio, port.value, target->mode);
  // Value-only request: update the stored level for writable/readable modes,
  // never overwrite interrupt input state or mode/config fields.
  switch (target->mode) {
    case PORT_ADC:
      target->value = analogRead(target->gpio);
      break;
    case PORT_PWM:
    case PORT_DAC:
      target->value = port.value;
      break;
    case PORT_OUTPUT:
    case PORT_OUTPUT_OPEN_DRAIN:
      target->value = digitalRead(target->gpio);
      break;
    default:
      break;
  }
  sendPortState((uint8_t)i);
}

void stateChangeProvider(uint8_t gpio, uint16_t value) {
  updatePort(gpio, value);
}

bool portProvider(uint8_t gpio, uint8_t action, uint16_t& value) {
  switch (action) {
    case PORT_READ:
      return getValue(gpio, value);
    case PORT_WRITE: {
      Port* target = findPortByGpio(gpio);
      if (!target || servicePinIsService(*target) || isFixedGpio(gpio)) return false;
      return writePortValue(gpio, value, target->mode);
    }
  }
  return false;
}

void processADC(uint32_t now) {
  if (isADC && now - lastTimeADC > 5000) {
    lastTimeADC = now;
    getADC();
  }
}
