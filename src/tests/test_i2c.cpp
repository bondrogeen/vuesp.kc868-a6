#include <stdio.h>

#include "../i2c/i2c_parse.h"

static int failures = 0;

static void expect(bool condition, const char* message) {
  if (!condition) {
    printf("FAIL: %s\n", message);
    failures++;
  }
}

static void testI2cAddress() {
  expect(!i2cAddressValid(0x07), "address 0x07 invalid");
  expect(i2cAddressValid(0x08), "address 0x08 valid");
  expect(i2cAddressValid(0x77), "address 0x77 valid");
  expect(!i2cAddressValid(0x78), "address 0x78 invalid");
  expect(!i2cAddressValid(0x00), "address 0x00 invalid");
  expect(!i2cAddressValid(0xFF), "address 0xFF invalid");
}

static void testI2cFrequency() {
  expect(i2cFrequencyKhzValid(100), "frequency 100 kHz valid");
  expect(i2cFrequencyKhzValid(400), "frequency 400 kHz valid");
  expect(i2cFrequencyKhzValid(1000), "frequency 1000 kHz valid");
  expect(!i2cFrequencyKhzValid(0), "frequency 0 invalid");
  expect(!i2cFrequencyKhzValid(50), "frequency 50 kHz invalid");
  expect(!i2cFrequencyKhzValid(800), "frequency 800 kHz invalid");
  expect(!i2cFrequencyKhzValid(2500), "out-of-range frequency invalid");
}

static void testI2cScanCount() {
  expect(i2cScanCountPlausible(0), "0 devices plausible");
  expect(i2cScanCountPlausible(2), "2 devices plausible");
  expect(i2cScanCountPlausible(63), "63 devices plausible");
  expect(!i2cScanCountPlausible(64), "64 devices implausible");
  expect(!i2cScanCountPlausible(111), "111 devices implausible");
}

int main() {
  testI2cAddress();
  testI2cFrequency();
  testI2cScanCount();

  if (failures == 0) {
    printf("All i2c tests passed\n");
    return 0;
  }
  printf("%d i2c test(s) failed\n", failures);
  return 1;
}
