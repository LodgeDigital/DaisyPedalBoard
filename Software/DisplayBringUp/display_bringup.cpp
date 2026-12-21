// Display bring-up for the EastRising ER-TFTM0784-2 (7.84" 1280x400, LT7683 + SSD2828 + GT911)
// on a Daisy Seed. Written from the vendor's 8051 demo (4-wire SPI folder) and the vendor
// interface PDF. NOT YET TESTED ON HARDWARE (screen not delivered when this was written).
//
// Build one stage at a time:  make clean && make STAGE=n   (see README.md)
//   0  backlight blink only
//   1  LT7683 SPI link test (reset, status, register write/read-back)
//   2  full display init (SSD2828 + LT7683) and colour test, landscape corner markers
//   3  touch only (GT911 product ID, then raw coordinates over USB serial)
//   4  display + touch: a tap draws a square, tapping the top-right corner clears
//
// Pins (Seed D-number / header pin):
//   LT7683  RESET D5 (6)   CS D7 (8)   SCLK D8 (9)   MISO D9 (10)   MOSI D10 (11)   [SPI1, mode 3]
//   SSD2828 CS D6 (7)  RST D13 (14)  SDI D1 (2)  SCLK D20 (27)   [bit-banged, write only]
//   GT911   SCL D11 (12)  SDA D12 (13)  RST D2 (3)  INT D3 (4)   [I2C1, address 0x5D]
//   Backlight (module pin 14, high = on)  D14 (15)
// Module power: 5 V on module pins 3,4; GND on 1,2,13. Logic is 3.3 V.

#include "daisy_seed.h"

using namespace daisy;
using namespace daisy::seed;

#ifndef STAGE
#define STAGE 0
#endif

// ---- configuration you may need to change after seeing the real screen ----
#define LT_SPI_PRESCALER SpiHandle::Config::BaudPrescaler::PS_64 // slow and safe for jumper wires
#define LANDSCAPE_ROTATION 2 // 0..3, picks which way up landscape is (see ToPortrait). 2 confirmed on the bench 2026-12-21 (0 was mirrored left-right)
#define TOUCH_SWAP_XY 0      // 1 if touch X/Y come out swapped relative to the screen
// ---------------------------------------------------------------------------

// Panel geometry as the controller sees it: 400 wide x 1280 tall (portrait).
static const uint16_t PORTRAIT_W = 400;
static const uint16_t PORTRAIT_H = 1280;
// Landscape (what we want to draw in): 1280 wide x 400 tall, mapped in software.
static const uint16_t LAND_W = 1280;
static const uint16_t LAND_H = 400;

DaisySeed hw;

// ---------------------------------------------------------------- GPIO helpers
static GPIO ltRst, ltCs, ssdCs, ssdRst, ssdSdi, ssdSclk, tpRst, tpInt, backlight;

static void OutInit(GPIO& g, Pin p, bool level)
{
    g.Init(p, GPIO::Mode::OUTPUT, GPIO::Pull::NOPULL, GPIO::Speed::VERY_HIGH);
    g.Write(level);
}

static void InitPins()
{
    OutInit(backlight, D14, false); // backlight OFF until we say so
    OutInit(ltRst, D5, true);
    OutInit(ltCs, D7, true);
    OutInit(ssdCs, D6, true);
    OutInit(ssdRst, D13, true);
    OutInit(ssdSdi, D1, true);
    OutInit(ssdSclk, D20, false);
    OutInit(tpRst, D2, true);
    OutInit(tpInt, D3, true);
}

// ---------------------------------------------------------------- LT7683 (SPI, mode 3)
// Frame format (from the vendor's demo):  command  = 0x00, reg
//                                          data wr  = 0x80, value
//                                          data rd  = 0xC0, (value clocked back)
//                                          status   = 0x40, (value clocked back)
static SpiHandle lt;

static void LtInitSpi()
{
    SpiHandle::Config c;
    c.periph         = SpiHandle::Config::Peripheral::SPI_1;
    c.mode           = SpiHandle::Config::Mode::MASTER;
    c.direction      = SpiHandle::Config::Direction::TWO_LINES;
    c.datasize       = 8;
    c.clock_polarity = SpiHandle::Config::ClockPolarity::HIGH;
    c.clock_phase    = SpiHandle::Config::ClockPhase::TWO_EDGE;
    c.nss            = SpiHandle::Config::NSS::SOFT; // CS is driven by hand on D7
    c.baud_prescaler = LT_SPI_PRESCALER;
    c.pin_config.sclk = D8;
    c.pin_config.miso = D9;
    c.pin_config.mosi = D10;
    c.pin_config.nss  = Pin();
    lt.Init(c);
}

