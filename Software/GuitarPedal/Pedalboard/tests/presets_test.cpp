// Host-side test of the preset store (on a pretend flash chip) and of the presets page: checks
// saving, replacing, renaming and deleting, that every button is where it is drawn, and writes a
// picture of each screen to the folder given (PPM), so the layout can be looked at without flashing.
#include "daisy_seed.h"
#include <map>
#include <string>
#include <vector>

#define DSY_SDRAM_BSS
static void SCB_InvalidateDCache_by_Addr(uint32_t *, int) {}
namespace daisy {
struct System {
    static uint32_t GetNow() { return 0; }
};
class QSPIHandle { // erased bytes read 0xFF, and writing can only clear bits, as on the real chip
  public:
    std::vector<uint8_t> mem = std::vector<uint8_t>(8 << 20, 0xFF);
    void Erase(uint32_t a, uint32_t b) { std::fill(mem.begin() + a, mem.begin() + b, 0xFF); }
    void Write(uint32_t a, uint32_t n, uint8_t *p) {
        for (uint32_t i = 0; i < n; i++) {
            mem[a + i] &= p[i];
        }
    }
    void *GetData(uint32_t a) { return &mem[a]; }
};
} // namespace daisy

#include "../pedal_view.cpp"
#include "../preset_store.cpp"
#include "../set_store.cpp"
#include "../screen_text.cpp"
#include "../preset_switch.h"

// ---- a screen in memory (the text itself is the real screen_text.cpp)
namespace screen {
static std::vector<uint16_t> s_page[kPages];
static int s_to = 0;
static int s_outside = 0; // pixels drawn off the edge
bool Ready() { return true; }
static uint16_t &At(int page, int x, int y) {
    if (s_page[page].empty()) {
        s_page[page].resize(kWidth * kHeight);
    }
    return s_page[page][y * kWidth + x];
}
void Fill(int x0, int y0, int x1, int y1, uint16_t c) {
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) {
                s_outside++;
            } else {
                At(s_to, x, y) = c;
            }
        }
    }
}
void Frame(int x0, int y0, int x1, int y1, int t, uint16_t c) {
    Fill(x0, y0, x1, y0 + t - 1, c);
    Fill(x0, y1 - t + 1, x1, y1, c);
    Fill(x0, y0, x0 + t - 1, y1, c);
    Fill(x1 - t + 1, y0, x1, y1, c);
}
void DrawToPage(int p) { s_to = p; }
void BeginOffscreen() { s_to = 1; }
void EndOffscreen(int x0, int y0, int x1, int y1) {
    s_to = 0;
    CopyRect(1, x0, y0, x1, y1, 0, x0, y0);
}
void CopyRect(int a, int x0, int y0, int x1, int y1, int b, int dx, int dy) {
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            At(b, dx + x - x0, dy + y - y0) = At(a, x, y);
        }
    }
}
void WritePixels(int x0, int y0, int w, int h, const uint16_t *p) {
    if (x0 < 0 || y0 < 0 || x0 + w > kWidth || y0 + h > kHeight) {
        s_outside += w * h; // the real one refuses these
        return;
    }
    for (int i = 0; i < w * h; i++) {
        At(s_to, x0 + i % w, y0 + i / w) = p[i];
    }
}
void FillCircle(int cx, int cy, int r, uint16_t c) {
    for (int y = -r; y <= r; y++) {
        for (int x = -r; x <= r; x++) {
            if (x * x + y * y <= r * r) {
                Fill(cx + x, cy + y, cx + x, cy + y, c);
            }
        }
    }
}
} // namespace screen

// ---- a small effect menu
using namespace bkshepherd;
class NamedEffect : public BaseEffectModule {
  public:
    NamedEffect(const char *name) { m_name = name; }
};
static NamedEffect s_fx[] = {"Comp", "Overdrive", "Chorus", "Delay", "Reverb"};
namespace bkshepherd::effect_menu {
int Count() { return 5; }
BaseEffectModule *Get(int i) { return &s_fx[i]; }
const char *Group(int) { return "Drive"; }
int IndexOf(const BaseEffectModule *e) {
    for (int i = 0; i < 5; i++) {
        if (e == &s_fx[i]) {
            return i;
        }
    }
    return -1;
}
BaseEffectModule *Find(const char *name) {
    for (NamedEffect &e : s_fx) {
        if (strcmp(e.GetName(), name) == 0) {
            return &e;
        }
    }
    return nullptr;
}
} // namespace bkshepherd::effect_menu

