#include "petcore/FeedView.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace petcore {

namespace {
constexpr float kOffscreen = 60.0f;  // the bowl slides in from this far past the screen's right
const uint16_t kKibble = rgb565(150, 88, 40);
const uint16_t kKibbleDark = rgb565(96, 52, 22);
const uint16_t kBowl = rgb565(196, 62, 52);      // placeholder bowl: red enamel
const uint16_t kBowlRim = rgb565(232, 120, 100);
const uint16_t kBowlInside = rgb565(120, 34, 30);
const uint16_t kInk = rgb565(48, 28, 20);
const uint16_t kBiscuit = rgb565(222, 170, 96);
const uint16_t kStar = rgb565(255, 220, 80);
const uint16_t kCrumb = rgb565(200, 150, 80);
const uint16_t kHeart = rgb565(255, 111, 142);
const uint16_t kBubble = rgb565(255, 255, 255);
const uint16_t kYum = rgb565(201, 79, 79);
constexpr float kMomentS = 2.2f, kFavouriteMomentS = 3.0f;
const char* const kTreatProp[3] = {"props/treat_cheese", "props/treat_jerky", "props/treat_cookie"};
const char* const kTreatMd[3] = {"ui/shop_cheese_md", "ui/shop_jerky_md", "ui/shop_cookie_md"};
constexpr float kDeg = 57.2957795f;
}  // namespace

FeedView::FeedView(Display& display, ImageCache& images, HomeView& home, float petX, float petY,
                   const Rect& petBounds)
    : display_(display), images_(images), home_(home) {
  const float floor = static_cast<float>(home_.floorY());
  // The bowl's box from its layers' real extents around their anchor (the base reaches a little
  // below the anchor, in perspective); placeholder: a box sitting on the anchor.
  bowlBox_ = {-static_cast<int>(bowlHalfW_), -static_cast<int>(bowlH_), 2 * static_cast<int>(bowlHalfW_),
              static_cast<int>(bowlH_)};
  bool first = true;
  for (const char* layer : {"bowl/empty", "bowl/low", "bowl/half", "bowl/full", "bowl/front"}) {
    Sprite s;
    if (!images_.info(layer, s)) continue;
    const Rect r{s.ox, s.oy, s.w, s.h};
    bowlBox_ = first ? r : unite(bowlBox_, r);
    first = false;
  }
  if (!first) {
    bowlHalfW_ = static_cast<float>(bowlBox_.w) * 0.5f;
    bowlH_ = static_cast<float>(-bowlBox_.y);  // anchor to the rim's top: where kibble pours in
  }
  place(petX, petY, petBounds, "baby");
}

void FeedView::place(float petX, float petY, const Rect& petBounds, const char* group) {
  const float floor = static_cast<float>(home_.floorY());
  char name[24];
  auto point = [&](const char* p, Sprite& out) {
    std::snprintf(name, sizeof name, "%s/%s", group, p);
    return images_.info(name, out);
  };
  // First guess until the art says where the snout reaches: just in front of the pet's right
  // side, on the floor a little nearer the viewer than its feet.
  const float right = static_cast<float>(petBounds.empty() ? petX + 50 : petBounds.right());
  bowlX_ = right - bowlHalfW_ * 0.6f;
  if (bowlX_ + bowlHalfW_ > display_.width() - 4) bowlX_ = display_.width() - 4 - bowlHalfW_;
  bowlY_ = floor + 14.0f;

  // The biscuit waits at the bottom, clear of the pet's feet; the mouth and head are guessed from
  // the pet's box the same way.
  restX_ = petBounds.empty() ? petX - 90.0f : static_cast<float>(petBounds.x) + 10.0f;
  if (restX_ < 24.0f) restX_ = 24.0f;
  restY_ = static_cast<float>(display_.height()) - 22.0f;
  const float top = static_cast<float>(petBounds.empty() ? floor - 100 : petBounds.y);
  const float h = floor - top;
  target_.mouthX = petX;
  target_.mouthY = top + h * 0.45f;
  target_.headX = petX;
  target_.headY = top + h * 0.18f;
  // The art's own points win over the guesses: "<group>/@mouth", "@head", "@bowl" are
  // offsets from the pet's anchor (its feet, standing on the floor: see BabyView's awake spot).
  Sprite pt;
  if (point("@mouth", pt)) {
    target_.mouthX = petX + pt.ox;
    target_.mouthY = petY + pt.oy;
  }
  if (point("@head", pt)) {
    target_.headX = petX + pt.ox;
    target_.headY = petY + pt.oy;
  }
  if (point("@bowl", pt)) {
    bowlX_ = petX + pt.ox;
    bowlY_ = petY + pt.oy;
  }
  // With the art's mouth known, the biscuit waits on the open floor just ahead of the face: a toss
  // up and a little back drops it into the jaws (caught only on the way down; see TreatToss), and a
  // miss lands where the pet can gobble it.
  if (point("@mouth", pt)) {
    restX_ = target_.mouthX + 30.0f;
    restY_ = static_cast<float>(display_.height()) - 16.0f;
    target_.floorY = restY_;
  }
  if (restX_ > display_.width() - 24.0f) restX_ = display_.width() - 24.0f;
  target_.floorY = restY_;
  target_.left = 10.0f;
  target_.right = static_cast<float>(display_.width()) - 10.0f;
}

