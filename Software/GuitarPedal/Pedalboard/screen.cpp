// Pedal screen driver: EastRising ER-TFTM0784-2 (LT7683 + SSD2828), 1280 x 400 landscape.
// The init sequence is the one proven on the bench by Software/DisplayBringUp (stages 2 and 4, 2026-12-21).
// Drawing uses the controller's rectangle engine, so the Seed keeps no frame buffer.
// Call only from the main loop, never from the audio callback: every call blocks on SPI.

#include "screen.h"
#include "screen_font.h"
#include "daisy_seed.h"
#include "stm32h7xx_hal.h"

using namespace daisy;
using namespace daisy::seed;

namespace screen {

#define LT_SPI_PRESCALER SpiHandle::Config::BaudPrescaler::PS_64 // proven on the bench with jumper wires
#define LANDSCAPE_ROTATION 2 // confirmed on the bench (0 was mirrored left to right)

// Panel geometry as the controller sees it: 400 wide x 1280 tall (portrait).
static const uint16_t PORTRAIT_W = 400;
static const uint16_t PORTRAIT_H = 1280;
// Landscape (what we want to draw in): 1280 wide x 400 tall, mapped in software.
static const uint16_t LAND_W = 1280;
static const uint16_t LAND_H = 400;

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

static SpiHandle::Config::BaudPrescaler s_prescaler = LT_SPI_PRESCALER;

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
    c.baud_prescaler = s_prescaler;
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
// Every register write is two slow SPI exchanges, and text is drawn as many small rectangles, so the
// colour and corner registers remember what they hold and are only written when the value changes.
// Nothing else in this driver writes 0x68-0x6F or 0xD2-0xD4. Forgotten on Init() (controller reset).
static uint8_t s_regShadow[256];
static bool    s_regKnown[256];

static void RegWriteCached(uint8_t reg, uint8_t v)
{
    if(s_regKnown[reg] && s_regShadow[reg] == v)
        return;
    RegWrite(reg, v);
    s_regShadow[reg] = v;
    s_regKnown[reg]  = true;
}

static void ForgetRegisters()
{
    for(bool& k : s_regKnown)
        k = false;
}

static void SetColor565(uint16_t c)
{
    RegWriteCached(0xD2, c >> 8);
    RegWriteCached(0xD3, (uint8_t)(c >> 3));
    RegWriteCached(0xD4, (uint8_t)(c << 3));
}

static void FillPortrait(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    SetColor565(color);
    RegWriteCached(0x68, x0); RegWriteCached(0x69, x0 >> 8);
    RegWriteCached(0x6A, y0); RegWriteCached(0x6B, y0 >> 8);
    RegWriteCached(0x6C, x1); RegWriteCached(0x6D, x1 >> 8);
    RegWriteCached(0x6E, y1); RegWriteCached(0x6F, y1 >> 8);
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
    if(!(buf[0] & 0x80))
        return -2; // no new report yet: NOT the same as "no fingers", which comes as a ready report with n = 0
    GtWrite1(0x814E, 0); // clear the buffer-status flag after reading a ready report
    int n = buf[0] & 0x0F;
    if(n == 0)
        return 0;
    uint16_t rx = buf[2] | (buf[3] << 8);
    uint16_t ry = buf[4] | (buf[5] << 8);
    x = rx; y = ry; // already landscape and matching the picture (bench, 2026-12-21)
    return n;
}

// ---------------------------------------------------------------- public API
static const uint32_t kPageBytes = (uint32_t)PORTRAIT_W * PORTRAIT_H * 2; // 16 bpp
static const uint32_t kOffscreen = kPageBytes;                            // page 1 (page 0 is shown)
static uint32_t PageAddress(int page) { return (uint32_t)page * kPageBytes; } // 16 MB holds 16 pages

static void SetCanvas(uint32_t address)
{
    RegWrite(0x50, address);
    RegWrite(0x51, address >> 8);
    RegWrite(0x52, address >> 16);
    RegWrite(0x53, address >> 24);
}


static bool s_ready = false;
static bool s_pinsDone = false;

bool Init()
{
    if(!s_pinsDone)
    {
        InitPins(); // backlight off, controllers held idle
        LtInitSpi();
        s_pinsDone = true;
    }
    ForgetRegisters();
    SsdReset();
    SsdInit();
    LtHwReset();
    if(!WaitStatusClear(0x02, 500)) // no answer: screen unpowered or not wired
        return false;
    // Same link check as bring-up stage 1: a register must read back what was written.
    RegWrite(0x28, 0xA5);
    if(RegRead(0x28) != 0xA5)
        return false;
    RegWrite(0x28, 0x5A);
    if(RegRead(0x28) != 0x5A)
        return false;
    if(!LtInit())
        return false;
    FillPortrait(0, 0, PORTRAIT_W - 1, PORTRAIT_H - 1, 0x0000);
    SetCanvas(kOffscreen); // clear the off-screen page too
    FillPortrait(0, 0, PORTRAIT_W - 1, PORTRAIT_H - 1, 0x0000);
    SetCanvas(0);
    backlight.Write(true);
    s_ready = true;
    return true;
}

bool Ready() { return s_ready; }

void Fill(int x0, int y0, int x1, int y1, uint16_t color)
{
    if(!s_ready)
        return;
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > LAND_W - 1) x1 = LAND_W - 1;
    if(y1 > LAND_H - 1) y1 = LAND_H - 1;
    if(x1 < x0 || y1 < y0)
        return;
    FillLandscape(x0, y0, x1, y1, color);
}

