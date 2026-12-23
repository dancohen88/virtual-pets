#pragma once
// Preview recorder: RECORD=<dir> pio run -e sim -t exec   (add RECORD_ALL=1 to keep every
// frame, e.g. to make a video: ffmpeg -framerate 30 -pattern_type glob -i '<dir>/*.png' ...)
// Plays a scripted tour of the egg's reactions straight into EggView (no game clock, so every
// run gives identical frames) and saves selected frames as true-size 320x240 PNGs. Used to
// review art and juice without hardware, and to make field-guide images.
// REGIONS=1 renders through dirty regions as the device does (only what changed is redrawn),
// so the PNGs show what the Core2's screen would: compare with a normal run to catch region bugs.

#include <M5Unified.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../m5/M5Platform.h"
#include "petcore/BabyView.h"
#include "petcore/Dirty.h"
#include "petcore/EggGuide.h"
#include "petcore/HatchPoof.h"
#include "petcore/EggView.h"
#include "petcore/TreatTin.h"
#include "petcore/BathScene.h"
#include "petcore/CarePanel.h"
#include "petcore/Credits.h"
#include "petcore/FeedScene.h"
#include "petcore/FetchScene.h"
#include "petcore/NeedsView.h"
#include "petcore/SickGuide.h"
#include "petcore/ParentMenu.h"
#include "petcore/SleepScene.h"
#include "petcore/GrowUp.h"
#include "petcore/StickerMoment.h"
#include "petcore/StrokeScene.h"
#include "petcore/HomeView.h"
#include "petcore/MoreScreens.h"
#include "petcore/TimeUtil.h"
#include "petcore/Weather.h"

class SilentSound : public petcore::Sound {
 public:
  void tone(int, int) override {}
  void play(const int16_t*, size_t, int, int, bool) override {}
};

class Recorder {
 public:
  Recorder(M5CanvasDisplay& display, petcore::ImageCache& images, std::string dir,
           const petcore::PetTraits& traits)
      : display_(display), images_(images), dir_(std::move(dir)), traits_(traits) {}

  // Each frame ends as the App's do: the image cache trims between frames, so a run with a small
  // IMAGE_BUDGET drops and re-decodes pictures all through the tour.
  void endFrame() {
    display_.endFrame();
    images_.trim();
  }