Rect FeedView::bowlRect(float x) const {
  constexpr int kPad = 3;  // sub-pixel placement while sliding
  return {static_cast<int>(x) + bowlBox_.x - kPad, static_cast<int>(bowlY_) + bowlBox_.y - kPad,
          bowlBox_.w + 2 * kPad, bowlBox_.h + 2 * kPad};
}

float FeedView::bowlSlideX(const Meal& meal) const {
  const float off = static_cast<float>(display_.width()) + kOffscreen;
  switch (meal.phase()) {
    case Meal::Phase::BowlIn:
      return off + (bowlX_ - off) * fx::easeOutBack(meal.phaseProgress());
    case Meal::Phase::BowlOut:
      return bowlX_ + (off - bowlX_) * fx::easeInBack(meal.phaseProgress());
    case Meal::Phase::Done: return off;
    default: return bowlX_;
  }
}

bool FeedView::hitBowl(int x, int y) const {
  constexpr int kSlop = 20;
  const Rect r = bowlRect(bowlX_);
  return x >= r.x - kSlop && x < r.right() + kSlop && y >= r.y - kSlop - 20 &&
         y < r.bottom() + kSlop;
}

void FeedView::update(float dt, const Meal* meal, const TreatToss* toss) {
  bowlVisible_ = meal && meal->phase() != Meal::Phase::Done;
  bowlSliding_ = meal && (meal->phase() == Meal::Phase::BowlIn || meal->phase() == Meal::Phase::BowlOut);
  treatVisible_ = toss && toss->phase() != TreatToss::Phase::Caught;
  if (toss) {
    treatX_ = toss->x();
    treatY_ = toss->y();
  }
  if (meal && meal->phase() == Meal::Phase::Pouring) {
    // A stream of kibble from above, landing in the bowl.
    pourT_ += dt;
    while (pourT_ > 0.03f) {
      pourT_ -= 0.03f;
      fx::Emit e;
      e.x = bowlX_ + particles_.rng().range(-6.0f, 6.0f);
      e.y = bowlY_ - bowlH_ - 70.0f;
      e.vx = particles_.rng().range(-15.0f, 15.0f);
      e.vy = 80.0f;
      e.gravity = 900.0f;
      e.life = 0.3f;  // gone just as it reaches the bowl
      e.size = 2.5f;
      e.color = particles_.rng().unit() < 0.5f ? kKibble : kKibbleDark;
      particles_.emit(e);
    }
  } else {
    pourT_ = 0.0f;
  }
  particles_.update(dt);
  if (momentS_ > 0.0f) momentS_ = momentS_ > dt ? momentS_ - dt : 0.0f;
}

