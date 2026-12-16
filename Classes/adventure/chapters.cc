#include "adventure/chapters.h"

#include <algorithm>
#include <random>
#include <utility>

#include "core/enemy/enemies.h"
#include "core/relic/relics.h"

namespace deckbuilder {

namespace {

// 地图上一个位置放什么。
enum class Slot {
  kEasyBattle,
  kHardBattle,
  kElite,
  kRest,
  kChest,
  kEvent,
  kShop,
  kBoss,
};

// 生成地图用的随机数。只用取模，不用 std::uniform_int_distribution 和
// std::shuffle：它们的结果随标准库实现不同，而同一个种子必须在任何
// 编译器下生成同一张地图。
class MapRandom {
 public:
  explicit MapRandom(std::uint32_t seed) : rng_(seed) {}

  // 0 到 bound - 1。
  std::size_t Below(std::size_t bound) {
    return static_cast<std::size_t>(rng_() % bound);
  }
  bool Chance(int percent) { return static_cast<int>(Below(100)) < percent; }
  // 2 或 3：有岔路的一层放几个节点。
  std::size_t BranchWidth() { return 2 + Below(2); }

 private:
  std::mt19937 rng_;
};

// 保证这一层最多只有一间墨坊，多出来的改成奇遇。
void KeepOneShop(std::vector<Slot>& floor) {
  bool seen = false;
  for (Slot& slot : floor) {
    if (slot == Slot::kShop) {
      if (seen) {
        slot = Slot::kEvent;
      }
      seen = true;
    }
  }
}

// 保证这一层至少有一场战斗：一场都没有时把第一个位置改成战斗。
void EnsureBattle(std::vector<Slot>& floor, Slot battle) {
  for (const Slot slot : floor) {
    if (slot == Slot::kEasyBattle || slot == Slot::kHardBattle) {
      return;
    }
  }
  floor.front() = battle;
}

// 决定每一层放哪些节点。下标 0 是第 1 层。
// 各层的固定安排保证每条路线都会经过入口战斗、宝箱和首领，并且在第 4 层
// 面对「打精英拿遗物，还是走稳妥的路」的选择、首领前至少能路过一次休整。
std::vector<std::vector<Slot>> PlanFloors(MapRandom& random) {
  std::vector<std::vector<Slot>> floors(chapters::kFloors);

  floors[0] = {Slot::kEasyBattle};

  for (std::size_t i = random.BranchWidth(); i > 0; --i) {
    floors[1].push_back(random.Chance(65) ? Slot::kEasyBattle : Slot::kEvent);
  }
  EnsureBattle(floors[1], Slot::kEasyBattle);

  for (std::size_t i = random.BranchWidth(); i > 0; --i) {
    const std::size_t roll = random.Below(100);
    floors[2].push_back(roll < 45   ? Slot::kEasyBattle
                        : roll < 75 ? Slot::kEvent
                                    : Slot::kShop);
  }
  KeepOneShop(floors[2]);

  // 第 4 层：一定有一个精英，其余是休整或更难的普通战斗。
  const std::size_t fourth_width = random.BranchWidth();
  const std::size_t elite_at = random.Below(fourth_width);
  for (std::size_t i = 0; i < fourth_width; ++i) {
    floors[3].push_back(i == elite_at        ? Slot::kElite
                        : random.Chance(50) ? Slot::kRest
                                             : Slot::kHardBattle);
  }

  floors[chapters::kChestFloor - 1] = {Slot::kChest};

  for (std::size_t i = random.BranchWidth(); i > 0; --i) {
    const std::size_t roll = random.Below(100);
    floors[5].push_back(roll < 50   ? Slot::kHardBattle
                        : roll < 80 ? Slot::kEvent
                                    : Slot::kShop);
  }
  KeepOneShop(floors[5]);
  EnsureBattle(floors[5], Slot::kHardBattle);

  // 首领前一层：一边是休整，另一边是精英或普通战斗。
  const Slot risky = random.Chance(50) ? Slot::kElite : Slot::kHardBattle;
  floors[6] = random.Chance(50) ? std::vector<Slot>{Slot::kRest, risky}
                                : std::vector<Slot>{risky, Slot::kRest};

  floors[7] = {Slot::kBoss};
  return floors;
}

// 上一层有 from 个节点、下一层有 to 个节点时，谁连到谁。
// 返回值的第 i 项是上一层第 i 个节点能去的下一层节点的下标。
// 保证每个节点都有出路，下一层的每个节点都有人能走到。
std::vector<std::vector<std::size_t>> ConnectFloors(std::size_t from,
                                                    std::size_t to,
                                                    MapRandom& random) {
  std::vector<std::vector<std::size_t>> links(from);
  const auto add = [&links](std::size_t source, std::size_t target) {
    std::vector<std::size_t>& out = links[source];
    if (std::find(out.begin(), out.end(), target) == out.end()) {
      out.push_back(target);
    }
  };
  // 把一层里第 index 个（共 count 个）节点对到另一层（共 other 个）里
  // 位置最接近的那个。
  const auto nearest = [](std::size_t index, std::size_t count,
                          std::size_t other) -> std::size_t {
    if (count <= 1 || other <= 1) {
      return 0;
    }
    return (index * (other - 1) * 2 + (count - 1)) / ((count - 1) * 2);
  };

  for (std::size_t i = 0; i < from; ++i) {
    if (from == 1) {
      for (std::size_t j = 0; j < to; ++j) {
        add(i, j);  // 上一层只有一个节点：通向下一层的每个节点。
      }
      continue;
    }
    const std::size_t straight = nearest(i, from, to);
    add(i, straight);
    // 一半的机会再多一条通向相邻节点的岔路。
    if (to > 1 && random.Chance(50)) {
      const bool upward = random.Chance(50);
      if (upward && straight > 0) {
        add(i, straight - 1);
      } else if (!upward && straight + 1 < to) {
        add(i, straight + 1);
      }
    }
  }
  // 下一层还没人能走到的节点，从上一层位置最接近的节点连过去。
  for (std::size_t j = 0; j < to; ++j) {
    bool reachable = false;
    for (const std::vector<std::size_t>& out : links) {
      reachable = reachable || std::find(out.begin(), out.end(), j) != out.end();
    }
    if (!reachable) {
      add(nearest(j, to, from), j);
    }
  }
  for (std::vector<std::size_t>& out : links) {
    std::sort(out.begin(), out.end());
  }
  return links;
}

// 一层有 width 个节点时，第 index 个画在哪一行（0 在中线，正数在上方）。
float LaneOf(std::size_t index, std::size_t width) {
  if (width == 1) {
    return 0.0f;
  }
  if (width == 2) {
    return index == 0 ? 0.6f : -0.6f;
  }
  return 1.1f - 1.1f * static_cast<float>(index);
}

std::string NodeId(int chapter_number, std::size_t floor, std::size_t index) {
  return "c" + std::to_string(chapter_number) + "_f" +
         std::to_string(floor + 1) + "_" + std::to_string(index);
}

// 从名字表里按顺序取名字，取完一轮从头再来。
class NamePicker {
 public:
  NamePicker(const std::vector<std::string>& names, std::size_t start)
      : names_(names), next_(start) {}

