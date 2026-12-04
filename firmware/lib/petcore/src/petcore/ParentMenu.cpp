#include "petcore/ParentMenu.h"

#include <cstdio>
#include <cstring>

#include "petcore/TimeUtil.h"

namespace petcore {

namespace {
const uint16_t kBg = rgb565(24, 22, 34);
const uint16_t kText = rgb565(235, 230, 245);
const uint16_t kDim = rgb565(150, 145, 170);
const uint16_t kHighlight = rgb565(255, 205, 120);
const uint16_t kInk = rgb565(40, 25, 15);
const uint16_t kBad = rgb565(255, 140, 120);

constexpr int kMargin = 8;
constexpr int kGlyph = 6 * ParentMenu::kTextSize;  // the font's advance at size 2

const char* const kAlertNames[kAlertLevelCount] = {"Off", "Rare", "Normal", "Persistent"};
const char* const kItemNames[] = {"Date & time", "Weekdays", "Weekends", "Holiday", "Alerts",
                                  "New egg",     "Change PIN", "Exit"};

int daysInMonth(int year, int month) {
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return month == 2 && leap ? 29 : kDays[month - 1];
}
}  // namespace

void ParentMenu::open(const Settings& settings, const Schedule& schedule, int64_t nowMs) {
  settings_ = settings;
  schedule_ = schedule;
  nowMs_ = nowMs;
  idle_ = 0;
  noticeFrames_ = 0;
  hasPending_ = false;
  selected_ = 0;
  enterDigits(settings_.pinSet ? Screen::PinEnter : Screen::PinChoose);
}

void ParentMenu::enterDigits(Screen s) {
  screen_ = s;
  for (int& d : digits_) d = 0;
  pos_ = 0;
  redraw_ = true;
}

int ParentMenu::pinValue() const {
  int v = 0;
  for (int d : digits_) v = v * 10 + d;
  return v;
}

void ParentMenu::notice(const char* text, Screen next) {
  noticeText_ = text;
  noticeFrames_ = kNoticeFrames;
  afterNotice_ = next;
  screen_ = Screen::Notice;
  redraw_ = true;
}

bool ParentMenu::takeCommit(Commit& out) {
  if (!hasPending_) return false;
  out = pending_;
  hasPending_ = false;
  return true;
}

void ParentMenu::commit(Commit::Kind kind) {
  pending_ = Commit{};
  pending_.kind = kind;
  pending_.schedule = schedule_;
  pending_.settings = settings_;
  hasPending_ = true;
}

void ParentMenu::update(const InputFrame& in, int64_t nowMs) {
  if (screen_ == Screen::Closed) return;
  nowMs_ = nowMs;
  if (in.a || in.b || in.c || in.tapped) {
    idle_ = 0;
  } else if (++idle_ >= kTimeoutFrames) {
    close();
    return;
  }
  if (screen_ == Screen::Notice) {  // input is ignored while a message shows
    if (--noticeFrames_ <= 0) {
      if (afterNotice_ == Screen::Closed) close();
      else enterDigits(afterNotice_);
    }
    return;
  }
  switch (screen_) {
    case Screen::PinEnter:
    case Screen::PinChoose:
    case Screen::PinConfirm: digitInput(in); break;
    case Screen::List: listInput(in); break;
    case Screen::Edit: editInput(in); break;
    case Screen::NewEgg: newEggInput(in); break;
    default: break;
  }
}

// ---------------------------------------------------------------- PIN
void ParentMenu::digitInput(const InputFrame& in) {
  int& d = digits_[pos_];
  if (in.a) d = (d + 9) % 10;
  if (in.c) d = (d + 1) % 10;
  if (in.a || in.c) redraw_ = true;
  if (in.b) {
    redraw_ = true;
    if (++pos_ == kPinDigits) submitDigits();
  }
}

void ParentMenu::submitDigits() {
  const int pin = pinValue();
  switch (screen_) {
    case Screen::PinEnter:
      if (pin == settings_.pin) {
        toList();
      } else {
        notice("Wrong PIN", Screen::Closed);
      }
      break;
    case Screen::PinChoose:
      firstPin_ = pin;
      enterDigits(Screen::PinConfirm);
      break;
    case Screen::PinConfirm:
      if (pin == firstPin_) {
        settings_.pin = pin;
        settings_.pinSet = true;
        commit(Commit::Kind::SettingsSet);
        toList();
      } else {
        notice("No match. Start over", Screen::PinChoose);
      }
      break;
    default: break;
  }
}

// ---------------------------------------------------------------- the list
void ParentMenu::listInput(const InputFrame& in) {
  constexpr int kCount = static_cast<int>(Item::Count);
  if (in.a) selected_ = (selected_ + kCount - 1) % kCount;
  if (in.c) selected_ = (selected_ + 1) % kCount;
  if (in.a || in.c) redraw_ = true;
  if (in.b) choose(static_cast<Item>(selected_));
  if (in.tapped) {
    const int row = (in.tapY - kListTop) / kRowH;
    if (in.tapY >= kListTop && row < kCount && in.tapX >= 4 && in.tapX < 316) {
      selected_ = row;
      choose(static_cast<Item>(row));
    } else {
      close();  // a tap outside the list
    }
  }
}

void ParentMenu::choose(Item item) {
  redraw_ = true;
  switch (item) {
    case Item::Time: openEdit(EditKind::DateTime); break;
    case Item::Weekdays: openEdit(EditKind::Weekdays); break;
    case Item::Weekends: openEdit(EditKind::Weekends); break;
    case Item::Holiday:
      schedule_.holiday = !schedule_.holiday;
      commit(Commit::Kind::ScheduleSet);
      break;
    case Item::Alerts:
      settings_.alerts = static_cast<AlertLevel>((static_cast<int>(settings_.alerts) + 1) % kAlertLevelCount);
      commit(Commit::Kind::SettingsSet);
      break;
    case Item::NewEgg:
      screen_ = Screen::NewEgg;
      selected_ = 0;  // No is highlighted
      break;
    case Item::ChangePin: enterDigits(Screen::PinChoose); break;
    case Item::Exit: close(); break;
    case Item::Count: break;
  }
}

// ---------------------------------------------------------------- editors
void ParentMenu::openEdit(EditKind kind) {
  editKind_ = kind;
  screen_ = Screen::Edit;
  cur_ = 0;
  using Fmt = Field::Fmt;
  if (kind == EditKind::DateTime) {
    int y, mo, d, h, mi, s;
    timeutil::civilFromLocalMs(nowMs_, y, mo, d, h, mi, s);
    fields_[0] = {"Year", y, 2020, 2099, 1, Fmt::Plain};
    fields_[1] = {"Month", mo, 1, 12, 1, Fmt::Pad2};
    fields_[2] = {"Day", d, 1, daysInMonth(y, mo), 1, Fmt::Pad2};
    fields_[3] = {"Hour", h, 0, 23, 1, Fmt::Pad2};
    fields_[4] = {"Minute", mi, 0, 59, 1, Fmt::Pad2};
    fieldCount_ = 5;
  } else if (kind == EditKind::Weekdays) {
    const DayProfile& p = schedule_.weekday;
    fields_[0] = {"Wake", p.wakeMin, 0, 1425, 15, Fmt::Clock};
    fields_[1] = {"School start", p.schoolStartMin, 0, 1425, 15, Fmt::Clock};
    fields_[2] = {"School end", p.schoolEndMin, 0, 1425, 15, Fmt::Clock};
    fields_[3] = {"Bedtime", p.bedtimeMin, 0, 1425, 15, Fmt::Clock};
    fieldCount_ = 4;
  } else {
    const DayProfile& p = schedule_.weekend;
    fields_[0] = {"Wake", p.wakeMin, 0, 1425, 15, Fmt::Clock};
    fields_[1] = {"Bedtime", p.bedtimeMin, 0, 1425, 15, Fmt::Clock};
    fieldCount_ = 2;
  }
}

void ParentMenu::bump(Field& f, int dir) {
  f.value += dir * f.step;
  if (f.value > f.hi) f.value = f.lo;  // wraps: past midnight, past December
  if (f.value < f.lo) f.value = f.hi;
}

void ParentMenu::fixDay() {  // a shorter month or a non-leap year can make the day too big
  Field& day = fields_[2];
  day.hi = daysInMonth(fields_[0].value, fields_[1].value);
  if (day.value > day.hi) day.value = day.hi;
}

void ParentMenu::editInput(const InputFrame& in) {
  if (in.a || in.c) {
    bump(fields_[cur_], in.c ? 1 : -1);
    if (editKind_ == EditKind::DateTime) fixDay();
    redraw_ = true;
  }
  if (in.b) {
    redraw_ = true;
    if (++cur_ == fieldCount_) saveEdit();  // the last B saves
  }
}

void ParentMenu::saveEdit() {
  if (editKind_ == EditKind::DateTime) {
    commit(Commit::Kind::TimeSet);
    pending_.timeMs = timeutil::localMsFromCivil(fields_[0].value, fields_[1].value, fields_[2].value,
                                                 fields_[3].value, fields_[4].value, 0);
    nowMs_ = pending_.timeMs;
  } else {
    if (editKind_ == EditKind::Weekdays) {
      schedule_.weekday.wakeMin = fields_[0].value;
      schedule_.weekday.schoolStartMin = fields_[1].value;
      schedule_.weekday.schoolEndMin = fields_[2].value;
      schedule_.weekday.bedtimeMin = fields_[3].value;
    } else {
      schedule_.weekend.wakeMin = fields_[0].value;
      schedule_.weekend.bedtimeMin = fields_[1].value;
    }
    commit(Commit::Kind::ScheduleSet);
  }
  toList();
}

// ---------------------------------------------------------------- new egg
namespace {
constexpr int kBtnY = 150, kBtnH = 44, kNoX = 12, kYesX = 164, kBtnW = 144;
}

void ParentMenu::newEggAnswer(bool yes) {
  if (yes) {
    commit(Commit::Kind::NewEgg);
    close();
  } else {
    selected_ = static_cast<int>(Item::NewEgg);  // back to the list, on "New egg"
    toList();
  }
}

void ParentMenu::newEggInput(const InputFrame& in) {
  if (in.a || in.c) {
    selected_ = 1 - selected_;
    redraw_ = true;
  }
  if (in.b) newEggAnswer(selected_ == 1);
  if (in.tapped) {
    const bool inRow = in.tapY >= kBtnY && in.tapY < kBtnY + kBtnH;
    if (inRow && in.tapX >= kNoX && in.tapX < kNoX + kBtnW) newEggAnswer(false);
    else if (inRow && in.tapX >= kYesX && in.tapX < kYesX + kBtnW) newEggAnswer(true);
    else newEggAnswer(false);  // a tap elsewhere is a No
  }
}

// ---------------------------------------------------------------- drawing
void ParentMenu::drawTitle(Display& d, const char* title) const {
  d.drawText(kMargin, 6, title, kHighlight, kTextSize);
}

void ParentMenu::drawFooter(Display& d, const char* text) const {
  d.drawText(kMargin, d.height() - 24, text, kDim, kTextSize);
}

void ParentMenu::render(Display& d) const {
  d.fillRect(0, 0, d.width(), d.height(), kBg);
  switch (screen_) {
    case Screen::PinEnter:
    case Screen::PinChoose:
    case Screen::PinConfirm: renderDigits(d); break;
    case Screen::Notice: d.drawText(kMargin, 100, noticeText_, kBad, kTextSize); break;
    case Screen::List: renderList(d); break;
    case Screen::Edit: renderEdit(d); break;
    case Screen::NewEgg: renderNewEgg(d); break;
    case Screen::Closed: break;
  }
}

void ParentMenu::renderDigits(Display& d) const {
  drawTitle(d, screen_ == Screen::PinEnter    ? "Enter PIN"
               : screen_ == Screen::PinChoose ? "Choose a PIN"
                                              : "Enter it again");
  constexpr int kBoxW = 48, kBoxH = 64, kGap = 12;
  const int x0 = (d.width() - (kPinDigits * kBoxW + (kPinDigits - 1) * kGap)) / 2;
  for (int i = 0; i < kPinDigits; ++i) {
    const int x = x0 + i * (kBoxW + kGap);
    const bool cur = i == pos_;
    if (cur) d.fillRect(x, 80, kBoxW, kBoxH, kHighlight);
    else d.drawRect(x, 80, kBoxW, kBoxH, kDim);
    char ch[2] = {'-', 0};
    if (cur) ch[0] = static_cast<char>('0' + digits_[i]);
    else if (i < pos_) ch[0] = '*';
    d.drawText(x + (kBoxW - 4 * 6) / 2, 80 + (kBoxH - 4 * 8) / 2, ch, cur ? kInk : kText, 4);
  }
  drawFooter(d, "A- C+  B: next digit");
}

void ParentMenu::renderList(Display& d) const {
  drawTitle(d, "Parent menu");
  for (int i = 0; i < static_cast<int>(Item::Count); ++i) {
    const int y = kListTop + i * kRowH;
    const bool sel = i == selected_;
    if (sel) d.fillRect(4, y, d.width() - 8, kRowH - 2, kHighlight);
    char line[40];
    const Item item = static_cast<Item>(i);
    if (item == Item::Holiday) {
      std::snprintf(line, sizeof line, "Holiday: %s", schedule_.holiday ? "On" : "Off");
    } else if (item == Item::Alerts) {
      std::snprintf(line, sizeof line, "Alerts: %s", kAlertNames[static_cast<int>(settings_.alerts)]);
    } else {
      std::snprintf(line, sizeof line, "%s", kItemNames[i]);
    }
    d.drawText(kMargin + 4, y + 4, line, sel ? kInk : kText, kTextSize);
  }
}

void ParentMenu::renderEdit(Display& d) const {
  drawTitle(d, editKind_ == EditKind::DateTime   ? "Date & time"
               : editKind_ == EditKind::Weekdays ? "Weekdays"
                                                 : "Weekends");
  for (int i = 0; i < fieldCount_; ++i) {
    const Field& f = fields_[i];
    const int y = 34 + i * 30;
    const bool sel = i == cur_;
    if (sel) d.fillRect(4, y, d.width() - 8, 28, kHighlight);
    char v[16];
    if (f.fmt == Field::Fmt::Clock) std::snprintf(v, sizeof v, "%02d:%02d", f.value / 60, f.value % 60);
    else if (f.fmt == Field::Fmt::Pad2) std::snprintf(v, sizeof v, "%02d", f.value);
    else std::snprintf(v, sizeof v, "%d", f.value);
    d.drawText(kMargin + 4, y + 6, f.label, sel ? kInk : kText, kTextSize);
    d.drawText(200, y + 6, v, sel ? kInk : kText, kTextSize);
  }
  drawFooter(d, cur_ == fieldCount_ - 1 ? "A- C+  B: save" : "A- C+  B: next");
}

void ParentMenu::renderNewEgg(Display& d) const {
  drawTitle(d, "New egg");
  d.drawText(kMargin, 44, "Start over with a", kText, kTextSize);
  d.drawText(kMargin, 62, "new egg?", kText, kTextSize);
  d.drawText(kMargin, 90, "The pet will be gone.", kBad, kTextSize);
  const char* const labels[2] = {"No", "Yes"};
  for (int i = 0; i < 2; ++i) {
    const int x = i == 0 ? kNoX : kYesX;
    const bool sel = i == selected_;
    if (sel) d.fillRect(x, kBtnY, kBtnW, kBtnH, kHighlight);
    else d.drawRect(x, kBtnY, kBtnW, kBtnH, kDim);
    const int tw = static_cast<int>(std::strlen(labels[i])) * kGlyph;
    d.drawText(x + (kBtnW - tw) / 2, kBtnY + 14, labels[i], sel ? kInk : kText, kTextSize);
  }
  drawFooter(d, "A/C choose  B: confirm");
}

}  // namespace petcore
