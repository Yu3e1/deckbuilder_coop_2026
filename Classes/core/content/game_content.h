// 游戏内容总表：全部卡牌、角色、遗物、敌人，以及用它们搭建一场战斗。
#ifndef CLASSES_CORE_CONTENT_GAME_CONTENT_H_
#define CLASSES_CORE_CONTENT_GAME_CONTENT_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/battle/battle.h"
#include "core/card/card.h"
#include "core/character/player_character.h"
#include "core/common/registry.h"
#include "core/enemy/enemy.h"
#include "core/relic/relic.h"

namespace deckbuilder {

// 一名玩家进入战斗时带什么。界面、冒险模式和联机房间都用它描述玩家。
struct PlayerSetup {
  std::string character_id;
  // 牌组的卡牌 id。留空表示用该角色的初始牌组。
  std::vector<std::string> deck_ids;
  // 按获得顺序排列，这也是同一时机的触发顺序。
  std::vector<std::string> relic_ids;
  // 进入战斗时的生命。0 表示满血（冒险中生命跨战斗保留时才需要填）。
  int hp = 0;
  // 生命上限。0 表示用该角色本来的上限（冒险里奇遇加过上限时才需要填）。
  int max_hp = 0;
  // 战斗日志里显示的名字。留空表示用角色名。
  std::string display_name;
  // 带进战斗的墨丸 id，最多 kMaxItems 颗，多出来的不带。
  std::vector<std::string> item_ids;
};

// 调整一场战斗难度的参数（冒险的难度阶梯用）。默认值是不调整。
struct BattleTuning {
  // 敌人生命的百分比。和双人联机的放大相乘。
  int enemy_hp_percent = 100;
  // 开场的每个敌人自带几层蓄力。
  int enemy_strength = 0;
};

// 一场可以直接开打的战斗配置（最小可玩版的「练习战」用）。
struct Encounter {
  std::string id;
  std::string name;
  std::vector<std::string> enemy_ids;
  // 这场战斗玩家带的遗物。
  std::vector<std::string> relic_ids;
};

// 联机房间一开始选中的练习战（首领战）。游戏里的房主和独立服务器共用。
constexpr char kDefaultCoopEncounterId[] = "boss";

// 整个程序只需要一份，用 Instance() 取得。
//
// 存档和联机消息里只保存字符串 id；进入战斗时由这里按 id 创建对象。
// 新增内容：写好子类，在 game_content.cc 的构造函数里注册一行。
//
// 它同时实现 BattleContent：战斗中途敌人塞废牌、召唤时，Battle 通过那个
// 接口回来按 id 取东西。
class GameContent : public BattleContent {
 public:
  // 双人联机时敌人生命乘 1.5（docs/design.md 1.4）。
  static constexpr int kCoopEnemyHpPercent = 150;
  // 多人联机时敌人按人数加码：生命每多一名玩家加 50%（2 人 150%、3 人
  // 200%、4 人 250%）；从第三名玩家起，每多一人敌人开场多 1 层蓄力
  // （3 人 1 层、4 人 2 层），因为单体攻击分摊到每个人身上变少了。
  static int CoopEnemyHpPercent(std::size_t player_count);
  static int CoopEnemyStrength(std::size_t player_count);

  GameContent();

  GameContent(const GameContent&) = delete;
  GameContent& operator=(const GameContent&) = delete;

  static const GameContent& Instance();

  const CardLibrary& cards() const { return cards_; }
  // 一次性道具「墨丸」。它们放在单独的库里，不会被抽到。
  const CardLibrary& items() const { return items_; }
  // 全部墨丸的 id，按图鉴顺序。
  const std::vector<std::string>& item_ids() const { return item_ids_; }

  // 可选角色的 id，按选角界面的显示顺序。
  const std::vector<std::string>& character_ids() const {
    return character_ids_;
  }
  const std::vector<Encounter>& encounters() const { return encounters_; }
  // 练习战（单人练习和联机房间）里每名玩家带的墨丸。
  std::vector<std::string> PracticeItemIds() const;
  // 单人练习战专用，不修改冒险牌组。
  PlayerSetup SignatureTrial(const std::string& character_id) const;
  // 按 id 查找练习战。id 不存在时抛出 std::out_of_range。
  const Encounter& EncounterById(const std::string& id) const;

  // 按 id 创建新对象。id 不存在时抛出 std::out_of_range。
  std::unique_ptr<PlayerCharacter> CreateCharacter(const std::string& id) const;
  std::unique_ptr<Relic> CreateRelic(const std::string& id) const;
  std::unique_ptr<Enemy> CreateEnemy(const std::string& id) const override;
  const Card& CardById(const std::string& id) const override;

  // 某个角色战后可能拿到的全部奖励牌：专属牌加上通用牌，都是没精修的版本。
  // character_id 不存在时抛出 std::out_of_range。
  std::vector<std::string> RewardPoolFor(const std::string& character_id) const;

  // 按配置创建一名装好牌组和遗物的玩家。
  std::unique_ptr<PlayerCharacter> CreatePlayer(const PlayerSetup& setup) const;

  // 搭建一场战斗（还没有 Start）。players 为 1 到 kMaxPlayers 人；
  // 多人时敌人按 CoopEnemyHpPercent、CoopEnemyStrength 加码；名字相同的
  // 玩家自动加上后缀（两人时是「房主」「客机」，更多人时是「房主」
  // 「2 号位」……），日志里才分得开。tuning 是难度阶梯的调整，默认不调整。
  // 任何 id 不存在时抛出 std::out_of_range。
  std::unique_ptr<Battle> CreateBattle(
      const std::vector<PlayerSetup>& players,
      const std::vector<std::string>& enemy_ids, std::uint32_t seed,
      const BattleTuning& tuning = BattleTuning()) const;

  // 搭建一场练习战（联机房间用，游戏里的房主和独立服务器共用这一个入口）：
  // 每名玩家用自己选的角色和初始牌组，带上这场练习战配的遗物和
  // PracticeItemIds() 里的墨丸。
  // seat_names：有人选了同一个角色时用来区分的称呼，按玩家顺序给出，
  // 例如 {"房主", "客机"}；只有撞了角色的那几个人会带上，日志里显示成
  // 「砚卫（房主）」。
  // 角色或练习战的 id 不存在时抛出 std::out_of_range。
  std::unique_ptr<Battle> CreateEncounterBattle(
      const std::vector<std::string>& character_ids,
      const std::string& encounter_id, std::uint32_t seed,
      const std::vector<std::string>& seat_names) const;

 private:
  void RegisterCharacters();
  void RegisterRelics();
  void RegisterEnemies();
  void RegisterEncounters();

  CardLibrary cards_;
  CardLibrary items_;
  std::vector<std::string> item_ids_;
  Registry<PlayerCharacter> characters_;
  Registry<Relic> relics_;
  Registry<Enemy> enemies_;
  std::vector<std::string> character_ids_;
  std::vector<Encounter> encounters_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CONTENT_GAME_CONTENT_H_
