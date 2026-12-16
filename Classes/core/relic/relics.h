// 20 件通用遗物和 12 件角色专属遗物。
#ifndef CLASSES_CORE_RELIC_RELICS_H_
#define CLASSES_CORE_RELIC_RELICS_H_

#include <vector>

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
// 联动：出牌多的牌组；砚卫的「凝墨」能把部分护盾留到下个回合。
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

std::vector<std::string> SignatureRelicIds();

// 玄武砚（砚卫）回合结束时有至少 10 点护盾，下回合多抽 1 张牌。
class TortoiseStone final : public Relic {
 public:
  static constexpr char kId[] = "tortoise_stone";
  TortoiseStone();
  void OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 云纹扣（砚卫）回合开始时若仍有护盾，再获得 2 点护盾。
class CloudClasp final : public Relic {
 public:
  static constexpr char kId[] = "cloud_clasp";
  CloudClasp();
  void OnTurnStart(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 叩玉（砚卫）每回合首次在有至少 8 点护盾时用攻击牌命中存活目标，追击 3 点。
class EchoStone final : public Relic {
 public:
  static constexpr char kId[] = "echo_stone";
  EchoStone();
  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
      const Card& card, Enemy* target) override;

 private:
  int last_turn_ = 0;
};

// 青瓷毒盏（蚀师）每场战斗第一次施毒时，给该目标额外施加 2 层中毒。
class CeladonCup final : public Relic {
 public:
  static constexpr char kId[] = "celadon_cup";
  CeladonCup();
  int BonusPoison(BattleContext& ctx, PlayerCharacter& owner) override;

 private:
  bool used_ = false;
};

// 药囊（蚀师）中毒的敌人倒下时，回复 1 点生命。
class AntidotePouch final : public Relic {
 public:
  static constexpr char kId[] = "antidote_pouch";
  AntidotePouch();
  void OnEnemyDied(BattleContext& ctx, PlayerCharacter& owner,
      const Enemy& enemy) override;
};

// 碧玉杵（蚀师）回合结束时，场上有中毒的敌人就获得 2 点护盾。
class JadeMortar final : public Relic {
 public:
  static constexpr char kId[] = "jade_mortar";
  JadeMortar();
  void OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) override;
};

// 白玉印（刻印师）每场战斗全队首次成字时，自己回复 1 点能量。
class WhiteJadeSeal final : public Relic {
 public:
  static constexpr char kId[] = "white_jade_seal";
  WhiteJadeSeal();
  void OnGlyphCompleted(BattleContext& ctx, PlayerCharacter& owner) override;

 private:
  bool used_ = false;
};

// 丹砂泥（刻印师）每场战斗全队每成两个字，对所有敌人造成 3 点伤害。
class RedSealPaste final : public Relic {
 public:
  static constexpr char kId[] = "red_seal_paste";
  RedSealPaste();
  void OnGlyphCompleted(BattleContext& ctx, PlayerCharacter& owner) override;

 private:
  int glyphs_ = 0;
};

// 印匣（刻印师）每回合首次成字时，下一回合多抽 1 张牌。
class SealCase final : public Relic {
 public:
  static constexpr char kId[] = "seal_case";
  SealCase();
  void OnGlyphCompleted(BattleContext& ctx, PlayerCharacter& owner) override;

 private:
  int last_turn_ = 0;
};

// 长明灯芯（执灯人）每回合打出第 4 张牌后，获得 3 点护盾。
class EverlastingWick final : public Relic {
 public:
  static constexpr char kId[] = "everlasting_wick";
  EverlastingWick();
  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
      const Card& card, Enemy* target) override;
};

// 纱灯罩（执灯人）每回合首次打出 0 费牌后，获得 2 点护盾。
class LampShade final : public Relic {
 public:
  static constexpr char kId[] = "lamp_shade";
  LampShade();
  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
      const Card& card, Enemy* target) override;

 private:
  int last_turn_ = 0;
};

// 夜火石（执灯人）每回合打出第 5 张牌后，对随机一个敌人造成 5 点伤害。
class NightFlint final : public Relic {
 public:
  static constexpr char kId[] = "night_flint";
  NightFlint();
  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
      const Card& card, Enemy* target) override;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_RELIC_RELICS_H_
