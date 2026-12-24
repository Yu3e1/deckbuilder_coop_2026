// 全部敌人：第一章 5 种普通敌人、1 个精英、1 个首领；
// 第二章 3 种普通敌人、1 种被召唤的小怪、1 个精英、2 个候选首领。第三章另有终章首领。
#ifndef CLASSES_CORE_ENEMY_ENEMIES_H_
#define CLASSES_CORE_ENEMY_ENEMIES_H_

#include "core/enemy/enemy.h"

namespace deckbuilder {

// ---------------- 第一章 ----------------

// 纸魅：生命 28。固定循环：撕咬（攻击 6）→ 卷刃（攻击 4 并获得 5 护盾）。
class PaperWraith : public Enemy {
 public:
  static constexpr char kId[] = "paper_wraith";
  static constexpr int kMaxHp = 28;

  PaperWraith();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
};

// 墨蠹：生命 22。平时啃噬（攻击 5）；生命低于一半时改为蜕壳
// （获得 8 护盾和 2 层蓄力），整场战斗只蜕壳一次。
// 这是「意图随战斗状态变化」的例子：看的是自己的生命值。
class InkMoth : public Enemy {
 public:
  static constexpr char kId[] = "ink_moth";
  static constexpr int kMaxHp = 22;

  InkMoth();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;

 private:
  bool molted_ = false;
};

// 书蠹：生命 12，成群出现。循环：啮咬（攻击 3 两次）→ 啮咬 → 钻纸
// （获得 4 护盾）。单个很弱，多段攻击专门克制「只叠一点护盾」。
class Bookworm : public Enemy {
 public:
  static constexpr char kId[] = "bookworm";
  static constexpr int kMaxHp = 12;

  Bookworm();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
};

// 封条：生命 32。循环：封缄（往每名玩家的弃牌堆塞 1 张「污页」，自己获得
// 6 护盾）→ 抽打（攻击 8）→ 抽打。拖得越久，牌堆里的废牌越多。
class SealStrip : public Enemy {
 public:
  static constexpr char kId[] = "seal_strip";
  static constexpr int kMaxHp = 32;

  SealStrip();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
  void PerformSpecial(BattleContext& ctx) override;
};

// 拓影：生命 36。循环：拓印（攻击 4 并施加 2 层纸裂）→ 重拓（攻击 10）
// → 重拓。纸裂让后两下打得更疼，要在「拓印」之后多叠护盾。
class RubbingShade : public Enemy {
 public:
  static constexpr char kId[] = "rubbing_shade";
  static constexpr int kMaxHp = 36;

  RubbingShade();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
};

// 蠹母：第一章精英，生命 56。循环：产卵（召唤一只书蠹；场上已经有两个
// 同伴时改为啃噬 10）→ 啃噬（攻击 8）→ 厚甲（获得 8 护盾和 1 层蓄力）。
class MothMatron : public Enemy {
 public:
  static constexpr char kId[] = "moth_matron";
  static constexpr int kMaxHp = 56;
  // 场上存活的敌人（包括自己）达到这个数就不再产卵。
  static constexpr int kMaxBrood = 3;

  MothMatron();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
  void PerformSpecial(BattleContext& ctx) override;
};

// 无字碑：第一章首领，生命 120。
// 一阶段循环：泼墨（全体攻击 8）→ 蓄势（获得 12 护盾）→ 倾覆（单体攻击 20）。
// 生命不高于一半时进入二阶段：先用一次碑裂（获得 3 层蓄力），
// 之后只在泼墨和倾覆之间循环，不再蓄势。
class BlankStele : public Enemy {
 public:
  static constexpr char kId[] = "blank_stele";
  static constexpr int kMaxHp = 120;

  BlankStele();
  BossState boss_state() const override {
    return second_phase_ ? BossState::kSecondPhase : BossState::kNormal;
  }

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;

 private:
  bool second_phase_ = false;
  // 当前阶段的循环里已经用过几招，进入二阶段时清零。
  int moves_in_phase_ = 0;
};

// ---------------- 第二章 ----------------

// 砚傀：生命 52。循环：砚击（攻击 12）→ 凝墨（获得 10 护盾和 2 层蓄力）。
// 每两回合伤害加 2，是一场和时间赛跑的战斗。
class InkstoneGolem : public Enemy {
 public:
  static constexpr char kId[] = "inkstone_golem";
  static constexpr int kMaxHp = 52;

