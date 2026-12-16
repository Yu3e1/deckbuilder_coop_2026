#include "core/relic/relics.h"

#include "core/battle/battle_context.h"
#include "core/card/card.h"
#include "core/character/characters.h"
#include "core/character/player_character.h"
#include "core/enemy/enemy.h"

namespace deckbuilder {

constexpr char OldBookmark::kId[];
constexpr int OldBookmark::kExtraCards;
constexpr char CinnabarSeal::kId[];
constexpr int CinnabarSeal::kTriggerOnCard;
constexpr int CinnabarSeal::kPoisonStacks;
constexpr char PaperweightStone::kId[];
constexpr int PaperweightStone::kBlockPerEnergy;
constexpr char InkDregsVial::kId[];
constexpr int InkDregsVial::kBlock;
constexpr char BrokenBrush::kId[];
constexpr int BrokenBrush::kDamage;
constexpr char WormeatenPage::kId[];
constexpr int WormeatenPage::kPoisonStacks;
constexpr char FellowKnot::kId[];
constexpr int FellowKnot::kAllyBlock;
constexpr int FellowKnot::kSelfBlock;
constexpr char EverLamp::kId[];
constexpr int EverLamp::kExtraEnergy;
constexpr char BookJacket::kId[];
constexpr int BookJacket::kBlockPerCard;
constexpr char PaperKnife::kId[];
constexpr int PaperKnife::kFractureStacks;
constexpr char InkJade::kId[];
constexpr int InkJade::kHeal;
constexpr char BrushRest::kId[];
constexpr int BrushRest::kBlock;
constexpr char CrimsonInkstone::kId[];
constexpr int CrimsonInkstone::kStrength;
constexpr char WasteBasket::kId[];
constexpr int WasteBasket::kCards;
constexpr char DoubleHookCopybook::kId[];
constexpr int DoubleHookCopybook::kTriggerOnCard;
constexpr int DoubleHookCopybook::kEnergy;
constexpr char EtchingKnife::kId[];
constexpr int EtchingKnife::kPoisonStacks;
constexpr char DazeSlip::kId[];
constexpr int DazeSlip::kDazeStacks;
constexpr char TwinBrush::kId[];
constexpr int TwinBrush::kBlock;
constexpr char RubbingCopy::kId[];
constexpr int RubbingCopy::kBlock;
constexpr char VermilionBrush::kId[];
constexpr int VermilionBrush::kDamage;

OldBookmark::OldBookmark()
    : Relic(kId, "旧书签", "战斗开始：第一回合多抽 2 张牌") {}

void OldBookmark::OnBattleStart(BattleContext& ctx, PlayerCharacter& owner) {
  ctx.NoteRelicTriggered(owner, name());
  ctx.DrawCards(owner, kExtraCards);
}

CinnabarSeal::CinnabarSeal()
    : Relic(kId, "朱砂印",
            "出牌：每回合打出的第 3 张牌，给目标施加 2 层中毒；"
            "没有目标时随机选一个敌人") {}

void CinnabarSeal::OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                                const Card& /*card*/, Enemy* enemy_target) {
  // 「本回合第几张牌」由 Battle 统一计数，回合开始时清零。
  if (owner.cards_played_this_turn() != kTriggerOnCard) {
    return;
  }
  Enemy* target = enemy_target;
  if (target == nullptr || !target->IsAlive()) {
    target = ctx.RandomAliveEnemy();
  }
  if (target == nullptr) {
    return;  // 敌人已经全灭，没有可以中毒的对象。
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.ApplyPoison(owner, *target, kPoisonStacks);
}

PaperweightStone::PaperweightStone()
    : Relic(kId, "镇纸石", "回合结束：每剩 1 点能量，获得 3 点护盾") {}

void PaperweightStone::OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) {
  if (owner.energy() <= 0) {
    return;
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, owner.energy() * kBlockPerEnergy);
}

InkDregsVial::InkDregsVial()
    : Relic(kId, "残墨瓶", "回合开始：获得 3 点护盾") {}

void InkDregsVial::OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) {
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, kBlock);
}

BrokenBrush::BrokenBrush()
    : Relic(kId, "断笔", "出牌：每回合第一张攻击牌，再对目标造成 4 点伤害") {}

void BrokenBrush::OnTurnStart(BattleContext& /*ctx*/,
                              PlayerCharacter& /*owner*/) {
  used_this_turn_ = false;
}

