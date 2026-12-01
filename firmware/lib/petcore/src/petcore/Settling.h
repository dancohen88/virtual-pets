#pragma once
// Settling the pet in bed (docs/design.md, "Sleep (slice 4)"): B -> Sleep puts it in its bed;
// rocking the device gently makes its eyes droop until it drifts off. Stop rocking and it slowly
// perks up again. A pet that isn't tired puts up with a little rocking, then wriggles back out;
// so does any pet that's shaken, or left in bed without being rocked.
//
// Rocking is told apart from holding still, hand tremor and rattling the device by counting
// swings of the sideways lean (leanDegrees): a reversal past a hysteresis, of a decent size and
// at a cradle's pace. Pure logic: the caller feeds the lean and the shake flag every frame.

#include "petcore/Tuning.h"

namespace petcore {

class Settling {
 public:
  enum class Outcome { None, FellAsleep, WriggledOut };

  // Into bed. `tired`: it can settle (Simulation::readyForBed); otherwise it wriggles out.
  void start(bool tired);
  void cancel() { *this = Settling(); }  // out of bed at once (another action took over)

  // One frame while in bed. Returns how it ended, on the frame it did.
  Outcome update(float dt, float leanDeg, bool shake);

  bool active() const { return active_; }
  // Rocking: a good swing lately, and the next one due (it stops counting soon after the hand
  // does, at the pace it was rocking).
  bool rocking() const { return active_ && swings_ > 0 && sinceTurnS_ <= lastSwingS_ * 1.3f + 0.15f; }
  float droop() const { return droop_; }  // 0 eyes open .. 1 asleep

 private:
  void swing(float degrees, float seconds);

  bool active_ = false;
  bool tired_ = false;
  float droop_ = 0.0f;
  float idleS_ = 0.0f;       // seconds in bed without rocking
  // Swing tracking on the smoothed lean.
  bool primed_ = false;      // the smoothing has a first reading
  float lean_ = 0.0f;
  int dir_ = 0;              // +1 leaning further right, -1 left, 0 not moving yet
  float turn_ = 0.0f;        // the lean at the last reversal (where this swing began)
  float extreme_ = 0.0f;     // the furthest this swing has gone
  float sinceTurnS_ = 0.0f;
  int swings_ = 0;           // good swings in a row
  float lastSwingS_ = 0.0f;  // how long the last good swing took
};

}  // namespace petcore