static int g_failures = 0;
#define CHECK(cond, msg)                                                                                                                 \
    do {                                                                                                                                 \
        if (!(cond)) {                                                                                                                   \
            std::printf("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__);                                                                \
            g_failures++;                                                                                                                \
        }                                                                                                                                \
    } while (0)

static const char *g_out = nullptr;
static void Shot(const char *name) {
    if (g_out == nullptr) {
        return;
    }
    FILE *f = std::fopen((std::string(g_out) + "/" + name + ".ppm").c_str(), "wb");
    std::fprintf(f, "P6 1280 400 255\n");
    for (int i = 0; i < 1280 * 400; i++) {
        const uint16_t p = screen::At(0, i % 1280, i / 1280);
        const unsigned char rgb[3] = {(unsigned char)((p >> 11) << 3), (unsigned char)((p >> 5 & 63) << 2), (unsigned char)((p & 31) << 3)};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
}

static std::string Songs(int set) { // the presets in a set list, as letters
    std::string s;
    for (int i = 0; i < set_store::Get(set)->count; i++) {
        const int preset = set_store::PresetOf(set, i);
        s += preset < 0 ? '?' : preset_store::Get(preset)->name[0];
    }
    return s;
}

static bool SameAsFresh(PedalView &view) { // what's on screen matches drawing it all again
    const std::vector<uint16_t> now = screen::s_page[0];
    view.DrawPresets();
    return now == screen::s_page[0];
}

static void TestSets(PedalView &view, SlotBoard &board, daisy::QSPIHandle &flash) {
    while (preset_store::Count() > 0) {
        preset_store::Delete(0);
    }
    const char *names[] = {"ACOUSTIC", "BIG SOLO", "CLEAN", "DIRTY VERSE", "ECHO", "FUNK", "GRUNGE WALL OF SOUND", "HEAVY", "INTRO", "JAZZ"};
    for (const char *name : names) {
        preset_store::Add(board, name);
    }
    set_store::Init(&flash);
    CHECK(set_store::Count() == 0 && !set_store::Start(0) && set_store::Running() == -1, "no set lists yet");
    view.ShowSets(true);
    Shot("sets_empty");
    CHECK(view.PresetsHitAt(900, 30) == PedalView::kPresetSaveNew && view.PresetsHitAt(100, 30) == PedalView::kTabPresets &&
              view.PresetsHitAt(270, 30) == PedalView::kTabSets && view.PresetsHitAt(480, 30) == PedalView::kPresetNone,
          "set list tab buttons");
    CHECK(set_store::Add("SCHOOL GIG") == 0 && set_store::Add("GARAGE") == 1, "set lists are added");
    CHECK(!set_store::Start(0), "an empty one can't start");
    view.EditPreset(0);
    CHECK(view.PresetsHitAt(100, 100) == PedalView::kSetAdd && view.PresetsHitAt(400, 100) == PedalView::kSetAdd + 1 &&
              view.PresetsHitAt(100, 170) == PedalView::kSetAdd + 2 && view.PresetsHitAt(700, 100) == PedalView::kPresetNone &&
              view.PresetsHitAt(100, 360) == PedalView::kSetPresetPage && view.PresetsHitAt(400, 360) == PedalView::kPresetNone,
          "presets to add");
    const int order[] = {8, 2, 1, 5, 2, 6, 0, 9, 4};
    for (int i = 0; i < 9; i++) {
        CHECK(set_store::InsertSong(0, i, order[i]), "song added");
        view.SongsChanged(i);
    }
    CHECK(Songs(0) == "ICBFCGAJE" && SameAsFresh(view), "songs in the order tapped, the same preset twice");
    CHECK(view.PresetsHitAt(700, 100) == PedalView::kSetSong + 8 && view.PresetsHitAt(700, 170) == PedalView::kPresetNone, "second page of songs");
    view.NextSongPage();
    CHECK(SameAsFresh(view) && view.PresetsHitAt(700, 170) == PedalView::kSetSong + 1 && view.PresetsHitAt(1000, 100) == PedalView::kSetSong + 4,
          "songs read down");
    view.ChooseSong(2);
    Shot("set_edit");
    CHECK(SameAsFresh(view), "choosing a song redraws it");
    CHECK(view.PresetsHitAt(700, 360) == PedalView::kSetEarlier && view.PresetsHitAt(860, 360) == PedalView::kSetLater &&
              view.PresetsHitAt(1020, 360) == PedalView::kSetRemove && view.PresetsHitAt(1180, 360) == PedalView::kSetSongPage &&
              view.PresetsHitAt(840, 30) == PedalView::kPresetRename && view.PresetsHitAt(1000, 30) == PedalView::kPresetDelete,
          "set page buttons");
    CHECK(set_store::MoveSong(0, 2, -1) && Songs(0) == "IBCFCGAJE" && !set_store::MoveSong(0, 0, -1) && !set_store::MoveSong(0, 8, 1), "move");
    view.ChooseSong(1);
    CHECK(SameAsFresh(view), "moving redraws both");

    CHECK(set_store::Start(0) && set_store::Running() == 0 && set_store::Song() == 0, "started");
    set_store::SetSong(3); // on the F
    set_store::InsertSong(0, 1, 3);
    CHECK(Songs(0) == "IDBCFCGAJE" && set_store::Song() == 4, "adding before the song playing keeps its place");
    set_store::RemoveSong(0, 1);
    set_store::MoveSong(0, 3, 1);
    CHECK(Songs(0) == "IBCCFGAJE" && set_store::Song() == 4, "so do removing and moving");
    set_store::DropPreset(2);
    preset_store::Delete(2);
    CHECK(Songs(0) == "IBFGAJE" && set_store::Song() == 2, "deleting a preset takes it out, and the rest still match");
    preset_store::Rename(1, "ZED");
    CHECK(Songs(0) == "IZFGAJE", "a renamed preset shows its new name");
    set_store::SetSong(6);
    set_store::RemoveSong(0, 6);
    CHECK(set_store::Song() == 5, "removing the last song while on it goes back one");
    view.ShowSets(true);
    Shot("sets");
    CHECK(view.PresetsHitAt(480, 30) == PedalView::kSetStop && view.PresetsHitAt(100, 100) == 0 && view.PresetsHitAt(500, 100) == 1 &&
              view.PresetsHitAt(900, 100) == PedalView::kPresetNone && view.PresetsHitAt(800, 100) == PedalView::kPresetEdit + 1,
          "set list tiles");
    view.SetPresetName(0, "GRUNGE WALL OF SOUND");
    view.ClosePresets(board, -1);
    Shot("board");
    CHECK(view.SetEndHitAt(300, 300) == PedalView::kPresetNone, "no end page yet");
    view.ShowSetEnd();
    Shot("set_end");
    CHECK(view.SetEndHitAt(300, 300) == PedalView::kSetRestart && view.SetEndHitAt(900, 300) == PedalView::kSetExit &&
              view.SetEndHitAt(900, 100) == PedalView::kPresetNone,
          "end page buttons");
    view.HidePresetName(board, -1);
    CHECK(!view.SetEndShown(), "end page closes");
    view.OpenPresets(board, 0);
    CHECK(view.SetsShown(), "opens on set lists during a gig");
    CHECK(set_store::InsertSong(1, 0, 0) && set_store::Start(1) && set_store::Delete(0) && set_store::Running() == 0, "still running after another is deleted");
    set_store::RemoveSong(0, 0);
    CHECK(set_store::Running() == -1, "stops when its last song goes");
    while (set_store::InsertSong(0, 0, 0)) {
    }
    CHECK(set_store::Get(0)->count == set_store::kMaxSongs, "40 songs at most");
    set_store::Init(&flash);
    CHECK(set_store::Count() == 1 && Songs(0) == std::string(40, 'A') && !strcmp(set_store::Get(0)->name, "GARAGE"), "remembered after a restart");
    while (set_store::Add("X") >= 0) {
    }
    CHECK(set_store::Count() == set_store::kMaxSets, "12 set lists at most");
    CHECK(preset_store::Count() == 9, "presets untouched");
}

// Letters stay in their cells, are solid inside and soft at the edges, at every size.
static void TestText() {
    for (int scale = 1; scale <= 5; scale++) {
        screen::Fill(0, 0, 1279, 399, screen::kBlack);
        screen::Text(100, 50, "O", scale, screen::kWhite, screen::kBlack);
        int solid = 0, soft = 0, stray = 0;
        for (int y = 0; y < 400; y++) {
            for (int x = 0; x < 1280; x++) {
                const uint16_t p = screen::At(0, x, y);
                solid += p == screen::kWhite;
                soft += p != screen::kWhite && p != screen::kBlack;
                stray += p != screen::kBlack && (x < 100 || y < 50 || x >= 100 + 12 * scale || y >= 50 + 20 * scale);
            }
        }
        CHECK(solid > 0 && soft > 0 && stray == 0, "smooth letters");
        CHECK(screen::At(0, 100 + 6 * scale, 50 + 10 * scale) == screen::kBlack, "the hole in an O is a hole");
    }
    screen::Text(1200, 390, "OFF THE EDGE", 1, screen::kWhite, screen::kBlack);
    screen::Text(-30, -5, "OFF THE EDGE", 1, screen::kWhite, screen::kBlack);
    screen::Text(0, 0, "  ", 1, screen::kWhite, screen::kBlack);
    screen::Text(0, 0, "", 1, screen::kWhite, screen::kBlack);
    CHECK(screen::s_outside == 0, "text is cut off at the edges");
    screen::Fill(0, 0, 1279, 399, screen::kBlack);
}

// The callback watches the switch; the main loop only looks now and then.
static void TestSwitch() {
    PresetSwitch sw(1000);
    std::string seen;
    uint32_t lastAt = 0;
    auto run = [&](bool down, uint32_t from, uint32_t to) {
        for (uint32_t t = from; t < to; t++) {
            sw.Update(down, t);
        }
    };
    auto collect = [&]() {
        seen.clear();
        PresetSwitch::Event e;
        while (sw.Next(e, lastAt)) {
            seen += e == PresetSwitch::Event::Down ? 'D' : (e == PresetSwitch::Event::Tap ? 'T' : 'H');
        }
        return seen;
    };
    run(false, 0, 100);
    run(true, 100, 180);
    run(false, 180, 900);
    CHECK(collect() == "DT" && lastAt == 180, "a quick tap while the main loop is busy is kept, with its time");
    run(true, 1000, 1700);
    run(false, 1700, 3000);
    CHECK(collect() == "DT", "a slow tap seen late is not taken for a hold");
    run(true, 3000, 3999);
    CHECK(collect() == "D" && sw.IsDown(), "not a hold yet");
    run(true, 3999, 6000);
    run(false, 6000, 6100);
    CHECK(collect() == "H" && lastAt == 4000 && !sw.IsDown(), "one hold at 1 s, and no tap after it");
    for (uint32_t i = 0; i < 3; i++) {
        run(true, 7000 + i * 200, 7100 + i * 200);
        run(false, 7100 + i * 200, 7200 + i * 200);
    }
    CHECK(collect() == "DTDTDT", "every tap counts");
}

int main(int argc, char **argv) {
    g_out = argc > 1 ? argv[1] : nullptr;
    TestText();
    TestSwitch();
    using namespace preset_store;
    static daisy::QSPIHandle flash;
    SlotBoard board;
    BaseEffectModule *fx[5] = {&s_fx[0], &s_fx[1], &s_fx[2], &s_fx[3], &s_fx[4]};
    board.Init(48000, false, fx, 0b00010);
    preset_store::Init(&flash);
    CHECK(Count() == 0, "an erased chip has no presets");

    PedalView view;
    view.OpenPresets(board, -1);
    Shot("empty");
    CHECK(view.PresetsHitAt(900, 30) == PedalView::kPresetSaveNew && view.PresetsHitAt(1200, 30) == PedalView::kPresetBack, "top buttons");
    CHECK(view.PresetsHitAt(100, 100) == PedalView::kPresetNone, "nothing to load yet");
    view.ClosePresets(board, -1);

    CHECK(Add(board, "CLEAN") == 0 && Add(board, "BIG SOLO") == 1 && Add(board, "WWWWWWWWWWWWWWWWWWWW") == 2, "presets are added in order");
    view.OpenPresets(board, 1);
    Shot("list");
    CHECK(view.PresetsHitAt(100, 100) == 0 && view.PresetsHitAt(500, 100) == 1, "tap a tile: load it");
    CHECK(view.PresetsHitAt(380, 100) == PedalView::kPresetEdit && view.PresetsHitAt(800, 100) == PedalView::kPresetEdit + 1, "EDIT buttons");
    CHECK(view.PresetsHitAt(680, 30) == PedalView::kPresetNone, "no page button with one page");
    view.EditPreset(0);
    Shot("edit");
    CHECK(view.PresetsHitAt(200, 200) == PedalView::kPresetRename && view.PresetsHitAt(640, 200) == PedalView::kPresetReplace &&
              view.PresetsHitAt(1100, 200) == PedalView::kPresetDelete && view.PresetsHitAt(1200, 30) == PedalView::kPresetBack,
          "edit page buttons");
    CHECK(!view.ConfirmPresetAction(PedalView::kPresetDelete), "the first tap only asks");
    Shot("confirm");
    CHECK(!view.ConfirmPresetAction(PedalView::kPresetReplace), "a different button asks again");
    CHECK(view.ConfirmPresetAction(PedalView::kPresetReplace), "the second tap does it");
    view.OpenKeyboard("");
    Shot("keyboard");
    view.EditPreset(-1);
    CHECK(!view.KeyboardOpen(), "going back to the list closes the keyboard");

    board.ToggleSlot(0);
    float l, r;
    for (int i = 0; i < 48000; i++) {
        board.Process(0, 0, l, r);
    }
    CHECK(Replace(0, board) && Get(0)->enabledMask == 0b00011 && !strcmp(Get(0)->name, "CLEAN"), "replace takes the board, keeps the name");
    CHECK(Get(1)->enabledMask == 0b00010, "the others are untouched");
    CHECK(Rename(0, "FUNK") && !strcmp(Get(0)->name, "FUNK") && Get(0)->enabledMask == 0b00011, "rename keeps the rest");
    CHECK(Delete(1) && Count() == 2 && !strcmp(Get(0)->name, "FUNK") && Get(1)->name[0] == 'W', "delete closes up the list");
    preset_store::Init(&flash);
    CHECK(Count() == 2 && Get(1)->name[0] == 'W', "and is remembered after a restart");
    CHECK(Add(board, "NEW") == 2, "a new one comes last");
    while (Add(board, "MORE") >= 0) {
    }
    CHECK(Count() == kMaxPresets, "every place gets used, gaps too");
    CHECK(Add(board, "X") == -1 && !Delete(-1) && !Rename(64, "X") && Get(64) == nullptr, "full, and out of range");
    view.ClosePresets(board, -1);
    view.OpenPresets(board, 13);
    Shot("page2");
    CHECK(view.PresetsHitAt(100, 100) == 12, "opens on the loaded preset's page");
    CHECK(view.PresetsHitAt(680, 30) == PedalView::kPresetNextPage && view.PresetsHitAt(900, 30) == PedalView::kPresetNone, "page button; no save when full");
    for (int i = 0; i < 4; i++) {
        view.NextPresetPage();
    }
    CHECK(view.PresetsHitAt(100, 100) == 60 && view.PresetsHitAt(900, 200) == PedalView::kPresetNone, "last page is part full");
    TestSets(view, board, flash);
    CHECK(screen::s_outside == 0, "nothing is drawn off the screen");
    if (g_failures == 0) {
        std::printf("All preset tests passed\n");
    }
    return g_failures != 0;
}
