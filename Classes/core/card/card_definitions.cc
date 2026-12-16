#include "core/card/card_definitions.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/effect/effects.h"

namespace deckbuilder {

namespace {

using std::make_unique;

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
  const char* signature = "";
};

constexpr int kSameCost = -1;

// 定义一张牌和它的精修版。精修版的效果单独写一份；多数牌精修后费用
// 不变，少数牌是费用减 1（upgraded_cost）。
void Define(CardLibrary& library, const CardSpec& spec, EffectList base,
            EffectList upgraded, int upgraded_cost = kSameCost,
            CardTraits traits = {}) {
  traits.signature = spec.signature;
  const std::string upgraded_id = UpgradedId(spec.id);
  library.Add(make_unique<Card>(spec.id, spec.name, spec.cost, spec.type,
                                spec.target, std::move(base), spec.rarity,
                                traits, upgraded_id, spec.stroke));
  library.Add(make_unique<Card>(
      upgraded_id, std::string(spec.name) + "+",
      upgraded_cost == kSameCost ? spec.cost : upgraded_cost, spec.type,
      spec.target, std::move(upgraded), spec.rarity, traits, "", spec.stroke));
}

// 定义一张废牌：没有效果，不能精修。
void DefineJunk(CardLibrary& library, const char* id, const char* name,
                int cost, CardTraits traits) {
  library.Add(make_unique<Card>(id, name, cost, CardType::kStatus,
                                TargetType::kNone, EffectList{},
                                CardRarity::kSpecial, traits, ""));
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
         Effects(make_unique<DamageEffect>(5)),
         Effects(make_unique<DamageEffect>(7)));
  Define(library, {"paper_press", "镇纸", 1, kSkill, kSelf, kStarter, kHeng},
         Effects(make_unique<BlockEffect>(5)),
         Effects(make_unique<BlockEffect>(7)));
  Define(library,
         {"guard_strike", "以守为攻", 1, kAttack, kEnemy, kStarter, kNa},
         Effects(make_unique<DamageFromBlockEffect>()),
         Effects(make_unique<DamageFromBlockEffect>()), 0);
  Define(library, {"grind_ink", "研墨", 1, kSkill, kSelf, kStarter, kDian},
         Effects(make_unique<BlockEffect>(6), make_unique<DrawEffect>(1)),
         Effects(make_unique<BlockEffect>(8), make_unique<DrawEffect>(1)));

  // 普通奖励牌
  Define(library, {"heavy_stroke", "重笔", 2, kAttack, kEnemy, kCommon, kShu},
         Effects(make_unique<DamageEffect>(13)),
         Effects(make_unique<DamageEffect>(16)));
  Define(library, {"bronze_wall", "铜墙", 2, kSkill, kSelf, kCommon, kHeng},
         Effects(make_unique<BlockEffect>(14)),
         Effects(make_unique<BlockEffect>(18)));
  Define(library, {"sweep", "横扫", 1, kAttack, kAllEnemies, kCommon, kHeng},
         Effects(make_unique<DamageAllEffect>(4)),
         Effects(make_unique<DamageAllEffect>(6)));
  Define(library, {"unroll", "展卷", 0, kSkill, kNoTargetNeeded, kCommon, kPie},
         Effects(make_unique<DrawEffect>(1)),
         Effects(make_unique<DrawEffect>(1), make_unique<BlockEffect>(3)));
  Define(library, {"shield_ally", "护友", 1, kSkill, kAlly, kCommon, kShu},
         Effects(make_unique<TargetBlockEffect>(6)),
         Effects(make_unique<TargetBlockEffect>(9)));
  Define(library, {"pause_stroke", "顿笔", 1, kAttack, kEnemy, kCommon, kDian},
         Effects(make_unique<DamageEffect>(5),
                 make_unique<ApplyStatusEffect>(StatusType::kFracture, 2)),
         Effects(make_unique<DamageEffect>(7),
                 make_unique<ApplyStatusEffect>(StatusType::kFracture, 2)));
  Define(library, {"press_strike", "压纸", 1, kAttack, kEnemy, kCommon, kHeng},
         Effects(make_unique<DamageEffect>(4), make_unique<BlockEffect>(4)),
         Effects(make_unique<DamageEffect>(6), make_unique<BlockEffect>(6)));
  Define(library, {"return_stroke", "回锋", 1, kAttack, kEnemy, kCommon, kNa},
         Effects(make_unique<DamageEffect>(6), make_unique<DrawEffect>(1)),
         Effects(make_unique<DamageEffect>(8), make_unique<DrawEffect>(1)));
  Define(library, {"ink_screen", "墨障", 1, kSkill, kAllEnemies, kCommon, kShu},
         Effects(make_unique<BlockEffect>(4),
                 make_unique<ApplyStatusAllEffect>(StatusType::kDaze, 1)),
         Effects(make_unique<BlockEffect>(6),
                 make_unique<ApplyStatusAllEffect>(StatusType::kDaze, 1)));

