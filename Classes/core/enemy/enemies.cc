#include "core/enemy/enemies.h"

#include <string>

#include "core/battle/battle_context.h"
#include "core/card/card_definitions.h"
#include "core/character/player_character.h"

namespace deckbuilder {

constexpr char PaperWraith::kId[];
constexpr int PaperWraith::kMaxHp;
constexpr char InkMoth::kId[];
constexpr int InkMoth::kMaxHp;
constexpr char Bookworm::kId[];
constexpr int Bookworm::kMaxHp;
constexpr char SealStrip::kId[];
constexpr int SealStrip::kMaxHp;
constexpr char RubbingShade::kId[];
constexpr int RubbingShade::kMaxHp;
constexpr char MothMatron::kId[];
constexpr int MothMatron::kMaxHp;
constexpr int MothMatron::kMaxBrood;
constexpr char BlankStele::kId[];
constexpr int BlankStele::kMaxHp;
constexpr char InkstoneGolem::kId[];
constexpr int InkstoneGolem::kMaxHp;
constexpr char ScrollRemnant::kId[];
constexpr int ScrollRemnant::kMaxHp;
constexpr int ScrollRemnant::kDeathStrength;
constexpr char InkDrop::kId[];
constexpr int InkDrop::kMaxHp;
constexpr char InkPool::kId[];
constexpr int InkPool::kMaxHp;
constexpr int InkPool::kMaxOnField;
constexpr char ForbiddenTome::kId[];
constexpr int ForbiddenTome::kMaxHp;
constexpr char AbyssShade::kId[];
constexpr int AbyssShade::kMaxHp;

namespace {

// 以下几个小函数用来拼意图，让每种敌人的 ChooseIntent 读起来像招式表。

// 攻击。target 是玩家编号，kNoTarget 表示全体玩家。
Intent Attack(const std::string& name, int damage, PlayerIndex target,
              int hits = 1) {
  Intent intent;
  intent.type = IntentType::kAttack;
  intent.name = name;
  intent.damage = damage;
  intent.hits = hits;
  intent.target_player = target;
  return intent;
}

// 获得护盾和（或）蓄力。只加护盾算防御，带蓄力算强化。
Intent Fortify(const std::string& name, int block, int strength = 0) {
  Intent intent;
  intent.type = strength > 0 ? IntentType::kBuff : IntentType::kDefend;
  intent.name = name;
  intent.block = block;
  intent.strength = strength;
  return intent;
}

// 给目标施加晕墨或纸裂，可以同时攻击（damage 为 0 表示不攻击）。
Intent Debuff(const std::string& name, int damage, StatusType status,
              int stacks, PlayerIndex target) {
  Intent intent = Attack(name, damage, target);
  intent.type = IntentType::kDebuff;
  intent.debuff = status;
  intent.debuff_stacks = stacks;
  return intent;
}

// 特殊招式：具体做什么由敌人自己的 PerformSpecial 决定，
// description 是给玩家看的说明。
Intent Special(const std::string& name, const std::string& description) {
  Intent intent;
  intent.type = IntentType::kSpecial;
  intent.name = name;
  intent.special = description;
  return intent;
}

// 往每名存活玩家的弃牌堆塞 count 张废牌。
void StuffAllPlayers(BattleContext& ctx, const char* card_id, int count) {
  for (PlayerCharacter* player : ctx.AlivePlayers()) {
    ctx.AddCardsToDiscard(*player, card_id, count);
  }
}

}  // namespace

// ---------------- 第一章 ----------------

PaperWraith::PaperWraith() : Enemy(kId, "纸魅", kMaxHp) {}

Intent PaperWraith::ChooseIntent(const BattleContext& ctx) {
  if (actions_taken() % 2 == 0) {
    return Attack("撕咬", 6, PickAttackTarget(ctx));
  }
  Intent intent = Attack("卷刃", 4, PickAttackTarget(ctx));
  intent.type = IntentType::kAttackAndDefend;
  intent.block = 5;
  return intent;
}

InkMoth::InkMoth() : Enemy(kId, "墨蠹", kMaxHp) {}

Intent InkMoth::ChooseIntent(const BattleContext& ctx) {
  if (!molted_ && hp() * 2 < max_hp()) {
    molted_ = true;
    return Fortify("蜕壳", 8, 2);
  }
  return Attack("啃噬", 5, PickAttackTarget(ctx));
}

Bookworm::Bookworm() : Enemy(kId, "书蠹", kMaxHp) {}

Intent Bookworm::ChooseIntent(const BattleContext& ctx) {
  if (actions_taken() % 3 == 2) {
    return Fortify("钻纸", 4);
  }
  return Attack("啮咬", 3, PickAttackTarget(ctx), 2);
}

SealStrip::SealStrip() : Enemy(kId, "封条", kMaxHp) {}

Intent SealStrip::ChooseIntent(const BattleContext& ctx) {
  if (actions_taken() % 3 == 0) {
    Intent intent = Special("封缄", "塞入 1 张污页");
    intent.block = 6;
    return intent;
  }
  return Attack("抽打", 8, PickAttackTarget(ctx));
}

void SealStrip::PerformSpecial(BattleContext& ctx) {
  StuffAllPlayers(ctx, kBlotPageId, 1);
}

RubbingShade::RubbingShade() : Enemy(kId, "拓影", kMaxHp) {}

Intent RubbingShade::ChooseIntent(const BattleContext& ctx) {
  if (actions_taken() % 3 == 0) {
    return Debuff("拓印", 4, StatusType::kFracture, 2, PickAttackTarget(ctx));
  }
  return Attack("重拓", 10, PickAttackTarget(ctx));
}

MothMatron::MothMatron() : Enemy(kId, "蠹母", kMaxHp) {}

Intent MothMatron::ChooseIntent(const BattleContext& ctx) {
  switch (actions_taken() % 3) {
    case 0:
      if (ctx.AliveEnemyCount() < kMaxBrood) {
        return Special("产卵", "召唤书蠹");
      }
      // 场上太挤：这一步改成更重的啃噬。
      return Attack("啃噬", 10, PickAttackTarget(ctx));
    case 1:
      return Attack("啃噬", 8, PickAttackTarget(ctx));
    default:
      return Fortify("厚甲", 8, 1);
  }
}

void MothMatron::PerformSpecial(BattleContext& ctx) {
  ctx.SummonEnemy(Bookworm::kId);
}

BlankStele::BlankStele() : Enemy(kId, "无字碑", kMaxHp) {}

Intent BlankStele::ChooseIntent(const BattleContext& ctx) {
  if (!second_phase_ && hp() * 2 <= max_hp()) {
    second_phase_ = true;
    moves_in_phase_ = 0;
    return Fortify("碑裂", 0, 3);
  }

  const int cycle_length = second_phase_ ? 2 : 3;
  const int step = moves_in_phase_ % cycle_length;
  ++moves_in_phase_;

  if (step == 0) {
    return Attack("泼墨", 8, kNoTarget);  // kNoTarget：攻击全体玩家
  }
  if (!second_phase_ && step == 1) {
    return Fortify("蓄势", 12);
  }
  return Attack("倾覆", 20, PickAttackTarget(ctx));
}

// ---------------- 第二章 ----------------

InkstoneGolem::InkstoneGolem() : Enemy(kId, "砚傀", kMaxHp) {}

Intent InkstoneGolem::ChooseIntent(const BattleContext& ctx) {
  if (actions_taken() % 2 == 0) {
    return Attack("砚击", 12, PickAttackTarget(ctx));
  }
  return Fortify("凝墨", 10, 2);
}

ScrollRemnant::ScrollRemnant() : Enemy(kId, "残卷灵", kMaxHp) {}

Intent ScrollRemnant::ChooseIntent(const BattleContext& ctx) {
  if (actions_taken() % 2 == 0) {
    return Debuff("卷缠", 6, StatusType::kDaze, 1, PickAttackTarget(ctx));
  }
  return Attack("纸刃", 9, PickAttackTarget(ctx));
}

void ScrollRemnant::OnDeath(BattleContext& ctx) {
  // 自己已经倒下，AliveEnemies 里只剩同伴。
  for (Enemy* ally : ctx.AliveEnemies()) {
    ctx.AddStatus(*ally, StatusType::kStrength, kDeathStrength);
  }
}

InkDrop::InkDrop() : Enemy(kId, "墨滴", kMaxHp) {}

Intent InkDrop::ChooseIntent(const BattleContext& ctx) {
  return Attack("溅射", 5, PickAttackTarget(ctx));
}

InkPool::InkPool() : Enemy(kId, "墨潭", kMaxHp) {}

Intent InkPool::ChooseIntent(const BattleContext& ctx) {
  if (actions_taken() % 2 == 0 && ctx.AliveEnemyCount() < kMaxOnField) {
    return Special("凝滴", "召唤墨滴");
  }
  return Attack("墨浪", 7, kNoTarget);
}

void InkPool::PerformSpecial(BattleContext& ctx) {
  ctx.SummonEnemy(InkDrop::kId);
}

ForbiddenTome::ForbiddenTome() : Enemy(kId, "禁书", kMaxHp) {}

Intent ForbiddenTome::ChooseIntent(const BattleContext& ctx) {
  switch (actions_taken() % 3) {
    case 0:
      return Special("禁言", "塞入 2 张墨渍");
    case 1:
      return Attack("翻页", 5, PickAttackTarget(ctx), 3);
    default: {
      Intent intent = Debuff("合卷", 0, StatusType::kDaze, 2, kNoTarget);
      intent.block = 14;
      return intent;
    }
  }
}

void ForbiddenTome::PerformSpecial(BattleContext& ctx) {
  StuffAllPlayers(ctx, kInkStainId, 2);
}

AbyssShade::AbyssShade() : Enemy(kId, "渊影", kMaxHp) {}

Intent AbyssShade::ChooseIntent(const BattleContext& ctx) {
  special_ = SpecialMove::kNone;
  if (!second_phase_ && hp() * 2 <= max_hp()) {
    second_phase_ = true;
    moves_in_phase_ = 0;
    special_ = SpecialMove::kStuffBlotPages;
    Intent intent = Special("渊涌", "塞入 2 张污页");
    intent.strength = 3;
    return intent;
  }

  const int step = moves_in_phase_ % 3;
  ++moves_in_phase_;

  if (!second_phase_) {
    if (step == 0) {
      return Attack("墨潮", 9, kNoTarget);
    }
    if (step == 1) {
      return Debuff("噬", 16, StatusType::kFracture, 2, PickAttackTarget(ctx));
    }
    special_ = SpecialMove::kSummonDrop;
    Intent intent = Special("凝渊", "召唤墨滴");
    intent.block = 14;
    return intent;
  }

  if (step == 0) {
    return Attack("墨潮", 11, kNoTarget);
  }
  if (step == 1) {
    return Attack("吞没", 22, PickAttackTarget(ctx));
  }
  Intent intent = Debuff("蔽光", 0, StatusType::kDaze, 2, kNoTarget);
  intent.block = 10;
  return intent;
}

void AbyssShade::PerformSpecial(BattleContext& ctx) {
  switch (special_) {
    case SpecialMove::kSummonDrop:
      ctx.SummonEnemy(InkDrop::kId);
      break;
    case SpecialMove::kStuffBlotPages:
      StuffAllPlayers(ctx, kBlotPageId, 2);
      break;
    case SpecialMove::kNone:
      break;
  }
}

constexpr char MoonCarp::kId[];
constexpr int MoonCarp::kMaxHp;
constexpr int MoonCarp::kBreakAt;

MoonCarp::MoonCarp() : Enemy(kId, "衔月鲤", kMaxHp) {}

Intent MoonCarp::ChooseIntent(const BattleContext& ctx) {
  const bool low = hp() * 2 <= max_hp();
  switch (actions_taken() % 3) {
    case 0:
      return Special("衔月", "一人本回合出满 4 张牌可打断，否则获得 12 护盾和 2 蓄力");
    case 1:
      return Attack("回澜", low ? 13 : 10, kNoTarget);
    default:
      return Attack("碎月", low ? 10 : 8, PickAttackTarget(ctx), 2);
  }
}

void MoonCarp::PerformSpecial(BattleContext& ctx) {
  // 「衔月」按个人计数，不能把几名队员打出的牌相加。
  for (const auto* player : ctx.AlivePlayers()) {
    if (player->cards_played_this_turn() >= kBreakAt) return;
  }
  ctx.GainBlock(*this, 12);
  ctx.AddStatus(*this, StatusType::kStrength, 2);
}

constexpr char SlipMaster::kId[];
constexpr int SlipMaster::kMaxHp;

SlipMaster::SlipMaster() : Enemy(kId, "错简之主", kMaxHp) {}

Intent SlipMaster::ChooseIntent(const BattleContext& ctx) {
  deciphered_ = false;
  const bool enraged = hp() * 2 <= max_hp();
  // 行动次数只由 Enemy::Act 更新。预告下一招时不推进回合。
  switch (actions_taken() % 3) {
    case 0:
      return Special("封简", "本回合成字可破印，否则首领获得 18 护盾和 2 蓄力");
    case 1:
      return Attack("散简", enraged ? 17 : 12, kNoTarget);
    default:
      return Debuff("断编", enraged ? 26 : 19, StatusType::kFracture, 1,
                    PickAttackTarget(ctx));
  }
}

void SlipMaster::PerformSpecial(BattleContext& ctx) {
  // 只有「封简」是特殊招式，另外两招由 Enemy 统一结算。
  if (!deciphered_) {
    ctx.GainBlock(*this, 18);
    ctx.AddStatus(*this, StatusType::kStrength, 2);
  }
}

}  // namespace deckbuilder
