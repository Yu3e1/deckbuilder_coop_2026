// 全部 18 个遗物。前三个是第一版就有的，分别覆盖「战斗开始」「出牌」
// 「回合结束」三个触发时机；中间六个补上了「回合开始」，并加了一个双人
// 联动；最后九个用到了晕墨、纸裂、消耗这些后来加的规则，还多了「敌人倒下」
// 和「战斗胜利」两个时机。
#ifndef CLASSES_CORE_RELIC_RELICS_H_
#define CLASSES_CORE_RELIC_RELICS_H_

#include "core/relic/relic.h"

namespace deckbuilder {

// 旧书签（战斗开始）：第一回合多抽 2 张牌。
// 战斗开始钩子在第一次抽牌之前触发，所以第一回合手里有 7 张牌。
class OldBookmark : public Relic {
 public:
  static constexpr char kId[] = "old_bookmark";
  static constexpr int kExtraCards = 2;

  OldBookmark();

  void OnBattleStart(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 朱砂印（出牌）：每回合打出的第 3 张牌，给目标施加 2 层中毒；
// 牌没有指定敌人（或目标已经被这张牌打死）时随机选一个存活的敌人。
// 联动：中毒状态、蚀师的「引蚀」。
class CinnabarSeal : public Relic {
 public:
  static constexpr char kId[] = "cinnabar_seal";
  static constexpr int kTriggerOnCard = 3;
  static constexpr int kPoisonStacks = 2;

  CinnabarSeal();

  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* enemy_target) override;
};

// 镇纸石（回合结束）：每剩 1 点能量，获得 3 点护盾。
// 联动：砚卫的「凝墨」（护盾留到下回合）和「以守为攻」。
class PaperweightStone : public Relic {
 public:
  static constexpr char kId[] = "paperweight_stone";
  static constexpr int kBlockPerEnergy = 3;

  PaperweightStone();

  void OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 残墨瓶（回合开始）：每回合开始获得 3 点护盾。
// 回合开始钩子在清除护盾之后触发，所以这 3 点能留到敌方行动。
class InkDregsVial : public Relic {
 public:
  static constexpr char kId[] = "ink_dregs_vial";
  static constexpr int kBlock = 3;

  InkDregsVial();

  void OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 断笔（出牌）：每回合打出的第一张攻击牌，结算后再对目标造成 4 点伤害；
// 牌没有指定敌人（或目标已经被这张牌打死）时随机选一个存活的敌人。
// 这 4 点是遗物造成的伤害，不吃蓄力加成。
class BrokenBrush : public Relic {
 public:
  static constexpr char kId[] = "broken_brush";
  static constexpr int kDamage = 4;

  BrokenBrush();

  void OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) override;
  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* enemy_target) override;

 private:
  // 本回合是否已经触发过。遗物自己记，回合开始时清掉。
  bool used_this_turn_ = false;
};

// 蛀页（战斗开始）：给所有敌人施加 5 层中毒。
// 联动：蚀师的「引蚀」「蚀发」一开场就有中毒可用。
class WormeatenPage : public Relic {
 public:
  static constexpr char kId[] = "wormeaten_page";
  static constexpr int kPoisonStacks = 5;

  WormeatenPage();

