#include "petcore/Life.h"

namespace petcore {

using namespace tuning;

Life::Life(const Schedule& schedule, int64_t startLocalMs)
    : schedule_(schedule), timeMs_(startLocalMs), tracker_(startLocalMs) {}

void Life::advanceTo(int64_t localNowMs) { advanceBy(tracker_.elapsedSince(localNowMs)); }

void Life::advanceBy(int64_t ms) {
  if (ms <= 0) return;
  if (stage_ == LifeStage::Baby) {
    pet_->advanceBy(ms);
    return;
  }
  carryMs_ += ms;
  while (carryMs_ >= kEggStepMs && stage_ != LifeStage::Baby) {
    if (stage_ == LifeStage::Egg && egg_.step(timeMs_, kEggStepMs, schedule_, faceDown_)) {
      stage_ = LifeStage::Hatching;
      hatchingStartMs_ = timeMs_ + kEggStepMs;
    }
    timeMs_ += kEggStepMs;
    carryMs_ -= kEggStepMs;
    if (stage_ == LifeStage::Hatching && timeMs_ - hatchingStartMs_ >= kHatchingMs) {
      stage_ = LifeStage::Baby;
      pet_.emplace(schedule_, timeMs_);
      pet_->setFaceDown(faceDown_);
      if (devStart_ == DevStart::Signs) pet_->devGrowthSigns();
      if (devStart_ == DevStart::Ready) pet_->devReadyToGrow();
      if (devStart_ == DevStart::Teen) pet_->devGrowUp();
    }
  }
  if (stage_ == LifeStage::Baby && carryMs_ > 0) {
    pet_->advanceBy(carryMs_);  // the baby's own fixed steps take the leftover
    carryMs_ = 0;
  }
}

int64_t Life::localTimeMs() const {
  return stage_ == LifeStage::Baby ? pet_->localTimeMs() : timeMs_ + carryMs_;
}

void Life::strokeEgg() {
  if (stage_ == LifeStage::Egg) egg_.stroke(localTimeMs());
}
void Life::tapEgg() {
  if (stage_ == LifeStage::Egg) egg_.tap(localTimeMs());
}
void Life::shakeEgg() {
  if (stage_ == LifeStage::Egg) egg_.shake(localTimeMs());
}
void Life::tiltEgg(float leanDeg) {
  if (stage_ == LifeStage::Egg) egg_.tilt(localTimeMs(), leanDeg);
}
void Life::eggScreenTime(int64_t realMs) {
  if (stage_ == LifeStage::Egg) egg_.addScreenTime(realMs);
}

void Life::setFaceDown(bool faceDown) {
  faceDown_ = faceDown;
  if (pet_) pet_->setFaceDown(faceDown);
}

void Life::setScreenOn(bool on) { egg_.setScreenOn(on); }

void Life::setClock(int64_t newNowMs) {
  const int64_t delta = newNowMs - tracker_.last();
  timeMs_ += delta;
  if (hatchingStartMs_ >= 0) hatchingStartMs_ += delta;
  tracker_ = ElapsedTracker(newNowMs);
  egg_.retime(delta, schedule_);
  if (pet_) pet_->retime(delta);
}

void Life::setSchedule(const Schedule& schedule) {
  schedule_ = schedule;
  egg_.retime(0, schedule_);
  if (pet_) pet_->setSchedule(schedule_);
}

void Life::devHatchNow(DevStart as) {
  if (stage_ != LifeStage::Egg) return;
  devStart_ = as;
  stage_ = LifeStage::Hatching;
  hatchingStartMs_ = timeMs_;
}

namespace {
void saveDay(SaveWriter& w, const DayProfile& d) {
  w.flag(d.school);
  w.i32(d.schoolStartMin);
  w.i32(d.schoolEndMin);
  w.i32(d.bedtimeMin);
  w.i32(d.wakeMin);
}
void loadDay(SaveReader& r, DayProfile& d) {
  constexpr int kDay = 24 * 60;
  r.flag(d.school);
  r.i32(d.schoolStartMin, 0, kDay);
  r.i32(d.schoolEndMin, 0, kDay);
  r.i32(d.bedtimeMin, 0, kDay);
  r.i32(d.wakeMin, 0, kDay);
}
}  // namespace

// Sections and their fields, in this order forever: append new ones at the end (see Save.h).
void Life::save(SaveWriter& w) const {
  w.beginSection(SaveTag::Life);
  w.i32(static_cast<int32_t>(stage_));
  w.i64(timeMs_);
  w.i64(carryMs_);
  w.i64(hatchingStartMs_);
  w.flag(faceDown_);
  w.i64(tracker_.last());
  w.endSection();

  w.beginSection(SaveTag::Schedule);
  saveDay(w, schedule_.weekday);
  saveDay(w, schedule_.weekend);
  w.flag(schedule_.holiday);
  w.endSection();

  w.beginSection(SaveTag::Egg);
  egg_.save(w);
  w.endSection();

  if (pet_) {
    w.beginSection(SaveTag::Pet);
    pet_->save(w);
    w.endSection();

    w.beginSection(SaveTag::Stats);
    pet_->state().stats.save(w);
    w.endSection();

    w.beginSection(SaveTag::Shop);
    pet_->state().inventory.save(w);
    w.endSection();

    w.beginSection(SaveTag::Awards);
    pet_->state().awards.save(w);
    w.endSection();
  }

  w.beginSection(SaveTag::Settings);  // section 6, after the pet's: older saves simply lack it
  settings_.save(w);
  w.endSection();
}

bool Life::load(const SaveRecord& record) {
  SaveReader r(nullptr, 0);
  if (!record.section(SaveTag::Life, r)) return false;
  int stage = 0;
  if (!r.i32(stage, 0, static_cast<int>(LifeStage::Baby))) return false;  // the one must-have
  stage_ = static_cast<LifeStage>(stage);
  r.i64(timeMs_);
  r.i64(carryMs_);
  r.i64(hatchingStartMs_);
  r.flag(faceDown_);
  int64_t clock = timeMs_ + carryMs_;
  r.i64(clock);
  tracker_ = ElapsedTracker(clock);  // catch-up runs from the save's clock reading, not boot

  if (record.section(SaveTag::Schedule, r)) {
    loadDay(r, schedule_.weekday);
    loadDay(r, schedule_.weekend);
    r.flag(schedule_.holiday);
  }
  settings_ = Settings();  // an older save has none: no PIN chosen yet
  if (record.section(SaveTag::Settings, r)) settings_.load(r);
  egg_ = Egg();
  if (record.section(SaveTag::Egg, r)) egg_.load(r);

  pet_.reset();
  if (stage_ == LifeStage::Baby) {
    if (!record.section(SaveTag::Pet, r)) return false;  // a baby with no pet data: not usable
    pet_.emplace(schedule_, timeMs_);
    pet_->load(r);
    if (record.section(SaveTag::Stats, r)) pet_->loadStats(r);  // older saves: none, zeros
    if (record.section(SaveTag::Shop, r)) pet_->loadInventory(r);  // older saves: nothing bought
    if (record.section(SaveTag::Awards, r)) pet_->loadAwards(r);  // older saves: an empty book
  }
  return true;
}

}  // namespace petcore
