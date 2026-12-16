// 冒险存档：把一局冒险停在地图上时的状态写成一段文字，下次接着玩。
#ifndef CLASSES_ADVENTURE_RUN_SAVE_H_
#define CLASSES_ADVENTURE_RUN_SAVE_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace deckbuilder {

// 存档里记的全部东西，纯数据。地图不存：它由种子重新生成，所以只要记
// 「现在在第几章、走过哪些节点」。随机数也不存内部状态，只记用掉了
// 几个：读档时用同一个种子重新起一个，跳过这么多个，后面的奖励、奇遇
// 和洗牌就和没存档时一样。
struct RunSave {
  std::uint32_t seed = 0;
  std::string character_id;
  int difficulty = 0;
  std::size_t chapter_index = 0;
  std::vector<std::string> path;  // 这一章里走过的节点 id，按先后
  int hp = 0;
  int max_hp = 0;
  int gold = 0;
  std::vector<std::string> deck_ids;
  std::vector<std::string> relic_ids;
  std::vector<std::string> item_ids;
  std::uint32_t rng_draws = 0;  // 这一局的随机数已经用掉了几个
  std::vector<std::string> seen_event_ids;
  int battles_won = 0;
  std::size_t build_index = 0;  // 旧存档默认为自由选牌。
};

// 写成文字：第一行是格式名和版本，之后每行一项「名字=值」，列表用逗号
// 隔开。人能直接看懂，也方便写测试。
std::string EncodeRunSave(const RunSave& save);

// 读回来。格式不对（不是这个格式、版本不认识、缺项、数字写错）时返回
// false，不改 *save。这里只检查格式；里面的 id 是不是真的存在，由
// AdventureRun::Restore 检查。
bool DecodeRunSave(const std::string& text, RunSave* save);

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_RUN_SAVE_H_