  void run() {
    std::string cmd = "mkdir -p '" + dir_ + "'";
    if (std::system(cmd.c_str()) != 0) return;
    using petcore::Weather;
    // The home follows a scripted clock: a clear winter day first, then other days and nights.
    const int64_t clearDay = dayWith(Weather::Clear), rainDay = dayWith(Weather::Rain),
                  snowDay = dayWith(Weather::Snow);
    const int64_t noon = 12 * petcore::timeutil::kMsPerHour, night = 21 * petcore::timeutil::kMsPerHour;
    int64_t now = clearDay + noon;
    petcore::HomeView home(display_, images_);
    home_ = &home;
    petcore::SoundBank sfx(images_.pack(), sound_);
    petcore::EggView view(display_, sfx, images_, home);
    petcore::EggState s;
    const int floor = view.floorY();

    // Each beat: (name, frames, setup per frame). Frames listed in `keep` are saved.
    auto beat = [&](const char* name, int frames, auto&& each, std::initializer_list<int> keep) {
      for (int f = 0; f < frames; ++f) {
        each(f);
        home.update(now, 1.0f / 30.0f);
        view.update(s, 1.0f / 30.0f);
        frame(view, s, name, f, keep);
      }
    };

    s.warmth = 85.0f;  // warm: heartbeat and rising hearts
    beat("warm_idle", 45, [&](int) {}, {0, 3, 7, 30});
    beat("stroke", 45, [&](int f) {  // a finger rubbing side to side over the egg
      if (f % 5 == 0) view.stroked(150 + (f % 10 == 0 ? -12 : 12), floor - 70, s);
    }, {6, 12, 20, 36});
    beat("lean", 50, [&](int f) { s.leanDeg = 28.0f * static_cast<float>(f) / 49.0f; }, {20, 40, 46, 49});
    s.toppled = true;
    s.toppleSide = 1;
    beat("topple", 45, [&](int) {}, {1, 4, 8, 14, 22, 44});
    s.toppled = false;
    s.leanDeg = 0.0f;
    beat("righted", 35, [&](int) {}, {3, 8, 14, 34});
    // And the other way: lean left until it falls left.
    beat("lean_left", 40, [&](int f) { s.leanDeg = -28.0f * static_cast<float>(f) / 39.0f; }, {39});
    s.toppled = true;
    s.toppleSide = -1;
    beat("topple_left", 45, [&](int) {}, {4, 8, 14, 22, 44});
    s.toppled = false;
    s.toppleSide = 0;
    s.leanDeg = 0.0f;
    beat("righted_left", 35, [&](int) {}, {3, 8, 14, 34});
    s.wobbleUntilMs = 1;  // a shake: dizzy
    beat("dizzy", 50, [&](int) {}, {4, 14, 26});
    for (float w : {40.0f, 22.0f, 6.0f}) {  // cooling: frost creeps in, shivering
      s.warmth = w;
      char name[24];
      std::snprintf(name, sizeof name, "cold_%02d", static_cast<int>(w));
      beat(name, 10, [&](int) {}, {9});
    }
    s.warmth = 85.0f;
    // The home through the day: rain by day, snow by night, a clear night.
    now = rainDay + noon;
    beat("day_rain", 60, [&](int) {}, {30, 59});
    now = snowDay + night;
    beat("night_snow", 60, [&](int) {}, {30, 59});
    now = rainDay + night;
    beat("night_rain", 45, [&](int) {}, {44});
    now = clearDay + night;
    beat("night_clear", 30, [&](int) {}, {29});
    now = clearDay + noon;
    for (int c = 1; c <= 3; ++c) {
      s.cracks = c;
      char name[16];
      std::snprintf(name, sizeof name, "crack%d", c);
      beat(name, 30, [&](int) {}, {0, 3, 6, 10, 29});
    }
    for (int f = 0; !view.hatchDone(); ++f) {
      home.update(now, 1.0f / 30.0f);
      view.updateHatch(1.0f / 30.0f);
      draw(home, view, nullptr, [&] { view.renderHatch(); });
      if (all_ || f % 6 == 0 || f == 53 || f == 57) save("hatch", f);
    }
    // The egg's guide (EggGuide.h, #41) over a fresh egg of its own, so the egg beats above keep
    // their frames: the welcome card, the demonstration after its tap, the cold and toppled
    // hints, and on hatch day "Stay with me!" when it's left alone (nothing announces the crack).
    {
      constexpr float dt = 1.0f / 30.0f;
      petcore::EggView egg(display_, sfx, images_, home);
      petcore::EggGuide guide(display_, home);
      petcore::EggState es;
      auto guideBeat = [&](const char* name, int frames, petcore::EggPhase phase, bool handled, auto keep) {
        for (int f = 0; f < frames; ++f) {
          home.update(now, dt);
          egg.update(es, dt);
          guide.update(dt, es, phase, handled, {egg.eggX(), egg.eggCentreY(), egg.eggTopY()});
          const bool redraw = guide.takeRedraw();
          auto render = [&] {
            egg.render(es);
            guide.render();
          };
          if (!regions_) {
            display_.beginFrame(kBg);
            render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0 || redraw) dirty_.addFull();
            home.addDirty(dirty_);
            egg.addDirty(&es, dirty_);
            guide.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, render);
          }
          if (all_ || keep(f)) save(name, f);
        }
      };
      using petcore::EggPhase;
      guide.woke(es, EggPhase::Incubating);  // a new egg: no screen-on time yet
      guideBeat("welcome_card", 45, EggPhase::Incubating, true, [](int f) { return f == 2 || f == 14 || f == 44; });
      guide.dismiss();
      guideBeat("welcome_demo", 246, EggPhase::Incubating, true, [](int f) { return f % 10 == 0; });
      es.warmth = 30.0f;  // cold: frost, and the egg asks
      guideBeat("hint_cold", 200, EggPhase::Incubating, true, [](int f) { return f >= 80 && f % 10 == 0; });
      es.warmth = 85.0f;
      es.toppled = true;
      es.toppleSide = 1;
      guideBeat("hint_topple", 200, EggPhase::Incubating, true, [](int f) { return f >= 80 && f % 10 == 0; });
      es.toppled = false;
      es.toppleSide = 0;
      guideBeat("hint_righted", 40, EggPhase::Incubating, true, [](int f) { return f == 39; });
      es.cracks = 1;
      guideBeat("cracked_quiet", 60, EggPhase::Cracked, true, [](int f) { return f == 59; });
      es.screenOnMs = petcore::tuning::kWelcomeScreenOnMs;  // long past the welcome by hatch day
      guide.woke(es, EggPhase::HatchDay);
      guideBeat("hatch_day", 200, EggPhase::HatchDay, false, [](int f) { return f >= 80 && f % 10 == 0; });
    }
    // The baby's idle loop in its nest (breathing, ears, tail), blinking now and then; by day,
    // then asleep at night (eyes shut, slower breaths).
    petcore::BabyView baby(display_, images_, home);
    // The room's text as the App draws it (App::renderBabyHud): the clock pill, or a scene's hint
    // pill in its place, and the button bar. `shown` is what the last frame drew, to redraw on change.
    auto drawHud = [&](const petcore::Hint& h) {
      if (!h.text) petcore::drawClockPill(display_, 12 * 60);
      petcore::drawHint(display_, h);
    };
    auto hudDirty = [&](const petcore::Hint& h, petcore::Hint& shown) {
      if (h.text != shown.text) dirty_.add({0, 0, display_.width(), 32});
      if (h.key != shown.key || h.keyWord != shown.keyWord) {
        dirty_.add(petcore::hintBarRect(shown, display_.width()));
        dirty_.add(petcore::hintBarRect(h, display_.width()));
      }
      shown = h;
    };
    auto babyBeat = [&](const char* name, int frames, bool asleep, auto keep) {
      for (int f = 0; f < frames; ++f) {
        home.update(now, 1.0f / 30.0f);
        baby.update(1.0f / 30.0f, asleep);
        if (!regions_) {
          display_.beginFrame(kBg);
          baby.render();
          drawHud({});
          endFrame();
        } else {
          dirty_.clear();
          if (f == 0) dirty_.addFull();  // a new scene
          home.addDirty(dirty_);
          baby.addDirty(dirty_);
          petcore::drawDirty(display_, dirty_, kBg, [&] {
            baby.render();
            drawHud({});
          });
        }
        if (all_ || keep(f)) save(name, f);
      }
    };
    {  // The hatch's ending (HatchPoof, #44): the puff over the swap, the puppy dropping out of it.
      petcore::HatchPoof poof(display_, sfx);
      poof.start(home.homeX(), static_cast<float>(home.floorY()), view.shellColour());
      baby.dropIn();
      for (int f = 0; f < 30; ++f) {
        home.update(now, 1.0f / 30.0f);
        baby.update(1.0f / 30.0f, false);
        poof.update(1.0f / 30.0f);
        auto draw = [&] {
          baby.render();
          poof.render();
          drawHud({});
        };
        if (!regions_) {
          display_.beginFrame(kBg);
          draw();
          endFrame();
        } else {
          dirty_.clear();
          if (f == 0) dirty_.addFull();  // a new scene: from the egg to the puppy's room
          home.addDirty(dirty_);
          baby.addDirty(dirty_);
          poof.addDirty(dirty_);
          petcore::drawDirty(display_, dirty_, kBg, draw);
        }
        if (all_ || f % 2 == 0) save("hatch_poof", f);
      }
      baby.place();  // the idle beat starts afresh
    }
    babyBeat("baby_idle", 96, false, [](int f) { return f % 4 == 0 || (f >= 44 && f <= 50); });
    now = clearDay + night;
    baby.place();  // a new scene: already in bed, no hop
    babyBeat("baby_asleep", 32, true, [](int f) { return f % 8 == 0; });

    constexpr float kDt = 1.0f / 30.0f;
    // One FeedScene and one FetchScene for the whole tour, as the App keeps one of each: when the
    // pet grows, the teen's tour refits them to its new art first (App::syncGrowth).
    petcore::FeedScene feed(display_, images_, home, baby, sfx, traits_);
    petcore::FetchScene fetch(display_, images_, home, baby, sfx, traits_);
    // The care tour (meals and treats, stroking, sleep, the bath, needs, the care panel and the
    // moods), played by the baby here and by the teen after growing up (#40). Each run makes its
    // own throwaway Simulations, so both start from the same state.
    auto careTour = [&] {
      // Meals and treats (Stage 5), by day, played through the same FeedScene as the App with
      // scripted touches. A throwaway Simulation takes the food.
      now = clearDay + noon;
      petcore::Simulation sim(petcore::Schedule{}, now);
      baby.place();  // up and standing on the floor, no hop
      auto feedBeat = [&](const char* name, int maxFrames, auto&& touchAt, auto keep) {
        petcore::Hint shown;
        for (int f = 0; f < maxFrames && (f == 0 || feed.active()); ++f) {
          if (f > 0) feed.input(touchAt(f), kDt, sim);
          feed.update(kDt, sim);
          home.update(now, kDt);
          baby.update(kDt, false);
          if (!regions_) {
            display_.beginFrame(kBg);
            baby.render([&] { feed.renderBehind(); });
            feed.render();
            drawHud(feed.hint());
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            feed.addDirty(dirty_);
            hudDirty(feed.hint(), shown);
            petcore::drawDirty(display_, dirty_, kBg, [&] {
              baby.render([&] { feed.renderBehind(); });
              feed.render();
              drawHud(feed.hint());
            });
          }
          if (all_ || keep(f)) save(name, f);
        }
      };
      // A meal: the bowl slides in, waits, is tapped at frame 30, and the pet eats it all.
      feed.startMeal();
      const petcore::FeedView& fv = feed.view();
      feedBeat("meal", 400, [&](int f) {
        petcore::InputFrame in;
        if (f == 30) {
          in.tapped = true;
          in.tapX = static_cast<int>(fv.bowlX());
          in.tapY = home.floorY();
        }
        return in;
      }, [](int f) { return f % 6 == 0; });

      // Treats: pick the biscuit up at frame 8, flick it for 3 frames, let go. Each flick is aimed
      // by working the throw backwards: to arrive at (tx, ty) after `flight` seconds, it needs
      // this release speed (the flick's own 3 frames of travel included).
      auto flickAt = [&](float tx, float ty, float flight) {
        const float rx = fv.treatRestX(), ry = fv.treatRestY(), lead = 3.0f * kDt;
        const float vx = ((tx - rx) / flight) / (1.0f + lead / flight);
        const float vy = ((ty - ry) / flight - 0.5f * petcore::tuning::kTreatGravity * flight) /
                         (1.0f + lead / flight);
        return [=](int f) {
          petcore::InputFrame in;
          if (f >= 8 && f <= 11) {
            const float k = static_cast<float>(f - 8) * kDt;
            in.touching = true;
            in.touchX = static_cast<int>(rx + vx * k);
            in.touchY = static_cast<int>(ry + vy * k);
          }
          return in;
        };
      };
      const petcore::TossTarget t = fv.tossTarget();
      auto every3 = [](int f) { return f % 3 == 0; };
      feed.startTreat();
      feedBeat("treat_catch", 200, flickAt(t.mouthX, t.mouthY, 0.35f), every3);
      feed.startTreat();
      feedBeat("treat_bonk", 200, flickAt(t.headX, t.headY, 0.8f), every3);
      feed.startTreat();  // a feeble flick: short of the pet, onto the floor, then gobbled
      feedBeat("treat_floor", 200, flickAt(fv.treatRestX() + 40.0f, fv.treatRestY() - 30.0f, 0.5f), every3);
      feed.startTreat();  // a wild miss ahead, across the room: it trots over, bites it up, trots home
      feedBeat("treat_wide", 240, flickAt(300.0f, fv.treatRestY() - 40.0f, 0.5f), every3);
      feed.startTreat();  // a low one behind it, under its head: it turns round to go for it
      feedBeat("treat_behind", 240, flickAt(20.0f, fv.treatRestY() - 10.0f, 0.45f), every3);

      // Bought treats (TreatTin.h, #21): the tin opens over the dimmed room (biscuits and three
      // treats), the selection moves along; then a bought treat caught ("Mmm!"), and the pet's
      // secret favourite (its bark, "Yum yum!" and its excited wiggle).
      {
        petcore::TreatTin tin(display_, home, sfx);
        const int tinTreats[petcore::kShopTreatCount] = {2, 1, 1};
        tin.open(3, tinTreats);
        auto tinBeat = [&](const char* name, const char* keys) {
          const int n = static_cast<int>(std::strlen(keys));
          for (int f = 0; f < n; ++f) {
            petcore::InputFrame in;
            in.a = keys[f] == 'A';
            in.c = keys[f] == 'C';
            tin.input(in);
            home.update(now, kDt);
            if (!regions_) {
              display_.beginFrame(kBg);
              baby.render([] {});
              tin.render();
              endFrame();
            } else {
              dirty_.clear();
              if (f == 0 || tin.takeRedraw()) dirty_.addFull();
              petcore::drawDirty(display_, dirty_, kBg, [&] {
                baby.render([] {});
                tin.render();
              });
            }
            if (all_ || f == n - 1) save(name, f);
          }
        };
        tinBeat("treat_tin", "..");
        tinBeat("treat_tin_cheese", "C.");
        tinBeat("treat_tin_back", "CCC.");
      }
      const int other = traits_.favouriteTreat == 0 ? 2 : 0;
      feed.startTreat(other);
      feedBeat("treat_bought", 200, flickAt(t.mouthX, t.mouthY, 0.35f), [](int f) { return f % 6 == 0; });
      feed.startTreat(traits_.favouriteTreat);
      feedBeat("treat_favourite", 200, flickAt(t.mouthX, t.mouthY, 0.35f), [](int f) { return f % 6 == 0; });

      // Stroking (Stage 5) through the same StrokeScene as the App: a finger rubbing side to side
      // on the head (a head pat), then on the body (it rolls over for a belly rub, and gets up
      // again once the finger lifts), then a boop.
      petcore::StrokeScene strokes(display_, home, baby, sfx, traits_);
      auto strokeBeat = [&](const char* name, int frames, auto&& touchAt, auto keep) {
        for (int f = 0; f < frames; ++f) {
          const petcore::InputFrame in = touchAt(f);
          strokes.input(in, kDt, sim, baby.hit(in.touchX, in.touchY), baby.hitHead(in.touchX, in.touchY));
          strokes.update(kDt);
          home.update(now, kDt);
          baby.update(kDt, false);
          if (!regions_) {
            display_.beginFrame(kBg);
            baby.render();
            strokes.render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            strokes.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, [&] {
              baby.render();
              strokes.render();
            });
          }
          if (all_ || keep(f)) save(name, f);
        }
      };
      // Rub side to side over 40 px around (x, y) at ~300 px/s for `rubFrames`, then lift.
      auto rubAt = [&](float x, float y, int rubFrames) {
        return [=](int f) {
          petcore::InputFrame in;
          if (f < rubFrames) {
            const int p = f % 8;
            in.touching = true;
            in.touchX = static_cast<int>(x - 20.0f + 10.0f * static_cast<float>(p < 4 ? p : 8 - p));
            in.touchY = static_cast<int>(y);
          }
          return in;
        };
      };
      const petcore::Rect& head = baby.headBox();
      const float headX = head.x + head.w * 0.5f, headY = head.y + head.h * 0.5f;
      // The middle of its back, clear of the head box (both pets face right).
      float bodyX = baby.anchorX(), bodyY = baby.anchorY() - baby.bounds().h * 0.3f;
      while (baby.hitHead(static_cast<int>(bodyX + 20.0f), static_cast<int>(bodyY)) && bodyX > 40.0f) bodyX -= 10.0f;
      strokeBeat("stroke_pat", 105, rubAt(headX, headY, 75), [](int f) { return f % 5 == 0; });
      strokeBeat("stroke_belly", 160, rubAt(bodyX, bodyY, 80), [](int f) { return f % 5 == 0; });
      strokeBeat("boop", 40, [&](int f) {
        petcore::InputFrame in;
        if (f == 3 || f == 4) {
          in.touching = true;
          in.touchX = static_cast<int>(bodyX);
          in.touchY = static_cast<int>(bodyY);
        }
        return in;
      }, [](int f) { return f % 3 == 0; });

      // Sleep (Stage 5) through the same SleepScene as the App, at night: B -> Sleep slides the bed
      // in as the pet hops into it, rocking droops its eyes until it drifts off, Zs drift up with
      // each snore, a tap makes it stir, and once it's dozing a tap gets it up: it hops out as the
      // bed slides away. A tired throwaway Simulation (six hours up) takes it.
      now = clearDay + night;
      petcore::Schedule holiday;
      holiday.holiday = true;  // no school hours slowing the drain: six hours up tires it
      petcore::Simulation tired(holiday, clearDay + noon);
      tired.advanceBy(6 * petcore::timeutil::kMsPerHour);
      if (!tired.readyForBed()) std::printf("Recorder: the sleep beats' pet isn't tired\n");
      petcore::SleepScene sleep(display_, home, baby, sfx, traits_);
      struct Touch {
        petcore::InputFrame in;
        petcore::MotionFrame motion;
      };
      auto sleepBeat = [&](const char* name, int frames, auto&& at, auto keep) {
        for (int f = 0; f < frames; ++f) {
          const Touch t = at(f);
          sleep.input(t.in, t.motion, tired, baby.hit(t.in.tapX, t.in.tapY));
          const bool asleep = tired.mode() == petcore::Mode::Asleep;
          sleep.update(kDt, asleep);
          home.update(now, kDt);
          baby.update(kDt, asleep);
          if (!regions_) {
            display_.beginFrame(kBg);
            baby.render();
            sleep.render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            sleep.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, [&] {
              baby.render();
              sleep.render();
            });
          }
          if (all_ || keep(f)) save(name, f);
        }
      };
      auto still = [](int) { return Touch{}; };
      // Rocked side to side, 20 degrees each way, once every 1.6 s.
      auto rocked = [](int f) {
        Touch t;
        const float lean = 0.349f * std::sin(6.2832f * static_cast<float>(f) / (30.0f * 1.6f));
        t.motion.gx = std::sin(lean);
        t.motion.gy = std::cos(lean);
        return t;
      };
      auto tapPet = [&](int f) {
        Touch t;
        if (f == 2) {
          t.in.tapped = true;
          t.in.tapX = static_cast<int>(baby.anchorX());
          t.in.tapY = static_cast<int>(baby.anchorY() - baby.bounds().h * 0.3f);
        }
        return t;
      };
      sleep.sleepAction(tired);
      sleepBeat("sleep_into_bed", 210, rocked, [](int f) { return f < 18 ? f % 3 == 0 : f % 15 == 0; });
      sleepBeat("sleep_zs", 150, still, [](int f) { return f % 5 == 0; });
      sleepBeat("sleep_stir", 24, tapPet, [](int f) { return f % 4 == 0; });
      tired.advanceBy(5 * petcore::timeutil::kMsPerHour / 2);  // rested before bedtime: dozing, waiting to be woken
      sleepBeat("sleep_wake", 60, tapPet, [](int f) { return f % 3 == 0; });

      // The bath (Stage 5) through the same BathScene as the App, by day: a grubby pet with its
      // smell lines; B -> Bath slides the tub in and it hops in; scrubbing piles foam; a tap on the
      // jug rinses it; out it hops dripping; a shake and it shakes itself dry, spraying the glass.
      now = clearDay + noon;
      petcore::Simulation grubby(holiday, clearDay + noon);
      for (int h = 0; h < 96 && grubby.state().needs[petcore::Need::Hygiene] >= 25.0f; ++h) {
        grubby.advanceBy(petcore::timeutil::kMsPerHour);  // hygiene down past the smelly line
      }
      petcore::BathScene bath(display_, home, baby, sfx, traits_);
      auto bathBeat = [&](const char* name, int frames, auto&& at, auto keep) {
        petcore::Hint shown;
        for (int f = 0; f < frames; ++f) {
          const Touch t = at(f);
          bath.input(t.in, t.motion, grubby, baby.hit(t.in.touchX, t.in.touchY));
          bath.update(kDt, grubby);
          home.update(now, kDt);
          baby.update(kDt, false);
          if (!regions_) {
            display_.beginFrame(kBg);
            baby.render([&] { bath.renderBehind(); });
            bath.render();
            drawHud(bath.hint());
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            bath.addDirty(dirty_);
            hudDirty(bath.hint(), shown);
            petcore::drawDirty(display_, dirty_, kBg, [&] {
              baby.render([&] { bath.renderBehind(); });
              bath.render();
              drawHud(bath.hint());
            });
          }
          if (all_ || keep(f)) save(name, f);
        }
      };
      bathBeat("smelly", 60, still, [](int f) { return f % 6 == 0; });
      bath.start();
      bathBeat("bath_tub", 30, still, [](int f) { return f % 3 == 0; });
      // Its back, from the head box (the redraw bounds also hold room for hops and the tub).
      const float scrubY = baby.anchorY() - 0.3f * (baby.anchorY() - static_cast<float>(head.y)) + 4.0f;
      const float scrubX = baby.anchorX() - 0.25f * baby.halfWidth();
      bathBeat("bath_scrub", 200, [&](int f) {
        Touch t;
        const int p = f % 8;
        t.in.touching = true;
        t.in.touchX = static_cast<int>(scrubX - 20.0f + 10.0f * static_cast<float>(p < 4 ? p : 8 - p)) + (f / 40) * 6 - 12;
        t.in.touchY = static_cast<int>(scrubY) + ((f / 20) % 3) * 6 - 6;
        return t;
      }, [](int f) { return f % 20 == 0; });
      bathBeat("bath_rinse", 50, [&](int f) {
        Touch t;
        if (f == 2) {
          t.in.tapped = true;
          bath.jugCentre(t.in.tapX, t.in.tapY);
        }
        return t;
      }, [](int f) { return f % 3 == 0; });
      bathBeat("bath_wet", 30, still, [](int f) { return f % 3 == 0; });
      bathBeat("bath_shake", 54, [](int f) {
        Touch t;
        t.motion.shake = f == 2;
        return t;
      }, [](int f) { return f % 3 == 0; });

      // Needs you can see (Stage 5): a thought bubble pops up over the pet for its lowest need.
      petcore::NeedsView needs(display_, home, baby, sfx);
      auto needsBeat = [&](const char* name, int frames, auto keep) {
        for (int f = 0; f < frames; ++f) {
          needs.update(kDt, grubby, true);
          home.update(now, kDt);
          baby.update(kDt, false);
          if (!regions_) {
            display_.beginFrame(kBg);
            baby.render();
            needs.render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            needs.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, [&] {
              baby.render();
              needs.render();
            });
          }
          if (all_ || keep(f)) save(name, f);
        }
      };
      needsBeat("thought_bubble", 150, [](int f) { return f % 10 == 0; });

      // The care panel: A/B opens it on the most urgent need (the grubby, hungry pet's lowest); the
      // selection steps along with A/C; low meters flash; a tap on the heart bounces it as the
      // panel tucks away; left alone, it tucks itself away.
      petcore::CarePanel panel(display_, home, sfx);
      auto careBeat = [&](const char* name, int frames, auto&& each, auto keep) {
        for (int f = 0; f < frames; ++f) {
          each(f);
          panel.update(kDt, grubby.state().needs);
          home.update(now, kDt);
          baby.update(kDt, false);
          auto render = [&] {
            baby.render();
            panel.render(grubby.state().needs, 3);
          };
          if (!regions_) {
            display_.beginFrame(kBg);
            render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            panel.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, render);
          }
          if (all_ || keep(f)) save(name, f);
        }
      };
      careBeat("care_open", 180, [&](int f) {
        if (f == 0) panel.open(grubby.state().needs);
        if (f >= 30 && f % 30 == 0) panel.move(1);
      }, [](int f) { return f < 9 ? f % 2 == 0 : f % 15 == 1; });
      careBeat("care_tap", 30, [&](int f) {
        if (f == 0) panel.open(grubby.state().needs);
        if (f == 12) panel.choose(panel.hit(panel.slotX(2), petcore::kPanelY + 16));  // the heart
      }, [](int f) { return f == 10 || (f >= 12 && f < 24 && f % 2 == 0) || f == 29; });
      careBeat("care_medicine", 20, [&](int f) {  // sick: the Treat slot is Medicine, opened on it
        panel.setSick(true, false);
        if (f == 0) panel.open(grubby.state().needs);
      }, [](int f) { return f == 10 || f == 19; });
      panel.setSick(false, false);
      panel.close();
      careBeat("care_idle", 240, [&](int f) {
        if (f == 0) panel.open(grubby.state().needs);
      }, [](int f) { return f == 170 || f == 180 || f == 186 || f == 239; });

      // The baby's moods (BabyView::setMood; App picks wet > sick > sulk > plump): each loop for a
      // while, the sulk long enough to catch its peek, then the medicine spoon once while sick.
      panel.close();
      auto moodBeat = [&](const char* name, int frames, petcore::BabyMood mood, int every) {
        baby.setMood(mood);
        careBeat(name, frames, [](int) {}, [every](int f) { return f % every == 0; });
      };
      moodBeat("mood_sick", 60, petcore::BabyMood::Sick, 12);
      careBeat("mood_medicine", 60, [&](int f) {
        if (f == 0) baby.takeMedicine();
      }, [](int f) { return f % 6 == 0; });
      moodBeat("mood_sulk", 300, petcore::BabyMood::Sulk, 20);
      moodBeat("mood_plump", 60, petcore::BabyMood::Plump, 12);
      moodBeat("mood_wet", 60, petcore::BabyMood::Wet, 12);

      // A sick pet (SickGuide; art/sick/ mockup): pale in every pose, saying what would make it
      // better, the hand pointing at the buttons; the panel opens on Sleep once it's dosed.
      careBeat("care_bed", 20, [&](int f) {
        panel.setSick(true, true);
        if (f == 0) panel.open(grubby.state().needs);
      }, [](int f) { return f == 10 || f == 19; });
      panel.setSick(false, false);
      panel.close();
      baby.setMood(petcore::BabyMood::Sick);
      baby.setSick(true);
      petcore::SickGuide sickGuide(display_, home);
      petcore::PetState ill;
      ill.sick = true;
      auto sickBeat = [&](const char* name, int frames, auto&& each, auto keep) {
        for (int f = 0; f < frames; ++f) {
          each(f);
          sickGuide.update(kDt, ill, true, baby.headBox());
          if (sickGuide.takeCheer()) baby.excite();
          home.update(now, kDt);
          baby.update(kDt, ill.sleeping);
          if (!regions_) {
            display_.beginFrame(kBg);
            baby.render();
            sickGuide.render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            sickGuide.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, [&] {
              baby.render();
              sickGuide.render();
            });
          }
          if (all_ || keep(f)) save(name, f);
        }
      };
      sickBeat("sick_poorly", 270, [](int) {}, [](int f) { return f >= 90 && f % 10 == 0; });
      ill.medicated = true;
      sickBeat("sick_bed", 200, [](int) {}, [](int f) { return f >= 90 && f % 10 == 0; });
      sickBeat("sick_woken", 200, [&](int f) { ill.sleeping = f == 0; }, [](int f) { return f % 10 == 0; });
      baby.setPose(petcore::BabyPose::Eat);
      sickBeat("sick_eat", 30, [](int) {}, [](int f) { return f == 0 || f == 29; });
      baby.setPose(petcore::BabyPose::Idle);
      sickBeat("sick_better", 150, [&](int f) {
        ill.sleeping = f == 0;
        if (f == 1) {
          ill.sick = ill.medicated = false;
          baby.setMood(petcore::BabyMood::Normal);
          baby.setSick(false);
        }
      }, [](int f) { return f % 6 == 0; });
      baby.setSick(false);
      baby.setMood(petcore::BabyMood::Normal);
    };
    careTour();

    // The credits (GitHub issue #7), both pages through the same CreditsScreen as the App: it
    // opens over the pet (a full redraw, as on the device), C turns the page, a tap closes it and
    // the pet comes back whole.
    petcore::CreditsScreen credits;
    bool creditsShown = false;
    auto creditsBeat = [&](const char* name, int frames, auto&& each, auto&& scene, auto keep) {
      for (int f = 0; f < frames; ++f) {
        petcore::InputFrame in;
        each(f, in);
        credits.input(in);
        home.update(now, kDt);
        baby.update(kDt, false);
        auto render = [&] {
          if (credits.isOpen()) {
            credits.render(display_);
          } else {
            scene();
          }
        };
        if (!regions_) {
          display_.beginFrame(kBg);
          render();
          endFrame();
        } else {
          dirty_.clear();
          if (f == 0 || credits.takeRedraw() || credits.isOpen() != creditsShown) dirty_.addFull();  // opened, turned or closed: whole
          creditsShown = credits.isOpen();
          home.addDirty(dirty_);
          baby.addDirty(dirty_);
          petcore::drawDirty(display_, dirty_, kBg, render);
        }
        if (all_ || keep(f)) save(name, f);
      }
    };
    auto pet = [&] { baby.render(); };
    creditsBeat("credits_pet", 4, [](int, petcore::InputFrame&) {}, pet, [](int f) { return f == 3; });
    credits.open();
    creditsBeat("credits_page1", 4, [](int, petcore::InputFrame&) {}, pet, [](int f) { return f == 3; });
    creditsBeat("credits_page2", 4, [](int f, petcore::InputFrame& in) { in.c = f == 0; }, pet,
                [](int f) { return f == 3; });
    creditsBeat("credits_closed", 4, [](int f, petcore::InputFrame& in) {
      in.tapped = f == 0;
      in.tapX = in.tapY = 100;
    }, pet, [](int f) { return f == 3; });

    // The parent menu: PIN entry, the list, the time editor and the new-egg question, through the
    // same ParentMenu as the App (it covers the pet; closing brings it back whole). Each beat is a
    // string of presses, one per frame (A, B, C, or T for a tap outside the list); its last frame
    // is saved. PIN 1234.
    petcore::ParentMenu menu;
    bool menuShown = false;
    auto menuBeat = [&](const char* name, const char* keys) {
      const int n = static_cast<int>(std::strlen(keys));
      for (int f = 0; f < n; ++f) {
        petcore::InputFrame in;
        in.a = keys[f] == 'A';
        in.b = keys[f] == 'B';
        in.c = keys[f] == 'C';
        in.tapped = keys[f] == 'T';
        in.tapX = in.tapY = 5;
        if (menu.isOpen()) menu.update(in, now);
        home.update(now, kDt);
        baby.update(kDt, false);
        auto render = [&] {
          if (menu.isOpen()) {
            menu.render(display_);
          } else {
            pet();
          }
        };
        if (!regions_) {
          display_.beginFrame(kBg);
          render();
          endFrame();
        } else {
          dirty_.clear();
          if (f == 0 || menu.takeRedraw() || menu.isOpen() != menuShown) dirty_.addFull();
          menuShown = menu.isOpen();
          home.addDirty(dirty_);
          baby.addDirty(dirty_);
          petcore::drawDirty(display_, dirty_, kBg, render);
        }
        if (all_ || f == n - 1) save(name, f);
      }
    };
    {
      petcore::Settings settings;
      settings.pinSet = true;
      settings.pin = 1234;
      petcore::Schedule schedule;
      menu.open(settings, schedule, petcore::timeutil::localMsFromCivil(2026, 12, 5, 12, 0));
    }
    menuBeat("menu_pin", "CBCCB");  // 1, 2 entered and masked; the third digit's turn
    menuBeat("menu_pin_done", "CCCBCCCCB");  // 3, 4: the right PIN opens the list
    menuBeat("menu_list", "C");              // on Weekdays
    menuBeat("menu_time", "ABBBBCC");        // Date & time, on the hour, nudged up two
    menuBeat("menu_weekdays", "BBCB");       // saved; the Weekdays editor on its second field
    menuBeat("menu_new_egg", "BBBBCCCCB");   // saved; the question, No highlighted
    menuBeat("menu_closed", "BT");           // No, then a tap outside the list: the pet is back
    // The More slot's screens (MoreScreens.h): the menu, the shop with a purchase and a "need N
    // more", the sticker book and options, through the same MoreScreens as the App. Keys as for
    // the parent menu, plus '.' for a frame with nothing pressed; each beat's last frame is saved.
    {
      petcore::Schedule holiday;
      holiday.holiday = true;
      petcore::Simulation shopper(holiday, petcore::timeutil::localMsFromCivil(2026, 12, 5, 12, 0));
      shopper.advanceBy(5 * petcore::timeutil::kMsPerDay);  // allowances, and the stickers time brings
      petcore::Settings options;
      petcore::MoreScreens more(display_, home, sfx);
      bool moreShown = false;
      auto moreBeat = [&](const char* name, const char* keys) {
        const int n = static_cast<int>(std::strlen(keys));
        for (int f = 0; f < n; ++f) {
          petcore::InputFrame in;
          in.a = keys[f] == 'A';
          in.b = keys[f] == 'B';
          in.c = keys[f] == 'C';
          in.tapped = keys[f] == 'T';
          in.tapX = in.tapY = 5;
          more.input(in, shopper, options);
          more.update(kDt);
          home.update(now, kDt);
          baby.update(kDt, false);
          auto render = [&] {
            if (more.isOpen()) {
              more.render(shopper, options);
            } else {
              pet();
            }
          };
          if (!regions_) {
            display_.beginFrame(kBg);
            render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0 || more.takeRedraw() || more.isOpen() != moreShown) dirty_.addFull();
            moreShown = more.isOpen();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, render);
          }
          if (all_ || f == n - 1) save(name, f);
        }
      };
      more.open();
      moreBeat("more_menu", ".");
      moreBeat("more_shop", "B");
      moreBeat("more_shop_check", "CB");          // chicken jerky: the check
      moreBeat("more_shop_bought", "B.......");   // yes: coins fly
      moreBeat("more_shop_bounce", "........");   // the item bounces
      moreBeat("more_shop_soon", "................................CCCCCB....");  // home skin 2: not on sale yet
      // Peanut cookies until the coins run short, then one more: "Need N more" and the shake.
      moreBeat("more_shop_poor", "AAAABB......BB......BB......BB......BB......B....");
      moreBeat("more_book", "T.CB");              // back to the menu, the book
      moreBeat("more_book_page4", "A");           // wraps back to the funny moments: secrets
      moreBeat("more_options", "T.CB");           // Options
      moreBeat("more_options_changed", "BCB");    // quiet, bright
      moreBeat("more_closed", "TT");              // back, back: the pet again
    }
    // A sticker's moment over the room (StickerMoment.h): dim, rays, the pop, the banner, the fly
    // into the album and its bounce.
    {
      petcore::StickerMoment moment(display_, home, sfx);
      moment.start(static_cast<int>(petcore::Sticker::Bonk));
      const int keep[] = {6, 12, 20, 40, 79, 84, 90, 95, 99, 104, 109};
      for (int f = 0; f < 110; ++f) {
        moment.update(kDt);
        home.update(now, kDt);
        baby.update(kDt, false);
        auto render = [&] {
          pet();
          moment.render();
        };
        if (!regions_) {
          display_.beginFrame(kBg);
          render();
          endFrame();
        } else {
          dirty_.clear();
          if (f == 0) dirty_.addFull();
          home.addDirty(dirty_);
          baby.addDirty(dirty_);
          moment.addDirty(dirty_);
          petcore::drawDirty(display_, dirty_, kBg, render);
        }
        for (int k : keep) {
          if (all_ || k == f) save("sticker_moment", f);
        }
      }
    }
    // The free ball and fetch (FetchScene.h, #22), at the tour's end so earlier frames keep their
    // numbers: the ball in its corner; a gentle flick into the room, fetched and dropped in front;
    // a hard one out of the room (off, away, back in carrying it); one off the back wall; the
    // sausage dog's snatch or the husky's "Again!" (whichever this pet does); two more, and it's
    // played out, flopped panting.
    auto fetchTour = [&] {
      petcore::Schedule holiday;
      holiday.holiday = true;
      petcore::Simulation player(holiday, clearDay + noon);
      now = clearDay + noon;
      baby.setMood(petcore::BabyMood::Normal);
      baby.setPose(petcore::BabyPose::Idle);
      // Pick the ball up where it's drawn at frame 4, drag it at (vx, vy) px/s for 4 frames, let go.
      auto flick = [&](float vx, float vy) {
        float x0 = 0.0f, y0 = 0.0f;
        return [&, vx, vy, x0, y0](int f) mutable {
          petcore::InputFrame in;
          const petcore::Ball& b = fetch.ball();
          if (f == 4) x0 = b.x(), y0 = b.y() - b.z() - petcore::tuning::kBallRadius;
          if (f >= 4 && f <= 8) {
            const float k = static_cast<float>(f - 4) * kDt;
            in.touching = true;
            in.touchX = static_cast<int>(x0 + vx * k);
            in.touchY = static_cast<int>(y0 + vy * k);
          }
          return in;
        };
      };
      auto touchBall = [&](int f) {
        petcore::InputFrame in;
        if (f >= 4 && f <= 6) {
          in.touching = true;
          in.touchX = static_cast<int>(fetch.ball().x());
          in.touchY = static_cast<int>(fetch.ball().y() - petcore::tuning::kBallRadius);
        }
        return in;
      };
      auto none = [](int) { return petcore::InputFrame{}; };
      auto fetchBeat = [&](const char* name, int frames, auto&& at, int every) {
        for (int f = 0; f < frames; ++f) {
          fetch.input(at(f), kDt, player);
          fetch.update(kDt, player);
          home.update(now, kDt);
          baby.update(kDt, false);
          auto render = [&] {
            baby.render([&] { fetch.renderBehind(); });
            fetch.render();
          };
          if (!regions_) {
            display_.beginFrame(kBg);
            render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            fetch.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, render);
          }
          if (all_ || f % every == 0 || f == frames - 1) save(name, f);
        }
        if (std::getenv("FETCH_TRACE")) {
          std::printf("%s: fetched %u, row %d, free %d, teasing %d, ball %d, dx %.1f\n", name,
                      static_cast<unsigned>(player.state().stats.fetches), fetch.fetch().inARow(),
                      fetch.fetch().free(), fetch.fetch().teasing(), static_cast<int>(fetch.ball().phase()), fetch.fetch().offsetX());
        }
      };
      // The sausage dog teases after every other ball: reach for it first (the snatch), then throw.
      bool snatchShown = false;
      auto throwBeat = [&](const char* name, int frames, auto&& at, int every) {
        if (fetch.fetch().teasing()) {
          fetchBeat("fetch_snatch", 150, touchBall, snatchShown ? 1000 : 5);
          snatchShown = true;
        }
        fetchBeat(name, frames, at, every);
      };
      fetchBeat("ball_rest", 12, none, 11);
      throwBeat("fetch_room", 210, flick(260.0f, -160.0f), 6);
      throwBeat("fetch_out", 240, flick(-1100.0f, -60.0f), 6);
      throwBeat("fetch_wall", 240, flick(fetch.ball().x() > 160.0f ? -90.0f : 90.0f, -1100.0f), 6);
      throwBeat("fetch_more", 300, flick(-260.0f, -160.0f), 1000);
      throwBeat("fetch_more", 300, flick(260.0f, -160.0f), 1000);
      fetchBeat("fetch_puffed", 120, none, 10);
      if (!fetch.fetch().puffed()) {
        std::printf("Recorder: the fetch beats' pet isn't played out (%u fetched, %d in a row)\n",
                    static_cast<unsigned>(player.state().stats.fetches), fetch.fetch().inARow());
      }
    };
    fetchTour();
    // Growing up (GrowUp.h, #34), last of all because it turns the pet into the teen: the three
    // signs (pacing, the tummy rumble and bowl thought, the stretch), then the "!" over its head,
    // a tap, and the moment (glow, flash, the teen, "I feel weird!", back to the room).
    {
      baby.setMood(petcore::BabyMood::Normal);
      baby.setPose(petcore::BabyPose::Idle);
      baby.setTravel(0.0f, 1);
      petcore::GrowUp grow(display_, home, baby, sfx, traits_.growing);
      bool grown = false;
      auto growBeat = [&](const char* name, int frames, bool ready, int every) {
        for (int f = 0; f < frames; ++f) {
          if (grow.update(kDt, !grown, ready && !grown, true, true)) {
            baby.setGrowth(petcore::Growth::Teen);
            grown = true;
          }
          home.update(now, kDt);
          baby.update(kDt, false);
          auto render = [&] {
            baby.render();
            grow.render();
          };
          if (!regions_) {
            display_.beginFrame(kBg);
            render();
            endFrame();
          } else {
            dirty_.clear();
            if (f == 0) dirty_.addFull();
            home.addDirty(dirty_);
            baby.addDirty(dirty_);
            grow.addDirty(dirty_);
            petcore::drawDirty(display_, dirty_, kBg, render);
          }
          if (all_ || f % every == 0 || f == frames - 1) save(name, f);
        }
      };
      grow.update(petcore::tuning::kGrowFirstSignS, true, false, true, true);  // the wait for the first sign
      growBeat("grow_pace", 84, false, 6);
      grow.update(petcore::tuning::kGrowSignEveryS, true, false, true, true);
      growBeat("grow_rumble", 100, false, 10);
      grow.update(petcore::tuning::kGrowSignEveryS, true, false, true, true);
      growBeat("grow_stretch", 62, false, 4);
      growBeat("grow_prompt", 30, true, 5);
      grow.begin();  // tapped
      growBeat("grow_moment", static_cast<int>(petcore::GrowUp::kEndS / kDt) + 30, true, 6);
    }
    // The teen (#40): it ships at launch, so its art goes through the baby's beats too, named
    // "teen_...". First, as App::syncGrowth does, the bowl and biscuit are refitted and the ball
    // goes back to its corner, measured from the new art.
    prefix_ = "teen_";
    feed.refit();
    fetch.restart();
    baby.setMood(petcore::BabyMood::Normal);
    baby.setPose(petcore::BabyPose::Idle);
    baby.setTravel(0.0f, 1);
    now = clearDay + noon;
    baby.place();
    babyBeat("idle", 96, false, [](int f) { return f % 4 == 0 || (f >= 44 && f <= 50); });
    now = clearDay + night;
    baby.place();
    babyBeat("asleep", 32, true, [](int f) { return f % 8 == 0; });
    careTour();
    fetchTour();
    prefix_.clear();
    std::printf("Recorded %d frames to %s\n", saved_, dir_.c_str());
  }

 private:
  // Midnight of the first day from 1 Dec 2026 whose weather is `w`.
  static int64_t dayWith(petcore::Weather w) {
    int64_t day = petcore::timeutil::localMsFromCivil(2026, 12, 1);
    while (petcore::weatherOn(day) != w) day += petcore::timeutil::kMsPerDay;
    return day;
  }

  static constexpr uint16_t kBg = petcore::rgb565(250, 230, 214);

  template <typename Keep>
  void frame(petcore::EggView& view, const petcore::EggState& s, const char* name, int f, Keep keep) {
    draw(*home_, view, &s, [&] { view.render(s); });
    for (int k : keep) {
      if (k == f || all_) {
        save(name, f);
        return;
      }
    }
  }

  // One frame, whole or (REGIONS=1) through dirty regions with the same bookkeeping as App.
  template <typename Render>
  void draw(petcore::HomeView& home, petcore::EggView& view, const petcore::EggState* s, Render render) {
    if (!regions_) {
      display_.beginFrame(kBg);
      render();
      endFrame();
      return;
    }
    dirty_.clear();
    if (first_) dirty_.addFull();
    first_ = false;
    home.addDirty(dirty_);
    view.addDirty(s, dirty_);
    petcore::drawDirty(display_, dirty_, kBg, render);
  }

  void save(const char* name, int f) {
    char path[512];
    std::snprintf(path, sizeof path, "%s/%04d_%s%s_%03d.png", dir_.c_str(), saved_, prefix_.c_str(), name, f);
    if (display_.savePng(path)) ++saved_;
  }

  M5CanvasDisplay& display_;
  petcore::ImageCache& images_;
  std::string dir_;
  petcore::PetTraits traits_;
  SilentSound sound_;
  int saved_ = 0;
  bool all_ = std::getenv("RECORD_ALL") != nullptr;
  bool regions_ = std::getenv("REGIONS") != nullptr;
  bool first_ = true;
  std::string prefix_;  // put before every frame's beat name: "teen_" for the teen's tour
  petcore::DirtyRects dirty_;
  petcore::HomeView* home_ = nullptr;
};
