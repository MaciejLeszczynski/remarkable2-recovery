#pragma once
#include "types.h"

namespace hal {
void setup();
void read(Sensors& s);         // fills a fresh snapshot
void apply(const Actuators& a);
void all_stop();               // unconditional: used by the watchdog
void take_board();             // hold the STM32 in reset
void release_board();          // hand control back to the stock firmware
uint8_t battery_percent(float v);
}  // namespace hal