void BrokenBrush::OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                               const Card& card, Enemy* enemy_target) {
  if (used_this_turn_ || card.type() != CardType::kAttack) {
    return;
  }
  // 这张牌就是本回合的第一张攻击牌：不管下面打不打得出伤害，机会都用掉了。
  used_this_turn_ = true;
  Enemy* target = enemy_target;
  if (target == nullptr || !target->IsAlive()) {
    target = ctx.RandomAliveEnemy();
  }
  if (target == nullptr) {
    return;  // 敌人已经全灭。
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.DealDamage(owner, *target, kDamage);
}

WormeatenPage::WormeatenPage()
    : Relic(kId, "蛀页", "战斗开始：给所有敌人施加 5 层中毒") {}

void WormeatenPage::OnBattleStart(BattleContext& ctx, PlayerCharacter& owner) {
  ctx.NoteRelicTriggered(owner, name());
  for (Enemy* enemy : ctx.AliveEnemies()) {
    ctx.ApplyPoison(owner, *enemy, kPoisonStacks);
  }
}

FellowKnot::FellowKnot()
    : Relic(kId, "同砚结",
            "回合结束：队友获得 4 点护盾；没有队友时自己获得 2 点") {}

void FellowKnot::OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) {
  ctx.NoteRelicTriggered(owner, name());
  PlayerCharacter& ally = ctx.AllyOf(owner);
  if (&ally == &owner) {
    ctx.GainBlock(owner, kSelfBlock);
  } else {
    ctx.GainBlock(ally, kAllyBlock);
  }
}

EverLamp::EverLamp() : Relic(kId, "长明灯", "战斗开始：第一回合多 1 点能量") {}

void EverLamp::OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) {
  if (ctx.turn_number() != 1) {
    return;
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainEnergy(owner, kExtraEnergy);
}

BookJacket::BookJacket()
    : Relic(kId, "书衣", "出牌：每打出一张牌，获得 1 点护盾") {}

void BookJacket::OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                              const Card& /*card*/, Enemy* /*enemy_target*/) {
  if (ctx.AliveEnemies().empty()) {
    return;  // 这张牌打完战斗就结束了，护盾没有意义。
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, kBlockPerCard);
}

PaperKnife::PaperKnife()
    : Relic(kId, "裂纸刀", "战斗开始：给所有敌人施加 2 层纸裂") {}

void PaperKnife::OnBattleStart(BattleContext& ctx, PlayerCharacter& owner) {
  ctx.NoteRelicTriggered(owner, name());
  for (Enemy* enemy : ctx.AliveEnemies()) {
    ctx.AddStatus(*enemy, StatusType::kFracture, kFractureStacks);
  }
}

InkJade::InkJade() : Relic(kId, "墨玉", "战斗胜利：回复 5 点生命") {}

void InkJade::OnVictory(BattleContext& ctx, PlayerCharacter& owner) {
  if (owner.hp() >= owner.max_hp()) {
    return;  // 已经满血，不用写一条「触发了但没效果」的日志。
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.Heal(owner, kHeal);
}

BrushRest::BrushRest()
    : Relic(kId, "铜笔架", "回合结束：本回合没打出攻击牌，获得 6 点护盾") {}

void BrushRest::OnTurnStart(BattleContext& /*ctx*/,
                            PlayerCharacter& /*owner*/) {
  attacked_this_turn_ = false;
}

void BrushRest::OnCardPlayed(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/,
                             const Card& card, Enemy* /*enemy_target*/) {
  if (card.type() == CardType::kAttack) {
    attacked_this_turn_ = true;
  }
}

void BrushRest::OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) {
  if (attacked_this_turn_) {
    return;
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, kBlock);
}

CrimsonInkstone::CrimsonInkstone()
    : Relic(kId, "朱砚", "敌人倒下：获得 1 层蓄力") {}

