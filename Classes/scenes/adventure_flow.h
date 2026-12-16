// 冒险模式几个场景共用的东西：按冒险的阶段切换场景、牌组的文字清单。
#ifndef CLASSES_SCENES_ADVENTURE_FLOW_H_
#define CLASSES_SCENES_ADVENTURE_FLOW_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "adventure/adventure_run.h"
#include "adventure/coop_adventure.h"
#include "scenes/online_context.h"

namespace deckbuilder {

// 地图、战斗、选牌、结算等几个场景先后使用同一局冒险，所以用
// std::shared_ptr 持有：场景切换时把指针传给下一个场景，最后一个场景
// 销毁时这一局自动释放。
using AdventureRunPtr = std::shared_ptr<AdventureRun>;

// 开一局新的冒险：按种子生成三章的地图。同一个种子的地图、奖励、遗物、
// 奇遇和洗牌都一样（种子复盘）。difficulty 是难度阶梯的级数。
// character_id 不存在时抛出 std::out_of_range。
AdventureRunPtr StartAdventure(const std::string& character_id,
                               std::uint32_t seed, int difficulty);

// 开一局新的冒险，种子随机挑一个。
AdventureRunPtr StartRandomAdventure(const std::string& character_id,
                                     int difficulty);

// 切换到冒险当前阶段对应的场景：
//   选节点 → 地图；战斗中 → 战斗；挑遗物、选牌、休整、奇遇、墨坊各有
//   自己的场景；胜利或失败 → 结算。
// 各个场景做完自己的事后只需要调用它，不用知道下一个场景是谁。
//
// 存档和战绩也在这里顺手处理：每次回到地图就存一次档；这一局打完了
// （通关或倒下）就把结果记进战绩，并把存档删掉。
void ShowSceneForRun(const AdventureRunPtr& run);

// 放弃这一局：记成没通关的一局，删掉存档。之后由调用方回主菜单。
void AbandonAdventure(const AdventureRunPtr& run);

// ---- 联机冒险 ----
//
// 联机冒险用的还是上面这些场景：每个人在自己那一局上选奖励、休整、逛墨坊，
// 只有选路改成投票、战斗改成联机战斗。区别都收在这里和状态条
// （RunTopBar）里，选牌、休整这些场景自己不用知道现在是不是联机。
// 联机冒险不存档、不记战绩，也不碰单人冒险的存档。

// 房间里开了一局联机冒险：记下这次联机，切到这一局现在该在的场景。
void EnterCoopAdventure(const OnlineContext& context);

// run 是不是现在连着的那一局联机冒险。是的话返回这次联机（会话、地址），
// 不是（单人冒险，或者那一局已经结束）返回 nullptr。
const OnlineContext* CoopContextFor(const AdventureRunPtr& run);

// 离开联机冒险：放下会话，连接随之关闭，队友那边看到的是「队友离开了」。
// 不在联机冒险里时什么都不做。回主菜单时会调用它。
void LeaveCoopAdventure();

// 队友现在在做什么，一个短语：「选奖励牌」「逛墨坊」「已投票」……
std::string PartyStatusText(const PartyMember& member);

// 把一组卡牌 id 写成清单，同名的牌合并，按第一次出现的顺序排列。
// 例如「挥毫 ×4、镇纸 ×4、研墨」。separator 是两项之间的分隔，
// 传 "\n" 就是每行一种牌。
std::string SummarizeCards(const std::vector<std::string>& card_ids,
                           const std::string& separator,
                           std::size_t break_after = 0);

// 遗物名字的清单，用顿号分隔；没有遗物时返回「无」。
std::string SummarizeRelics(const std::vector<std::string>& relic_ids);

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_ADVENTURE_FLOW_H_
