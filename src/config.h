// project config

#ifndef SRC_CONFIG_H
#define SRC_CONFIG_H

#include <stdint.h>

const unsigned numParams = 8;

// 14-bit MIDI uses two midi CC for one control. The standard is to have CC 0-31
// send the MSB (Most Significant Bit) and CC 32-63 send the LSB (Least
// Significant Bit).
const uint8_t CC_MSB_ValueBase = 9;
const uint8_t CC_LSB_ValueBase = 9 + 32;
const uint8_t CC_ButtonBase = 9 + 8;

//#define HW_VER 1
#define HW_VER 2

#define FW_VER_MAJOR 0
#define FW_VER_MINOR 1
#define FW_VER_PATCH 0

// enable 14bit mode, otherwise 7bit
#define CTRL_HIRES
#ifdef CTRL_HIRES
// max control value
#define VAL_MAX ((1<<14)-1)
#else
#define VAL_MAX ((1<<7)-1)
#endif

#endif // SRC_CONFIG_H
