#include "core/item/item_definitions.h"

#include <memory>
#include <utility>

#include "core/effect/effects.h"

namespace deckbuilder {

namespace {

using std::make_unique;

struct ItemRow {
  const char* id;
  const char* name;
};

// 图鉴顺序。新增一种墨丸：这里加一行，RegisterAllItems 里加一条定义。
const ItemRow kItems[] = {
    {"pill_cinnabar", "朱砂丸"}, {"pill_ink", "凝墨丸"},
    {"pill_life", "续命丸"},     {"pill_clear", "清心丸"},
    {"pill_vigor", "提神丸"},    {"pill_blight", "蚀骨丸"},
    {"pill_crack", "裂纸丸"},    {"pill_daze", "晕墨丸"},
    {"pill_stroke", "运笔丸"},
};

const char* NameOf(const char* id) {
  for (const ItemRow& row : kItems) {
    if (std::string(row.id) == id) {
      return row.name;
    }
  }
  return "";
}

// 墨丸复用 Card 的效果和说明，费用固定为零，存放在独立的道具库。
void Define(CardLibrary& library, const char* id, TargetType target,
            std::unique_ptr<Effect> effect) {
  library.Add(make_unique<Card>(id, NameOf(id), 0, CardType::kSkill, target,
                                Effects(std::move(effect)),
                                CardRarity::kSpecial));
}

}  // namespace

void RegisterAllItems(CardLibrary& library) {
  Define(library, "pill_cinnabar", TargetType::kSingleEnemy,
         make_unique<DamageEffect>(15));
  Define(library, "pill_ink", TargetType::kSelf, make_unique<BlockEffect>(12));
  Define(library, "pill_life", TargetType::kSelf, make_unique<HealEffect>(12));
  Define(library, "pill_clear", TargetType::kNone, make_unique<DrawEffect>(3));
  Define(library, "pill_vigor", TargetType::kNone,
         make_unique<GainEnergyEffect>(2));
  Define(library, "pill_blight", TargetType::kAllEnemies,
         make_unique<PoisonAllEffect>(4));
  Define(library, "pill_crack", TargetType::kSingleEnemy,
         make_unique<ApplyStatusEffect>(StatusType::kFracture, 3));
  Define(library, "pill_daze", TargetType::kAllEnemies,
         make_unique<ApplyStatusAllEffect>(StatusType::kDaze, 2));
  Define(library, "pill_stroke", TargetType::kNone,
         make_unique<WriteStrokeEffect>());
}

std::vector<std::string> AllItemIds() {
  std::vector<std::string> ids;
  for (const ItemRow& row : kItems) {
    ids.push_back(row.id);
  }
  return ids;
}

}  // namespace deckbuilder
