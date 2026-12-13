#pragma once
// Sound effects by name, from the asset pack ("snd/<name>"). Each event plays on its own
// mixer channel, so a stream of stroke blips never cuts off a crack or the fanfare.
// Pitch is changed by playing faster or slower (raising the sample rate), as the design says
// for baby/teen voices, so no pitched copies are stored.

#include "petcore/Platform.h"
#include "petcore/Sprites.h"

namespace petcore {

enum SoundChannel : int {
  kChStroke = 0,   // the stroke purr: each stroke queues the next, so rubbing keeps it going
  kChEffect = 1,   // cracks, topples, pops
  kChAmbient = 2,  // heartbeat, shiver
  kChChime = 3,    // sparkles layered on effects
  kChVoice = 4,    // the pet's voice
};

class SoundBank {
 public:
  SoundBank(const SpritePack* pack, Sound& sound) : pack_(pack), sound_(sound) {}

  // Play "snd/<name>" at `pitch` (1 = as recorded). Without the clip (no pack yet), fall back
  // to a beep if one is given. Returns true if the clip played.
  bool play(const char* name, SoundChannel channel, float pitch = 1.0f, bool interrupt = false,
            int fallbackHz = 0, int fallbackMs = 0);
  // The voice channel's pitch for the pet's growth stage (Tuning.h, kBabyVoicePitch...): every
  // kChVoice clip plays this much faster on top of its own pitch.
  void setVoicePitch(float pitch) { voicePitch_ = pitch; }

 private:
  const SpritePack* pack_;
  Sound& sound_;
  float voicePitch_ = 1.0f;
};

}  // namespace petcore