static void LtTx2(uint8_t a, uint8_t b)
{
    uint8_t buf[2] = {a, b};
    ltCs.Write(false);
    lt.BlockingTransmit(buf, 2);
    ltCs.Write(true);
}

static uint8_t LtRx(uint8_t kind)
{
    uint8_t tx[2] = {kind, 0};
    uint8_t rx[2] = {0, 0};
    ltCs.Write(false);
    lt.BlockingTransmitAndReceive(tx, rx, 2);
    ltCs.Write(true);
    return rx[1];
}

static void    LcdCmd(uint8_t reg) { LtTx2(0x00, reg); }
static void    LcdData(uint8_t v) { LtTx2(0x80, v); }
static uint8_t LcdDataRead() { return LtRx(0xC0); }
static uint8_t LcdStatus() { return LtRx(0x40); }

static void    RegWrite(uint8_t reg, uint8_t v) { LcdCmd(reg); LcdData(v); }
static uint8_t RegRead(uint8_t reg) { LcdCmd(reg); return LcdDataRead(); }
static void    RegSet(uint8_t reg, uint8_t mask) { RegWrite(reg, RegRead(reg) | mask); }
static void    RegClr(uint8_t reg, uint8_t mask) { RegWrite(reg, RegRead(reg) & ~mask); }

static void LtHwReset()
{
    ltRst.Write(true);
    System::Delay(10);
    ltRst.Write(false);
    System::Delay(50);
    ltRst.Write(true);
    System::Delay(50);
}

static bool WaitStatusClear(uint8_t mask, uint32_t timeoutMs)
{
    uint32_t t0 = System::GetNow();
    while(LcdStatus() & mask)
        if(System::GetNow() - t0 > timeoutMs)
            return false;
    return true;
}

static bool WaitStatusSet(uint8_t mask, uint32_t timeoutMs)
{
    uint32_t t0 = System::GetNow();
    while((LcdStatus() & mask) == 0)
        if(System::GetNow() - t0 > timeoutMs)
            return false;
    return true;
}

// Controller clocks. Crystal on the module is 10 MHz (vendor demo: OSC_FREQ 10).
// Values are what the vendor demo computes for SCAN 50 MHz, DRAM 100 MHz, CORE 100 MHz.
static void LtPll()
{
    RegWrite(0x05, 0x06); // pixel clock: PLL divided by 8
    RegWrite(0x06, 39);   //   (50*8/10)-1
    RegWrite(0x07, 0x04); // SDRAM clock: divided by 4
    RegWrite(0x08, 39);   //   (100*4/10)-1
    RegWrite(0x09, 0x04); // core clock: divided by 4
    RegWrite(0x0A, 39);   //   (100*4/10)-1
    LcdCmd(0x01);
    LcdData(0x00);
    System::DelayUs(10);
    LcdData(0x80); // enable PLL
    System::Delay(10);
}

// UNVERIFIED FOR LT7683: these are the vendor's RA8876 settings for a 128 Mbit W9812G6JH
// SDRAM. The LT7683 has 128 Mbit built in, so the same values are likely, but check the
// LT7683 datasheet if the screen stays blank after stage 2.
static void LtSdram()
{
    const uint32_t itv = (64000000 / 8192) / (1000 / 100) - 2; // = 779
    RegWrite(0xE0, 0x29);
    RegWrite(0xE1, 0x03); // CAS 3
    RegWrite(0xE2, itv & 0xFF);
    RegWrite(0xE3, itv >> 8);
    RegWrite(0xE4, 0x01);
}