  // 稀有奖励牌
  Define(library, {"ink_hold", "墨守", 1, kSkill, kSelf, kRare, kShu},
         Effects(make_unique<GainStatusEffect>(StatusType::kRetainBlock, 1,
                                               "下个回合开始时护盾全部保留")),
         Effects(make_unique<GainStatusEffect>(StatusType::kRetainBlock, 1,
                                               "下个回合开始时护盾全部保留")),
         0);
  Define(library, {"hidden_edge", "藏锋", 1, kSkill, kSelf, kRare, kDian},
         Effects(make_unique<GainStatusEffect>(StatusType::kStrength, 2,
                                               "获得 2 层蓄力")),
         Effects(make_unique<GainStatusEffect>(StatusType::kStrength, 3,
                                               "获得 3 层蓄力")));
  Define(library, {"amass", "厚积", 2, kSkill, kSelf, kRare, kHeng},
         Effects(make_unique<DoubleBlockEffect>()),
         Effects(make_unique<DoubleBlockEffect>()), 1);
  Define(library,
         {"through_paper", "力透纸背", 2, kAttack, kEnemy, kRare, kShu},
         Effects(make_unique<DamageEffect>(7, 2)),
         Effects(make_unique<DamageEffect>(9, 2)));
  Define(library, {"gather_force", "蓄势", 1, kSkill, kSelf, kRare, kNa},
         Effects(make_unique<BlockEffect>(6),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnEnergy, 1,
                                               "下回合多 1 点能量")),
         Effects(make_unique<BlockEffect>(8),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnEnergy, 1,
                                               "下回合多 1 点能量")));
}

