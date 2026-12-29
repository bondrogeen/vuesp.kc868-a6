# C++ unit tests for the device runtime.
# Run from the repo root: make -C src/tests run
CXX ?= g++
CXXFLAGS := -std=c++11 -DVUESP_LOG_LEVEL=3
INCLUDES := -I.. -I.

REMOTE_EVENTS_CORE_SOURCES := \
	../discovery/RemoteEvents.cpp \
	../discovery/RemoteEventsPublisher.cpp \
	../discovery/RemoteEventsSubscriber.cpp \
	../discovery/RemoteEventsScript.cpp

BYTECODE_SOURCES := \
	../runner/bytecode/BytecodeFormat.cpp \
	../runner/bytecode/BytecodeInstruction.cpp \
	../runner/bytecode/BytecodeVerifier.cpp \
	../runner/bytecode/VariablePool.cpp \
	../runner/bytecode/OpMath.cpp \
	../runner/bytecode/BytecodeVM.cpp \
	../runner/bytecode/BytecodeVMValues.cpp \
	../runner/bytecode/BytecodeVMVariables.cpp \
	../runner/bytecode/BytecodeVMCalls.cpp \
	../runner/bytecode/BytecodeVMEvents.cpp

SCRIPT_FILES_SOURCES := \
	../runner/bytecode/ScriptFiles.cpp \
	../runner/bytecode/BytecodeService.cpp \
	../runner/bytecode/BytecodeJson.cpp \
	../data/DataRegistry.cpp \
	$(BYTECODE_SOURCES) \
	$(REMOTE_EVENTS_CORE_SOURCES)

DATA_SOURCES := ../data/DataRegistry.cpp

JSON_SOURCES := ../runner/bytecode/BytecodeJson.cpp

MODBUS_SOURCES := ../modbus/modbus_codec.cpp

I2C_SOURCES := ../i2c/i2c_parse.cpp

SERVICE_PINS_SOURCES := ../gpio/servicePins.cpp

CONFIG_FORMAT_SOURCES := ../config/ConfigFormat.cpp

DISCOVERY_SOURCES := ../discovery/protocol/DeviceProtocol.cpp $(REMOTE_EVENTS_CORE_SOURCES)

TEXT_RPC_SOURCES := $(DISCOVERY_SOURCES) ../discovery/TextRpc.cpp ../discovery/PeerRpcProxy.cpp

REMOTE_EVENTS_SOURCES := $(DISCOVERY_SOURCES)

BUILD := $(CXX) $(CXXFLAGS) $(INCLUDES)

CONFIG_STORE_SOURCES := ../config/ConfigStore.cpp ../config/ConfigFormat.cpp

RESTART_SERVICE_SOURCES := ../system/RestartService.cpp

all: test_bytecode test_script_files test_data test_bytecode_json test_modbus test_config_format test_i2c test_service_pins test_gpio_debounce test_discovery test_text_rpc test_remote_events test_config_store test_restart_service test_timing test_input

test_bytecode: test_bytecode.cpp arduino_stub.cpp arduino_stub.h $(BYTECODE_SOURCES) $(REMOTE_EVENTS_CORE_SOURCES)
	$(BUILD) -o $@ test_bytecode.cpp arduino_stub.cpp $(BYTECODE_SOURCES) $(REMOTE_EVENTS_CORE_SOURCES)

test_script_files: test_script_files.cpp arduino_stub.cpp arduino_stub.h stubs/Arduino.h stubs/LittleFS.h ../runner/bytecode/ScriptFiles.h fixtures/bytecode_vectors.h fixtures/script_files.h $(SCRIPT_FILES_SOURCES)
	$(BUILD) -Istubs -o $@ test_script_files.cpp arduino_stub.cpp $(SCRIPT_FILES_SOURCES)

test_data: test_data.cpp $(DATA_SOURCES)
	$(BUILD) -o $@ test_data.cpp $(DATA_SOURCES)

test_bytecode_json: test_bytecode_json.cpp $(JSON_SOURCES)
	$(BUILD) -o $@ test_bytecode_json.cpp $(JSON_SOURCES)

test_modbus: test_modbus.cpp $(MODBUS_SOURCES)
	$(BUILD) -o $@ test_modbus.cpp $(MODBUS_SOURCES)

test_i2c: test_i2c.cpp $(I2C_SOURCES)
	$(BUILD) -o $@ test_i2c.cpp $(I2C_SOURCES)

test_service_pins: test_service_pins.cpp $(SERVICE_PINS_SOURCES)
	$(BUILD) -o $@ test_service_pins.cpp $(SERVICE_PINS_SOURCES)

test_gpio_debounce: test_gpio_debounce.cpp ../gpio/gpioDebounce.h
	$(BUILD) -o $@ test_gpio_debounce.cpp

test_config_format: test_config_format.cpp $(CONFIG_FORMAT_SOURCES)
	$(BUILD) -o $@ test_config_format.cpp $(CONFIG_FORMAT_SOURCES)

test_discovery: test_discovery.cpp arduino_stub.cpp arduino_stub.h $(DISCOVERY_SOURCES)
	$(BUILD) -o $@ test_discovery.cpp arduino_stub.cpp $(DISCOVERY_SOURCES)

test_text_rpc: test_text_rpc.cpp arduino_stub.cpp arduino_stub.h $(TEXT_RPC_SOURCES)
	$(BUILD) -o $@ test_text_rpc.cpp arduino_stub.cpp $(TEXT_RPC_SOURCES)

test_remote_events: test_remote_events.cpp arduino_stub.cpp arduino_stub.h $(REMOTE_EVENTS_SOURCES)
	$(BUILD) -o $@ test_remote_events.cpp arduino_stub.cpp $(REMOTE_EVENTS_SOURCES)

test_config_store: test_config_store.cpp arduino_stub.cpp arduino_stub.h stubs/Arduino.h stubs/LittleFS.h $(CONFIG_STORE_SOURCES)
	$(BUILD) -Istubs -o $@ test_config_store.cpp arduino_stub.cpp $(CONFIG_STORE_SOURCES)

test_restart_service: test_restart_service.cpp arduino_stub.cpp arduino_stub.h stubs/Arduino.h stubs/LittleFS.h $(RESTART_SERVICE_SOURCES) $(CONFIG_STORE_SOURCES)
	$(BUILD) -Istubs -o $@ test_restart_service.cpp arduino_stub.cpp $(RESTART_SERVICE_SOURCES) $(CONFIG_STORE_SOURCES)

test_timing: test_timing.cpp arduino_stub.cpp arduino_stub.h stubs/Arduino.h ../utils/uptime.h ../diag/diag.h ../const/protocol.h
	$(BUILD) -Istubs -DVUESP_SCRIPT=0 -DVUESP_DISCOVERY=0 -o $@ test_timing.cpp arduino_stub.cpp ../diag/diag.cpp

test_input: test_input.cpp ../device/input.h ../gpio/button.h
	$(BUILD) -o $@ test_input.cpp

run: all
	./test_bytecode
	./test_script_files
	./test_data
	./test_bytecode_json
	./test_modbus
	./test_i2c
	./test_service_pins
	./test_config_format
	./test_gpio_debounce
	./test_discovery
	./test_text_rpc
	./test_remote_events
	./test_config_store
	./test_restart_service
	./test_timing
	./test_input

clean:
	rm -f test_bytecode test_script_files test_data test_bytecode_json test_modbus test_i2c test_service_pins test_config_format test_gpio_debounce test_discovery test_text_rpc test_remote_events test_config_store test_restart_service test_timing test_input

.PHONY: all run clean
