#include "core/enemy/enemy.h"

#include <utility>
#include <vector>

#include "core/battle/battle_context.h"
#include "core/character/player_character.h"

namespace deckbuilder {

Enemy::Enemy(std::string id, std::string name, int max_hp)
    : Combatant(std::move(name), max_hp), id_(std::move(id)) {}

void Enemy::PlanNextIntent(const BattleContext& ctx) {
  intent_ = ChooseIntent(ctx);
}

int Enemy::AttackDamage() const {
  // 蓄力不在锁定意图时算死，而是用的时候现算：意图锁定之后敌人还可能
  // 得到蓄力（例如同伴「残卷灵」倒下），界面预告和实际结算都读这里，
  // 所以两边始终一致。
  if (intent_.damage <= 0) {
    return 0;
  }
  return intent_.damage + GetStatus(StatusType::kStrength);
}

void Enemy::Act(BattleContext& ctx) {
  PerformIntent(ctx);
  ++actions_taken_;
}

void Enemy::OnDeath(BattleContext& /*ctx*/) {}

std::vector<PlayerCharacter*> Enemy::IntentTargets(BattleContext& ctx) const {
  if (intent_.target_player == kNoTarget) {
    return ctx.AlivePlayers();
  }
  std::vector<PlayerCharacter*> targets;
  if (PlayerCharacter* target = ctx.PlayerAt(intent_.target_player)) {
    targets.push_back(target);
  } else {
    // 原定目标已经阵亡（例如被中毒毒死）：改打第一个存活的玩家。
    const std::vector<PlayerCharacter*> alive = ctx.AlivePlayers();
    if (!alive.empty()) {
      targets.push_back(alive.front());
    }
  }
  return targets;
}

void Enemy::PerformIntent(BattleContext& ctx) {
  if (intent_.damage > 0 || intent_.debuff_stacks > 0) {
    for (PlayerCharacter* target : IntentTargets(ctx)) {
      // 多段攻击每一段单独结算护盾。
      const int damage = AttackDamage();
      for (int hit = 0; hit < intent_.hits && damage > 0; ++hit) {
        ctx.DealDamage(*this, *target, damage);
      }
      // 状态在伤害之后施加：这一招自己不吃刚加上的纸裂。
      if (intent_.debuff_stacks > 0) {
        ctx.AddStatus(*target, intent_.debuff, intent_.debuff_stacks);
      }
    }
  }
  if (intent_.block > 0) {
    ctx.GainBlock(*this, intent_.block);
  }
  if (intent_.strength > 0) {
    ctx.AddStatus(*this, StatusType::kStrength, intent_.strength);
  }
  if (!intent_.special.empty()) {
    PerformSpecial(ctx);
  }
}

void Enemy::PerformSpecial(BattleContext& /*ctx*/) {}

PlayerIndex Enemy::PickAttackTarget(const BattleContext& ctx) {
  const std::vector<const PlayerCharacter*> players = ctx.Players();
  PlayerIndex best = 0;
  int best_hp = -1;
  for (std::size_t i = 0; i < players.size(); ++i) {
    // 用严格大于：生命相同时保留编号小的玩家。
    if (players[i]->IsAlive() && players[i]->hp() > best_hp) {
      best = static_cast<PlayerIndex>(i);
      best_hp = players[i]->hp();
    }
  }
  return best;
}

}  // namespace deckbuilder
