#pragma once
// The parent menu (docs/design.md, "Time"): how a parent sets the device up before giving it,
// and corrects it afterwards, without a computer. Opened by a hidden knock (App::kMenuKnock),
// guarded by a 4-digit PIN the parent chooses the first time (there is no default). Presentation
// and settings only: it never touches the pet's needs. It covers the whole screen and takes all
// input while open, in plain light text at size 2 and up (the screen is 2" across).
//
// Buttons come first: A / C change the current digit, field or selection, B confirms or moves on.
// Taps work on the list and the new-egg question. ParentMenu keeps working copies of the schedule
// and settings; each finished change is handed to App as a Commit (App applies it to Life, the
// clock and the save), so this class stays free of Life and Clock.

#include <cstdint>

#include "petcore/Platform.h"
#include "petcore/Schedule.h"
#include "petcore/Settings.h"

namespace petcore {

class ParentMenu {
 public:
  static constexpr int kTimeoutFrames = 30 * 30;  // 30 s untouched closes it (~30 fps)
  static constexpr int kNoticeFrames = 45;        // a wrong PIN, a mismatch: shown ~1.5 s

  enum class Screen { Closed, PinEnter, PinChoose, PinConfirm, Notice, List, Edit, NewEgg };
  enum class Item { Time, Weekdays, Weekends, Holiday, Alerts, NewEgg, ChangePin, Exit, Count };
  enum class EditKind { DateTime, Weekdays, Weekends };

  // A finished change for App to apply.
  struct Commit {
    enum class Kind { None, TimeSet, ScheduleSet, SettingsSet, NewEgg } kind = Kind::None;
    int64_t timeMs = 0;  // TimeSet: the corrected local time
    Schedule schedule;   // ScheduleSet (holiday included)
    Settings settings;   // SettingsSet
  };

  // Open: asks for the PIN, or to choose one if none is set yet.
  void open(const Settings& settings, const Schedule& schedule, int64_t nowMs);
  void close() { screen_ = Screen::Closed; }
  bool isOpen() const { return screen_ != Screen::Closed; }

  // One frame (while open): input, then the timeouts. `nowMs` is the clock's current reading.
  void update(const InputFrame& in, int64_t nowMs);
  bool takeCommit(Commit& out);
  bool takeRedraw() {  // true once after anything that needs the whole screen drawn again
    const bool r = redraw_;
    redraw_ = false;
    return r;
  }
  void render(Display& display) const;

  // For tests and the recorder.
  Screen screen() const { return screen_; }
  int selected() const { return selected_; }
  int digitPos() const { return pos_; }
  int editField() const { return cur_; }
  EditKind editKind() const { return editKind_; }
  const Settings& settings() const { return settings_; }
  const Schedule& schedule() const { return schedule_; }

  // Layout shared with the hit test.
  static constexpr int kListTop = 28, kRowH = 25, kTextSize = 2;

 private:
  struct Field {
    const char* label;
    int value, lo, hi, step;
    enum class Fmt { Plain, Pad2, Clock } fmt;
  };

  void enterDigits(Screen s);
  void digitInput(const InputFrame& in);
  void submitDigits();
  void notice(const char* text, Screen next);
  void listInput(const InputFrame& in);
  void choose(Item item);
  void openEdit(EditKind kind);
  void editInput(const InputFrame& in);
  void saveEdit();
  void bump(Field& f, int dir);
  void fixDay();
  void newEggInput(const InputFrame& in);
  void newEggAnswer(bool yes);
  void commit(Commit::Kind kind);
  void toList() {
    screen_ = Screen::List;
    redraw_ = true;
  }
  int pinValue() const;
  void drawTitle(Display& d, const char* title) const;
  void drawFooter(Display& d, const char* text) const;
  void renderDigits(Display& d) const;
  void renderList(Display& d) const;
  void renderEdit(Display& d) const;
  void renderNewEgg(Display& d) const;

  Screen screen_ = Screen::Closed;
  Settings settings_;
  Schedule schedule_;
  int64_t nowMs_ = 0;
  bool redraw_ = false;
  int idle_ = 0;

  int digits_[kPinDigits] = {};
  int pos_ = 0;
  int firstPin_ = 0;  // the PIN as entered the first time, while confirming

  const char* noticeText_ = "";
  int noticeFrames_ = 0;
  Screen afterNotice_ = Screen::Closed;

  int selected_ = 0;  // list row; in the new-egg question 0 = No, 1 = Yes
  EditKind editKind_ = EditKind::DateTime;
  Field fields_[5];
  int fieldCount_ = 0;
  int cur_ = 0;

  Commit pending_;
  bool hasPending_ = false;
};

}  // namespace petcore
