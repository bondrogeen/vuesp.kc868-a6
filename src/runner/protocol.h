#pragma once

// Script runner protocol structs.
//
// Included by src/generated/protocol.modules.h inside the packed region of
// src/const/protocol.h, and directly by the runner sources that serialize
// them. The structs are laid out with 1-byte alignment there, so this file
// must never be included before src/const/protocol.h: an unpacked definition
// would give different sizeof/offsetof values. Keep this file free of
// includes of ../const/protocol.h: it is included from there (include cycle).

#include <stdint.h>

// vuesp-struct matches KEY_SCRIPTCMD to the struct name case-insensitively,
// so this type must stay "ScriptCmd" (not ScriptCommand).
struct ScriptCmd {
  uint8_t key;
  uint8_t action;
  uint8_t flags;
  uint16_t requestId;
  char name[16];
};

struct ScriptStatus {
  uint8_t key;
  uint8_t result;
  uint8_t state;
  uint8_t packError;
  uint16_t requestId;
  uint8_t error;
  uint16_t errorPc;
  char name[16];
};

// Shared global script variables: RAM only, no persistence. The field layout
// mirrors the local script variable limits (10/10/5/2) and is exposed to
// scripts as "$vars.*" through DataRegistry and to the panel via KEY_VARS.
struct Vars {
  uint8_t key;
  uint8_t command;
  uint32_t u0;
  uint32_t u1;
  uint32_t u2;
  uint32_t u3;
  uint32_t u4;
  uint32_t u5;
  uint32_t u6;
  uint32_t u7;
  uint32_t u8;
  uint32_t u9;
  int32_t i0;
  int32_t i1;
  int32_t i2;
  int32_t i3;
  int32_t i4;
  int32_t i5;
  int32_t i6;
  int32_t i7;
  int32_t i8;
  int32_t i9;
  float f0;
  float f1;
  float f2;
  float f3;
  float f4;
  char s0[32];
  char s1[32];
};
