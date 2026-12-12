// 各章的内容表，以及按内容表随机生成一章地图。
#ifndef CLASSES_ADVENTURE_CHAPTERS_H_
#define CLASSES_ADVENTURE_CHAPTERS_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "adventure/adventure_map.h"

namespace deckbuilder {

// 一场战斗的敌人 id 列表。
using Fight = std::vector<std::string>;

// 一章的内容：名字、可能遇到的战斗、各种房间的名字。
// 地图的形状每局随机生成，但用到的敌人和名字都从这里取。
struct ChapterDefinition {
  std::string name;
  std::vector<Fight> easy_fights;   // 前三层的普通战斗
  std::vector<Fight> hard_fights;   // 第四层以后的普通战斗
  std::vector<Fight> elite_fights;  // 精英战
  Fight boss_fight;
  // 打赢首领后拿出几个遗物供挑选。最后一章的首领打完就通关，填 0。
  std::size_t boss_relic_choices;
  std::vector<std::string> battle_names;
  std::vector<std::string> elite_names;
  std::vector<std::string> rest_names;
  std::vector<std::string> event_names;
  std::string chest_name;
  std::string shop_name;
  std::string boss_name;
};

namespace chapters {
// 每章 8 层：第 1 层入口战斗，第 5 层宝箱，第 8 层首领，其余各层有 2 到 3
// 个节点可选（docs/design.md 1.5）。
constexpr int kFloors = 8;
constexpr int kChestFloor = 5;
// 休整回复生命上限的百分比。
constexpr int kRestHealPercent = 30;
// 精英战胜利后随机给 1 个遗物；宝箱拿出 2 个让玩家挑。
constexpr std::size_t kEliteRelicChoices = 1;
constexpr std::size_t kChestRelicChoices = 2;
// 普通战斗、精英战、首领战给的墨锭。前两种在这个数上再随机加 0 到几点。
constexpr int kBattleGold = 20;
constexpr int kBattleGoldSpread = 8;
constexpr int kEliteGold = 40;
constexpr int kEliteGoldSpread = 10;
constexpr int kBossGold = 80;
}  // namespace chapters

// 两章的内容表：第一章「蚀墨书阁」，第二章「墨渊」。整个程序共用一份。
const std::vector<ChapterDefinition>& ChapterDefinitions();

// 开局自带的遗物，以及冒险里会随机出现的遗物（不含开局自带的和只在
// 双人联机里有意义的「同砚结」）。
std::vector<std::string> StartingRelicIds();
std::vector<std::string> AdventureRelicPoolIds();

// 按内容表随机生成一章的地图。chapter_number 从 1 开始，只用来给节点 id
// 加前缀。同一个种子一定生成同一张地图，和编译器无关。
std::unique_ptr<AdventureMap> GenerateChapterMap(
    const ChapterDefinition& definition, int chapter_number,
    std::uint32_t seed);

// 生成一整局的地图：每章一张，按顺序排列。
std::vector<std::unique_ptr<AdventureMap>> GenerateCampaign(std::uint32_t seed);

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_CHAPTERS_H_