void FeedView::gulped(int spills) {
  // Kibble bouncing out of the bowl and onto the floor.
  fx::Emit e;
  e.gravity = 700.0f;
  e.life = 0.45f;
  e.size = 2.5f;
  e.color = kKibble;
  for (int i = 0; i < spills; ++i) {
    e.x = bowlX_ + particles_.rng().range(-bowlHalfW_ * 0.5f, bowlHalfW_ * 0.5f);
    e.y = bowlY_ - bowlH_;
    const float side = particles_.rng().unit() < 0.5f ? -1.0f : 1.0f;
    e.vx = side * particles_.rng().range(60.0f, 140.0f);
    e.vy = -particles_.rng().range(120.0f, 220.0f);
    particles_.emit(e);
  }
}

void FeedView::bonked(float x, float y) {
  fx::Emit star;
  star.kind = fx::ParticleKind::Sparkle;
  star.color = kStar;
  star.size = 5.0f;
  star.life = 0.6f;
  star.drag = 2.0f;
  particles_.burst(x, y, 6, 160.0f, star, 160.0f, -90.0f);
}

void FeedView::celebrate(int kind, bool favourite) {
  momentKind_ = kind;
  momentFav_ = favourite;
  momentS_ = momentLen_ = favourite ? kFavouriteMomentS : kMomentS;
  // A sparkle at the mouth and a few hearts rising (not many: "overdone" in the mockup).
  fx::Emit star;
  star.kind = fx::ParticleKind::Sparkle;
  star.color = kStar;
  star.size = 5.0f;
  star.life = 0.5f;
  star.drag = 2.5f;
  particles_.burst(target_.mouthX, target_.mouthY, favourite ? 5 : 3, 110.0f, star, 120.0f, -90.0f);
  fx::Emit heart;
  heart.kind = fx::ParticleKind::Heart;
  heart.color = kHeart;
  heart.size = 4.0f;
  heart.life = 1.3f;
  heart.drag = 0.6f;
  const int hearts = favourite ? 4 : 2;
  for (int i = 0; i < hearts; ++i) {
    heart.x = target_.mouthX - 16.0f + 32.0f * i / (hearts > 1 ? hearts - 1 : 1) + particles_.rng().range(-4.0f, 4.0f);
    heart.y = target_.mouthY - 6.0f;
    heart.vx = particles_.rng().range(-10.0f, 10.0f);
    heart.vy = -particles_.rng().range(40.0f, 60.0f);
    particles_.emit(heart);
  }
}

// The thought bubble: above and behind the head, so it never covers the face.
Rect FeedView::momentRect() const {
  const int w = 96, h = 46;
  int x = static_cast<int>(target_.headX) - w + 10, y = static_cast<int>(target_.headY) - h - 30;
  if (x < 4) x = 4;
  if (y < 30) y = 30;  // under the clock
  return {x, y, w, h + 16};  // the two little puffs hang below it
}