void Frame(int x0, int y0, int x1, int y1, int thickness, uint16_t color)
{
    Fill(x0, y0, x1, y0 + thickness - 1, color);
    Fill(x0, y1 - thickness + 1, x1, y1, color);
    Fill(x0, y0, x0 + thickness - 1, y1, color);
    Fill(x1 - thickness + 1, y0, x1, y1, color);
}

void FillCircle(int cx, int cy, int r, uint16_t color)
{
    if(!s_ready || r <= 0)
        return;
    uint16_t px, py;
    ToPortrait((uint16_t)cx, (uint16_t)cy, px, py);
    SetColor565(color);
    RegWrite(0x7B, px); RegWrite(0x7C, px >> 8); // centre
    RegWrite(0x7D, py); RegWrite(0x7E, py >> 8);
    RegWrite(0x77, r);  RegWrite(0x78, r >> 8);  // radii (equal for a circle)
    RegWrite(0x79, r);  RegWrite(0x7A, r >> 8);
    RegWrite(0x76, 0xC0); // start, filled, circle/ellipse
    WaitStatusClear(0x08, 200);
}

// ---- off-screen drawing: draw into a second page of the controller's memory, then copy the
// finished rectangle to the visible page with the block transfer engine (BTE), so a redrawn pedal
// appears at once instead of being painted in front of you.
#ifndef SCREEN_OFFSCREEN
#define SCREEN_OFFSCREEN 1 // 0: draw straight onto the screen (make ... OFFSCREEN=0)
#endif

void BeginOffscreen()
{
    if(SCREEN_OFFSCREEN && s_ready)
        SetCanvas(kOffscreen);
}

static void Reg32(uint8_t reg, uint32_t v)
{
    RegWrite(reg, v);
    RegWrite(reg + 1, v >> 8);
    RegWrite(reg + 2, v >> 16);
    RegWrite(reg + 3, v >> 24);
}

static void Reg16(uint8_t reg, uint16_t v)
{
    RegWrite(reg, v);
    RegWrite(reg + 1, v >> 8);
}

void DrawToPage(int page)
{
    if(s_ready && page >= 0 && page < kPages)
        SetCanvas(PageAddress(page));
}

void CopyRect(int srcPage, int x0, int y0, int x1, int y1, int dstPage, int dx, int dy)
{
    if(!s_ready || srcPage < 0 || srcPage >= kPages || dstPage < 0 || dstPage >= kPages)
        return;
    if(x0 < 0) x0 = 0;
    if(y0 < 0) y0 = 0;
    if(x1 > LAND_W - 1) x1 = LAND_W - 1;
    if(y1 > LAND_H - 1) y1 = LAND_H - 1;
    if(x1 < x0 || y1 < y0)
        return;
    const int dx1 = dx + (x1 - x0), dy1 = dy + (y1 - y0);
    if(dx < 0 || dy < 0 || dx1 > LAND_W - 1 || dy1 > LAND_H - 1)
        return;
    uint16_t ax, ay, bx, by, cx, cy, ex, ey;
    ToPortrait(x0, y0, ax, ay);
    ToPortrait(x1, y1, bx, by);
    ToPortrait(dx, dy, cx, cy);
    ToPortrait(dx1, dy1, ex, ey);
    const uint16_t sx = ax < bx ? ax : bx, sy = ay < by ? ay : by;
    const uint16_t tx = cx < ex ? cx : ex, ty = cy < ey ? cy : ey;
    const uint16_t w = (ax < bx ? bx - ax : ax - bx) + 1, h = (ay < by ? by - ay : ay - by) + 1;

    Reg32(0x93, PageAddress(srcPage)); // source 0
    Reg16(0x97, PORTRAIT_W);
    Reg16(0x99, sx);
    Reg16(0x9B, sy);
    Reg32(0xA7, PageAddress(dstPage)); // destination
    Reg16(0xAB, PORTRAIT_W);
    Reg16(0xAD, tx);
    Reg16(0xAF, ty);
    Reg16(0xB1, w);
    Reg16(0xB3, h);
    RegWrite(0x92, 0x25);     // 16 bpp source 0, source 1 and destination
    RegWrite(0x91, 0xC2);     // ROP "source 0", operation "memory copy with ROP"
    RegWrite(0x90, 0x10);     // start
    uint32_t t0 = System::GetNow();
    while(RegRead(0x90) & 0x10)
        if(System::GetNow() - t0 > 100)
            break;
}