void CrimsonInkstone::OnEnemyDied(BattleContext& ctx, PlayerCharacter& owner,
                                  const Enemy& /*enemy*/) {
  if (ctx.AliveEnemies().empty()) {
    return;  // 最后一个敌人倒下，战斗已经结束，蓄力没有意义。
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.AddStatus(owner, StatusType::kStrength, kStrength);
}

WasteBasket::WasteBasket()
    : Relic(kId, "废稿篓", "出牌：每打出一张带「消耗」的牌，抽 1 张牌") {}

void WasteBasket::OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                               const Card& card, Enemy* /*enemy_target*/) {
  if (!card.traits().exhaust || ctx.AliveEnemies().empty()) {
    return;
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.DrawCards(owner, kCards);
}

DoubleHookCopybook::DoubleHookCopybook()
    : Relic(kId, "双钩帖", "出牌：每回合打出的第 4 张牌，获得 1 点能量") {}

void DoubleHookCopybook::OnCardPlayed(BattleContext& ctx,
                                      PlayerCharacter& owner,
                                      const Card& /*card*/,
                                      Enemy* /*enemy_target*/) {
  if (owner.cards_played_this_turn() != kTriggerOnCard ||
      ctx.AliveEnemies().empty()) {
    return;
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainEnergy(owner, kEnergy);
}

EtchingKnife::EtchingKnife()
    : Relic(kId, "蚀刻刀", "回合开始：给随机一个敌人施加 2 层中毒") {}

void EtchingKnife::OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) {
  Enemy* target = ctx.RandomAliveEnemy();
  if (target == nullptr) {
    return;
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.ApplyPoison(owner, *target, kPoisonStacks);
}

DazeSlip::DazeSlip()
    : Relic(kId, "晕墨笺",
            "出牌：每回合第一张技能牌，给目标施加 1 层晕墨；"
            "没有目标时随机选一个敌人") {}

void DazeSlip::OnTurnStart(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/) {
  used_this_turn_ = false;
}

void DazeSlip::OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                            const Card& card, Enemy* enemy_target) {
  if (used_this_turn_ || card.type() != CardType::kSkill) {
    return;
  }
  used_this_turn_ = true;
  Enemy* target = enemy_target;
  if (target == nullptr || !target->IsAlive()) {
    target = ctx.RandomAliveEnemy();
  }
  if (target == nullptr) {
    return;
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.AddStatus(*target, StatusType::kDaze, kDazeStacks);
}

TwinBrush::TwinBrush()
    : Relic(kId, "连理笔", "出牌：打出给队友的牌时，自己也获得 3 点护盾") {}

void TwinBrush::OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                             const Card& card, Enemy* /*enemy_target*/) {
  if (card.target_type() != TargetType::kAlly || ctx.AliveEnemies().empty()) {
    return;
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, kBlock);
}

RubbingCopy::RubbingCopy() : Relic(kId, "拓本", "写完一个字：获得 4 点护盾") {}

void RubbingCopy::OnGlyphCompleted(BattleContext& ctx, PlayerCharacter& owner) {
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, kBlock);
}

VermilionBrush::VermilionBrush()
    : Relic(kId, "朱笔", "写完一个字：对随机一个敌人造成 6 点伤害") {}

void VermilionBrush::OnGlyphCompleted(BattleContext& ctx,
                                      PlayerCharacter& owner) {
  Enemy* target = ctx.RandomAliveEnemy();
  if (target == nullptr) {
    return;  // 字的效果已经打倒了最后一个敌人。
  }
  ctx.NoteRelicTriggered(owner, name());
  ctx.DealDamage(owner, *target, kDamage);
}

std::vector<std::string> SignatureRelicIds() {
  return {TortoiseStone::kId, CloudClasp::kId, EchoStone::kId,
          CeladonCup::kId, AntidotePouch::kId, JadeMortar::kId,
          WhiteJadeSeal::kId, RedSealPaste::kId, SealCase::kId,
          EverlastingWick::kId, LampShade::kId, NightFlint::kId};
}

constexpr char TortoiseStone::kId[];

TortoiseStone::TortoiseStone()
    : Relic(kId, "玄武砚", "砚卫专属：回合结束时有至少 10 点护盾，下回合多抽 1 张牌。",
            Inkguard::kId) {}

void TortoiseStone::OnTurnEnd(
    BattleContext& ctx, PlayerCharacter& owner) {
  if (owner.block() < 10) return;
  ctx.NoteRelicTriggered(owner, name());
  ctx.AddStatus(owner, StatusType::kNextTurnDraw, 1);
}

constexpr char CloudClasp::kId[];

CloudClasp::CloudClasp()
    : Relic(kId, "云纹扣", "砚卫专属：回合开始时若仍有护盾，再获得 2 点护盾。",
            Inkguard::kId) {}

void CloudClasp::OnTurnStart(
    BattleContext& ctx, PlayerCharacter& owner) {
  if (owner.block() == 0) return;
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, 2);
}

constexpr char EchoStone::kId[];

EchoStone::EchoStone()
    : Relic(kId, "叩玉", "砚卫专属：每回合首次在有至少 8 点护盾时用攻击牌命中存活目标，追击 3 点。",
            Inkguard::kId) {}

void EchoStone::OnCardPlayed(
    BattleContext& ctx, PlayerCharacter& owner,
    const Card& card, Enemy* target) {
  if (owner.block() < 8 || card.type() != CardType::kAttack ||
      !target || !target->IsAlive() || last_turn_ == ctx.turn_number()) return;
  last_turn_ = ctx.turn_number();
  ctx.NoteRelicTriggered(owner, name());
  ctx.DealDamage(owner, *target, 3);
}

constexpr char CeladonCup::kId[];

CeladonCup::CeladonCup()
    : Relic(kId, "青瓷毒盏", "蚀师专属：每场战斗第一次施毒时，给该目标额外施加 2 层中毒。",
            Blightscribe::kId) {}

