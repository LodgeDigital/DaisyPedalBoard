#pragma once
#ifndef GUITAR_PEDAL_BOARD_H
#define GUITAR_PEDAL_BOARD_H /**< & */

#include "base_hardware_module.h"

#ifdef __cplusplus

/** @file guitar_pedal_board.h */

using namespace daisy;

namespace bkshepherd {

/**
   @brief Hardware definition for the five-slot touchscreen pedalboard (VARIANT_PEDALBOARD).

   Controls:
     - 5 momentary footswitches, one under each slot  -> switches[0..4]
     - 5 LEDs, one per footswitch                      -> leds[0..4]
     - 1 jog wheel (rotary encoder with push button)   -> encoders[0]

   Daisy Seed pin map (the full plan, including parts that are not coded yet):

     D0         footswitch 1 (to ground, internal pull-ups, debounced in software)
     D1  - D6   kept free for a possible microSD card (SDMMC1: D3, D2, D1, D0, CMD, CLK)
     D7  - D10  SPI1 to the display: CS, SCK, MISO, MOSI (not initialised yet)
     D11, D12   I2C1 SCL, SDA to the touch controller (not initialised yet)
     D13        display reset                    (not initialised yet)
     D14        display spare / wait line        (not initialised yet)
     D15 - D18  footswitches 2-5
     D19        preset switch (planned, not coded yet)
     D20        expression pedal input (planned, not coded yet)
     D21, D22   jog wheel A and B
     D23        jog wheel push button
     D24, D25   touch controller interrupt and reset (not initialised yet)
     D26 - D30  LEDs 1-5

   There is no relay true-bypass and no OLED on this variant. The display is added with the
   touch UI work, so SupportsDisplay() is false for now.
*/
class GuitarPedalBoard : public BaseHardwareModule {
  public:
    static constexpr int kFootswitchCount = 5;
    static constexpr int kLedCount = 5;
    static constexpr int kJogWheelIndex = 0; // index into encoders[]; the push button is read with encoders[0].Pressed()

    GuitarPedalBoard();
    ~GuitarPedalBoard();
    void Init(size_t blockSize, bool boost) override;
};
} // namespace bkshepherd
#endif
#endif