void FeedView::drawMoment() {
  const float age = momentLen_ - momentS_;
  if (age < 0.3f) return;  // the snap and the sparkle first
  const Rect r = momentRect();
  const int w = r.w, h = 46;
  // Rounded by three overlapping shapes, inked, then the puffs leading down to the head.
  display_.fillEllipse(r.x + 14, r.y + h / 2, 14, h / 2, kInk);
  display_.fillEllipse(r.x + w - 14, r.y + h / 2, 14, h / 2, kInk);
  display_.fillRect(r.x + 14, r.y, w - 28, h, kInk);
  display_.fillEllipse(r.x + 14, r.y + h / 2, 12, h / 2 - 2, kBubble);
  display_.fillEllipse(r.x + w - 14, r.y + h / 2, 12, h / 2 - 2, kBubble);
  display_.fillRect(r.x + 14, r.y + 2, w - 28, h - 4, kBubble);
  display_.fillEllipse(r.x + w - 20, r.y + h + 5, 5, 4, kInk);
  display_.fillEllipse(r.x + w - 20, r.y + h + 5, 4, 3, kBubble);
  display_.fillEllipse(r.x + w - 12, r.y + h + 12, 3, 3, kInk);
  display_.fillEllipse(r.x + w - 12, r.y + h + 12, 2, 2, kBubble);
  // The treat, then what it thinks of it.
  const int px = r.x + 24, py = r.y + h / 2;
  if (momentKind_ >= 0 && momentKind_ < 3) {
    if (const Image* img = home_.plain(kTreatProp[momentKind_])) {
      display_.drawImage(img->pixels.data(), img->w, img->h, static_cast<float>(px), static_cast<float>(py),
                         img->w * 0.5f, img->h * 0.5f);
    } else if (const Image* md = home_.plain(kTreatMd[momentKind_])) {
      const float k = 26.0f / static_cast<float>(md->w > md->h ? md->w : md->h);
      display_.drawImage(md->pixels.data(), md->w, md->h, static_cast<float>(px), static_cast<float>(py),
                         md->w * 0.5f, md->h * 0.5f, 0.0f, k, k);
    } else {
      display_.fillEllipse(px, py, 9, 7, kBiscuit);
    }
  }
  if (momentFav_) {
    display_.drawText(r.x + 44, r.y + 7, "Yum", kInk, 2);
    display_.drawText(r.x + 44, r.y + 25, "yum!", kYum, 2);
  } else {
    display_.drawText(r.x + 42, r.y + 16, "Mmm!", kInk, 2);
  }
}

void FeedView::caught(float x, float y) {
  fx::Emit crumb;
  crumb.color = kCrumb;
  crumb.size = 2.0f;
  crumb.life = 0.4f;
  crumb.gravity = 600.0f;
  particles_.burst(x, y, 5, 120.0f, crumb, 140.0f, 90.0f);
}

void FeedView::drawBowl(float x, const char* layer, float foodLeft) {
  char name[16];
  std::snprintf(name, sizeof name, "bowl/%s", layer);
  const Image* img = home_.lit(name);
  if (!img && std::strcmp(layer, "low") == 0) img = home_.lit("bowl/half");  // older packs
  if (img) {
    display_.drawImage(img->pixels.data(), img->w, img->h, x, bowlY_, static_cast<float>(-img->ox),
                       static_cast<float>(-img->oy));
    return;
  }
  if (std::strcmp(layer, "front") == 0) return;  // the placeholder has no separate rim
  // Placeholder: a squat enamel dish seen from slightly above, a heap of kibble in it.
  const int cx = static_cast<int>(x), by = static_cast<int>(bowlY_);
  const int hw = static_cast<int>(bowlHalfW_), h = static_cast<int>(bowlH_);
  display_.fillEllipse(cx, by - 3, hw, 4, kInk);
  display_.fillRect(cx - hw + 3, by - h + 5, 2 * hw - 6, h - 7, kBowl);
  display_.fillEllipse(cx, by - h + 5, hw, 6, kBowlRim);
  display_.fillEllipse(cx, by - h + 5, hw - 4, 4, kBowlInside);
  if (foodLeft > 0.0f) {
    const int heap = static_cast<int>(3 + 6 * foodLeft);
    display_.fillEllipse(cx, by - h + 4, static_cast<int>((hw - 5) * (0.5f + 0.5f * foodLeft)), heap,
                         kKibble);
    for (int i = -2; i <= 2; ++i) display_.fillEllipse(cx + i * 5, by - h + 3 - (i & 1) * 2, 2, 2, kKibbleDark);
  }
}