static bool LtInit()
{
    // software reset: set bit 0 of reg 0x00, wait for it to clear
    RegSet(0x00, 0x01);
    uint32_t t0 = System::GetNow();
    while(RegRead(0x00) & 0x01)
        if(System::GetNow() - t0 > 200)
            return false;

    LtPll();
    LtSdram();
    if(!WaitStatusSet(0x04, 500)) // SDRAM ready
        return false;
    System::Delay(10);

    RegClr(0x01, 0x18); // TFT 24-bit output
    RegSet(0x01, 0x02); // serial flash SPI enable
    RegClr(0x01, 0x01); // host bus 8-bit

    RegClr(0x02, 0x80); // RGB 8-bit host, 16 bpp
    RegSet(0x02, 0x40);
    RegClr(0x02, 0x06); // memory write left->right, top->down

    RegClr(0x03, 0x04); // graphic mode
    RegClr(0x03, 0x03); // memory = SDRAM

    RegClr(0x12, 0x10); // scan left to right
    RegClr(0x12, 0x08); // scan top to bottom
    RegWrite(0x12, RegRead(0x12) & 0xF8); // data order RGB
    RegClr(0x12, 0x80); // PCLK rising

    RegClr(0x13, 0x20); // DE high active
    RegClr(0x13, 0x80); // HSYNC low active
    RegClr(0x13, 0x40); // VSYNC low active

    // panel timing (vendor: 400 x 1280, HBP/HFP 160, HSYNC 24, VBP 10, VFP 12, VSYNC 2)
    RegWrite(0x14, 400 / 8 - 1);
    RegWrite(0x15, 400 % 8);
    RegWrite(0x1A, (PORTRAIT_H - 1) & 0xFF);
    RegWrite(0x1B, (PORTRAIT_H - 1) >> 8);
    RegWrite(0x16, 160 / 8 - 1);
    RegWrite(0x17, 160 % 8);
    RegWrite(0x18, 160 / 8 - 1);
    RegWrite(0x19, 24 / 8 - 1);
    RegWrite(0x1C, 10 - 1);
    RegWrite(0x1D, 0);
    RegWrite(0x1E, 12 - 1);
    RegWrite(0x1F, 2 - 1);

    // main image / windows
    RegSet(0x10, 0x04); // main window 16 bpp
    RegClr(0x10, 0x08);
    for(uint8_t r = 0x20; r <= 0x23; r++) RegWrite(r, 0); // main image start address 0
    RegWrite(0x24, PORTRAIT_W & 0xFF);
    RegWrite(0x25, PORTRAIT_W >> 8);
    for(uint8_t r = 0x26; r <= 0x29; r++) RegWrite(r, 0); // main window start 0,0
    for(uint8_t r = 0x50; r <= 0x53; r++) RegWrite(r, 0); // canvas start address 0
    RegWrite(0x54, PORTRAIT_W & 0xFF);
    RegWrite(0x55, PORTRAIT_W >> 8);
    for(uint8_t r = 0x56; r <= 0x59; r++) RegWrite(r, 0); // active window 0,0
    RegWrite(0x5A, PORTRAIT_W & 0xFF);
    RegWrite(0x5B, PORTRAIT_W >> 8);
    RegWrite(0x5C, PORTRAIT_H & 0xFF);
    RegWrite(0x5D, PORTRAIT_H >> 8);
    RegClr(0x5E, 0x04); // canvas block (X-Y) mode
    RegClr(0x5E, 0x02); // 16 bpp memory access
    RegSet(0x5E, 0x01);

    RegSet(0x12, 0x40); // display ON
    System::Delay(20);
    return true;
}

// ---- drawing: filled rectangles in PORTRAIT coordinates, via the controller's engine
static void SetColor565(uint16_t c)
{
    RegWrite(0xD2, c >> 8);
    RegWrite(0xD3, (uint8_t)(c >> 3));
    RegWrite(0xD4, (uint8_t)(c << 3));
}

static void FillPortrait(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    SetColor565(color);
    RegWrite(0x68, x0); RegWrite(0x69, x0 >> 8);
    RegWrite(0x6A, y0); RegWrite(0x6B, y0 >> 8);
    RegWrite(0x6C, x1); RegWrite(0x6D, x1 >> 8);
    RegWrite(0x6E, y1); RegWrite(0x6F, y1 >> 8);
    RegWrite(0x76, 0xE0); // start filled square
    WaitStatusClear(0x08, 200); // drawing engine busy
}

// Landscape -> portrait. Four possible rotations; pick LANDSCAPE_ROTATION to suit how the
// screen is mounted. (lx 0..1279 across, ly 0..399 down in landscape.)
static void ToPortrait(uint16_t lx, uint16_t ly, uint16_t& px, uint16_t& py)
{
    switch(LANDSCAPE_ROTATION)
    {
        default:
        case 0: px = ly;                 py = lx;                 break;
        case 1: px = PORTRAIT_W - 1 - ly; py = lx;                 break;
        case 2: px = ly;                 py = PORTRAIT_H - 1 - lx; break;
        case 3: px = PORTRAIT_W - 1 - ly; py = PORTRAIT_H - 1 - lx; break;
    }
}