  std::string Next() {
    if (names_.empty()) {
      return "";
    }
    return names_[next_++ % names_.size()];
  }

 private:
  const std::vector<std::string>& names_;
  std::size_t next_;
};

const Fight& PickFight(const std::vector<Fight>& fights, MapRandom& random) {
  return fights[random.Below(fights.size())];
}

}  // namespace

const std::vector<ChapterDefinition>& ChapterDefinitions() {
  // 函数内的静态对象：第一次用到时才创建，C++11 起保证只创建一次。
  static const std::vector<ChapterDefinition> definitions = [] {
    ChapterDefinition one;
    one.name = "第一章 · 蚀墨书阁";
    one.easy_fights = {
        {PaperWraith::kId},
        {InkMoth::kId, InkMoth::kId},
        {Bookworm::kId, Bookworm::kId},
        {SealStrip::kId},
    };
    one.hard_fights = {
        {PaperWraith::kId, InkMoth::kId},
        {RubbingShade::kId},
        {SealStrip::kId, Bookworm::kId},
        {RubbingShade::kId, Bookworm::kId},
        {PaperWraith::kId, PaperWraith::kId},
        {Bookworm::kId, Bookworm::kId, Bookworm::kId},
    };
    one.elite_fights = {{MothMatron::kId}};
    one.boss_fight = {BlankStele::kId};
    one.boss_relic_choices = 3;
    one.battle_names = {"残页回廊", "虫蛀书架", "积尘书库",
                        "断简长廊", "漏雨偏厅", "蛛网角楼"};
    one.elite_names = {"蠹蚀暗阁", "蠹母巢"};
    one.rest_names = {"静墨斋", "听雨轩"};
    one.event_names = {"岔道", "暗门", "旧案", "回廊拐角"};
    one.chest_name = "封存书匣";
    one.shop_name = "蠹鱼墨坊";
    one.boss_name = "阁底碑室";

    ChapterDefinition two;
    two.name = "第二章 · 墨渊";
    two.easy_fights = {
        {InkstoneGolem::kId},
        {ScrollRemnant::kId, ScrollRemnant::kId},
        {InkPool::kId},
        {RubbingShade::kId, SealStrip::kId},
    };
    two.hard_fights = {
        {InkstoneGolem::kId, ScrollRemnant::kId},
        {InkPool::kId, ScrollRemnant::kId},
        {InkstoneGolem::kId, Bookworm::kId, Bookworm::kId},
        {ScrollRemnant::kId, ScrollRemnant::kId, Bookworm::kId},
    };
    two.elite_fights = {{ForbiddenTome::kId},
                        {MothMatron::kId, ScrollRemnant::kId}};
    two.boss_fight = {AbyssShade::kId};
    two.boss_relic_choices = 3;
    two.battle_names = {"墨染石阶", "沉卷深井", "倒悬书林",
                        "无光甬道", "浸墨回廊", "断桥"};
    two.elite_names = {"禁书库", "封印之间"};
    two.rest_names = {"余烬灯台", "干燥石室"};
    two.event_names = {"裂隙", "水声", "石刻", "微光"};
    two.chest_name = "沉底书箱";
    two.shop_name = "渡口墨坊";
    two.boss_name = "墨渊之底";

    ChapterDefinition three;
    three.name = "第三章 · 错简天阁";
    three.easy_fights = {{InkstoneGolem::kId, InkMoth::kId},
                         {InkPool::kId, Bookworm::kId},
                         {ScrollRemnant::kId, SealStrip::kId}};
    three.hard_fights = {{InkstoneGolem::kId, InkPool::kId},
                         {ScrollRemnant::kId, ScrollRemnant::kId, SealStrip::kId},
                         {InkPool::kId, RubbingShade::kId}};
    three.elite_fights = {{ForbiddenTome::kId, Bookworm::kId},
                          {MothMatron::kId, InkstoneGolem::kId}};
    three.boss_fight = {SlipMaster::kId};
    three.boss_relic_choices = 0;
    three.battle_names = {"悬简廊", "风蚀碑林", "残印台", "飞白渡"};
    three.elite_names = {"焚书庭", "锁文井"};
    three.rest_names = {"藏灯亭", "听松台"};
    three.event_names = {"失序长阶", "天外残篇", "断弦桥"};
    three.chest_name = "漆封简匣";
    three.shop_name = "云上墨坊";
    three.boss_name = "万简归墟";
    return std::vector<ChapterDefinition>{one, two, three};
  }();
  return definitions;
}

std::vector<std::string> StartingRelicIds() { return {OldBookmark::kId}; }

std::vector<std::string> AdventureRelicPoolIds() {
  std::vector<std::string> ids = {
          CinnabarSeal::kId,       PaperweightStone::kId, InkDregsVial::kId,
          BrokenBrush::kId,        WormeatenPage::kId,    EverLamp::kId,
          BookJacket::kId,         PaperKnife::kId,       InkJade::kId,
          BrushRest::kId,          CrimsonInkstone::kId,  WasteBasket::kId,
          DoubleHookCopybook::kId, EtchingKnife::kId,     DazeSlip::kId,
          TwinBrush::kId,          RubbingCopy::kId,      VermilionBrush::kId};
  const auto extra = SignatureRelicIds();
  ids.insert(ids.end(), extra.begin(), extra.end());
  return ids;
}

std::unique_ptr<AdventureMap> GenerateChapterMap(
    const ChapterDefinition& definition, int chapter_number,
    std::uint32_t seed) {
  MapRandom random(seed);
  const std::vector<std::vector<Slot>> floors = PlanFloors(random);

  NamePicker battle_names(definition.battle_names, random.Below(16));
  NamePicker elite_names(definition.elite_names, random.Below(16));
  NamePicker rest_names(definition.rest_names, random.Below(16));
  NamePicker event_names(definition.event_names, random.Below(16));

  std::vector<std::unique_ptr<MapNode>> nodes;
  for (std::size_t floor = 0; floor < floors.size(); ++floor) {
    const std::size_t width = floors[floor].size();
    // 这一层的每个节点通向下一层的哪些节点。最后一层没有后继。
    std::vector<std::vector<std::size_t>> links(width);
    if (floor + 1 < floors.size()) {
      links = ConnectFloors(width, floors[floor + 1].size(), random);
    }

    for (std::size_t index = 0; index < width; ++index) {
      NodeInfo info;
      info.id = NodeId(chapter_number, floor, index);
      info.floor = static_cast<int>(floor) + 1;
      info.position = {static_cast<float>(floor), LaneOf(index, width)};
      for (const std::size_t target : links[index]) {
        info.next_ids.push_back(NodeId(chapter_number, floor + 1, target));
      }

      std::unique_ptr<MapNode> node;
      switch (floors[floor][index]) {
        case Slot::kEasyBattle:
        case Slot::kHardBattle: {
          const bool easy = floors[floor][index] == Slot::kEasyBattle;
          info.name = battle_names.Next();
          const Fight& fight = PickFight(
              easy ? definition.easy_fights : definition.hard_fights, random);
          const int gold = chapters::kBattleGold +
                           static_cast<int>(
                               random.Below(chapters::kBattleGoldSpread));
          node.reset(new BattleNode(std::move(info), NodeType::kBattle, fight,
                                    0, gold));
          break;
        }
        case Slot::kElite: {
          info.name = elite_names.Next();
          const Fight& fight = PickFight(definition.elite_fights, random);
          const int gold = chapters::kEliteGold +
                           static_cast<int>(
                               random.Below(chapters::kEliteGoldSpread));
          node.reset(new BattleNode(std::move(info), NodeType::kElite, fight,
                                    chapters::kEliteRelicChoices, gold));
          break;
        }
        case Slot::kBoss:
          info.name = definition.boss_name;
          node.reset(new BattleNode(std::move(info), NodeType::kBoss,
                                    definition.boss_fight,
                                    definition.boss_relic_choices,
                                    chapters::kBossGold));
          break;
        case Slot::kRest:
          info.name = rest_names.Next();
          node.reset(new RestNode(std::move(info), chapters::kRestHealPercent));
          break;
        case Slot::kChest:
          info.name = definition.chest_name;
          node.reset(
              new TreasureNode(std::move(info), chapters::kChestRelicChoices));
          break;
        case Slot::kEvent:
          info.name = event_names.Next();
          node.reset(new EventNode(std::move(info)));
          break;
        case Slot::kShop:
          info.name = definition.shop_name;
          node.reset(new ShopNode(std::move(info)));
          break;
      }
      nodes.push_back(std::move(node));
    }
  }

  // AdventureMap 的构造函数会把整张图检查一遍（连通、无环、只有一个首领、
  // 遗物池够用），生成算法如果有错会在这里抛出异常，而不是把玩家带进死路。
  return std::unique_ptr<AdventureMap>(
      new AdventureMap(definition.name, std::move(nodes),
                       NodeId(chapter_number, 0, 0), StartingRelicIds(),
                       AdventureRelicPoolIds()));
}

std::vector<std::unique_ptr<AdventureMap>> GenerateCampaign(
    std::uint32_t seed) {
  // 每一章从整局的种子派生出自己的种子。
  std::mt19937 seeds(seed);
  std::vector<std::unique_ptr<AdventureMap>> campaign;
  int chapter_number = 1;
  for (ChapterDefinition definition : ChapterDefinitions()) {
    // 只替换第二章首领，不额外消耗随机数。联机各座位、读档都使用同一个地图种子。
    if (chapter_number == 2 && seed % 2 == 1) {
      definition.boss_fight = {MoonCarp::kId};
      definition.boss_name = "沉月潭";
    }
    campaign.push_back(GenerateChapterMap(
        definition, chapter_number, static_cast<std::uint32_t>(seeds())));
    ++chapter_number;
  }
  return campaign;
}

}  // namespace deckbuilder
