#include "petcore/Sounds.h"

#include <cstdio>

namespace petcore {

bool SoundBank::play(const char* name, SoundChannel channel, float pitch, bool interrupt,
                     int fallbackHz, int fallbackMs) {
  char key[32];
  std::snprintf(key, sizeof key, "snd/%s", name);
  SoundClip clip;
  if (channel == kChVoice) pitch *= voicePitch_;
  if (pack_ && pack_->findSound(key, clip)) {
    sound_.play(clip.pcm, clip.samples, static_cast<int>(static_cast<float>(clip.sampleRate) * pitch),
                channel, interrupt);
    return true;
  }
  if (fallbackHz > 0) sound_.tone(fallbackHz, fallbackMs);
  return false;
}

}  // namespace petcore
