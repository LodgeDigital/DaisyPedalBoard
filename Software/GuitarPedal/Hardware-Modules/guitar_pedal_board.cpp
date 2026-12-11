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
    // D1 to D6 are left free on purpose: the Seed's microSD interface uses them if a card slot is added later.
    Pin switchPins[kFootswitchCount] = {seed::D0, seed::D15, seed::D16, seed::D17, seed::D18};
    InitSwitches(kFootswitchCount, switchPins);

    // One LED per footswitch, same order.
    Pin ledPins[kLedCount] = {seed::D26, seed::D27, seed::D28, seed::D29, seed::D30};
    InitLeds(kLedCount, ledPins);

    // Jog wheel: {A, B, push}.
    Pin encoderPins[1][3] = {{seed::D21, seed::D22, seed::D23}};
    InitEncoders(1, encoderPins);
}
