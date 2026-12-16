#include "core/content/game_content.h"

#include <cstddef>
#include <stdexcept>
#include <utility>

#include "core/card/card_definitions.h"
#include "core/character/characters.h"
#include "core/enemy/enemies.h"
#include "core/glyph/glyph.h"
#include "core/item/item_definitions.h"
#include "core/relic/relics.h"

namespace deckbuilder {

constexpr int GameContent::kCoopEnemyHpPercent;

GameContent::GameContent() {
  RegisterAllCards(cards_);
  RegisterAllItems(items_);
  item_ids_ = AllItemIds();

  RegisterCharacters();
  RegisterRelics();
  RegisterEnemies();
  RegisterEncounters();
}

void GameContent::RegisterCharacters() {
  characters_.Register<Inkguard>();
  characters_.Register<Blightscribe>();
  characters_.Register<SealCarver>();
  characters_.Register<LanternKeeper>();
  character_ids_ = {Inkguard::kId, Blightscribe::kId, SealCarver::kId,
                    LanternKeeper::kId};
}

void GameContent::RegisterRelics() {
  relics_.Register<OldBookmark>();
  relics_.Register<CinnabarSeal>();
  relics_.Register<PaperweightStone>();
  relics_.Register<InkDregsVial>();
  relics_.Register<BrokenBrush>();
  relics_.Register<WormeatenPage>();
  relics_.Register<FellowKnot>();
  relics_.Register<EverLamp>();
  relics_.Register<BookJacket>();
  relics_.Register<PaperKnife>();
  relics_.Register<InkJade>();
  relics_.Register<BrushRest>();
  relics_.Register<CrimsonInkstone>();
  relics_.Register<WasteBasket>();
  relics_.Register<DoubleHookCopybook>();
  relics_.Register<EtchingKnife>();
  relics_.Register<DazeSlip>();
  relics_.Register<TwinBrush>();
  relics_.Register<RubbingCopy>();
  relics_.Register<VermilionBrush>();
  relics_.Register<TortoiseStone>();
  relics_.Register<CloudClasp>();
  relics_.Register<EchoStone>();
  relics_.Register<CeladonCup>();
  relics_.Register<AntidotePouch>();
  relics_.Register<JadeMortar>();
  relics_.Register<WhiteJadeSeal>();
  relics_.Register<RedSealPaste>();
  relics_.Register<SealCase>();
  relics_.Register<EverlastingWick>();
  relics_.Register<LampShade>();
  relics_.Register<NightFlint>();
}

void GameContent::RegisterEnemies() {
  enemies_.Register<PaperWraith>();
  enemies_.Register<InkMoth>();
  enemies_.Register<Bookworm>();
  enemies_.Register<SealStrip>();
  enemies_.Register<RubbingShade>();
  enemies_.Register<MothMatron>();
  enemies_.Register<BlankStele>();
  enemies_.Register<InkstoneGolem>();
  enemies_.Register<ScrollRemnant>();
  enemies_.Register<InkDrop>();
  enemies_.Register<InkPool>();
  enemies_.Register<ForbiddenTome>();
  enemies_.Register<SlipMaster>();
  enemies_.Register<AbyssShade>();
  enemies_.Register<MoonCarp>();
}

void GameContent::RegisterEncounters() {
  // 练习战和联机用的八场战斗，从易到难，各带一组固定的遗物。
  // 同砚结、连理笔是双人联动遗物：联机时两人都带着。
  encounters_.push_back(
      {"floor1", "入门：纸魅", {PaperWraith::kId}, {OldBookmark::kId}});
  encounters_.push_back({"pair",
                         "双敌：纸魅 + 墨蠹",
                         {PaperWraith::kId, InkMoth::kId},
                         {OldBookmark::kId, FellowKnot::kId}});
  encounters_.push_back({"boss",
                         "首领：无字碑",
                         {BlankStele::kId},
                         {OldBookmark::kId, CinnabarSeal::kId,
                          PaperweightStone::kId}});
  encounters_.push_back({"matron",
                         "精英：蠹母",
                         {MothMatron::kId},
                         {OldBookmark::kId, FellowKnot::kId,
                          CrimsonInkstone::kId}});
  encounters_.push_back({"tome",
                         "精英：禁书",
                         {ForbiddenTome::kId},
                         {OldBookmark::kId, TwinBrush::kId,
                          WasteBasket::kId}});
  encounters_.push_back({"abyss",
                         "首领：渊影",
                         {AbyssShade::kId},
                         {OldBookmark::kId, FellowKnot::kId, TwinBrush::kId,
                          PaperKnife::kId, InkDregsVial::kId}});
  encounters_.push_back({"moon", "首领：衔月鲤", {MoonCarp::kId},
                         {OldBookmark::kId, EverLamp::kId, BookJacket::kId,
                          PaperKnife::kId, InkDregsVial::kId}});
  encounters_.push_back({"slips", "终章：错简之主", {SlipMaster::kId},
                         {OldBookmark::kId, TwinBrush::kId, CrimsonInkstone::kId,
                          DoubleHookCopybook::kId, PaperKnife::kId}});
}

const GameContent& GameContent::Instance() {
  // 函数内的静态对象：第一次用到时才创建，C++11 起保证只创建一次。
  static const GameContent content;
  return content;
}

std::unique_ptr<PlayerCharacter> GameContent::CreateCharacter(
    const std::string& id) const {
  return characters_.Create(id);
}

std::unique_ptr<Relic> GameContent::CreateRelic(const std::string& id) const {
  return relics_.Create(id);
}

std::unique_ptr<Enemy> GameContent::CreateEnemy(const std::string& id) const {
  return enemies_.Create(id);
}

const Card& GameContent::CardById(const std::string& id) const {
  return cards_.Get(id);
}

std::vector<std::string> GameContent::RewardPoolFor(
    const std::string& character_id) const {
  std::vector<std::string> pool = CreateCharacter(character_id)->RewardPoolIds();
  const std::vector<std::string> neutral = NeutralRewardCardIds();
  pool.insert(pool.end(), neutral.begin(), neutral.end());
  return pool;
}

std::unique_ptr<PlayerCharacter> GameContent::CreatePlayer(
    const PlayerSetup& setup) const {
  std::unique_ptr<PlayerCharacter> player = CreateCharacter(setup.character_id);
  player->SetDeck(cards_.Resolve(
      setup.deck_ids.empty() ? player->StarterDeckIds() : setup.deck_ids));
  for (const std::string& relic_id : setup.relic_ids) {
    player->AddRelic(CreateRelic(relic_id));
  }
  std::vector<std::string> item_ids = setup.item_ids;
  if (item_ids.size() > kMaxItems) {
    item_ids.resize(kMaxItems);
  }
  player->SetItems(items_.Resolve(item_ids));
  if (setup.max_hp > 0) {
    player->ResetMaxHp(setup.max_hp);  // 同时把生命回满，下面再按 hp 改。
  }
  if (setup.hp > 0) {
    player->set_hp(setup.hp);
  }
  if (!setup.display_name.empty()) {
    player->set_name(setup.display_name);
  }
  return player;
}

std::vector<std::string> GameContent::PracticeItemIds() const {
  return {"pill_cinnabar", "pill_ink"};
}

PlayerSetup GameContent::SignatureTrial(const std::string& character_id) const {
  PlayerSetup setup;
  setup.character_id = character_id;
  for (const auto& id : RewardPoolFor(character_id)) {
    if (!cards_.Get(id).traits().signature.empty()) {
      setup.deck_ids.push_back(id);
    }
  }
  // 旧书签保证首轮抽齐六张牌。
  setup.relic_ids.push_back(OldBookmark::kId);
  for (const auto& id : SignatureRelicIds()) {
    if (CreateRelic(id)->CanEquip(character_id)) setup.relic_ids.push_back(id);
  }
  setup.item_ids = PracticeItemIds();
  return setup;
}

int GameContent::CoopEnemyHpPercent(std::size_t player_count) {
  if (player_count <= 1) {
    return 100;
  }
  return 100 + (kCoopEnemyHpPercent - 100) * static_cast<int>(player_count - 1);
}

int GameContent::CoopEnemyStrength(std::size_t player_count) {
  return player_count > 2 ? static_cast<int>(player_count) - 2 : 0;
}

const Encounter& GameContent::EncounterById(const std::string& id) const {
  for (const Encounter& encounter : encounters_) {
    if (encounter.id == id) {
      return encounter;
    }
  }
  throw std::out_of_range("unknown encounter: " + id);
}

std::unique_ptr<Battle> GameContent::CreateEncounterBattle(
    const std::vector<std::string>& character_ids,
    const std::string& encounter_id, std::uint32_t seed,
    const std::vector<std::string>& seat_names) const {
  const Encounter& encounter = EncounterById(encounter_id);
  std::vector<PlayerSetup> players;
  for (std::size_t i = 0; i < character_ids.size(); ++i) {
    PlayerSetup setup;
    setup.character_id = character_ids[i];
    setup.relic_ids = encounter.relic_ids;
    setup.item_ids = PracticeItemIds();
    // 还有别人选了同一个角色：名字后面带上位置的称呼。
    bool same_character = false;
    for (std::size_t j = 0; j < character_ids.size(); ++j) {
      same_character =
          same_character || (j != i && character_ids[j] == character_ids[i]);
    }
    if (same_character && i < seat_names.size()) {
      setup.display_name = CreateCharacter(character_ids[i])->name() + "（" +
                           seat_names[i] + "）";
    }
    players.push_back(setup);
  }
  return CreateBattle(players, encounter.enemy_ids, seed);
}

std::unique_ptr<Battle> GameContent::CreateBattle(
    const std::vector<PlayerSetup>& players,
    const std::vector<std::string>& enemy_ids, std::uint32_t seed,
    const BattleTuning& tuning) const {
  // 敌人生命的总倍率：多人联机的放大乘上难度的放大。召唤出来的敌人也用它。
  const int enemy_hp_percent =
      CoopEnemyHpPercent(players.size()) * tuning.enemy_hp_percent / 100;
  // 开场的蓄力：难度给的加上多人联机给的。
  const int enemy_strength =
      tuning.enemy_strength + CoopEnemyStrength(players.size());
  std::vector<std::unique_ptr<PlayerCharacter>> characters;
  for (const PlayerSetup& setup : players) {
    characters.push_back(CreatePlayer(setup));
  }
  // 有人名字相同（选了同一个角色）时，日志里要能区分开：撞了名字的那几个
  // 人各带一个后缀。先把要改的记下来再一起改，免得改过的名字影响比较。
  std::vector<bool> clashes(characters.size(), false);
  for (std::size_t i = 0; i < characters.size(); ++i) {
    for (std::size_t j = 0; j < characters.size(); ++j) {
      if (j != i && characters[j]->name() == characters[i]->name()) {
        clashes[i] = true;
      }
    }
  }
  for (std::size_t i = 0; i < characters.size(); ++i) {
    if (!clashes[i]) {
      continue;
    }
    std::string suffix = "房主";
    if (i > 0) {
      suffix = characters.size() == 2 ? "客机"
                                      : std::to_string(i + 1) + " 号位";
    }
    characters[i]->set_name(characters[i]->name() + "（" + suffix + "）");
  }

  std::vector<std::unique_ptr<Enemy>> enemies;
  for (std::size_t i = 0; i < enemy_ids.size(); ++i) {
    std::unique_ptr<Enemy> enemy = CreateEnemy(enemy_ids[i]);
    if (enemy_hp_percent != 100) {
      enemy->ResetMaxHp(enemy->max_hp() * enemy_hp_percent / 100);
    }
    if (enemy_strength > 0) {
      enemy->AddStatus(StatusType::kStrength, enemy_strength);
    }
    // 同一种敌人出现多个时编号：纸魅 1、纸魅 2。
    int total = 0;
    int ordinal = 0;
    for (std::size_t j = 0; j < enemy_ids.size(); ++j) {
      if (enemy_ids[j] == enemy_ids[i]) {
        ++total;
        if (j <= i) {
          ++ordinal;
        }
      }
    }
    if (total > 1) {
      enemy->set_name(enemy->name() + " " + std::to_string(ordinal));
    }
    enemies.push_back(std::move(enemy));
  }

  // Battle 的构造函数会检查人数和敌人数量，不合法时抛出异常。
  auto battle = std::make_unique<Battle>(std::move(characters),
                                         std::move(enemies), seed);
  // 接上内容表：敌人塞废牌、召唤时按 id 回到这里取。
  battle->SetContent(this, enemy_hp_percent);
  // 正式的战斗都带字帖（「成字」玩法）。
  battle->EnableCopybook(AllGlyphPointers());
  return battle;
}

}  // namespace deckbuilder
