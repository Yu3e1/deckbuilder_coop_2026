#include "core/item/item_definitions.h"

#include <memory>
#include <utility>

#include "core/effect/effects.h"

namespace deckbuilder {

namespace {

using EffectList = std::vector<std::unique_ptr<Effect>>;

template <typename EffectT, typename... Args>
std::unique_ptr<Effect> Make(Args&&... args) {
  return std::unique_ptr<Effect>(new EffectT(std::forward<Args>(args)...));
}

// 墨丸都只有一个效果，所以不需要 card_definitions.cc 里那个可变参数的
// Effects()。
void Define(CardLibrary& library, const char* id, const char* name,
            TargetType target, std::unique_ptr<Effect> effect) {
  EffectList effects;
  effects.push_back(std::move(effect));
  library.Add(std::unique_ptr<const Card>(
      new Card(id, name, 0, CardType::kSkill, target, std::move(effects),
               CardRarity::kSpecial)));
}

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

}  // namespace

void RegisterAllItems(CardLibrary& library) {
  const auto define = [&library](const char* id, TargetType target,
                                 std::unique_ptr<Effect> effect) {
    Define(library, id, NameOf(id), target, std::move(effect));
  };
  define("pill_cinnabar", TargetType::kSingleEnemy, Make<DamageEffect>(15));
  define("pill_ink", TargetType::kSelf, Make<BlockEffect>(12));
  define("pill_life", TargetType::kSelf, Make<HealEffect>(12));
  define("pill_clear", TargetType::kNone, Make<DrawEffect>(3));
  define("pill_vigor", TargetType::kNone, Make<GainEnergyEffect>(2));
  define("pill_blight", TargetType::kAllEnemies, Make<PoisonAllEffect>(4));
  define("pill_crack", TargetType::kSingleEnemy,
         Make<ApplyStatusEffect>(StatusType::kFracture, 3));
  define("pill_daze", TargetType::kAllEnemies,
         Make<ApplyStatusAllEffect>(StatusType::kDaze, 2));
  define("pill_stroke", TargetType::kNone, Make<WriteStrokeEffect>());
}

std::vector<std::string> AllItemIds() {
  std::vector<std::string> ids;
  for (const ItemRow& row : kItems) {
    ids.push_back(row.id);
  }
  return ids;
}

}  // namespace deckbuilder
