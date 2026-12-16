#include "core/relic/relic.h"

#include <utility>

namespace deckbuilder {

Relic::Relic(std::string id, std::string name, std::string description,
             std::string owner_id)
    : id_(std::move(id)),
      name_(std::move(name)),
      description_(std::move(description)),
      owner_id_(std::move(owner_id)) {}

// 八个钩子默认什么都不做，子类只重写自己需要的时机。
void Relic::OnBattleStart(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/) {}

void Relic::OnTurnStart(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/) {}

void Relic::OnCardPlayed(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/,
                         const Card& /*card*/, Enemy* /*enemy_target*/) {}

void Relic::OnTurnEnd(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/) {}

void Relic::OnEnemyDied(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/,
                        const Enemy& /*enemy*/) {}

void Relic::OnVictory(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/) {}

void Relic::OnGlyphCompleted(BattleContext& /*ctx*/,
                             PlayerCharacter& /*owner*/) {}

int Relic::BonusPoison(BattleContext& /*ctx*/, PlayerCharacter& /*owner*/) {
  return 0;
}

}  // namespace deckbuilder