static void FillLandscape(uint16_t lx0, uint16_t ly0, uint16_t lx1, uint16_t ly1, uint16_t color)
{
    uint16_t ax, ay, bx, by;
    ToPortrait(lx0, ly0, ax, ay);
    ToPortrait(lx1, ly1, bx, by);
    FillPortrait(ax < bx ? ax : bx, ay < by ? ay : by, ax < bx ? bx : ax, ay < by ? by : ay, color);
}

static const uint16_t BLACK = 0x0000, WHITE = 0xFFFF, RED = 0xF800, GREEN = 0x07E0,
                      BLUE = 0x001F, YELLOW = 0xFFE0;

// ---------------------------------------------------------------- SSD2828 (3-wire, bit-banged)
// Vendor protocol: 1 bit "data/command" (0 = command, 1 = data) then 8 bits, MSB first,
// data set up before each rising clock edge. Write only: its SDO line is not connected.
static void SsdBit(bool b)
{
    ssdSdi.Write(b);
    ssdSclk.Write(false);
    System::DelayUs(1);
    ssdSclk.Write(true);
    System::DelayUs(1);
}

static void SsdByte(bool isData, uint8_t v)
{
    ssdCs.Write(false);
    ssdSdi.Write(isData);
    ssdSclk.Write(false);
    System::DelayUs(1);
    ssdSclk.Write(true);
    System::DelayUs(1);
    for(int i = 0; i < 8; i++)
        SsdBit(v & (0x80 >> i));
    ssdSclk.Write(false);
    ssdCs.Write(true);
}

static void SsdCmd(uint8_t c) { SsdByte(false, c); }
static void SsdData(uint8_t d) { SsdByte(true, d); }
static void SsdReg(uint8_t c, uint8_t lo, uint8_t hi)
{
    SsdCmd(c);
    SsdData(lo);
    SsdData(hi);
}

static void SsdReset()
{
    ssdRst.Write(false);
    System::Delay(30);
    ssdRst.Write(true);
    System::Delay(50);
    ssdCs.Write(true);
    ssdSclk.Write(false);
    ssdSdi.Write(true);
}

// Exactly the sequence the vendor demo runs (SSD2828_initial in 2828.h): MIPI bridge with a
// 4-lane link, 400 x 1280 timing. The panel register table (LCD_initial) in the vendor file
// is never called by the demo, so it is not used here either.
static void SsdInit()
{
    // first pass: low-speed PLL
    SsdReg(0xB7, 0x50, 0x00);
    SsdReg(0xB8, 0x00, 0x00);
    SsdReg(0xB9, 0x00, 0x00);
    SsdReg(0xBA, 0x14, 0x42);
    SsdReg(0xBB, 0x03, 0x00);
    SsdReg(0xB9, 0x01, 0x00);
    SsdReg(0xDE, 0x00, 0x00);
    SsdReg(0xC9, 0x02, 0x23);
    // second pass: final PLL and lane timing
    SsdReg(0xB7, 0x50, 0x00);
    SsdReg(0xB8, 0x00, 0x00);
    SsdReg(0xB9, 0x00, 0x00);
    SsdReg(0xBA, 0x2D, 0x82);
    SsdReg(0xBB, 0x07, 0x00);
    SsdReg(0xB9, 0x01, 0x00);
    SsdReg(0xC9, 0x02, 0x23);
    System::Delay(100);
    SsdReg(0xCA, 0x01, 0x23);
    SsdReg(0xCB, 0x10, 0x05);
    SsdReg(0xCC, 0x05, 0x10);
    SsdReg(0xD0, 0x00, 0x00);
    SsdReg(0xB1, 24, 2);     // HSPW, VSPW
    SsdReg(0xB2, 160, 10);   // HBPD, VBPD
    SsdReg(0xB3, 160, 12);   // HFPD, VFPD
    SsdReg(0xB4, 0x90, 0x01); // active width 400
    SsdReg(0xB5, 0x00, 0x05); // active height 1280
    SsdReg(0xB6, 0x0B, 0xC0); // 24 bpp, sync polarity
    SsdReg(0xDE, 0x03, 0x00); // 4 lanes
    SsdReg(0xD6, 0x01, 0x00);
    SsdReg(0xDB, 0x58, 0x00);
    SsdReg(0xB7, 0x4B, 0x02); // start video
    SsdCmd(0x2C);
}

