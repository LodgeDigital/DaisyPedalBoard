#include "effect_menu.h"
#include <string.h>

#include "../Effect-Modules/autopan_module.h"
#include "../Effect-Modules/boost_module.h"
#include "../Effect-Modules/chopper_module.h"
#include "../Effect-Modules/chorus_module.h"
#include "../Effect-Modules/compressor_module.h"
#include "../Effect-Modules/crusher_module.h"
#include "../Effect-Modules/delay_module.h"
#include "../Effect-Modules/distortion_module.h"
#include "../Effect-Modules/dual_echo_module.h"
#include "../Effect-Modules/flanger_module.h"
#include "../Effect-Modules/geq_module.h"
#include "../Effect-Modules/granulardelay_module.h"
#include "../Effect-Modules/harmonic_tremolo_module.h"
#include "../Effect-Modules/metal_module.h"
#include "../Effect-Modules/modulated_tremolo_module.h"
#include "../Effect-Modules/multi_delay_module.h"
#include "../Effect-Modules/noise_gate_module.h"
#include "../Effect-Modules/overdrive_module.h"
#include "../Effect-Modules/peq_module.h"
#include "../Effect-Modules/phaser_module.h"
#include "../Effect-Modules/pitch_shifter_module.h"
#include "../Effect-Modules/reverb_module.h"
#include "../Effect-Modules/tape_delay_module.h"
#include "../Effect-Modules/wah_module.h"

namespace bkshepherd {
namespace effect_menu {

namespace {

struct Entry {
    const char *group;
    BaseEffectModule *effect;
};

constexpr int kMaxEntries = 40;
Entry s_entries[kMaxEntries];
int s_count = 0;

void Add(const char *group, BaseEffectModule *effect) {
    if (s_count < kMaxEntries) {
        s_entries[s_count++] = {group, effect};
    }
}

} // namespace

void Init(float sampleRate) {
    if (s_count > 0) {
        return;
    }
    // Drive
    Add("Drive", new BoostModule());
    Add("Drive", new OverdriveModule());
    Add("Drive", new DistortionModule());
    Add("Drive", new MetalModule());
    Add("Drive", new CrusherModule());
    // Dynamics and tone
    Add("Tone", new CompressorModule());
    Add("Tone", new NoiseGateModule());
    Add("Tone", new GraphicEQModule());
    Add("Tone", new ParametricEQModule());
    Add("Tone", new WahModule());
    // Modulation
    Add("Modulation", new ChorusModule());
    Add("Modulation", new PhaserModule());
    Add("Modulation", new FlangerModule());
    Add("Modulation", new ModulatedTremoloModule());
    Add("Modulation", new HarmonicTremoloModule());
    Add("Modulation", new AutoPanModule());
    Add("Modulation", new ChopperModule());
    // Time
    Add("Time", new DelayModule());
    Add("Time", new MultiDelayModule());
    Add("Time", new TapeDelayModule());
    Add("Time", new DualEchoModule());
    Add("Time", new GranularDelayModule());
    Add("Time", new ReverbModule());
    // Pitch
    Add("Pitch", new PitchShifterModule());

    for (int i = 0; i < s_count; i++) {
        s_entries[i].effect->Init(sampleRate);
    }
}

int Count() { return s_count; }

BaseEffectModule *Get(int index) { return (index >= 0 && index < s_count) ? s_entries[index].effect : nullptr; }

const char *Group(int index) { return (index >= 0 && index < s_count) ? s_entries[index].group : ""; }

int IndexOf(const BaseEffectModule *effect) {
    for (int i = 0; i < s_count; i++) {
        if (s_entries[i].effect == effect) {
            return i;
        }
    }
    return -1;
}

BaseEffectModule *Find(const char *name) {
    for (int i = 0; i < s_count; i++) {
        if (strcmp(s_entries[i].effect->GetName(), name) == 0) {
            return s_entries[i].effect;
        }
    }
    return nullptr;
}

// CloudSeed, SciFi, SpctDelay and PolyOctave were taken out of the menu on 2026-12-21 (too heavy on
// CPU), and IR (a cab sim, not wanted through a real amp), so no
// menu effect needs to run on its own any more. Kept so one can be added back here.
bool IsStandalone(const BaseEffectModule *effect) { (void)effect; return false; }

// The echoes and the reverb. Not GranDelay: it plays from a stretch it has recorded, and with that held
// it would never stop.
bool RingsOut(const BaseEffectModule *effect) {
    const int i = IndexOf(effect);
    return i >= 0 && strcmp(s_entries[i].group, "Time") == 0 && effect != Find("GranDelay");
}

bool UsesFootPedal(const BaseEffectModule *effect) { return effect != nullptr && effect == Find("Wah"); }

} // namespace effect_menu
} // namespace bkshepherd