  void OnBattleStart(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 同砚结（回合结束）：给队友 4 点护盾；单人或队友已阵亡时改为自己获得
// 2 点。双人联机专用的联动：先结束回合的人替后结束的人挡一下。
class FellowKnot : public Relic {
 public:
  static constexpr char kId[] = "fellow_knot";
  static constexpr int kAllyBlock = 4;
  static constexpr int kSelfBlock = 2;

  FellowKnot();

  void OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 长明灯（战斗开始）：第一回合多 1 点能量。
// 能量在每回合开始时回满，战斗开始钩子触发时还没有回满，给了也会被
// 覆盖，所以实际写在回合开始钩子里，只在第 1 回合生效。
class EverLamp : public Relic {
 public:
  static constexpr char kId[] = "ever_lamp";
  static constexpr int kExtraEnergy = 1;

  EverLamp();

  void OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 书衣（出牌）：每打出一张牌，获得 1 点护盾。
// 联动：出牌多的牌组；砚卫的「凝墨」能把攒下的护盾留一半。
class BookJacket : public Relic {
 public:
  static constexpr char kId[] = "book_jacket";
  static constexpr int kBlockPerCard = 1;

  BookJacket();

  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* enemy_target) override;
};

// 裂纸刀（战斗开始）：给所有敌人施加 2 层纸裂。
// 纸裂在敌人自己的回合开始时减 1 层，所以头两个回合打得更疼。
class PaperKnife : public Relic {
 public:
  static constexpr char kId[] = "paper_knife";
  static constexpr int kFractureStacks = 2;

  PaperKnife();

  void OnBattleStart(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 墨玉（战斗胜利）：回复 5 点生命。回复写进最后的战斗状态，
// 所以冒险里带到下一场的生命已经包含它。
class InkJade : public Relic {
 public:
  static constexpr char kId[] = "ink_jade";
  static constexpr int kHeal = 5;

  InkJade();

  void OnVictory(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 铜笔架（回合结束）：这个回合一张攻击牌都没打，获得 6 点护盾。
// 联动：砚卫的防守回合；本回合有没有打过攻击牌由遗物自己记。
class BrushRest : public Relic {
 public:
  static constexpr char kId[] = "brush_rest";
  static constexpr int kBlock = 6;

  BrushRest();

  void OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) override;
  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* enemy_target) override;
  void OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) override;

 private:
  bool attacked_this_turn_ = false;
};

// 朱砚（敌人倒下）：每有一个敌人倒下，获得 1 层蓄力。
// 联动：成群的敌人（书蠹、被召唤的墨蠹和墨滴）。
class CrimsonInkstone : public Relic {
 public:
  static constexpr char kId[] = "crimson_inkstone";
  static constexpr int kStrength = 1;

  CrimsonInkstone();

  void OnEnemyDied(BattleContext& ctx, PlayerCharacter& owner,
                   const Enemy& enemy) override;
};

// 废稿篓（出牌）：每打出一张带「消耗」的牌，抽 1 张牌。
// 联动：消耗牌；被塞进牌堆的「墨渍」打掉时也算。
class WasteBasket : public Relic {
 public:
  static constexpr char kId[] = "waste_basket";
  static constexpr int kCards = 1;

  WasteBasket();

  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* enemy_target) override;
};

// 双钩帖（出牌）：每回合打出的第 4 张牌，获得 1 点能量。
// 联动：低费牌多的牌组、「展卷」「疾书」。
class DoubleHookCopybook : public Relic {
 public:
  static constexpr char kId[] = "double_hook";
  static constexpr int kTriggerOnCard = 4;
  static constexpr int kEnergy = 1;

  DoubleHookCopybook();

  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* enemy_target) override;
};

// 蚀刻刀（回合开始）：给随机一个敌人施加 2 层中毒。
class EtchingKnife : public Relic {
 public:
  static constexpr char kId[] = "etching_knife";
  static constexpr int kPoisonStacks = 2;

  EtchingKnife();

  void OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 晕墨笺（出牌）：每回合打出的第一张技能牌，给目标施加 1 层晕墨；
// 牌没有指定敌人时随机选一个存活的敌人。
class DazeSlip : public Relic {
 public:
  static constexpr char kId[] = "daze_slip";
  static constexpr int kDazeStacks = 1;

  DazeSlip();

  void OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) override;
  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* enemy_target) override;

 private:
  bool used_this_turn_ = false;
};

// 连理笔（出牌）：打出给队友的牌时，自己也获得 3 点护盾。
// 第二个双人联动：帮队友的同时自己不吃亏。单人时队友牌作用于自己，照样触发。
class TwinBrush : public Relic {
 public:
  static constexpr char kId[] = "twin_brush";
  static constexpr int kBlock = 3;

  TwinBrush();

  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* enemy_target) override;
};

// 拓本（写完一个字）：获得 4 点护盾。「成字」玩法的联动遗物。
class RubbingCopy : public Relic {
 public:
  static constexpr char kId[] = "rubbing_copy";
  static constexpr int kBlock = 4;

  RubbingCopy();

  void OnGlyphCompleted(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 朱笔（写完一个字）：对随机一个敌人造成 6 点伤害。
// 这是遗物造成的伤害，不吃蓄力（和断笔一样）。
class VermilionBrush : public Relic {
 public:
  static constexpr char kId[] = "vermilion_brush";
  static constexpr int kDamage = 6;

  VermilionBrush();

  void OnGlyphCompleted(BattleContext& ctx, PlayerCharacter& owner) override;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_RELIC_RELICS_H_
