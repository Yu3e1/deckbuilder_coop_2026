#include "core/common/types.h"

namespace deckbuilder {

const char* ToMessage(RejectReason reason) {
  switch (reason) {
    case RejectReason::kNone:
      return "";
    case RejectReason::kBattleOver:
      return "战斗已经结束";
    case RejectReason::kNotYourTurn:
      return "现在不是你的回合";
    case RejectReason::kCardNotInHand:
      return "这张牌不在你的手牌中";
    case RejectReason::kUnplayable:
      return "这张牌不能打出";
    case RejectReason::kNotEnoughEnergy:
      return "能量不足";
    case RejectReason::kInvalidTarget:
      return "请选择一个有效的目标";
    case RejectReason::kNoTeammate:
      return "没有可以递牌的队友";
    case RejectReason::kAlreadyPassed:
      return "这个回合已经递过一张牌了";
    case RejectReason::kTeammateTurnEnded:
      return "队友已经结束回合，接不到牌";
    case RejectReason::kTeammateHandFull:
      return "队友的手牌已经满了";
    case RejectReason::kNoSuchItem:
      return "身上没有这颗墨丸";
  }
  return "";
}

const char* ToName(Stroke stroke) {
  switch (stroke) {
    case Stroke::kNone:
      return "";
    case Stroke::kHeng:
      return "横";
    case Stroke::kShu:
      return "竖";
    case Stroke::kPie:
      return "撇";
    case Stroke::kNa:
      return "捺";
    case Stroke::kDian:
      return "点";
  }
  return "";
}

const char* ToName(StatusType type) {
  switch (type) {
    case StatusType::kPoison:
      return "中毒";
    case StatusType::kRetainBlock:
      return "墨守";
    case StatusType::kStrength:
      return "蓄力";
    case StatusType::kDaze:
      return "晕墨";
    case StatusType::kFracture:
      return "纸裂";
    case StatusType::kNextTurnEnergy:
      return "下回合能量";
    case StatusType::kNextTurnDraw:
      return "下回合抽牌";
  }
  return "";
}

const char* ToName(CardRarity rarity) {
  switch (rarity) {
    case CardRarity::kStarter:
      return "初始";
    case CardRarity::kCommon:
      return "普通";
    case CardRarity::kRare:
      return "稀有";
    case CardRarity::kSpecial:
      return "废牌";
  }
  return "";
}

int ModifyAttackDamage(int amount, bool source_dazed, bool target_fractured) {
  if (amount <= 0) {
    return 0;
  }
  if (source_dazed) {
    amount = amount * kDazeDamagePercent / 100;
  }
  if (target_fractured) {
    amount = amount * kFractureDamagePercent / 100;
  }
  return amount;
}

}  // namespace deckbuilder