  InkstoneGolem();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
};

// 残卷灵：生命 30。循环：卷缠（攻击 6 并施加 1 层晕墨）→ 纸刃（攻击 9）。
// 倒下时给其他存活的敌人各 2 层蓄力（重写 OnDeath），所以先打谁有讲究。
class ScrollRemnant : public Enemy {
 public:
  static constexpr char kId[] = "scroll_remnant";
  static constexpr int kMaxHp = 30;
  static constexpr int kDeathStrength = 2;

  ScrollRemnant();

  void OnDeath(BattleContext& ctx) override;

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
};

// 墨滴：生命 12，只会被墨潭和渊影召唤出来。每回合溅射（攻击 5）。
class InkDrop : public Enemy {
 public:
  static constexpr char kId[] = "ink_drop";
  static constexpr int kMaxHp = 12;

  InkDrop();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
};

// 墨潭：生命 44。循环：凝滴（召唤一个墨滴；场上已经有三个敌人时改为
// 墨浪）→ 墨浪（全体攻击 7）。
class InkPool : public Enemy {
 public:
  static constexpr char kId[] = "ink_pool";
  static constexpr int kMaxHp = 44;
  static constexpr int kMaxOnField = 3;

  InkPool();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
  void PerformSpecial(BattleContext& ctx) override;
};

// 禁书：第二章精英，生命 96。循环：禁言（往每名玩家的弃牌堆塞 2 张
// 「墨渍」）→ 翻页（攻击 5 三次）→ 合卷（获得 14 护盾，给全体玩家 2 层晕墨）。
class ForbiddenTome : public Enemy {
 public:
  static constexpr char kId[] = "forbidden_tome";
  static constexpr int kMaxHp = 96;

  ForbiddenTome();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
  void PerformSpecial(BattleContext& ctx) override;
};

// 渊影：第二章首领，生命 220。
// 一阶段循环：墨潮（全体攻击 9）→ 噬（单体攻击 16 并施加 2 层纸裂）
// → 凝渊（获得 14 护盾，召唤一个墨滴）。
// 生命不高于一半时进入二阶段：先用一次渊涌（获得 3 层蓄力，往每名玩家的
// 弃牌堆塞 2 张「污页」），之后循环：墨潮（全体攻击 11）→ 吞没（单体攻击
// 22）→ 蔽光（获得 10 护盾，给全体玩家 2 层晕墨）。
class AbyssShade : public Enemy {
 public:
  static constexpr char kId[] = "abyss_shade";
  static constexpr int kMaxHp = 220;

  AbyssShade();
  BossState boss_state() const override {
    return second_phase_ ? BossState::kSecondPhase : BossState::kNormal;
  }

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
  void PerformSpecial(BattleContext& ctx) override;

 private:
  // 当前意图里的特殊部分是哪一种。
  enum class SpecialMove { kNone, kSummonDrop, kStuffBlotPages };

  bool second_phase_ = false;
  int moves_in_phase_ = 0;
  SpecialMove special_ = SpecialMove::kNone;
};

// 第二章的另一位首领。预告「衔月」时，任意一名存活玩家当回合出满四张牌即可打断。
class MoonCarp final : public Enemy {
 public:
  static constexpr char kId[] = "moon_carp";
  static constexpr int kMaxHp = 215;
  static constexpr int kBreakAt = 4;

  MoonCarp();

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
  void PerformSpecial(BattleContext& ctx) override;
};

class SlipMaster final : public Enemy {
 public:
  static constexpr char kId[] = "slip_master";
  static constexpr int kMaxHp = 280;

  SlipMaster();
  BossState boss_state() const override {
    // 成字也可能发生在散简或断编回合，只有封简可以破印。
    return intent().type == IntentType::kSpecial && deciphered_
               ? BossState::kSealBroken
               : BossState::kNormal;
  }
  void OnTeamGlyph(BattleContext&, int) override { deciphered_ = true; }

 protected:
  Intent ChooseIntent(const BattleContext& ctx) override;
  void PerformSpecial(BattleContext& ctx) override;

 private:
  bool deciphered_ = false;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_ENEMY_ENEMIES_H_
