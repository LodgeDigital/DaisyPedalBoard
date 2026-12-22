#pragma once
#include <stdint.h>

namespace daisy {
class QSPIHandle;
}

namespace bkshepherd {

// Set lists: named running orders of presets for a gig. The same preset can come up more than
// once. Songs refer to a preset by its lasting id (preset_store::IdOf), so renaming or replacing a
// preset shows up in every set list. Kept in their own part of the flash chip, like the presets.
// This also remembers which set list is running and which song it is on; editing keeps its place.
// Main loop only.
namespace set_store {

constexpr int kMaxSets = 12;
constexpr int kMaxSongs = 40;
constexpr int kNameLength = 20;

struct SetList {
    uint32_t magic, format;
    char name[kNameLength + 4];
    uint8_t count;
    uint8_t song[kMaxSongs]; // preset ids, in playing order
};

/** Call once at start-up, after preset_store::Init. */
void Init(daisy::QSPIHandle *flash);

int Count();
const SetList *Get(int index);
/** Index in preset_store of a song's preset, or -1. */
int PresetOf(int set, int song);

/** A new, empty set list. Returns its index, or -1 if there is no room. */
int Add(const char *name);
bool Rename(int set, const char *name);
bool Delete(int set);

/** Put a preset (preset_store index) into the set so that it becomes song `at` (0..count). */
bool InsertSong(int set, int at, int preset);
bool RemoveSong(int set, int song);
/** Swap a song with the one before (-1) or after (+1) it. */
bool MoveSong(int set, int song, int direction);
/** Take a preset out of every set list. Call before deleting the preset. */
void DropPreset(int preset);

/** Run a set list from its first song. False if it has no songs. */
bool Start(int set);
void Stop();
/** The set list running, or -1. */
int Running();
/** The song it is on (0..count-1). */
int Song();
void SetSong(int song);

} // namespace set_store
} // namespace bkshepherd
