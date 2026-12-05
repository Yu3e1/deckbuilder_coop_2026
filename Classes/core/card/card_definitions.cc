#include "core/card/card_definitions.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/effect/effects.h"

namespace deckbuilder {

namespace {

using EffectList = std::vector<std::unique_ptr<Effect>>;

// 创建一个效果对象。写成模板是为了让下面的牌表读起来像数据：
//   Make<DamageEffect>(6)、Make<PoisonEffect>(4)。
template <typename EffectT, typename... Args>
std::unique_ptr<Effect> Make(Args&&... args) {
  return std::unique_ptr<Effect>(new EffectT(std::forward<Args>(args)...));
}

// 把若干个效果装进一个列表，按书写顺序结算。
// std::unique_ptr 不能放进花括号初始化列表，所以用可变参数模板逐个移进去。
template <typename... Ts>
EffectList Effects(Ts... effects) {
  EffectList list;
  const int expand[] = {0, (list.push_back(std::move(effects)), 0)...};
  (void)expand;
  return list;
}

// 一张牌不随精修变化的部分。
struct CardSpec {
  const char* id;
  const char* name;
  int cost;
  CardType type;
  TargetType target;
  CardRarity rarity;
  // 「成字」玩法里这张牌带的笔画，精修版相同。
  Stroke stroke;
};

constexpr int kSameCost = -1;

// 定义一张牌和它的精修版。精修版的效果单独写一份；多数牌精修后费用
// 不变，少数牌是费用减 1（upgraded_cost）。
void Define(CardLibrary& library, const CardSpec& spec, EffectList base,
            EffectList upgraded, int upgraded_cost = kSameCost,
            CardTraits traits = {}) {
  const std::string upgraded_id = UpgradedId(spec.id);
  library.Add(std::unique_ptr<const Card>(new Card(
      spec.id, spec.name, spec.cost, spec.type, spec.target, std::move(base),
      spec.rarity, traits, upgraded_id, spec.stroke)));
  library.Add(std::unique_ptr<const Card>(new Card(
      upgraded_id, std::string(spec.name) + "+",
      upgraded_cost == kSameCost ? spec.cost : upgraded_cost, spec.type,
      spec.target, std::move(upgraded), spec.rarity, traits, "", spec.stroke)));
}

// 定义一张废牌：没有效果，不能精修。
void DefineJunk(CardLibrary& library, const char* id, const char* name,
                int cost, CardTraits traits) {
  library.Add(std::unique_ptr<const Card>(
      new Card(id, name, cost, CardType::kStatus, TargetType::kNone,
               EffectList(), CardRarity::kSpecial, traits, "")));
}

const CardType kAttack = CardType::kAttack;
const CardType kSkill = CardType::kSkill;
const TargetType kEnemy = TargetType::kSingleEnemy;
const TargetType kAllEnemies = TargetType::kAllEnemies;
const TargetType kSelf = TargetType::kSelf;
const TargetType kAlly = TargetType::kAlly;
const TargetType kNoTargetNeeded = TargetType::kNone;
const CardRarity kStarter = CardRarity::kStarter;
const CardRarity kCommon = CardRarity::kCommon;
const CardRarity kRare = CardRarity::kRare;
// 笔画。分配的原则：每名角色的四种初始牌各带横、撇、捺、点中的一种，
// 「竖」只出现在奖励牌上，所以牌组里有了带竖的牌，字帖才会出现需要竖的字。
const Stroke kHeng = Stroke::kHeng;
const Stroke kShu = Stroke::kShu;
const Stroke kPie = Stroke::kPie;
const Stroke kNa = Stroke::kNa;
const Stroke kDian = Stroke::kDian;
const Stroke kNoStroke = Stroke::kNone;

CardTraits Exhaust() {
  CardTraits traits;
  traits.exhaust = true;
  return traits;
}

// ---- 砚卫：护盾越滚越厚，再把护盾变成伤害 ----
void RegisterInkguardCards(CardLibrary& library) {
  // 初始牌
  Define(library, {"brushstroke", "挥毫", 1, kAttack, kEnemy, kStarter, kPie},
         Effects(Make<DamageEffect>(5)), Effects(Make<DamageEffect>(7)));
  Define(library, {"paper_press", "镇纸", 1, kSkill, kSelf, kStarter, kHeng},
         Effects(Make<BlockEffect>(5)), Effects(Make<BlockEffect>(7)));
  Define(library,
         {"guard_strike", "以守为攻", 1, kAttack, kEnemy, kStarter, kNa},
         Effects(Make<DamageFromBlockEffect>()),
         Effects(Make<DamageFromBlockEffect>()), 0);
  Define(library, {"grind_ink", "研墨", 1, kSkill, kSelf, kStarter, kDian},
         Effects(Make<BlockEffect>(6), Make<DrawEffect>(1)),
         Effects(Make<BlockEffect>(8), Make<DrawEffect>(1)));

  // 普通奖励牌
  Define(library, {"heavy_stroke", "重笔", 2, kAttack, kEnemy, kCommon, kShu},
         Effects(Make<DamageEffect>(13)), Effects(Make<DamageEffect>(16)));
  Define(library, {"bronze_wall", "铜墙", 2, kSkill, kSelf, kCommon, kHeng},
         Effects(Make<BlockEffect>(12)), Effects(Make<BlockEffect>(16)));
  Define(library, {"sweep", "横扫", 1, kAttack, kAllEnemies, kCommon, kHeng},
         Effects(Make<DamageAllEffect>(4)), Effects(Make<DamageAllEffect>(6)));
  Define(library, {"unroll", "展卷", 0, kSkill, kNoTargetNeeded, kCommon, kPie},
         Effects(Make<DrawEffect>(1)),
         Effects(Make<DrawEffect>(1), Make<BlockEffect>(3)));
  Define(library, {"shield_ally", "护友", 1, kSkill, kAlly, kCommon, kShu},
         Effects(Make<TargetBlockEffect>(6)),
         Effects(Make<TargetBlockEffect>(9)));
  Define(library, {"pause_stroke", "顿笔", 1, kAttack, kEnemy, kCommon, kDian},
         Effects(Make<DamageEffect>(5),
                 Make<ApplyStatusEffect>(StatusType::kFracture, 2)),
         Effects(Make<DamageEffect>(7),
                 Make<ApplyStatusEffect>(StatusType::kFracture, 2)));
  Define(library, {"press_strike", "压纸", 1, kAttack, kEnemy, kCommon, kHeng},
         Effects(Make<DamageEffect>(4), Make<BlockEffect>(4)),
         Effects(Make<DamageEffect>(6), Make<BlockEffect>(6)));
  Define(library, {"return_stroke", "回锋", 1, kAttack, kEnemy, kCommon, kNa},
         Effects(Make<DamageEffect>(6), Make<DrawEffect>(1)),
         Effects(Make<DamageEffect>(8), Make<DrawEffect>(1)));
  Define(library, {"ink_screen", "墨障", 1, kSkill, kAllEnemies, kCommon, kShu},
         Effects(Make<BlockEffect>(4),
                 Make<ApplyStatusAllEffect>(StatusType::kDaze, 1)),
         Effects(Make<BlockEffect>(6),
                 Make<ApplyStatusAllEffect>(StatusType::kDaze, 1)));

  // 稀有奖励牌
  Define(library, {"ink_hold", "墨守", 1, kSkill, kSelf, kRare, kShu},
         Effects(Make<GainStatusEffect>(StatusType::kRetainBlock, 1,
                                        "下个回合开始时护盾全部保留")),
         Effects(Make<GainStatusEffect>(StatusType::kRetainBlock, 1,
                                        "下个回合开始时护盾全部保留")),
         0);
  Define(library, {"hidden_edge", "藏锋", 1, kSkill, kSelf, kRare, kDian},
         Effects(
             Make<GainStatusEffect>(StatusType::kStrength, 2, "获得 2 层蓄力")),
         Effects(Make<GainStatusEffect>(StatusType::kStrength, 3,
                                        "获得 3 层蓄力")));
  Define(library, {"amass", "厚积", 2, kSkill, kSelf, kRare, kHeng},
         Effects(Make<DoubleBlockEffect>()), Effects(Make<DoubleBlockEffect>()),
         1);
  Define(library,
         {"through_paper", "力透纸背", 2, kAttack, kEnemy, kRare, kShu},
         Effects(Make<DamageEffect>(7, 2)), Effects(Make<DamageEffect>(9, 2)));
  Define(library, {"gather_force", "蓄势", 1, kSkill, kSelf, kRare, kNa},
         Effects(Make<BlockEffect>(6),
                 Make<GainStatusEffect>(StatusType::kNextTurnEnergy, 1,
                                        "下回合多 1 点能量")),
         Effects(Make<BlockEffect>(8),
                 Make<GainStatusEffect>(StatusType::kNextTurnEnergy, 1,
                                        "下回合多 1 点能量")));
}

// ---- 蚀师：持续叠毒，在合适的回合把毒变成伤害、护盾或生命 ----
void RegisterBlightscribeCards(CardLibrary& library) {
  // 初始牌
  Define(library, {"needle", "点刺", 1, kAttack, kEnemy, kStarter, kDian},
         Effects(Make<DamageEffect>(5)), Effects(Make<DamageEffect>(7)));
  Define(library, {"sidestep", "侧身", 1, kSkill, kSelf, kStarter, kHeng},
         Effects(Make<BlockEffect>(5)), Effects(Make<BlockEffect>(7)));
  Define(library, {"corrode", "蚀墨", 1, kSkill, kEnemy, kStarter, kPie},
         Effects(Make<PoisonEffect>(3)), Effects(Make<PoisonEffect>(5)));
  Define(library, {"detonate", "引蚀", 1, kAttack, kEnemy, kStarter, kNa},
         Effects(Make<ConsumePoisonForDamageEffect>(2)),
         Effects(Make<ConsumePoisonForDamageEffect>(3)));

  // 普通奖励牌
  Define(library, {"venom_edge", "淬毒", 1, kAttack, kEnemy, kCommon, kDian},
         Effects(Make<DamageEffect>(3), Make<PoisonEffect>(2)),
         Effects(Make<DamageEffect>(4), Make<PoisonEffect>(3)));
  Define(library, {"suffuse", "漫染", 2, kSkill, kAllEnemies, kCommon, kHeng},
         Effects(Make<PoisonAllEffect>(3)), Effects(Make<PoisonAllEffect>(5)));
  Define(library, {"siphon", "汲取", 1, kSkill, kEnemy, kCommon, kShu},
         Effects(Make<ConsumePoisonForBlockEffect>(3, 3)),
         Effects(Make<ConsumePoisonForBlockEffect>(4, 3)));
  Define(library, {"twin_needle", "连刺", 1, kAttack, kEnemy, kCommon, kPie},
         Effects(Make<DamageEffect>(3, 2)), Effects(Make<DamageEffect>(4, 2)));
  Define(library, {"cover_ally", "援护", 1, kSkill, kAlly, kCommon, kShu},
         Effects(Make<TargetBlockEffect>(5), Make<DrawEffect>(1)),
         Effects(Make<TargetBlockEffect>(8), Make<DrawEffect>(1)));
  Define(library, {"bone_rot", "蚀骨", 1, kAttack, kEnemy, kCommon, kShu},
         Effects(Make<DamageVsStatusEffect>(6, StatusType::kPoison, 10)),
         Effects(Make<DamageVsStatusEffect>(8, StatusType::kPoison, 13)));
  Define(library, {"seep", "洇开", 1, kSkill, kEnemy, kCommon, kHeng},
         Effects(Make<SpreadPoisonEffect>()),
         Effects(Make<SpreadPoisonEffect>()), 0);
  Define(library, {"veil", "掩墨", 1, kSkill, kEnemy, kCommon, kNa},
         Effects(Make<ApplyStatusEffect>(StatusType::kDaze, 1),
                 Make<BlockEffect>(5)),
         Effects(Make<ApplyStatusEffect>(StatusType::kDaze, 2),
                 Make<BlockEffect>(7)));
  Define(library,
         {"flying_white", "飞白", 1, kAttack, kNoTargetNeeded, kCommon, kPie},
         Effects(Make<DamageRandomEffect>(3, 3)),
         Effects(Make<DamageRandomEffect>(3, 4)));

  // 稀有奖励牌
  Define(library, {"catalyze", "催化", 1, kSkill, kEnemy, kRare, kDian},
         Effects(Make<MultiplyPoisonEffect>(2)),
         Effects(Make<MultiplyPoisonEffect>(2)), 0);
  Define(library, {"flare_up", "发作", 1, kSkill, kEnemy, kRare, kShu},
         Effects(Make<TriggerPoisonEffect>()),
         Effects(Make<TriggerPoisonEffect>()), 0);
  Define(library, {"deep_rot", "入骨", 1, kSkill, kEnemy, kRare, kShu},
         Effects(Make<PoisonEffect>(5),
                 Make<ApplyStatusEffect>(StatusType::kFracture, 2)),
         Effects(Make<PoisonEffect>(7),
                 Make<ApplyStatusEffect>(StatusType::kFracture, 2)));
  Define(library, {"miasma", "瘴气", 1, kSkill, kAllEnemies, kRare, kHeng},
         Effects(Make<ApplyStatusAllEffect>(StatusType::kDaze, 2),
                 Make<PoisonAllEffect>(2)),
         Effects(Make<ApplyStatusAllEffect>(StatusType::kDaze, 2),
                 Make<PoisonAllEffect>(3)),
         kSameCost, Exhaust());
  Define(library, {"backflow", "回流", 1, kSkill, kEnemy, kRare, kNa},
         Effects(Make<ConsumePoisonForHealEffect>(4, 1)),
         Effects(Make<ConsumePoisonForHealEffect>(6, 1)), kSameCost, Exhaust());
}

// ---- 通用牌：两名角色都能拿，其中四张是给队友的 ----
void RegisterNeutralCards(CardLibrary& library) {
  Define(library, {"swift_script", "疾书", 0, kAttack, kEnemy, kCommon, kPie},
         Effects(Make<DamageEffect>(3), Make<DrawEffect>(1)),
         Effects(Make<DamageEffect>(5), Make<DrawEffect>(1)));
  Define(library, {"blank_space", "留白", 1, kSkill, kSelf, kCommon, kHeng},
         Effects(Make<BlockEffect>(4),
                 Make<GainStatusEffect>(StatusType::kNextTurnDraw, 2,
                                        "下回合多抽 2 张牌")),
         Effects(Make<BlockEffect>(6),
                 Make<GainStatusEffect>(StatusType::kNextTurnDraw, 2,
                                        "下回合多抽 2 张牌")));
  Define(library, {"clean_hands", "净手", 1, kSkill, kSelf, kCommon, kDian},
         Effects(Make<CleanseEffect>(), Make<BlockEffect>(4)),
         Effects(Make<CleanseEffect>(), Make<BlockEffect>(7)));
  Define(library, {"pass_ink", "递墨", 1, kSkill, kAlly, kCommon, kNa},
         Effects(Make<AllyEnergyEffect>(1), Make<AllyDrawEffect>(1)),
         Effects(Make<AllyEnergyEffect>(1), Make<AllyDrawEffect>(1)), 0);
  Define(library, {"linked_stroke", "连笔", 1, kAttack, kEnemy, kCommon, kShu},
         Effects(Make<DamagePerCardPlayedEffect>(4, 2)),
         Effects(Make<DamagePerCardPlayedEffect>(5, 3)));
  Define(library, {"one_heart", "齐心", 1, kSkill, kAlly, kCommon, kHeng},
         Effects(Make<SharedBlockEffect>(6)),
         Effects(Make<SharedBlockEffect>(8)));

  // 「成字」专用：自己没有笔画，但能替字帖补上任何一笔。
  Define(library, {"trace_copy", "描红", 1, kSkill, kSelf, kCommon, kNoStroke},
         Effects(Make<WriteStrokeEffect>(), Make<DrawEffect>(1)),
         Effects(Make<WriteStrokeEffect>(), Make<DrawEffect>(1)), 0);

  Define(library, {"burn_boats", "破釜", 0, kSkill, kSelf, kRare, kNa},
         Effects(Make<LoseHpEffect>(2), Make<GainEnergyEffect>(1)),
         Effects(Make<LoseHpEffect>(2), Make<GainEnergyEffect>(2)), kSameCost,
         Exhaust());
  Define(library, {"final_touch", "点睛", 2, kAttack, kEnemy, kRare, kDian},
         Effects(Make<DamageEffect>(19)), Effects(Make<DamageEffect>(24)),
         kSameCost, Exhaust());
  Define(library, {"refill_ink", "续墨", 1, kSkill, kSelf, kRare, kShu},
         Effects(Make<HealEffect>(5)), Effects(Make<HealEffect>(8)), kSameCost,
         Exhaust());
  Define(library, {"whet", "砥砺", 1, kSkill, kAlly, kRare, kPie},
         Effects(Make<SharedStatusEffect>(StatusType::kStrength, 2)),
         Effects(Make<SharedStatusEffect>(StatusType::kStrength, 3)), kSameCost,
         Exhaust());
}

// ---- 废牌：敌人塞进弃牌堆，战斗结束后消失 ----
void RegisterJunkCards(CardLibrary& library) {
  CardTraits blot;
  blot.unplayable = true;
  DefineJunk(library, kBlotPageId, "污页", 0, blot);

  CardTraits stain;
  stain.exhaust = true;
  stain.end_turn_hp_loss = 2;
  DefineJunk(library, kInkStainId, "墨渍", 1, stain);
}

}  // namespace

void RegisterAllCards(CardLibrary& library) {
  RegisterInkguardCards(library);
  RegisterBlightscribeCards(library);
  RegisterNeutralCards(library);
  RegisterJunkCards(library);
}

std::vector<std::string> NeutralRewardCardIds() {
  return {"swift_script",  "blank_space", "clean_hands", "pass_ink",
          "linked_stroke", "one_heart",   "trace_copy",  "burn_boats",
          "final_touch",   "refill_ink",  "whet"};
}

}  // namespace deckbuilder
