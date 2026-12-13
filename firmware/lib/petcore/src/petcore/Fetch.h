#pragma once
// What the pet does about a thrown ball (docs/design.md, "The free ball and fetch"): watches it,
// runs after it (across the room, or out of it), picks it up, brings it back to its spot and
// drops it in front of you, in character (FetchStyle): the husky overshoots and skids, the
// sausage dog sometimes snatches it back as you reach for it. After kFetchesBeforePuffed in a row
// it's played out for a while (it flops down panting, and flops again if you throw it meanwhile); a
// pet that isn't up to it (sick, sulking, worn out) just watches the ball go and sighs.
//
// It moves the pet as an offset from its usual spot and a facing; the scene draws the pose there
// (travelling poses are drawn facing right and mirrored to go left). Real seconds, like the
// views: nothing here is game time, and the Simulation only hears about a ball brought back.

#include <cstdint>

#include "petcore/Ball.h"
#include "petcore/Tuning.h"

namespace petcore {

// The pet's shape for fetching, from its art: offsets from its anchor (its feet), facing right.
struct FetchBody {
  float homeX = 160.0f, homeY = 206.0f;  // the anchor at its usual spot
  float grabX = 80.0f, grabY = -20.0f;   // the ball's middle as it bites (the art's "@grab")
  float dropX = 70.0f, dropY = -40.0f;   // ...as it lets go (the art's "@drop")
  float halfWidth = 110.0f;              // the art's furthest reach either side of the anchor
  float grabS = tuning::kFetchGrabS;     // the pick-up and the drop take this long (the art's own length)
  float dropS = tuning::kFetchDropS;
  float releaseS = tuning::kFetchDropS;  // ...the ball leaving its jaws this far into the drop
  float snatchS = 0.0f;                  // the sausage dog's snatch (the drop backwards) before it trots
  float snatchTakeS = 0.0f;              // ...the ball back in its jaws this far in
};

enum class FetchPose { Idle, Ready, Watch, Run, Carry, Grab, Drop, Skid, Again, Puffed, Sigh, Snatch };

class Fetch {
 public:
  enum Event : uint16_t {
    kPickedUp = 1,     // the ball's in its mouth (in the room, or after a snatch)
    kBroughtBack = 2,  // dropped in front of you: one fetch (Simulation::fetched)
    kWentOut = 4,      // ran out of the room after it
    kAwayLanded = 8,   // out of sight: the ball lands...
    kAwayGrabbed = 16, // ...and is picked up
    kCameBack = 32,    // back in, carrying it
    kSkid = 64,
    kAgain = 128,      // the husky asks for another
    kSnatched = 256,   // the sausage dog: "Mine!"
    kSighed = 512,     // won't fetch
    kPuffed = 1024,    // played out: flops down
  };

  Fetch(const tuning::FetchStyle& style, const FetchBody& body) : style_(style), body_(body) {}

  // Is it up for a game? (The Simulation's say, and not played out.) The ball may only leave
  // the room when it is (Ball::setCanLeave).
  bool willing(bool simSaysYes) const { return simSaysYes && puffedS_ <= 0.0f; }
  // The player just threw the ball: go after it, or (not willing) watch it and sigh, saying
  // "Too tired" if that's why (`tired`: Simulation::tooTiredToFetch).
  void thrown(bool willing, bool tired = false);
  // The ball is under the player's finger (it waits, ready), or not. Picked up while it asks
  // again or sighs, it stops and waits for the throw.
  void setHeld(bool held);
  // The sausage dog's tease: it's waiting for you to reach for the ball, to snatch it first.
  bool teasing() const { return state_ == State::Tease; }
  void snatch(Ball& ball);
  void update(float dt, Ball& ball);
  uint16_t takeEvents() {
    const uint16_t e = events_;
    events_ = 0;
    return e;
  }

  // Free: nothing under way, so the panel, stroking and other care may have the hands.
  bool free() const { return state_ == State::Idle || state_ == State::Tease; }
  // The ball may be picked up: it isn't going for the ball (chasing, carrying or dropping it).
  // Wider than free(): the ball can be taken while it asks again, sighs, lies played out or
  // trots home, so a reach for it is never ignored.
  bool mayPickUp() const {
    return free() || state_ == State::Again || state_ == State::Sigh || state_ == State::Puffed ||
           state_ == State::Home;
  }
  // Back on its spot at once (another scene needs it there: a meal, the bath, bed).
  void reset();
  bool away() const { return state_ == State::Away; }  // out of the room: draw no pet
  FetchPose pose() const;
  float poseS() const { return t_; }  // seconds into the pose (for poses played once)
  float offsetX() const { return dx_; }
  int facing() const { return face_; }  // 1 right (as drawn), -1 mirrored
  const char* saying() const { return sayS_ > 0.0f ? say_ : nullptr; }
  bool puffed() const { return puffedS_ > 0.0f; }
  int inARow() const { return inARow_; }
  // Where its mouth is now, for the ball it carries (drawn there when the art has no carry loop).
  float mouthX() const;
  float mouthY() const { return body_.homeY + body_.dropY; }

 private:
  enum class State { Idle, Watch, Chase, Grab, Out, Away, Back, Skid, Drop, Again, Tease, Snatch, Trot, Sigh, Puffed, Home };
  void go(State s);
  bool runTo(float target, float speed, float dt);
  void bringBack();
  void arrive();
  void release(Ball& ball);  // the ball leaves its jaws
  void dropped();            // the drop's over: what next
  void say(const char* s, float holdS = tuning::kFetchSayS) {
    say_ = s;
    sayS_ = holdS;
  }
  float offscreenDx(int side) const;

  tuning::FetchStyle style_;
  FetchBody body_;
  State state_ = State::Idle;
  float t_ = 0.0f;          // seconds in this state
  float dx_ = 0.0f;         // offset from its usual spot
  int face_ = 1;
  float target_ = 0.0f;     // where it's running to (an offset)
  bool overshooting_ = false;
  bool snatchDrop_ = false; // the drop after a snatch: not a fetch
  bool released_ = false;   // this drop's ball has left its jaws
  int side_ = 0;            // which way the ball went out
  bool held_ = false;
  bool awayLanded_ = false, awayGrabbed_ = false;
  int fetches_ = 0;         // balls brought back, for the tease (every n-th)
  int inARow_ = 0;
  float sinceFetchS_ = 1e9f;
  float puffedS_ = 0.0f;
  const char* say_ = nullptr;
  float sayS_ = 0.0f;
  uint16_t events_ = 0;
};

}  // namespace petcore