// ---------------------------------------------------------------- GT911 touch (I2C)
static I2CHandle i2c;
static const uint8_t GT_ADDR = 0x5D; // INT held low while RST rises selects 0x5D (0xBA/0xBB in 8-bit form)

static bool GtRead(uint16_t reg, uint8_t* buf, uint16_t n)
{
    uint8_t r[2] = {(uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF)};
    if(i2c.TransmitBlocking(GT_ADDR, r, 2, 50) != I2CHandle::Result::OK)
        return false;
    return i2c.ReceiveBlocking(GT_ADDR, buf, n, 50) == I2CHandle::Result::OK;
}

static bool GtWrite1(uint16_t reg, uint8_t v)
{
    uint8_t b[3] = {(uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF), v};
    return i2c.TransmitBlocking(GT_ADDR, b, 3, 50) == I2CHandle::Result::OK;
}

static bool TouchInit()
{
    // reset with INT low to pick I2C address 0x5D (vendor sequence), then release INT
    tpInt.Init(D3, GPIO::Mode::OUTPUT, GPIO::Pull::NOPULL, GPIO::Speed::VERY_HIGH);
    tpInt.Write(false);
    tpRst.Write(false);
    System::Delay(50);
    tpRst.Write(true);
    System::Delay(200);
    tpInt.Init(D3, GPIO::Mode::INPUT, GPIO::Pull::NOPULL);
    System::Delay(200);

    I2CHandle::Config c;
    c.periph         = I2CHandle::Config::Peripheral::I2C_1;
    c.pin_config.scl = D11;
    c.pin_config.sda = D12;
    c.speed          = I2CHandle::Config::Speed::I2C_400KHZ;
    c.mode           = I2CHandle::Config::Mode::I2C_MASTER;
    return i2c.Init(c) == I2CHandle::Result::OK;
}

// Returns number of touches (0..5); first touch coordinates in x,y (raw GT911 units).
static int TouchRead(uint16_t& x, uint16_t& y)
{
    uint8_t buf[8] = {0};
    if(!GtRead(0x814E, buf, 8))
        return -1;
    GtWrite1(0x814E, 0); // must clear the buffer-status flag after every read
    if(!(buf[0] & 0x80))
        return 0;
    int n = buf[0] & 0x0F;
    if(n == 0)
        return 0;
    uint16_t rx = buf[2] | (buf[3] << 8);
    uint16_t ry = buf[4] | (buf[5] << 8);
#if TOUCH_SWAP_XY
    x = ry; y = rx;
#else
    x = rx; y = ry;
#endif
    return n;
}

// ---------------------------------------------------------------- stages
static void Stage0()
{
    hw.PrintLine("STAGE 0: backlight blink on D14 (module pin 14). 1 s on, 1 s off.");
    while(true)
    {
        backlight.Write(true);  hw.SetLed(true);  System::Delay(1000);
        backlight.Write(false); hw.SetLed(false); System::Delay(1000);
    }
}

static void Stage1()
{
    hw.PrintLine("STAGE 1: LT7683 SPI link test");
    LtInitSpi();
    LtHwReset();
    for(int i = 0; i < 5; i++)
    {
        hw.PrintLine("status = 0x%02X", LcdStatus());
        System::Delay(200);
    }
    uint8_t ok = 0;
    const uint8_t pats[2] = {0xA5, 0x5A};
    for(int i = 0; i < 2; i++)
    {
        RegWrite(0x28, pats[i]);
        uint8_t rb = RegRead(0x28);
        hw.PrintLine("reg 0x28: wrote 0x%02X read 0x%02X %s", pats[i], rb, rb == pats[i] ? "OK" : "MISMATCH");
        ok += (rb == pats[i]);
    }
    hw.PrintLine(ok == 2 ? "LINK OK: controller answers on SPI." : "LINK FAILED: check wiring (CS, SCLK, MOSI, MISO, RESET), 5 V, GND.");
    while(true) { hw.SetLed(ok == 2); System::Delay(250); hw.SetLed(false); System::Delay(250); }
}