// ---- 蚀师：持续叠毒，在合适的回合把毒变成伤害、护盾或生命 ----
void RegisterBlightscribeCards(CardLibrary& library) {
  // 初始牌
  Define(library, {"needle", "点刺", 1, kAttack, kEnemy, kStarter, kDian},
         Effects(make_unique<DamageEffect>(5)),
         Effects(make_unique<DamageEffect>(7)));
  Define(library, {"sidestep", "侧身", 1, kSkill, kSelf, kStarter, kHeng},
         Effects(make_unique<BlockEffect>(5)),
         Effects(make_unique<BlockEffect>(7)));
  Define(library, {"corrode", "蚀墨", 1, kSkill, kEnemy, kStarter, kPie},
         Effects(make_unique<PoisonEffect>(3)),
         Effects(make_unique<PoisonEffect>(5)));
  Define(library, {"detonate", "引蚀", 1, kAttack, kEnemy, kStarter, kNa},
         Effects(make_unique<ConsumePoisonForDamageEffect>(2)),
         Effects(make_unique<ConsumePoisonForDamageEffect>(3)));

  // 普通奖励牌
  Define(library, {"venom_edge", "淬毒", 1, kAttack, kEnemy, kCommon, kDian},
         Effects(make_unique<DamageEffect>(3), make_unique<PoisonEffect>(2)),
         Effects(make_unique<DamageEffect>(4), make_unique<PoisonEffect>(3)));
  Define(library, {"suffuse", "漫染", 2, kSkill, kAllEnemies, kCommon, kHeng},
         Effects(make_unique<PoisonAllEffect>(3)),
         Effects(make_unique<PoisonAllEffect>(5)));
  Define(library, {"siphon", "汲取", 1, kSkill, kEnemy, kCommon, kShu},
         Effects(make_unique<ConsumePoisonForBlockEffect>(3, 3)),
         Effects(make_unique<ConsumePoisonForBlockEffect>(4, 3)));
  Define(library, {"twin_needle", "连刺", 1, kAttack, kEnemy, kCommon, kPie},
         Effects(make_unique<DamageEffect>(3, 2)),
         Effects(make_unique<DamageEffect>(4, 2)));
  Define(
      library, {"cover_ally", "援护", 1, kSkill, kAlly, kCommon, kShu},
      Effects(make_unique<TargetBlockEffect>(5), make_unique<DrawEffect>(1)),
      Effects(make_unique<TargetBlockEffect>(8), make_unique<DrawEffect>(1)));
  Define(
      library, {"bone_rot", "蚀骨", 1, kAttack, kEnemy, kCommon, kShu},
      Effects(make_unique<DamageVsStatusEffect>(6, StatusType::kPoison, 10)),
      Effects(make_unique<DamageVsStatusEffect>(8, StatusType::kPoison, 13)));
  Define(library, {"seep", "洇开", 1, kSkill, kEnemy, kCommon, kHeng},
         Effects(make_unique<SpreadPoisonEffect>()),
         Effects(make_unique<SpreadPoisonEffect>()), 0);
  Define(library, {"veil", "掩墨", 1, kSkill, kEnemy, kCommon, kNa},
         Effects(make_unique<ApplyStatusEffect>(StatusType::kDaze, 1),
                 make_unique<BlockEffect>(5)),
         Effects(make_unique<ApplyStatusEffect>(StatusType::kDaze, 2),
                 make_unique<BlockEffect>(7)));
  Define(library,
         {"flying_white", "飞白", 1, kAttack, kNoTargetNeeded, kCommon, kPie},
         Effects(make_unique<DamageRandomEffect>(3, 3)),
         Effects(make_unique<DamageRandomEffect>(3, 4)));

  // 稀有奖励牌
  Define(library, {"catalyze", "催化", 1, kSkill, kEnemy, kRare, kDian},
         Effects(make_unique<MultiplyPoisonEffect>(2)),
         Effects(make_unique<MultiplyPoisonEffect>(2)), 0);
  Define(library, {"flare_up", "发作", 1, kSkill, kEnemy, kRare, kShu},
         Effects(make_unique<TriggerPoisonEffect>()),
         Effects(make_unique<TriggerPoisonEffect>()), 0);
  Define(library, {"deep_rot", "入骨", 1, kSkill, kEnemy, kRare, kShu},
         Effects(make_unique<PoisonEffect>(5),
                 make_unique<ApplyStatusEffect>(StatusType::kFracture, 2)),
         Effects(make_unique<PoisonEffect>(7),
                 make_unique<ApplyStatusEffect>(StatusType::kFracture, 2)));
  Define(library, {"miasma", "瘴气", 1, kSkill, kAllEnemies, kRare, kHeng},
         Effects(make_unique<ApplyStatusAllEffect>(StatusType::kDaze, 2),
                 make_unique<PoisonAllEffect>(2)),
         Effects(make_unique<ApplyStatusAllEffect>(StatusType::kDaze, 2),
                 make_unique<PoisonAllEffect>(3)),
         kSameCost, Exhaust());
  Define(library, {"backflow", "回流", 1, kSkill, kEnemy, kRare, kNa},
         Effects(make_unique<ConsumePoisonForHealEffect>(4, 1)),
         Effects(make_unique<ConsumePoisonForHealEffect>(6, 1)), kSameCost,
         Exhaust());
}