// SPI clock divider for the link (64 = the bench-proven default; smaller = faster).
void SetLinkDivider(int divider)
{
    using P = SpiHandle::Config::BaudPrescaler;
    switch(divider)
    {
        case 2: s_prescaler = P::PS_2; break;
        case 4: s_prescaler = P::PS_4; break;
        case 8: s_prescaler = P::PS_8; break;
        case 16: s_prescaler = P::PS_16; break;
        case 32: s_prescaler = P::PS_32; break;
        default: s_prescaler = P::PS_64; break;
    }
    LtInitSpi();
}

uint16_t ReadPixel(int page, int x, int y)
{
    if(!s_ready || x < 0 || y < 0 || x >= LAND_W || y >= LAND_H)
        return 0;
    uint16_t px, py;
    ToPortrait(x, y, px, py);
    SetCanvas(PageAddress(page));
    Reg16(0x5F, px);
    Reg16(0x61, py);
    LcdCmd(0x04);
    (void)LcdDataRead(); // the first read after setting the cursor is a dummy
    const uint8_t lo = LcdDataRead();
    const uint8_t hi = LcdDataRead();
    SetCanvas(0);
    return (uint16_t)(lo | (hi << 8));
}

// Picture upload: the host writes pixels through the memory data port (reg 0x04) into the
// active window, which the controller fills in portrait raster order. The picture is landscape,
// so it is walked in the order that lands each pixel in the right place (LANDSCAPE_ROTATION 2:
// portrait x = landscape y, portrait y = 1279 - landscape x). One byte per SPI exchange, low byte
// first, as the RA8876/LT7683 serial interface expects. A 236 x 297 pedal takes about 0.4 s.
void WritePixels(int x0, int y0, int w, int h, const uint16_t* pixels)
{
    if(!s_ready || w <= 0 || h <= 0 || x0 < 0 || y0 < 0 || x0 + w > LAND_W || y0 + h > LAND_H)
        return;
    static_assert(LANDSCAPE_ROTATION == 2, "WritePixels walks the picture for rotation 2 only");
    const uint16_t px0 = y0, py0 = PORTRAIT_H - (x0 + w);
    Reg16(0x56, px0); // active window: where the pixels go, in portrait coordinates
    Reg16(0x58, py0);
    Reg16(0x5A, h);
    Reg16(0x5C, w);
    Reg16(0x5F, px0); // write cursor at the window's top-left
    Reg16(0x61, py0);
    LcdCmd(0x04);
    // The pixel data goes at half the SPI clock's input instead of a 64th: every speed up to /2 sent
    // pictures without a single wrong pixel on the breadboard (2026-12-21), and /2 is in use since
    // (Anthony's OK). If pictures ever show speckles, go back to PS_4. Register traffic and reads stay
    // at the proven /64.
    const SpiHandle::Config::BaudPrescaler normal = s_prescaler;
    s_prescaler = SpiHandle::Config::BaudPrescaler::PS_2;
    LtInitSpi();
    for(int row = 0; row < w; row++) // portrait rows run from the picture's right edge to its left
    {
        const int lx = w - 1 - row;
        for(int ly = 0; ly < h; ly++)
        {
            const uint16_t c = pixels[ly * w + lx];
            LcdData((uint8_t)c);
            LcdData((uint8_t)(c >> 8));
        }
    }
    s_prescaler = normal;
    LtInitSpi();
    WaitStatusSet(0x40, 100); // memory write FIFO empty: everything has landed
    // Active window back to the whole page: the drawing engine clips to it.
    Reg16(0x56, 0);
    Reg16(0x58, 0);
    Reg16(0x5A, PORTRAIT_W);
    Reg16(0x5C, PORTRAIT_H);
}

void EndOffscreen(int x0, int y0, int x1, int y1)
{
    if(!SCREEN_OFFSCREEN || !s_ready)
        return;
    SetCanvas(0);
    CopyRect(1, x0, y0, x1, y1, 0, x0 < 0 ? 0 : x0, y0 < 0 ? 0 : y0);
}