int CeladonCup::BonusPoison(
    BattleContext& ctx, PlayerCharacter& owner) {
  if (used_) return 0;
  used_ = true;
  ctx.NoteRelicTriggered(owner, name());
  return 2;
}

constexpr char AntidotePouch::kId[];

AntidotePouch::AntidotePouch()
    : Relic(kId, "药囊", "蚀师专属：中毒的敌人倒下时，回复 1 点生命。",
            Blightscribe::kId) {}

void AntidotePouch::OnEnemyDied(
    BattleContext& ctx, PlayerCharacter& owner,
    const Enemy& enemy) {
  if (enemy.GetStatus(StatusType::kPoison) <= 0) return;
  ctx.NoteRelicTriggered(owner, name());
  ctx.Heal(owner, 1);
}

constexpr char JadeMortar::kId[];

JadeMortar::JadeMortar()
    : Relic(kId, "碧玉杵", "蚀师专属：回合结束时，场上有中毒的敌人就获得 2 点护盾。",
            Blightscribe::kId) {}

void JadeMortar::OnTurnEnd(
    BattleContext& ctx, PlayerCharacter& owner) {
  bool poisoned = false;
  for (const auto* enemy : ctx.AliveEnemies()) {
    if (enemy->GetStatus(StatusType::kPoison) > 0) poisoned = true;
  }
  if (!poisoned) return;
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, 2);
}

constexpr char WhiteJadeSeal::kId[];

WhiteJadeSeal::WhiteJadeSeal()
    : Relic(kId, "白玉印", "刻印师专属：每场战斗全队首次成字时，自己回复 1 点能量。",
            SealCarver::kId) {}

void WhiteJadeSeal::OnGlyphCompleted(
    BattleContext& ctx, PlayerCharacter& owner) {
  if (used_) return;
  used_ = true;
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainEnergy(owner, 1);
}

constexpr char RedSealPaste::kId[];

RedSealPaste::RedSealPaste()
    : Relic(kId, "丹砂泥", "刻印师专属：每场战斗全队每成两个字，对所有敌人造成 3 点伤害。",
            SealCarver::kId) {}

void RedSealPaste::OnGlyphCompleted(
    BattleContext& ctx, PlayerCharacter& owner) {
  if (++glyphs_ % 2 != 0) return;
  ctx.NoteRelicTriggered(owner, name());
  for (auto* enemy : ctx.AliveEnemies()) ctx.DealDamage(owner, *enemy, 3);
}

constexpr char SealCase::kId[];

SealCase::SealCase()
    : Relic(kId, "印匣", "刻印师专属：每回合首次成字时，下一回合多抽 1 张牌。",
            SealCarver::kId) {}

void SealCase::OnGlyphCompleted(
    BattleContext& ctx, PlayerCharacter& owner) {
  if (last_turn_ == ctx.turn_number()) return;
  last_turn_ = ctx.turn_number();
  ctx.NoteRelicTriggered(owner, name());
  ctx.AddStatus(owner, StatusType::kNextTurnDraw, 1);
}

constexpr char EverlastingWick::kId[];

EverlastingWick::EverlastingWick()
    : Relic(kId, "长明灯芯", "执灯人专属：每回合打出第 4 张牌后，获得 3 点护盾。",
            LanternKeeper::kId) {}

void EverlastingWick::OnCardPlayed(
    BattleContext& ctx, PlayerCharacter& owner,
    const Card& /*card*/, Enemy* /*target*/) {
  if (owner.cards_played_this_turn() != 4) return;
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, 3);
}

constexpr char LampShade::kId[];

LampShade::LampShade()
    : Relic(kId, "纱灯罩", "执灯人专属：每回合首次打出 0 费牌后，获得 2 点护盾。",
            LanternKeeper::kId) {}

void LampShade::OnCardPlayed(
    BattleContext& ctx, PlayerCharacter& owner,
    const Card& card, Enemy* /*target*/) {
  if (card.cost() != 0 || last_turn_ == ctx.turn_number()) return;
  last_turn_ = ctx.turn_number();
  ctx.NoteRelicTriggered(owner, name());
  ctx.GainBlock(owner, 2);
}

constexpr char NightFlint::kId[];

NightFlint::NightFlint()
    : Relic(kId, "夜火石", "执灯人专属：每回合打出第 5 张牌后，对随机一个敌人造成 5 点伤害。",
            LanternKeeper::kId) {}

void NightFlint::OnCardPlayed(
    BattleContext& ctx, PlayerCharacter& owner,
    const Card& /*card*/, Enemy* /*target*/) {
  if (owner.cards_played_this_turn() != 5) return;
  auto* enemy = ctx.RandomAliveEnemy();
  if (!enemy) return;
  ctx.NoteRelicTriggered(owner, name());
  ctx.DealDamage(owner, *enemy, 5);
}

}  // namespace deckbuilder