static bool DisplayBringUp()
{
    LtInitSpi();
    hw.PrintLine("SSD2828 reset + init...");
    SsdReset();
    SsdInit();
    hw.PrintLine("LT7683 reset + init...");
    LtHwReset();
    if(!WaitStatusClear(0x02, 500))
    {
        hw.PrintLine("controller busy bit never cleared (check SPI link with stage 1)");
        return false;
    }
    if(!LtInit())
    {
        hw.PrintLine("LT7683 init failed (soft reset or SDRAM ready timed out)");
        return false;
    }
    FillPortrait(0, 0, PORTRAIT_W - 1, PORTRAIT_H - 1, BLACK);
    backlight.Write(true);
    hw.PrintLine("init done, backlight on");
    return true;
}

static void CornerMarkers()
{
    // landscape corners: top-left red, top-right green, bottom-left blue, bottom-right white
    FillLandscape(0, 0, 79, 79, RED);
    FillLandscape(LAND_W - 80, 0, LAND_W - 1, 79, GREEN);
    FillLandscape(0, LAND_H - 80, 79, LAND_H - 1, BLUE);
    FillLandscape(LAND_W - 80, LAND_H - 80, LAND_W - 1, LAND_H - 1, WHITE);
}

static void Stage2()
{
    hw.PrintLine("STAGE 2: display init + colour test");
    if(!DisplayBringUp())
        while(true) { hw.SetLed(true); System::Delay(100); hw.SetLed(false); System::Delay(100); }
    const uint16_t cols[] = {RED, GREEN, BLUE, WHITE, BLACK};
    while(true)
    {
        for(uint16_t c : cols)
        {
            FillPortrait(0, 0, PORTRAIT_W - 1, PORTRAIT_H - 1, c);
            System::Delay(1500);
        }
        FillPortrait(0, 0, PORTRAIT_W - 1, PORTRAIT_H - 1, BLACK);
        CornerMarkers();
        hw.PrintLine("corner markers (landscape): TL red, TR green, BL blue, BR white. Set LANDSCAPE_ROTATION if wrong.");
        System::Delay(6000);
    }
}

static void Stage3()
{
    hw.PrintLine("STAGE 3: touch only");
    if(!TouchInit())
    {
        hw.PrintLine("I2C init failed");
        while(true) {}
    }
    uint8_t id[4] = {0};
    if(GtRead(0x8140, id, 4))
        hw.PrintLine("GT911 product ID: %c%c%c%c (expect 911)", id[0], id[1], id[2], id[3]);
    else
        hw.PrintLine("could not read GT911 (check SDA/SCL, RST, INT, address 0x5D)");
    uint8_t cfg[6] = {0};
    if(GtRead(0x8047, cfg, 6))
        hw.PrintLine("config ver 0x%02X, X max %d, Y max %d, touches %d", cfg[0], cfg[1] | (cfg[2] << 8), cfg[3] | (cfg[4] << 8), cfg[5]);
    while(true)
    {
        uint16_t x, y;
        int n = TouchRead(x, y);
        if(n > 0)
            hw.PrintLine("touch x=%d y=%d (n=%d)", x, y, n);
        System::Delay(20);
    }
}

static void Stage4()
{
    hw.PrintLine("STAGE 4: display + touch");
    if(!DisplayBringUp())
        while(true) { hw.SetLed(true); System::Delay(100); hw.SetLed(false); System::Delay(100); }
    CornerMarkers();
    if(!TouchInit())
        hw.PrintLine("touch init failed");
    while(true)
    {
        uint16_t x, y;
        int n = TouchRead(x, y);
        if(n > 0)
        {
            hw.PrintLine("touch x=%d y=%d", x, y);
            if(x > LAND_W - 80 && y < 80)
            {
                FillPortrait(0, 0, PORTRAIT_W - 1, PORTRAIT_H - 1, BLACK);
                CornerMarkers();
            }
            else
            {
                uint16_t x0 = x > 8 ? x - 8 : 0, y0 = y > 8 ? y - 8 : 0;
                uint16_t x1 = x + 8 < LAND_W ? x + 8 : LAND_W - 1, y1 = y + 8 < LAND_H ? y + 8 : LAND_H - 1;
                FillLandscape(x0, y0, x1, y1, YELLOW);
            }
        }
        System::Delay(10);
    }
}

int main(void)
{
    hw.Init();
    InitPins();
    hw.StartLog(false);
    System::Delay(4000); // time to open the USB serial monitor
    hw.PrintLine("Display bring-up, stage %d", STAGE);
#if STAGE == 0
    Stage0();
#elif STAGE == 1
    Stage1();
#elif STAGE == 2
    Stage2();
#elif STAGE == 3
    Stage3();
#else
    Stage4();
#endif
    while(true) {}
}
