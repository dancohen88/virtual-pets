#pragma once
// The shop (docs/design.md, "Shop"): the smallest form, a list of items with prices and a buy
// button. This is its game side: the catalogue, and what the pet owns (Inventory, saved in its
// own section). Coins come from the morning allowance (Simulation). No real money, ever.
//
// Launch stock: 3 treats (used up; each pet has a secret favourite, PetTraits), 2 toys
// (permanent; the ball is free) and 2 home skins per pet (permanent, the big goal).
// Item order is part of the save format: append new items, never reorder.

#include <cstdint>

#include "petcore/Save.h"
#include "petcore/Tuning.h"

namespace petcore {

enum class ItemKind : uint8_t { Treat, Toy, Skin };

enum class ShopItem : uint8_t {
  CheeseCube = 0,
  ChickenJerky,
  PeanutCookie,
  SqueakyToy,
  Rope,
  Skin1,
  Skin2,
  Count
};
constexpr int kShopItemCount = static_cast<int>(ShopItem::Count);
constexpr int kShopTreatCount = 3;  // the first three items, in order
constexpr int kShopToyCount = 2;
constexpr int kShopSkinCount = 2;

struct ItemInfo {
  const char* name;  // shown in the shop (skins get each pet's own names with their art)
  ItemKind kind;
  int slot;          // index within its kind
  int price;         // coins
};

constexpr ItemInfo kCatalogue[kShopItemCount] = {
    {"Cheese cube", ItemKind::Treat, 0, tuning::kPriceTreatCheap},
    {"Chicken jerky", ItemKind::Treat, 1, tuning::kPriceTreatMid},
    {"Peanut cookie", ItemKind::Treat, 2, tuning::kPriceTreatDear},
    {"Squeaky toy", ItemKind::Toy, 0, tuning::kPriceSqueakyToy},
    {"Rope", ItemKind::Toy, 1, tuning::kPriceRope},
    {"Mystery room", ItemKind::Skin, 0, tuning::kPriceSkin1},  // surprises until their art comes
    {"Secret room", ItemKind::Skin, 1, tuning::kPriceSkin2},
};

inline const ItemInfo& itemInfo(ShopItem item) { return kCatalogue[static_cast<int>(item)]; }

// Can the shop sell it yet? Treats always; toys and skins once their play and art exist (until
// then the shelf shows them with a "Soon" tag). Simulation::buy doesn't check: the shop does.
inline bool onSale(ShopItem item) {
  switch (itemInfo(item).kind) {
    case ItemKind::Treat: return true;
    case ItemKind::Toy: return tuning::kToysOnSale;
    case ItemKind::Skin: return tuning::kSkinsOnSale;
  }
  return false;
}

// What the pet owns. Shop treats are separate from the free daily biscuits (the stash).
struct Inventory {
  int treats[kShopTreatCount] = {};
  bool toys[kShopToyCount] = {};
  bool skins[kShopSkinCount] = {};
  int skinWorn = -1;  // -1: the home as it came

  bool owns(ShopItem item) const {
    const ItemInfo& i = itemInfo(item);
    switch (i.kind) {
      case ItemKind::Treat: return treats[i.slot] > 0;
      case ItemKind::Toy: return toys[i.slot];
      case ItemKind::Skin: return skins[i.slot];
    }
    return false;
  }
  // Can this be bought at all (ignoring coins)? Permanent items once; treats up to a full tin.
  bool canAdd(ShopItem item) const {
    const ItemInfo& i = itemInfo(item);
    if (i.kind == ItemKind::Treat) return treats[i.slot] < tuning::kShopTreatMax;
    return !owns(item);
  }
  void add(ShopItem item) {
    const ItemInfo& i = itemInfo(item);
    switch (i.kind) {
      case ItemKind::Treat: ++treats[i.slot]; break;
      case ItemKind::Toy: toys[i.slot] = true; break;
      case ItemKind::Skin: skins[i.slot] = true; break;
    }
  }

  // The Shop section (SaveTag::Shop): fields in this order forever, new ones appended.
  void save(SaveWriter& w) const {
    for (int t : treats) w.i32(t);
    for (bool b : toys) w.flag(b);
    for (bool b : skins) w.flag(b);
    w.i32(skinWorn);
  }
  void load(SaveReader& r) {
    for (int& t : treats) r.i32(t, 0, tuning::kShopTreatMax);
    for (bool& b : toys) r.flag(b);
    for (bool& b : skins) r.flag(b);
    r.i32(skinWorn, -1, kShopSkinCount - 1);
    if (skinWorn >= 0 && !skins[skinWorn]) skinWorn = -1;
  }
};

}  // namespace petcore
