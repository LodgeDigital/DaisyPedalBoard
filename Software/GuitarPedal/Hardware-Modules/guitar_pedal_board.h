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
     - 2 preset footswitches (back and forward), read by pedalboard_main.cpp

   Daisy Seed pin map (the full plan, including parts that are not coded yet):

     D0         preset forward switch, right of the screen (to ground, internal pull-up)
     D1  - D6   kept free for a possible microSD card (SDMMC1: D3, D2, D1, D0, CMD, CLK)
     D7  - D10  SPI1 to the display: CS, SCK, MISO, MOSI (not initialised yet)
     D11, D12   I2C1 SCL, SDA to the touch controller (not initialised yet)
     D2, D3     touch controller reset and interrupt (planned, moved here from D24 and D25)
     D13        display reset                    (not initialised yet)
     D14        display spare / wait line        (not initialised yet)
     D15 - D19  footswitches 5-1 (to ground, internal pull-ups, debounced in software). D19 is footswitch 1
                and D15 is footswitch 5, so they read 1 to 5 left to right with the Seed's USB end on the left.
     D20        display clock (SSD2828)
     D21        foot (expression) pedal, 0 to 3.3 V, read by pedalboard_main.cpp
     D22        free, can read an analogue voltage
     D23        preset back switch, left of the screen (to ground, internal pull-up)
     D24 - D28  LEDs 5-1 (D28 is LED 1 and D24 is LED 5, so they read 1 to 5 left to right with the USB end on the left)
     D29, D30   not used: they did not drive an LED on the bench build (Seed pins 36 and 37)

   There is no relay true-bypass and no OLED on this variant. The display is added with the
   touch UI work, so SupportsDisplay() is false for now.
*/
class GuitarPedalBoard : public BaseHardwareModule {
  public:
    static constexpr int kFootswitchCount = 5;
    static constexpr int kLedCount = 5;

    GuitarPedalBoard();
    ~GuitarPedalBoard();
    void Init(size_t blockSize, bool boost) override;
};
} // namespace bkshepherd
#endif
#endif
