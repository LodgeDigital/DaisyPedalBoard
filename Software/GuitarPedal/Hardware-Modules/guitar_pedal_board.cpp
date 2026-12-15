#include "guitar_pedal_board.h"

using namespace bkshepherd;

GuitarPedalBoard::GuitarPedalBoard() : BaseHardwareModule() {
    // Footswitches are tied to slots, not to special functions, so there is no Bypass / Alternate mapping.
    m_switchMetaDataParamCount = 0;
    m_switchMetaData = nullptr;
}

GuitarPedalBoard::~GuitarPedalBoard() {}

void GuitarPedalBoard::Init(size_t blockSize, bool boost) {
    BaseHardwareModule::Init(blockSize, boost);

    m_supportsStereo = true;

    // Footswitches 1-5, left to right. Index N is the footswitch under slot N.
    // They sit on five neighbouring Seed pins, D19 down to D15 (pins 26 to 22), so with the USB end on the left
    // the switches read 1 to 5 left to right along the top row.
    // D1 to D6 are left free on purpose: the Seed's microSD interface uses them if a card slot is added later.
    Pin switchPins[kFootswitchCount] = {seed::D19, seed::D18, seed::D17, seed::D16, seed::D15};
    InitSwitches(kFootswitchCount, switchPins);

    // One LED per footswitch, same order.
    // The LEDs sit on five neighbouring pins, D28 down to D24 (pins 35 to 31), so with the USB end on the left they
    // read 1 to 5 left to right along the top row. D29 and D30 (pins 36 and 37) did not drive an LED on the bench.
    Pin ledPins[kLedCount] = {seed::D28, seed::D27, seed::D26, seed::D25, seed::D24};
    InitLeds(kLedCount, ledPins);

    // Jog wheel: {A, B, push}.
    Pin encoderPins[1][3] = {{seed::D21, seed::D22, seed::D23}};
    InitEncoders(1, encoderPins);
}