void FeedView::drawTreat(float x, float y, float spin) {
  const Image* img = treatKind_ >= 0 && treatKind_ < 3 ? home_.lit(kTreatProp[treatKind_]) : home_.lit("props/biscuit");
  if (img) {
    display_.drawImage(img->pixels.data(), img->w, img->h, x, y, img->w * 0.5f, img->h * 0.5f,
                       spin * kDeg);
    return;
  }
  // Placeholder: a bone-shaped biscuit, its two knobbly ends turning with the spin.
  const float c = std::cos(spin), s = std::sin(spin);
  const int ex = static_cast<int>(9 * c), ey = static_cast<int>(9 * s);
  const int cx = static_cast<int>(x), cy = static_cast<int>(y);
  display_.drawLine(cx - ex, cy - ey, cx + ex, cy + ey, kInk);
  for (int side : {-1, 1}) {
    const int kx = cx + side * ex, ky = cy + side * ey;
    display_.fillEllipse(kx - static_cast<int>(3 * s), ky + static_cast<int>(3 * c), 4, 4, kInk);
    display_.fillEllipse(kx + static_cast<int>(3 * s), ky - static_cast<int>(3 * c), 4, 4, kInk);
    display_.fillEllipse(kx - static_cast<int>(3 * s), ky + static_cast<int>(3 * c), 3, 3, kBiscuit);
    display_.fillEllipse(kx + static_cast<int>(3 * s), ky - static_cast<int>(3 * c), 3, 3, kBiscuit);
  }
  for (int t = -1; t <= 1; ++t) {
    display_.fillEllipse(cx + t * ex / 2, cy + t * ey / 2, 3, 3, kBiscuit);
  }
}

void FeedView::renderBehind(const Meal* meal) {
  if (!meal || meal->phase() == Meal::Phase::Done) return;
  // Empty until the pour lands; then full, half, low, empty as the gulps go down, so even the
  // sausage dog's three gulps each take visible food away.
  float food = meal->foodLeft();
  if (meal->phase() == Meal::Phase::Pouring && meal->phaseProgress() <= 0.4f) food = 0.0f;
  const char* layer = food > 0.7f ? "full" : food > 0.4f ? "half" : food > 0.0f ? "low" : "empty";
  const float x = bowlSlideX(*meal);
  // A small contact shadow, as under the baby, so the bowl sits on the floor.
  display_.shadeEllipse(static_cast<int>(x), static_cast<int>(bowlY_), static_cast<int>(bowlHalfW_ * 0.9f), 4,
                        0.75f);
  drawBowl(x, layer, food);
}

void FeedView::render(const Meal* meal, const TreatToss* toss) {
  if (meal && meal->phase() != Meal::Phase::Done) drawBowl(bowlSlideX(*meal), "front", 0.0f);
  particles_.render(display_);
  if (toss && toss->phase() != TreatToss::Phase::Caught) drawTreat(toss->x(), toss->y(), toss->spin());
  if (momentS_ > 0.0f) drawMoment();
}

void FeedView::addDirty(DirtyRects& d) {
  // The bowl, the biscuit and the particles are small: redraw their boxes every frame they're
  // up, plus last frame's boxes so whatever moved away is erased.
  Rect now[4];
  int n = 0;
  if (momentS_ > 0.0f) now[n++] = momentRect();
  // While it slides, its whole path is one box (cheap: it's short and low); then just the bowl,
  // whose kibble heap shrinks gulp by gulp.
  if (bowlVisible_) {
    // The slide's "back" easing overshoots the spot (and winds up before leaving) by ~10% of the
    // distance: cover that too, or the device leaves a smear of bowl behind.
    const float off = static_cast<float>(display_.width()) + kOffscreen;
    const float overshoot = 0.12f * (off - bowlX_) + 4.0f;
    now[n++] = bowlSliding_ ? unite(bowlRect(bowlX_ - overshoot), bowlRect(off)) : bowlRect(bowlX_);
  }
  if (treatVisible_) {
    const int r = 20;  // the 26 x 16 biscuit spun any way, plus rounding
    now[n++] = {static_cast<int>(treatX_) - r, static_cast<int>(treatY_) - r, 2 * r, 2 * r};
  }
  int x0, y0, x1, y1;
  if (particles_.bounds(x0, y0, x1, y1)) now[n++] = {x0, y0, x1 - x0, y1 - y0};
  for (int i = 0; i < shownN_; ++i) d.add(shown_[i]);
  for (int i = 0; i < n; ++i) d.add(now[i]);
  for (int i = 0; i < n; ++i) shown_[i] = now[i];
  shownN_ = n;
}

}  // namespace petcore