// ---- 通用牌：所有角色都能拿，其中四张是给队友的 ----
void RegisterNeutralCards(CardLibrary& library) {
  Define(library, {"swift_script", "疾书", 0, kAttack, kEnemy, kCommon, kPie},
         Effects(make_unique<DamageEffect>(2), make_unique<DrawEffect>(1)),
         Effects(make_unique<DamageEffect>(4), make_unique<DrawEffect>(1)));
  Define(library, {"blank_space", "留白", 1, kSkill, kSelf, kCommon, kHeng},
         Effects(make_unique<BlockEffect>(4),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnDraw, 2,
                                               "下回合多抽 2 张牌")),
         Effects(make_unique<BlockEffect>(6),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnDraw, 2,
                                               "下回合多抽 2 张牌")));
  Define(library, {"clean_hands", "净手", 1, kSkill, kSelf, kCommon, kDian},
         Effects(make_unique<CleanseEffect>(), make_unique<BlockEffect>(4)),
         Effects(make_unique<CleanseEffect>(), make_unique<BlockEffect>(7)));
  Define(
      library, {"pass_ink", "递墨", 1, kSkill, kAlly, kCommon, kNa},
      Effects(make_unique<AllyEnergyEffect>(1), make_unique<AllyDrawEffect>(1)),
      Effects(make_unique<AllyEnergyEffect>(1), make_unique<AllyDrawEffect>(1)),
      0);
  Define(library, {"linked_stroke", "连笔", 1, kAttack, kEnemy, kCommon, kShu},
         Effects(make_unique<DamagePerCardPlayedEffect>(4, 2)),
         Effects(make_unique<DamagePerCardPlayedEffect>(5, 3)));
  Define(library, {"one_heart", "齐心", 1, kSkill, kAlly, kCommon, kHeng},
         Effects(make_unique<SharedBlockEffect>(6)),
         Effects(make_unique<SharedBlockEffect>(8)));

  // 「成字」专用：自己没有笔画，但能替字帖补上任何一笔。
  Define(library, {"trace_copy", "描红", 1, kSkill, kSelf, kCommon, kNoStroke},
         Effects(make_unique<WriteStrokeEffect>(), make_unique<DrawEffect>(1)),
         Effects(make_unique<WriteStrokeEffect>(), make_unique<DrawEffect>(1)),
         0);

  Define(
      library, {"burn_boats", "破釜", 0, kSkill, kSelf, kRare, kNa},
      Effects(make_unique<LoseHpEffect>(2), make_unique<GainEnergyEffect>(1)),
      Effects(make_unique<LoseHpEffect>(2), make_unique<GainEnergyEffect>(2)),
      kSameCost, Exhaust());
  Define(library, {"final_touch", "点睛", 2, kAttack, kEnemy, kRare, kDian},
         Effects(make_unique<DamageEffect>(19)),
         Effects(make_unique<DamageEffect>(24)), kSameCost, Exhaust());
  Define(library, {"refill_ink", "续墨", 1, kSkill, kSelf, kRare, kShu},
         Effects(make_unique<HealEffect>(5)),
         Effects(make_unique<HealEffect>(8)), kSameCost, Exhaust());
  Define(library, {"whet", "砥砺", 1, kSkill, kAlly, kRare, kPie},
         Effects(make_unique<SharedStatusEffect>(StatusType::kStrength, 2)),
         Effects(make_unique<SharedStatusEffect>(StatusType::kStrength, 3)),
         kSameCost, Exhaust());
}

