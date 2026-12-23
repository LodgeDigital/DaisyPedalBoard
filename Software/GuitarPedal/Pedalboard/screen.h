#pragma once
#include <stdint.h>

// Pedal screen (1280 x 400 landscape, x across, y down). Main loop only: every call blocks on SPI.
namespace screen {

static const int kWidth = 1280;
static const int kHeight = 400;

// RGB565 colours
static const uint16_t kBlack = 0x0000, kWhite = 0xFFFF, kGrey = 0x7BEF, kDarkGrey = 0x2945;

/** Set up the controllers and clear the screen, with the light behind it still off: draw the first picture,
    then call LightOn(). False if the screen does not answer
    (unpowered or not wired); safe to call again later to retry. */
bool Init();
/** Keep the light off and the screen's chips in reset from the first moment. Before Init(), as early as possible. */
void HoldOff();
/** Why the last Init() failed: 1 busy or not there, 2 its registers don't read back, 3 it doesn't finish its own
    restart, 4 its picture memory doesn't start. 0 if it didn't. */
int Fault();
/** Show what has been drawn. */
void LightOn();
bool Ready();

void Fill(int x0, int y0, int x1, int y1, uint16_t color);           // inclusive corners
void Frame(int x0, int y0, int x1, int y1, int thickness, uint16_t color);
/** Send drawing to an off-screen page until EndOffscreen(), which copies the given rectangle
    (inclusive corners) to the screen in one go. Draw the whole rectangle in between. */
void BeginOffscreen();
void EndOffscreen(int x0, int y0, int x1, int y1);

/** Pages of the controller's picture memory, each a whole screen: 0 is shown, 1 is the off-screen
    page above, 2.. are free for pictures kept for later (pre-drawn menus, a saved board, pedals). */
static const int kPages = 16;
/** Send drawing to a page (0 = straight to the screen) until the next call. */
void DrawToPage(int page);
/** SPI clock divider for the screen link: 64 (default, proven), 32, 16, 8, 4 or 2. Bench testing only. */
void SetLinkDivider(int divider);
/** Read one pixel back from a page (for checking uploads). */
uint16_t ReadPixel(int page, int x, int y);
/** Upload a w x h picture (RGB565, row by row, landscape) to (x0, y0) on the current drawing page. */
void WritePixels(int x0, int y0, int w, int h, const uint16_t* pixels);
/** Copy a rectangle (inclusive corners) from one page to (dx, dy) on another, on the controller. */
void CopyRect(int srcPage, int x0, int y0, int x1, int y1, int dstPage, int dx, int dy);

void FillCircle(int cx, int cy, int r, uint16_t color);
// Text (screen_text.cpp): smooth letters, blended into the plain `background` colour they are on.
// Normal letters sit in 12 x 20 cells, small ones in 7 x 13; scale (1 to 5) multiplies the size.
// y = top of the cell.
int  TextWidth(const char* text, int scale, bool small = false);
void Text(int x, int y, const char* text, int scale, uint16_t color, uint16_t background, bool small = false);
void TextCentered(int cx, int y, const char* text, int scale, uint16_t color, uint16_t background, bool small = false);
// Large letters, 16 x 32 cells.
int  TextLargeWidth(const char* text);
void TextLargeCentered(int cx, int y, const char* text, uint16_t color, uint16_t background);
void TextLargeScaledCentered(int cx, int y, const char* text, int scale, uint16_t color, uint16_t background);
// Knob labels, 9 x 18 cells.
void TextLabelCentered(int cx, int y, const char* text, uint16_t color, uint16_t background);
// Small letters over a picture: no single colour to blend with, so these keep hard edges.
void TextSmallOnPicture(int cx, int y, const char* text, uint16_t color);

/** Start the touch panel (GT911). Call after Init() succeeds. False if it does not answer. */
bool TouchStart();

/** True (once) if the panel has signalled new touch data since the last call. Cheap: no bus traffic. */
bool TouchEvent();

/** Number of fingers down (0..5); -2 if the panel has no new report yet (keep the last state);
    -1 if touch is not running or the read failed.
    x, y: first finger, in the same landscape pixels as drawing. One short I2C exchange. */
int ReadTouch(int& x, int& y);

} // namespace screen
