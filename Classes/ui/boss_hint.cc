#include "ui/boss_hint.h"

#include <algorithm>

#include "core/enemy/enemies.h"

namespace deckbuilder {

BossHint BossHint::Read(const EnemySnapshot& enemy,
                        const BattleSnapshot& battle) {
  BossHint h;
  if (!enemy.alive) return h;
  h.stele = enemy.id == BlankStele::kId;
  const bool shade = enemy.id == AbyssShade::kId;
  const bool moon = enemy.id == MoonCarp::kId;
  const bool seal = enemy.id == SlipMaster::kId;
  h.boss = h.stele || shade || moon || seal;
  if (!h.boss) return h;

  const auto& intent = enemy.intent;
  // 多段按合计判断，单体目标继续沿用战斗界面原有的名字。
  h.danger = static_cast<long long>(intent.damage) * intent.hits >= 18;
  if (h.stele || shade) {
    h.second = enemy.boss_state == BossState::kSecondPhase;
    if (h.second) {
      h.note = "二阶";
      h.detail = h.stele ? "碑裂后交替使用泼墨与倾覆，不再蓄势。"
                         : "渊涌后改用墨潮、吞没与蔽光，不再召唤。";
    } else if (enemy.max_hp > 0 && enemy.hp <= enemy.max_hp / 2) {
      h.note = "将转阶";
      h.detail = h.stele
                     ? "这招结算后预告碑裂，获得 3 层蓄力。"
                     : "这招结算后预告渊涌，蓄力并向每人弃牌堆塞入 2 张污页。";
    } else {
      h.detail = "生命降至一半时，先执行已预告的招式，再进入二阶。";
    }
    if (shade && intent.type == IntentType::kSpecial) {
      h.note = h.second ? "污页 ×2" : "召唤墨滴";
      if (h.second) {
        h.detail = "每名存活玩家的弃牌堆都会加入污页。";
      } else if (enemy.hp <= enemy.max_hp / 2) {
        h.note = "召唤后转阶";
      } else {
        h.detail = "墨滴从下回合开始行动，可单独选中。";
      }
    }
    return h;
  }
  if (intent.type != IntentType::kSpecial) return h;
  if (moon) {
    h.sign = Sign::kMoon;
    h.total = MoonCarp::kBreakAt;
    // 衔月按存活玩家中的个人最高值计算，同伴之间不能凑张数。
    std::string leader;
    for (const auto& player : battle.players) {
      // 已结束的队友不能再补牌，但已达标的打断仍然有效。
      if (!player.alive ||
          (player.ended_turn && player.cards_played < h.total)) {
        continue;
      }
      if (player.cards_played > h.progress) {
        h.progress = player.cards_played;
        leader = player.name;
      }
    }
    h.progress = std::min(h.progress, h.total);
    h.broken = h.progress == h.total;
    h.note = h.broken ? "衔月已破"
                      : "单人出牌 " + std::to_string(h.progress) + "/" +
                            std::to_string(h.total);
    if (!h.broken && h.progress > 0) {
      h.detail = leader + "再出 " + std::to_string(h.total - h.progress) +
                 " 张即可打断。";
    }
  } else {
    h.sign = Sign::kSeal;
    h.broken = enemy.boss_state == BossState::kSealBroken;
    const auto& book = battle.copybook;
    if (h.broken) {
      h.note = "封简已破";
    } else if (book.active && !book.current.strokes.empty()) {
      h.total = static_cast<int>(book.current.strokes.size());
      h.progress = std::max(0, std::min(book.progress, h.total));
      h.note = "成字差 " + std::to_string(h.total - h.progress) + " 笔";
      h.detail = "全队共写「" + book.current.name + "」，本回合写完即可。";
    } else {
      h.note = "暂无可写字";
    }
  }
  if (h.broken) h.detail = "本次不再获得护盾和蓄力。";
  return h;
}

BossHint::Effect BossHint::ChangeFrom(const BossHint& old) const {
  if (!boss || !old.boss) return Effect::kNone;
  if (second && !old.second) return stele ? Effect::kCrack : Effect::kSurge;
  if (broken && !old.broken && sign == old.sign) {
    if (sign == Sign::kMoon) return Effect::kMoonBreak;
    if (sign == Sign::kSeal) return Effect::kSealBreak;
  }
  return Effect::kNone;
}

bool BossHint::operator==(const BossHint& other) const {
  return boss == other.boss && stele == other.stele && second == other.second &&
         danger == other.danger && broken == other.broken &&
         sign == other.sign && progress == other.progress &&
         total == other.total && note == other.note;
}

}  // namespace deckbuilder