struct FontInfo
{
    int             w, h;
    const uint16_t* glyphs; // 95 glyphs of h rows
};

static FontInfo GetFont(bool small)
{
    if(small)
        return {FONT_SMALL_W, FONT_SMALL_H, &FONT_SMALL_GLYPHS[0][0]};
    return {FONT_W, FONT_H, &FONT_GLYPHS[0][0]};
}

int TextWidth(const char* text, int scale, bool small)
{
    int n = 0;
    while(text[n])
        n++;
    return n * GetFont(small).w * scale;
}

// Each glyph row is drawn as runs of lit pixels, one filled rectangle per run.
static void DrawText(const FontInfo& f, int x, int y, const char* text, int scale, uint16_t color)
{
    for(; *text; text++, x += f.w * scale)
    {
        int c = (unsigned char)*text;
        if(c <= 32 || c > 126)
            continue;
        const uint16_t* g = f.glyphs + (c - 32) * f.h;
        for(int row = 0; row < f.h; row++)
        {
            int col = 0;
            while(col < f.w)
            {
                if(!(g[row] & (1 << (f.w - 1 - col))))
                {
                    col++;
                    continue;
                }
                int start = col;
                while(col < f.w && (g[row] & (1 << (f.w - 1 - col))))
                    col++;
                Fill(x + start * scale, y + row * scale, x + col * scale - 1, y + (row + 1) * scale - 1, color);
            }
        }
    }
}

void Text(int x, int y, const char* text, int scale, uint16_t color, bool small)
{
    DrawText(GetFont(small), x, y, text, scale, color);
}

static const FontInfo kLargeFont = {FONT_LARGE_W, FONT_LARGE_H, &FONT_LARGE_GLYPHS[0][0]};
static const FontInfo kLabelFont = {FONT_LABEL_W, FONT_LABEL_H, &FONT_LABEL_GLYPHS[0][0]};

void TextLabelCentered(int cx, int y, const char* text, uint16_t color)
{
    int n = 0;
    while(text[n])
        n++;
    DrawText(kLabelFont, cx - n * FONT_LABEL_W / 2, y, text, 1, color);
}

int TextLargeWidth(const char* text)
{
    int n = 0;
    while(text[n])
        n++;
    return n * FONT_LARGE_W;
}

void TextLargeCentered(int cx, int y, const char* text, uint16_t color)
{
    DrawText(kLargeFont, cx - TextLargeWidth(text) / 2, y, text, 1, color);
}

void TextLargeScaledCentered(int cx, int y, const char* text, int scale, uint16_t color)
{
    DrawText(kLargeFont, cx - TextLargeWidth(text) * scale / 2, y, text, scale, color);
}

void TextCentered(int cx, int y, const char* text, int scale, uint16_t color, bool small)
{
    Text(cx - TextWidth(text, scale, small) / 2, y, text, scale, color, small);
}

static bool s_touchReady = false;

// The GT911 pulses its INT line (D3 = PC9) whenever it has new touch data, so the pedal only talks
// to it over I2C after a pulse, not all the time: constant I2C polling was audible on the breadboard.
static volatile bool s_touchEvent = false;

extern "C" void EXTI9_5_IRQHandler()
{
    if(__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_9))
    {
        __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_9);
        s_touchEvent = true;
    }
}

static void TouchIrqInit()
{
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    GPIO_InitTypeDef g = {};
    g.Pin   = GPIO_PIN_9;
    g.Mode  = GPIO_MODE_IT_RISING_FALLING; // the panel's pulse polarity is set in its own config; take either edge
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &g);
    __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_9);
    HAL_NVIC_SetPriority(EXTI9_5_IRQn, 15, 0); // lowest priority: never delays audio
    HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);
}

bool TouchStart()
{
    if(!s_ready)
        return false;
    uint8_t id[4] = {0};
    s_touchReady = TouchInit() && GtRead(0x8140, id, 4) && id[0] == '9' && id[1] == '1' && id[2] == '1';
    if(s_touchReady)
    {
        GtWrite1(0x814E, 0); // clear anything pending so the next touch raises a fresh pulse
        TouchIrqInit();
    }
    return s_touchReady;
}

bool TouchEvent()
{
    if(!s_touchEvent)
        return false;
    s_touchEvent = false;
    return true;
}

int ReadTouch(int& x, int& y)
{
    if(!s_touchReady)
        return -1;
    uint16_t tx = 0, ty = 0;
    int n = TouchRead(tx, ty);
    x = tx;
    y = ty;
    return n;
}

} // namespace screen
