#pragma once
// The fixed core traits that differ between the two pets (docs/design.md, "Personality").
// The art pack is what makes a device one pet or the other, so the entry points pick the
// traits by the same pet name the pack was built for; the rest of the game code never asks
// which pet it is, only how this one behaves.

#include <cstring>

#include "petcore/Tuning.h"

namespace petcore {

struct PetTraits {
  tuning::EatStyle eating;
  tuning::StrokeStyle stroking;
  tuning::SleepStyle sleeping;
  tuning::BathStyle bathing;
  int favouriteTreat;  // the shop treat it secretly loves (Shop.h slot): twice the happiness
  tuning::FetchStyle fetching;
  tuning::GrowStyle growing;
  tuning::SickLook sick;  // its unwell colour on every pose
};

constexpr PetTraits kSausageDogTraits{tuning::kSausageDogEating, tuning::kSausageDogStroking,
                                      tuning::kSausageDogSleeping, tuning::kSausageDogBathing,
                                      0 /* cheese cube */, tuning::kSausageDogFetching,
                                      tuning::kSausageDogGrowing, tuning::kSausageDogSick};
constexpr PetTraits kHuskyTraits{tuning::kHuskyEating, tuning::kHuskyStroking, tuning::kHuskySleeping,
                                 tuning::kHuskyBathing, 1 /* chicken jerky */,
                                 tuning::kHuskyFetching, tuning::kHuskyGrowing,
                                 tuning::kHuskySick};

// "sausage_dog" or "husky", as in art/pack/packs.json. Anything else: the sausage dog, which is
// also the builds' default pet.
inline const PetTraits& petTraits(const char* petName) {
  if (petName && std::strcmp(petName, "husky") == 0) return kHuskyTraits;
  return kSausageDogTraits;
}

}  // namespace petcore