// 角色专属奖励牌，每组前四张普通、后两张稀有。
void RegisterSignatureCards(CardLibrary& library) {
  // 砚卫
  Define(library,
         {"guard_iron", "铁砚", 1, kAttack, kEnemy, kCommon, kHeng, "砚卫"},
         Effects(make_unique<BlockEffect>(5),
                 make_unique<DamageEffect>(5)),
         Effects(make_unique<BlockEffect>(7),
                 make_unique<DamageEffect>(7)));
  Define(library,
         {"guard_armor", "墨甲", 1, kSkill, kSelf, kCommon, kPie, "砚卫"},
         Effects(make_unique<BlockEffect>(9),
                 make_unique<CleanseEffect>()),
         Effects(make_unique<BlockEffect>(12),
                 make_unique<CleanseEffect>()));
  Define(library,
         {"guard_rebound", "回震", 2, kAttack, kEnemy, kCommon, kNa, "砚卫"},
         Effects(make_unique<BlockEffect>(8),
                 make_unique<DamageFromBlockEffect>()),
         Effects(make_unique<BlockEffect>(11),
                 make_unique<DamageFromBlockEffect>()));
  Define(library,
         {"guard_ridge", "叠嶂", 1, kSkill, kSelf, kCommon, kPie, "砚卫"},
         Effects(make_unique<BlockEffect>(6),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnDraw, 1,
                     "下回合多抽 1 张")),
         Effects(make_unique<BlockEffect>(9),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnDraw, 1,
                     "下回合多抽 1 张")));
  Define(library,
         {"guard_mountain", "山河不动", 2, kSkill, kSelf, kRare, kDian, "砚卫"},
         Effects(make_unique<BlockEffect>(15),
                 make_unique<GainStatusEffect>(StatusType::kRetainBlock, 1,
                     "下回合保留护盾")),
         Effects(make_unique<BlockEffect>(19),
                 make_unique<GainStatusEffect>(StatusType::kRetainBlock, 1,
                     "下回合保留护盾")), kSameCost, Exhaust());
  Define(library,
         {"guard_cliff", "崩崖", 2, kAttack, kAllEnemies, kRare, kDian, "砚卫"},
         Effects(make_unique<DamageAllEffect>(9),
                 make_unique<BlockEffect>(8)),
         Effects(make_unique<DamageAllEffect>(12),
                 make_unique<BlockEffect>(10)));

  // 蚀师
  Define(library,
         {"blight_heart", "蚀心", 1, kAttack, kEnemy, kCommon, kDian, "蚀师"},
         Effects(make_unique<PoisonEffect>(2),
                 make_unique<DamageEffect>(4)),
         Effects(make_unique<PoisonEffect>(3),
                 make_unique<DamageEffect>(6)));
  Define(library,
         {"blight_dew", "青露", 1, kSkill, kEnemy, kCommon, kHeng, "蚀师"},
         Effects(make_unique<PoisonEffect>(2),
                 make_unique<BlockEffect>(6)),
         Effects(make_unique<PoisonEffect>(3),
                 make_unique<BlockEffect>(8)));
  Define(library,
         {"blight_fang", "双牙", 1, kAttack, kEnemy, kCommon, kPie, "蚀师"},
         Effects(make_unique<DamageEffect>(2, 2),
                 make_unique<PoisonEffect>(1)),
         Effects(make_unique<DamageEffect>(3, 2),
                 make_unique<PoisonEffect>(2)));
  Define(library,
         {"blight_mist", "毒雾", 0, kSkill, kEnemy, kCommon, kDian, "蚀师"},
         Effects(make_unique<SpreadPoisonEffect>(),
                 make_unique<DrawEffect>(1)),
         Effects(make_unique<SpreadPoisonEffect>(),
                 make_unique<DrawEffect>(2)), kSameCost, Exhaust());
  Define(library,
         {"blight_hundred", "百毒", 2, kSkill, kAllEnemies, kRare, kNa, "蚀师"},
         Effects(make_unique<PoisonAllEffect>(5),
                 make_unique<ApplyStatusAllEffect>(StatusType::kDaze, 1)),
         Effects(make_unique<PoisonAllEffect>(7),
                 make_unique<ApplyStatusAllEffect>(StatusType::kDaze, 1)), kSameCost, Exhaust());
  Define(library,
         {"blight_abyss", "万墨归墟", 2, kSkill, kEnemy, kRare, kPie, "蚀师"},
         Effects(make_unique<PoisonEffect>(5),
                 make_unique<TriggerPoisonEffect>()),
         Effects(make_unique<PoisonEffect>(7),
                 make_unique<TriggerPoisonEffect>()));

  // 刻印师
  Define(library,
         {"seal_stamp", "落印", 1, kAttack, kEnemy, kCommon, kPie, "刻印师"},
         Effects(make_unique<DamageEffect>(8),
                 make_unique<WriteStrokeEffect>()),
         Effects(make_unique<DamageEffect>(11),
                 make_unique<WriteStrokeEffect>()));
  Define(library,
         {"seal_border", "印边", 1, kSkill, kSelf, kCommon, kHeng, "刻印师"},
         Effects(make_unique<BlockEffect>(8),
                 make_unique<WriteStrokeEffect>()),
         Effects(make_unique<BlockEffect>(11),
                 make_unique<WriteStrokeEffect>()));
  Define(library,
         {"seal_cut", "朱文", 0, kAttack, kEnemy, kCommon, kPie, "刻印师"},
         Effects(make_unique<DamageFromBlockEffect>(),
                 make_unique<DrawEffect>(1)),
         Effects(make_unique<DamageFromBlockEffect>(),
                 make_unique<DrawEffect>(2)), kSameCost, Exhaust());
  Define(library,
         {"seal_mirror", "对印", 1, kSkill, kSelf, kCommon, kDian, "刻印师"},
         Effects(make_unique<SharedBlockEffect>(5),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnDraw, 1,
                     "下回合多抽 1 张")),
         Effects(make_unique<SharedBlockEffect>(7),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnDraw, 1,
                     "下回合多抽 1 张")));
  Define(library,
         {"seal_copy", "复刻", 2, kSkill, kSelf, kRare, kNa, "刻印师"},
         Effects(make_unique<WriteStrokeEffect>(2)),
         Effects(make_unique<WriteStrokeEffect>(2)), 1);
  Define(library,
         {"seal_weight", "一字千钧", 2, kAttack, kEnemy, kRare, kNa, "刻印师"},
         Effects(make_unique<DamageEffect>(18),
                 make_unique<WriteStrokeEffect>()),
         Effects(make_unique<DamageEffect>(22),
                 make_unique<WriteStrokeEffect>()));

  // 执灯人
  Define(library,
         {"lamp_kindle", "引灯", 0, kSkill, kSelf, kCommon, kDian, "执灯人"},
         Effects(make_unique<BlockEffect>(4),
                 make_unique<GainEnergyEffect>(1)),
         Effects(make_unique<BlockEffect>(6),
                 make_unique<GainEnergyEffect>(1)), kSameCost, Exhaust());
  Define(library,
         {"lamp_ember", "余烬", 1, kAttack, kEnemy, kCommon, kPie, "执灯人"},
         Effects(make_unique<DamagePerCardPlayedEffect>(4, 2),
                 make_unique<BlockEffect>(5)),
         Effects(make_unique<DamagePerCardPlayedEffect>(6, 2),
                 make_unique<BlockEffect>(6)));
  Define(library,
         {"lamp_veil", "灯影", 1, kSkill, kSelf, kCommon, kHeng, "执灯人"},
         Effects(make_unique<BlockPerCardPlayedEffect>(5, 2)),
         Effects(make_unique<BlockPerCardPlayedEffect>(7, 2)));
  Define(library,
         {"lamp_wick", "挑芯", 1, kAttack, kEnemy, kCommon, kShu, "执灯人"},
         Effects(make_unique<DamageEffect>(8),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnEnergy, 1,
                     "下回合多 1 能量")),
         Effects(make_unique<DamageEffect>(11),
                 make_unique<GainStatusEffect>(StatusType::kNextTurnEnergy, 1,
                     "下回合多 1 能量")));
  Define(library,
         {"lamp_city", "万家灯火", 2, kAttack, kEnemy, kRare, kNa, "执灯人"},
         Effects(make_unique<DamagePerCardPlayedEffect>(10, 4),
                 make_unique<DrawEffect>(1)),
         Effects(make_unique<DamagePerCardPlayedEffect>(14, 5),
                 make_unique<DrawEffect>(1)));
  Define(library,
         {"lamp_oil", "添油", 0, kSkill, kSelf, kRare, kShu, "执灯人"},
         Effects(make_unique<BlockEffect>(5),
                 make_unique<DrawEffect>(2)),
         Effects(make_unique<BlockEffect>(7),
                 make_unique<DrawEffect>(2)), kSameCost, Exhaust());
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
  // 执灯人的「灯花」沿用连笔的效果，留到回能后打出可以多算一张牌。
  Define(library, {"lamp_spark", "灯花", 1, kAttack, kEnemy, kStarter, kNa},
         Effects(make_unique<DamagePerCardPlayedEffect>(3, 1)),
         Effects(make_unique<DamagePerCardPlayedEffect>(4, 2)));
  RegisterSignatureCards(library);
  RegisterNeutralCards(library);
  RegisterJunkCards(library);
}

std::vector<std::string> NeutralRewardCardIds() {
  return {"swift_script",  "blank_space", "clean_hands", "pass_ink",
          "linked_stroke", "one_heart",   "trace_copy",  "burn_boats",
          "final_touch",   "refill_ink",  "whet"};
}

}  // namespace deckbuilder
