// 「成字」玩法的测试：字帖的进度规则、写完一个字的结算、搁笔、
// 配套的牌和遗物，以及正式内容里每张牌带的笔画。
// 规则以 docs/design.md 1.6、3.6 节为准。
#include "core/glyph/glyph.h"

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/card/card_definitions.h"
#include "core/content/game_content.h"
#include "core/glyph/copybook.h"
#include "core/relic/relics.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

using Ids = std::vector<std::string>;

const GameContent& Content() { return GameContent::Instance(); }

const Stroke kHeng = Stroke::kHeng;
const Stroke kShu = Stroke::kShu;
const Stroke kPie = Stroke::kPie;
const Stroke kNa = Stroke::kNa;
const Stroke kDian = Stroke::kDian;

// 牌组里的笔画：没有竖的（像初始牌组），和五种都有的。每种 4 张，
// 够写任何一个字。
const StrokeCounts kNoShu = {{kHeng, 4}, {kPie, 4}, {kNa, 4}, {kDian, 4}};
const StrokeCounts kAllStrokes = {
    {kHeng, 4}, {kShu, 4}, {kPie, 4}, {kNa, 4}, {kDian, 4}};

std::unique_ptr<const Glyph> MakeGlyph(const std::string& name,
                                       std::vector<Stroke> strokes,
                                       GlyphScope scope,
                                       std::unique_ptr<Effect> effect) {
  std::vector<std::unique_ptr<Effect>> effects;
  effects.push_back(std::move(effect));
  return std::unique_ptr<const Glyph>(
      new Glyph(name, name, std::move(strokes), scope, std::move(effects)));
}

// 测试用的字。效果和正式的字不同，数值挑得容易分辨。
const Glyph& Shi() {  // 十：横竖，每人 5 点护盾
  static const std::unique_ptr<const Glyph> glyph =
      MakeGlyph("十", {kHeng, kShu}, GlyphScope::kEachPlayer,
                std::unique_ptr<Effect>(new BlockEffect(5)));
  return *glyph;
}
const Glyph& Tu() {  // 土：横竖横，每人 9 点护盾
  static const std::unique_ptr<const Glyph> glyph =
      MakeGlyph("土", {kHeng, kShu, kHeng}, GlyphScope::kEachPlayer,
                std::unique_ptr<Effect>(new BlockEffect(9)));
  return *glyph;
}
const Glyph& Ren() {  // 人：撇捺，写的人对所有敌人造成 5 点伤害
  static const std::unique_ptr<const Glyph> glyph =
      MakeGlyph("人", {kPie, kNa}, GlyphScope::kWriter,
                std::unique_ptr<Effect>(new DamageAllEffect(5)));
  return *glyph;
}

// 测试牌：0 费，只带一种笔画，本身没有效果（抽 0 张牌）。
std::unique_ptr<const Card> StrokeCard(const std::string& id, Stroke stroke,
                                       CardTraits traits = {}) {
  std::vector<std::unique_ptr<Effect>> effects;
  effects.push_back(std::unique_ptr<Effect>(new DrawEffect(0)));
  return std::unique_ptr<const Card>(
      new Card(id, id, 0, CardType::kSkill, TargetType::kNone,
               std::move(effects), CardRarity::kStarter, traits, "", stroke));
}

const CardLibrary& StrokeCards() {
  static const CardLibrary* library = [] {
    auto* cards = new CardLibrary();
    cards->Add(StrokeCard("heng", kHeng));
    cards->Add(StrokeCard("shu", kShu));
    cards->Add(StrokeCard("pie", kPie));
    cards->Add(StrokeCard("na", kNa));
    cards->Add(StrokeCard("dian", kDian));
    cards->Add(StrokeCard("blank", Stroke::kNone));
    CardTraits exhaust;
    exhaust.exhaust = true;
    cards->Add(StrokeCard("shu_once", kShu, exhaust));
    // 带「横」的攻击牌：60 点伤害，用来测「打死最后一个敌人的那张牌不写字」。
    std::vector<std::unique_ptr<Effect>> effects;
    effects.push_back(std::unique_ptr<Effect>(new DamageEffect(60)));
    cards->Add(std::unique_ptr<const Card>(
        new Card("heng_kill", "heng_kill", 0, CardType::kAttack,
                 TargetType::kSingleEnemy, std::move(effects),
                 CardRarity::kStarter, {}, "", kHeng)));
    return cards;
  }();
  return *library;
}

const Card* FindCard(const std::string& id) {
  if (StrokeCards().Contains(id)) {
    return &StrokeCards().Get(id);
  }
  return &Content().cards().Get(id);
}

std::unique_ptr<PlayerCharacter> Writer(const Ids& deck,
                                        const std::string& name = "写字的人",
                                        int max_hp = 50,
                                        const Ids& relics = {}) {
  std::unique_ptr<PlayerCharacter> hero(new PlainHero(name, max_hp));
  std::vector<const Card*> cards;
  for (const std::string& id : deck) {
    cards.push_back(FindCard(id));
  }
  hero->SetDeck(cards);
  for (const std::string& relic_id : relics) {
    hero->AddRelic(Content().CreateRelic(relic_id));
  }
  return hero;
}

// 搭一场带字帖的战斗，已经 Start。牌组不超过 5 张时第一回合全部在手里。
std::unique_ptr<Battle> GlyphBattle(
    std::vector<std::unique_ptr<PlayerCharacter>> players,
    std::unique_ptr<Enemy> enemy, std::vector<const Glyph*> glyphs,
    std::uint32_t seed = 5) {
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(std::move(enemy));
  std::unique_ptr<Battle> battle(
      new Battle(std::move(players), std::move(enemies), seed));
  battle->EnableCopybook(std::move(glyphs));
  battle->Start();
  return battle;
}

std::unique_ptr<Battle> SoloGlyphBattle(
    std::unique_ptr<PlayerCharacter> hero, std::vector<const Glyph*> glyphs,
    std::unique_ptr<Enemy> enemy = nullptr) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(hero));
  return GlyphBattle(std::move(players),
                     enemy != nullptr ? std::move(enemy) : Dummy(60),
                     std::move(glyphs));
}

std::unique_ptr<Battle> CoopGlyphBattle(
    std::unique_ptr<PlayerCharacter> host,
    std::unique_ptr<PlayerCharacter> guest, std::vector<const Glyph*> glyphs,
    std::unique_ptr<Enemy> enemy = nullptr) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(host));
  players.push_back(std::move(guest));
  return GlyphBattle(std::move(players),
                     enemy != nullptr ? std::move(enemy) : Dummy(60),
                     std::move(glyphs));
}

// 最后一条某种事件；没有时返回一条空事件。
BattleEvent LastEvent(const Battle& battle, EventType type) {
  BattleEvent found;
  for (const BattleEvent& event : battle.log().events()) {
    if (event.type == type) {
      found = event;
    }
  }
  return found;
}

bool HasShu(const Glyph& glyph) {
  for (const Stroke stroke : glyph.strokes()) {
    if (stroke == kShu) {
      return true;
    }
  }
  return false;
}

// ---- 字的定义 ----

TEST(Glyph_RejectsEmptyOrBlankStrokes) {
  EXPECT_THROW(MakeGlyph("空", {}, GlyphScope::kEachPlayer,
                         std::unique_ptr<Effect>(new BlockEffect(1))),
               std::invalid_argument);
  EXPECT_THROW(MakeGlyph("缺", {kHeng, Stroke::kNone}, GlyphScope::kEachPlayer,
                         std::unique_ptr<Effect>(new BlockEffect(1))),
               std::invalid_argument);
}

TEST(Glyph_DescribesStrokesAndEffect) {
  EXPECT_EQ(Tu().StrokeText(), std::string("横 竖 横"));
  EXPECT_EQ(Tu().Description(), std::string("获得 9 点护盾"));
  EXPECT_EQ(Ren().Description(), std::string("对所有敌人造成 5 点伤害"));
}

TEST(Glyphs_TwelveDefinedHalfNeedNoShu) {
  const auto& glyphs = AllGlyphs();
  EXPECT_EQ(glyphs.size(), 12u);
  std::set<std::string> ids;
  std::set<std::string> names;
  int without_shu = 0;
  for (const auto& glyph : glyphs) {
    ids.insert(glyph->id());
    names.insert(glyph->name());
    EXPECT_TRUE(glyph->strokes().size() >= 2u);
    EXPECT_TRUE(glyph->strokes().size() <= 5u);
    EXPECT_FALSE(glyph->Description().empty());
    without_shu += HasShu(*glyph) ? 0 : 1;
  }
  EXPECT_EQ(ids.size(), 12u);
  EXPECT_EQ(names.size(), 12u);
  // 初始牌组没有「竖」，所以必须有足够多不用竖的字。
  EXPECT_EQ(without_shu, 6);
  EXPECT_EQ(AllGlyphPointers().size(), 12u);
}

TEST(Glyphs_DescriptionsMatchDesignDocument) {
  std::map<std::string, std::string> text;
  for (const auto& glyph : AllGlyphs()) {
    text[glyph->name()] = glyph->StrokeText() + "｜" + glyph->Description();
  }
  EXPECT_EQ(text["人"], std::string("撇 捺｜抽 1 张牌"));
  EXPECT_EQ(text["大"], std::string("横 撇 捺｜对所有敌人造成 5 点伤害"));
  EXPECT_EQ(text["之"], std::string("点 横 捺｜对所有敌人施加 3 层中毒"));
  EXPECT_EQ(text["文"], std::string("点 横 撇 捺｜抽 2 张牌"));
  EXPECT_EQ(text["火"], std::string("点 撇 撇 捺｜对所有敌人造成 9 点伤害"));
  EXPECT_EQ(text["太"], std::string("横 撇 捺 点｜获得 1 点能量，抽 1 张牌"));
  EXPECT_EQ(text["十"], std::string("横 竖｜获得 5 点护盾"));
  EXPECT_EQ(text["下"], std::string("横 竖 点｜对所有敌人施加 1 层晕墨"));
  EXPECT_EQ(text["土"], std::string("横 竖 横｜获得 9 点护盾"));
  EXPECT_EQ(text["木"], std::string("横 竖 撇 捺｜获得 6 点护盾，抽 1 张牌"));
  EXPECT_EQ(text["王"], std::string("横 横 竖 横｜对所有敌人施加 2 层纸裂"));
  EXPECT_EQ(text["永"], std::string("点 横 竖 撇 捺｜获得 2 层蓄力"));
}

// ---- 字帖（不经过战斗） ----

TEST(Copybook_RejectsNullGlyph) {
  EXPECT_THROW(Copybook({&Shi(), nullptr}, 1), std::invalid_argument);
}

TEST(Copybook_OnlyPicksGlyphsTheDeckCanWrite) {
  for (std::uint32_t seed = 1; seed <= 200; ++seed) {
    Copybook book(AllGlyphPointers(), seed);
    book.Begin(kNoShu);
    EXPECT_TRUE(book.current() != nullptr);
    EXPECT_TRUE(book.next() != nullptr);
    EXPECT_FALSE(HasShu(*book.current()));
    EXPECT_FALSE(HasShu(*book.next()));
    EXPECT_TRUE(book.current() != book.next());
    // 一路翻下去也不会翻到写不出来的字，相邻两个字也不重复。
    for (int page = 0; page < 10; ++page) {
      const Glyph* expected = book.next();
      book.TurnPage(kNoShu);
      EXPECT_TRUE(book.current() == expected);
      EXPECT_FALSE(HasShu(*book.next()));
      EXPECT_TRUE(book.current() != book.next());
    }
  }
}

TEST(Copybook_EveryGlyphAppearsOnceAllStrokesAreAvailable) {
  std::set<std::string> seen;
  for (std::uint32_t seed = 1; seed <= 200; ++seed) {
    Copybook book(AllGlyphPointers(), seed);
    book.Begin(kAllStrokes);
    seen.insert(book.current()->id());
    seen.insert(book.next()->id());
  }
  EXPECT_EQ(seen.size(), 12u);
}

TEST(Copybook_GlyphNeedsAsManyCardsAsItRepeatsAStroke) {
  // 「土」是横竖横：只有一张带横的牌时写不出来，有两张才行。
  Copybook one_heng({&Tu()}, 1);
  one_heng.Begin({{kHeng, 1}, {kShu, 1}});
  EXPECT_TRUE(one_heng.current() == nullptr);
  Copybook two_heng({&Tu()}, 1);
  two_heng.Begin({{kHeng, 2}, {kShu, 1}});
  EXPECT_TRUE(two_heng.current() == &Tu());
  // 张数写成 0 和没有这种笔画是一回事。
  Copybook zero({&Shi()}, 1);
  zero.Begin({{kHeng, 3}, {kShu, 0}});
  EXPECT_TRUE(zero.current() == nullptr);
}

TEST(Copybook_EmptyWhenNothingCanBeWritten) {
  Copybook book(AllGlyphPointers(), 1);
  book.Begin({{kHeng, 1}});  // 只有一张横：十二个字都写不出来
  EXPECT_TRUE(book.current() == nullptr);
  EXPECT_TRUE(book.next() == nullptr);
  EXPECT_TRUE(book.NextStroke() == Stroke::kNone);
  EXPECT_TRUE(book.Write(kHeng) == Copybook::WriteResult::kNoMatch);
  EXPECT_TRUE(book.WriteNext() == Copybook::WriteResult::kNoMatch);
  EXPECT_FALSE(book.OnTurnStart({{kHeng, 1}}));
  EXPECT_FALSE(book.OnTurnStart({{kHeng, 1}}));
  EXPECT_EQ(book.completed_count(), 0);
}

TEST(Copybook_WrongStrokeChangesNothing) {
  Copybook book({&Tu()}, 1);
  book.Begin(kAllStrokes);
  EXPECT_TRUE(book.NextStroke() == kHeng);
  EXPECT_TRUE(book.Write(kShu) == Copybook::WriteResult::kNoMatch);
  EXPECT_TRUE(book.Write(Stroke::kNone) == Copybook::WriteResult::kNoMatch);
  EXPECT_EQ(book.progress(), 0);
  EXPECT_TRUE(book.Write(kHeng) == Copybook::WriteResult::kAdvanced);
  EXPECT_EQ(book.progress(), 1);
  // 写错不清进度。
  EXPECT_TRUE(book.Write(kHeng) == Copybook::WriteResult::kNoMatch);
  EXPECT_TRUE(book.Write(kPie) == Copybook::WriteResult::kNoMatch);
  EXPECT_EQ(book.progress(), 1);
  EXPECT_TRUE(book.NextStroke() == kShu);
}

TEST(Copybook_LastStrokeCompletesAndTurnPageMovesOn) {
  Copybook book({&Shi(), &Tu()}, 3);
  book.Begin(kAllStrokes);
  const Glyph* first = book.current();
  const Glyph* second = book.next();
  EXPECT_TRUE(first != second);
  EXPECT_TRUE(book.Write(kHeng) == Copybook::WriteResult::kAdvanced);
  if (first == &Tu()) {
    EXPECT_TRUE(book.Write(kShu) == Copybook::WriteResult::kAdvanced);
    EXPECT_TRUE(book.Write(kHeng) == Copybook::WriteResult::kCompleted);
  } else {
    EXPECT_TRUE(book.Write(kShu) == Copybook::WriteResult::kCompleted);
  }
  EXPECT_EQ(book.completed_count(), 1);
  book.TurnPage(kAllStrokes);
  EXPECT_TRUE(book.current() == second);
  EXPECT_TRUE(book.next() == first);  // 只有两个字，只能轮着来
  EXPECT_EQ(book.progress(), 0);
  EXPECT_EQ(book.completed_count(), 1);
}

TEST(Copybook_SingleGlyphPoolRepeatsIt) {
  Copybook book({&Shi()}, 1);
  book.Begin(kAllStrokes);
  EXPECT_TRUE(book.current() == &Shi());
  EXPECT_TRUE(book.next() == &Shi());
  book.TurnPage(kAllStrokes);
  EXPECT_TRUE(book.current() == &Shi());
}

TEST(Copybook_WriteNextIgnoresTheStroke) {
  Copybook book({&Shi()}, 1);
  book.Begin(kAllStrokes);
  EXPECT_TRUE(book.WriteNext() == Copybook::WriteResult::kAdvanced);
  EXPECT_TRUE(book.WriteNext() == Copybook::WriteResult::kCompleted);
  EXPECT_EQ(book.completed_count(), 1);
}

TEST(Copybook_NextGlyphIsRepickedWhenItBecomesUnwritable) {
  // 「人」不用竖，「十」要用。带竖的牌用掉之后，轮到「十」时应该跳过它。
  for (std::uint32_t seed = 1; seed <= 20; ++seed) {
    Copybook book({&Shi(), &Ren()}, seed);
    book.Begin(kAllStrokes);
    book.TurnPage(kNoShu);
    EXPECT_TRUE(book.current() == &Ren());
    EXPECT_TRUE(book.next() == &Ren());
  }
}

TEST(Copybook_IdleForTwoTurnsSkipsTheGlyph) {
  Copybook book({&Shi(), &Tu()}, 3);
  book.Begin(kAllStrokes);
  const Glyph* first = book.current();
  const Glyph* second = book.next();
  // 第 1 回合写了一笔，第 2、3 回合没写。
  EXPECT_TRUE(book.Write(kHeng) == Copybook::WriteResult::kAdvanced);
  EXPECT_FALSE(book.OnTurnStart(kAllStrokes));  // 第 2 回合开始：上回合写了
  EXPECT_FALSE(book.OnTurnStart(kAllStrokes));  // 第 3 回合开始：空了 1 回合
  EXPECT_TRUE(book.current() == first);
  EXPECT_EQ(book.progress(), 1);               // 进度跨回合保留
  EXPECT_TRUE(book.OnTurnStart(kAllStrokes));  // 第 4 回合开始：空了 2 回合
  EXPECT_TRUE(book.current() == second);
  EXPECT_EQ(book.progress(), 0);
  EXPECT_EQ(book.completed_count(), 0);  // 搁笔不算写完
  // 换字之后重新计数。
  EXPECT_FALSE(book.OnTurnStart(kAllStrokes));
  EXPECT_TRUE(book.OnTurnStart(kAllStrokes));
  EXPECT_TRUE(book.current() == first);
}

TEST(Copybook_WritingResetsTheIdleCount) {
  Copybook book({&Tu()}, 1);
  book.Begin(kAllStrokes);
  EXPECT_FALSE(book.OnTurnStart(kAllStrokes));  // 空 1 回合
  EXPECT_TRUE(book.Write(kHeng) == Copybook::WriteResult::kAdvanced);
  EXPECT_FALSE(book.OnTurnStart(kAllStrokes));  // 写了，清零
  EXPECT_FALSE(book.OnTurnStart(kAllStrokes));  // 空 1 回合
  EXPECT_EQ(book.progress(), 1);
  EXPECT_TRUE(book.OnTurnStart(kAllStrokes));  // 空 2 回合
  EXPECT_EQ(book.progress(), 0);
}

TEST(Copybook_SameSeedSameSequence) {
  Copybook first(AllGlyphPointers(), 77);
  Copybook second(AllGlyphPointers(), 77);
  Copybook other(AllGlyphPointers(), 78);
  first.Begin(kAllStrokes);
  second.Begin(kAllStrokes);
  other.Begin(kAllStrokes);
  std::string a;
  std::string b;
  std::string c;
  for (int page = 0; page < 12; ++page) {
    a += first.current()->id() + ",";
    b += second.current()->id() + ",";
    c += other.current()->id() + ",";
    first.TurnPage(kAllStrokes);
    second.TurnPage(kAllStrokes);
    other.TurnPage(kAllStrokes);
  }
  EXPECT_EQ(a, b);
  EXPECT_TRUE(a != c);
}

// ---- 战斗里写字 ----

TEST(Battle_NoCopybookUnlessEnabled) {
  auto battle = SoloBattle(Writer({"heng", "shu"}), Dummy(60));
  EXPECT_FALSE(battle->Snapshot().copybook.active);
  EXPECT_EQ(Play(*battle, "heng"), RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "shu"), RejectReason::kNone);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphStroke), 0);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphChanged), 0);
  EXPECT_EQ(battle->Snapshot().players[0].block, 0);
}

TEST(Battle_EnableCopybookMustComeBeforeStart) {
  auto battle = SoloBattle(Writer({"heng", "shu"}), Dummy(60));
  EXPECT_THROW(battle->EnableCopybook({&Shi()}), std::logic_error);
}

TEST(Battle_SnapshotShowsTheCopybookAndCardStrokes) {
  auto battle = SoloGlyphBattle(Writer({"heng", "heng", "shu", "blank"}),
                                {&Tu(), &Shi()});
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_TRUE(s.copybook.active);
  EXPECT_EQ(s.copybook.progress, 0);
  EXPECT_EQ(s.copybook.completed_count, 0);
  EXPECT_TRUE(s.copybook.current.name != s.copybook.next.name);
  const Glyph& current = s.copybook.current.name == "土" ? Tu() : Shi();
  EXPECT_TRUE(s.copybook.current.strokes == current.strokes());
  // 单人时效果照原样写，不加「两人各自」。
  EXPECT_EQ(s.copybook.current.effect, current.Description());
  for (const CardSnapshot& card : s.players[0].hand) {
    EXPECT_TRUE(card.stroke == FindCard(card.id)->stroke());
  }
  EXPECT_TRUE(s.players[0]
                  .hand[static_cast<std::size_t>(HandIndex(*battle, "blank"))]
                  .stroke == Stroke::kNone);
  // 开场记一条「字帖换字」，写着第一个字。
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphChanged), 1);
  EXPECT_EQ(LastEvent(*battle, EventType::kGlyphChanged).detail,
            s.copybook.current.name);
  EXPECT_EQ(LastEvent(*battle, EventType::kGlyphChanged).value, 0);
}

TEST(Battle_CopybookStaysEmptyWhenTheDeckHasNoStrokes) {
  auto battle = SoloGlyphBattle(Writer({"blank", "heng"}), {&Shi()});
  EXPECT_FALSE(battle->Snapshot().copybook.active);
  EXPECT_EQ(Play(*battle, "heng"), RejectReason::kNone);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphStroke), 0);
  EndTurn(*battle);
  EndTurn(*battle);
  EndTurn(*battle);
  EXPECT_FALSE(battle->Snapshot().copybook.active);
}

TEST(Battle_StrokesInOrderCompleteTheGlyph) {
  auto battle =
      SoloGlyphBattle(Writer({"pie", "shu", "heng", "shu"}), {&Shi()});
  // 撇不是「十」的笔画，竖还没轮到：都不算。
  EXPECT_EQ(Play(*battle, "pie"), RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "shu"), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().copybook.progress, 0);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphStroke), 0);

  EXPECT_EQ(Play(*battle, "heng"), RejectReason::kNone);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.copybook.progress, 1);
  EXPECT_EQ(s.players[0].block, 0);
  EXPECT_EQ(LastEvent(*battle, EventType::kGlyphStroke).detail,
            std::string("横，「十」1/2"));
  EXPECT_EQ(LastEvent(*battle, EventType::kGlyphStroke).value, 1);

  EXPECT_EQ(Play(*battle, "shu"), RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].block, 5);
  EXPECT_EQ(s.copybook.progress, 0);  // 已经翻到下一个字
  EXPECT_EQ(s.copybook.completed_count, 1);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphStroke), 2);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphCompleted), 1);
  EXPECT_EQ(LastEvent(*battle, EventType::kGlyphCompleted).detail,
            std::string("十"));
  EXPECT_EQ(LastEvent(*battle, EventType::kGlyphCompleted).source,
            std::string("写字的人"));
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphChanged), 2);
}

TEST(Battle_EventsComeInTheOrderTheyHappen) {
  auto battle = SoloGlyphBattle(Writer({"heng", "shu"}), {&Shi()});
  Play(*battle, "heng");
  Play(*battle, "shu");
  // 出牌 → 写下一笔 → 写完 → 字的效果 → 字帖换字。
  std::vector<EventType> order;
  bool after_last_card = false;
  int cards_seen = 0;
  for (const BattleEvent& event : battle->log().events()) {
    if (event.type == EventType::kCardPlayed) {
      after_last_card = ++cards_seen == 2;
      continue;
    }
    if (after_last_card && event.type != EventType::kCardsDrawn) {
      order.push_back(event.type);
    }
  }
  const std::vector<EventType> expected = {
      EventType::kGlyphStroke, EventType::kGlyphCompleted,
      EventType::kBlockGained, EventType::kGlyphChanged};
  EXPECT_TRUE(order == expected);
}

TEST(Battle_ProgressCarriesOverToTheNextTurn) {
  auto battle = SoloGlyphBattle(Writer({"heng", "shu"}), {&Shi()});
  Play(*battle, "heng");
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().copybook.progress, 1);
  EXPECT_EQ(Play(*battle, "shu"), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().copybook.completed_count, 1);
  // 护盾是第 2 回合拿到的。
  EXPECT_EQ(battle->Snapshot().players[0].block, 5);
}

TEST(Battle_IdleTurnsSkipTheGlyph) {
  auto battle = SoloGlyphBattle(Writer({"heng", "heng", "shu", "blank"}),
                                {&Tu(), &Shi()});
  const std::string first = battle->Snapshot().copybook.current.name;
  const std::string second = battle->Snapshot().copybook.next.name;
  Play(*battle, "heng");  // 第 1 回合写了一笔
  EndTurn(*battle);       // 第 2 回合不写
  EndTurn(*battle);       // 第 3 回合不写
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.turn_number, 3);
  EXPECT_EQ(s.copybook.current.name, first);
  EXPECT_EQ(s.copybook.progress, 1);
  EndTurn(*battle);  // 第 4 回合开始：空了两个回合，换字
  s = battle->Snapshot();
  EXPECT_EQ(s.turn_number, 4);
  EXPECT_EQ(s.copybook.current.name, second);
  EXPECT_EQ(s.copybook.progress, 0);
  EXPECT_EQ(s.copybook.completed_count, 0);
  const BattleEvent changed = LastEvent(*battle, EventType::kGlyphChanged);
  EXPECT_EQ(changed.value, 1);
  EXPECT_EQ(changed.detail, second);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphCompleted), 0);
  EXPECT_EQ(s.players[0].block, 0);  // 搁笔没有奖励
}

TEST(Battle_ExhaustedStrokeNoLongerCounts) {
  // 唯一带竖的牌是消耗牌：写完「十」之后竖没了，只能再写「人」。
  auto battle = SoloGlyphBattle(Writer({"heng", "shu_once", "pie", "na"}),
                                {&Shi(), &Ren()});
  BattleSnapshot s = battle->Snapshot();
  if (s.copybook.current.name == "人") {
    Play(*battle, "pie");
    Play(*battle, "na");
    EXPECT_EQ(battle->Snapshot().copybook.current.name, std::string("十"));
  }
  Play(*battle, "heng");
  Play(*battle, "shu_once");
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].exhaust_pile_size, 1);
  EXPECT_EQ(s.copybook.current.name, std::string("人"));
  EXPECT_EQ(s.copybook.next.name, std::string("人"));
}

TEST(Battle_WriterScopeHitsEnemiesOnceInTheWritersName) {
  auto battle = CoopGlyphBattle(Writer({"pie"}, "房主"), Writer({"na"}, "客机"),
                                {&Ren()});
  EXPECT_EQ(Play(*battle, "pie", kNoTarget, 0), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 60);
  EXPECT_EQ(Play(*battle, "na", kNoTarget, 1), RejectReason::kNone);
  // 只结算一次，不是每人一次。
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 55);
  EXPECT_EQ(CountEvents(*battle, EventType::kDamage), 1);
  EXPECT_EQ(LastEvent(*battle, EventType::kDamage).source, std::string("客机"));
  EXPECT_EQ(LastEvent(*battle, EventType::kGlyphCompleted).source,
            std::string("客机"));
  // 这种效果不加「两人各自」。
  EXPECT_EQ(battle->Snapshot().copybook.current.effect, Ren().Description());
}

TEST(Battle_EachPlayerScopeGivesBothPlayersTheEffect) {
  auto battle = CoopGlyphBattle(Writer({"heng"}, "房主"),
                                Writer({"shu"}, "客机"), {&Shi()});
  EXPECT_EQ(battle->Snapshot().copybook.current.effect,
            std::string("两人各自获得 5 点护盾"));
  // 两个人合写：房主写横，客机写竖。
  EXPECT_EQ(Play(*battle, "heng", kNoTarget, 0), RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "shu", kNoTarget, 1), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].block, 5);
  EXPECT_EQ(s.players[1].block, 5);
  EXPECT_EQ(s.copybook.completed_count, 1);
}

TEST(Battle_StrokesOfBothDecksDecideWhichGlyphsAppear) {
  // 房主只有横，客机只有竖：分开都写不出「十」，合起来可以。
  auto battle = CoopGlyphBattle(Writer({"heng"}, "房主"),
                                Writer({"shu"}, "客机"), {&Shi()});
  EXPECT_TRUE(battle->Snapshot().copybook.active);
  auto alone = SoloGlyphBattle(Writer({"heng"}), {&Shi()});
  EXPECT_FALSE(alone->Snapshot().copybook.active);
}

TEST(Battle_FallenPlayerGetsNoGlyphEffect) {
  // 敌人第一回合打死只有 5 点生命的房主。
  auto battle = CoopGlyphBattle(Writer({"blank"}, "房主", 5),
                                Writer({"heng", "shu"}, "客机"), {&Shi()},
                                Dummy(60, AttackIntent(10, 0)));
  EndTurn(*battle, 0);
  EndTurn(*battle, 1);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_FALSE(s.players[0].alive);
  EXPECT_EQ(Play(*battle, "heng", kNoTarget, 1), RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "shu", kNoTarget, 1), RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].block, 0);
  EXPECT_EQ(s.players[1].block, 5);
  EXPECT_EQ(CountEvents(*battle, EventType::kBlockGained), 1);
}

TEST(Battle_GlyphEffectCanWinTheBattle) {
  auto battle = SoloGlyphBattle(
      Writer({"pie", "na"}, "写字的人", 50, {VermilionBrush::kId}), {&Ren()},
      Dummy(5));
  Play(*battle, "pie");
  Play(*battle, "na");
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_TRUE(s.phase == BattlePhase::kVictory);
  EXPECT_EQ(s.enemies[0].hp, 0);
  // 敌人已经全倒，朱笔没有目标，不触发。
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 0);
  EXPECT_EQ(CountEvents(*battle, EventType::kBattleEnd), 1);
}

TEST(Battle_CardThatKillsTheLastEnemyDoesNotWrite) {
  auto battle = SoloGlyphBattle(Writer({"heng_kill", "shu"}), {&Shi()});
  EXPECT_EQ(Play(*battle, "heng_kill", 0), RejectReason::kNone);
  EXPECT_TRUE(battle->Snapshot().phase == BattlePhase::kVictory);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphStroke), 0);
  EXPECT_EQ(battle->Snapshot().copybook.progress, 0);
}

TEST(Battle_SameSeedGivesTheSameCopybook) {
  const std::vector<PlayerSetup> players = {PlayerSetup{"inkguard", {}, {}}};
  std::set<std::string> first_glyphs;
  for (std::uint32_t seed = 1; seed <= 60; ++seed) {
    auto first = Content().CreateBattle(players, {"paper_wraith"}, seed);
    auto second = Content().CreateBattle(players, {"paper_wraith"}, seed);
    first->Start();
    second->Start();
    const BattleSnapshot a = first->Snapshot();
    const BattleSnapshot b = second->Snapshot();
    EXPECT_TRUE(a.copybook.active);
    EXPECT_EQ(a.copybook.current.name, b.copybook.current.name);
    EXPECT_EQ(a.copybook.next.name, b.copybook.next.name);
    first_glyphs.insert(a.copybook.current.name);
    // 初始牌组没有带竖的牌，所以不会出现要用竖的字。
    for (const Stroke stroke : a.copybook.current.strokes) {
      EXPECT_TRUE(stroke != kShu);
    }
    for (const Stroke stroke : a.copybook.next.strokes) {
      EXPECT_TRUE(stroke != kShu);
    }
  }
  EXPECT_EQ(first_glyphs.size(), 6u);  // 不同的种子，六个字都当过第一个
}

// ---- 配套的牌和遗物 ----

TEST(Card_TraceCopyWritesWhateverStrokeIsNext) {
  const Card& card = Content().cards().Get("trace_copy");
  EXPECT_EQ(card.name(), std::string("描红"));
  EXPECT_EQ(card.Description(), std::string("写下字帖的下一笔，抽 1 张牌"));
  EXPECT_EQ(card.cost(), 1);
  EXPECT_EQ(Content().cards().Get("trace_copy+").cost(), 0);
  EXPECT_TRUE(card.stroke() == Stroke::kNone);

  auto battle = SoloGlyphBattle(
      Writer({"trace_copy", "trace_copy", "heng", "shu"}), {&Shi()});
  EXPECT_EQ(Play(*battle, "trace_copy"), RejectReason::kNone);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.copybook.progress, 1);
  EXPECT_EQ(s.players[0].energy, 2);
  EXPECT_EQ(LastEvent(*battle, EventType::kGlyphStroke).detail,
            std::string("横，「十」1/2"));
  EXPECT_EQ(Play(*battle, "trace_copy"), RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.copybook.completed_count, 1);
  EXPECT_EQ(s.players[0].block, 5);
  // 自己不带笔画，所以一张牌只写一笔。
  EXPECT_EQ(s.copybook.progress, 0);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphStroke), 2);
}

TEST(Card_TraceCopyDoesNothingWithoutACopybook) {
  auto battle = SoloBattle(Writer({"trace_copy", "heng"}), Dummy(60));
  EXPECT_EQ(Play(*battle, "trace_copy"), RejectReason::kNone);
  EXPECT_EQ(CountEvents(*battle, EventType::kGlyphStroke), 0);
  EXPECT_EQ(battle->Snapshot().players[0].energy, 2);
}

TEST(Relic_RubbingCopyGivesBlockForEachGlyph) {
  auto relic = Content().CreateRelic(RubbingCopy::kId);
  EXPECT_EQ(relic->name(), std::string("拓本"));
  EXPECT_EQ(relic->description(), std::string("写完一个字：获得 4 点护盾"));

  auto battle = SoloGlyphBattle(Writer({"heng", "shu", "heng", "shu"},
                                       "写字的人", 50, {RubbingCopy::kId}),
                                {&Shi()});
  Play(*battle, "heng");
  EXPECT_EQ(battle->Snapshot().players[0].block, 0);
  Play(*battle, "shu");
  EXPECT_EQ(battle->Snapshot().players[0].block, 9);  // 字 5 + 拓本 4
  Play(*battle, "heng");
  Play(*battle, "shu");
  EXPECT_EQ(battle->Snapshot().players[0].block, 18);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 2);
}

TEST(Relic_VermilionBrushHitsAnEnemyForEachGlyph) {
  auto relic = Content().CreateRelic(VermilionBrush::kId);
  EXPECT_EQ(relic->name(), std::string("朱笔"));
  EXPECT_EQ(relic->description(),
            std::string("写完一个字：对随机一个敌人造成 6 点伤害"));

  auto battle = SoloGlyphBattle(
      Writer({"heng", "shu"}, "写字的人", 50, {VermilionBrush::kId}), {&Shi()});
  Play(*battle, "heng");
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 60);
  Play(*battle, "shu");
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 54);
}

TEST(Relic_GlyphRelicsTriggerForWhoeverOwnsThem) {
  // 遗物在房主身上，最后一笔是客机写的：照样触发，护盾给房主。
  auto battle =
      CoopGlyphBattle(Writer({"heng"}, "房主", 50, {RubbingCopy::kId}),
                      Writer({"shu"}, "客机"), {&Shi()});
  Play(*battle, "heng", kNoTarget, 0);
  Play(*battle, "shu", kNoTarget, 1);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].block, 9);
  EXPECT_EQ(s.players[1].block, 5);
  EXPECT_EQ(LastEvent(*battle, EventType::kRelicTriggered).source,
            std::string("房主"));
}

TEST(Relic_GlyphRelicsAreInTheAdventurePool) {
  EXPECT_TRUE(Content().CreateRelic(RubbingCopy::kId) != nullptr);
  EXPECT_TRUE(Content().CreateRelic(VermilionBrush::kId) != nullptr);
}

// ---- 正式内容里的笔画 ----

TEST(Cards_EveryRealCardCarriesAStroke) {
  std::map<Stroke, int> kinds;
  std::set<std::string> counted;
  for (const std::string& character_id : Content().character_ids()) {
    const auto character = Content().CreateCharacter(character_id);
    Ids ids = character->StarterDeckIds();
    const Ids rewards = character->RewardPoolIds();
    ids.insert(ids.end(), rewards.begin(), rewards.end());
    for (const std::string& id :
         std::set<std::string>(ids.begin(), ids.end())) {
      const Card& card = Content().cards().Get(id);
      EXPECT_TRUE(card.stroke() != Stroke::kNone);
      // 精修不改笔画。
      EXPECT_TRUE(Content().cards().Get(card.upgrade_id()).stroke() ==
                  card.stroke());
      if (counted.insert(id).second) ++kinds[card.stroke()];
    }
  }
  for (const std::string& id : NeutralRewardCardIds()) {
    const Card& card = Content().cards().Get(id);
    EXPECT_TRUE(Content().cards().Get(card.upgrade_id()).stroke() ==
                card.stroke());
    if (id == "trace_copy") {
      EXPECT_TRUE(card.stroke() == Stroke::kNone);
    } else {
      EXPECT_TRUE(card.stroke() != Stroke::kNone);
      ++kinds[card.stroke()];
    }
  }
  // 废牌没有笔画。
  EXPECT_TRUE(Content().cards().Get(kBlotPageId).stroke() == Stroke::kNone);
  EXPECT_TRUE(Content().cards().Get(kInkStainId).stroke() == Stroke::kNone);
  // 71 种带笔画的牌，五种笔画都有，分布大致均匀。
  int total = 0;
  for (const Stroke stroke : {kHeng, kShu, kPie, kNa, kDian}) {
    EXPECT_TRUE(kinds[stroke] >= 14);
    EXPECT_TRUE(kinds[stroke] <= 15);
    total += kinds[stroke];
  }
  EXPECT_EQ(total, 71);
}

TEST(Cards_StarterDecksHaveFourStrokesAndNoShu) {
  for (const std::string& character_id : Content().character_ids()) {
    const auto character = Content().CreateCharacter(character_id);
    std::set<Stroke> strokes;
    for (const std::string& id : character->StarterDeckIds()) {
      strokes.insert(Content().cards().Get(id).stroke());
    }
    EXPECT_TRUE(strokes == std::set<Stroke>({kHeng, kPie, kNa, kDian}));
    // 奖励牌里有带竖的牌，拿到之后才能写要用竖的字。
    int shu_cards = 0;
    for (const std::string& id : character->RewardPoolIds()) {
      shu_cards += Content().cards().Get(id).stroke() == kShu ? 1 : 0;
    }
    EXPECT_TRUE(shu_cards >= 3);
  }
}

}  // namespace

namespace {
TEST(Signature_TeammateCompletesTwoGlyphsAndTriggersThreeRelics) {
  auto carver = Content().CreateCharacter("seal_carver");
  carver->SetDeck(Content().cards().Resolve(Ids(10, "needle")));
  carver->AddRelic(Content().CreateRelic(WhiteJadeSeal::kId));
  carver->AddRelic(Content().CreateRelic(RedSealPaste::kId));
  carver->AddRelic(Content().CreateRelic(SealCase::kId));
  auto battle = CoopGlyphBattle(Writer({"pie", "na", "pie", "na"}),
                                std::move(carver), {&Ren()});
  for (int i = 1; i <= 2; ++i) {
    Play(*battle, "pie");
    Play(*battle, "na");
    const auto state = battle->Snapshot();
    EXPECT_EQ(state.players[1].energy, 4);
    EXPECT_EQ(state.enemies[0].hp, i == 1 ? 55 : 47);
  }
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 3);
  EndTurn(*battle, 0);
  EndTurn(*battle, 1);
  EXPECT_EQ(battle->Snapshot().players[1].hand.size(), 6u);
}

TEST(SealCarver_GainsBlockOnEveryGlyphAndDrawsOnTheSecond) {
  auto carver = Content().CreateCharacter("seal_carver");
  carver->SetDeck(Content().cards().Resolve(Ids(7, "needle")));
  auto battle = CoopGlyphBattle(Writer({"pie", "na", "pie", "na"}),
                                std::move(carver), {&Ren()});
  EXPECT_EQ(battle->Snapshot().players[1].max_hp, 72);
  for (int i = 1; i <= 2; ++i) {
    EXPECT_EQ(Play(*battle, "pie"), RejectReason::kNone);
    EXPECT_EQ(Play(*battle, "na"), RejectReason::kNone);
    const auto state = battle->Snapshot();
    EXPECT_EQ(state.copybook.completed_count, i);
    EXPECT_EQ(state.players[0].block, 0);
    EXPECT_EQ(state.players[1].block, 4 * i);
    EXPECT_EQ(state.players[1].hand.size(), i == 1 ? 5u : 6u);
  }
}

TEST(SealCarver_TeammateBreaksSealAndAwardsBlock) {
  auto battle = Content().CreateBattle({PlayerSetup{"inkguard", Ids(10, "trace_copy+"), {}},
                                        PlayerSetup{"seal_carver", {}, {}}},
                                       {"slip_master"}, 38);
  battle->Start();
  for (int i = 0; i < 6 && battle->Snapshot().copybook.completed_count == 0; ++i)
    battle->Execute(Command::PlayCard(0, 0));
  EXPECT_EQ(battle->Snapshot().copybook.completed_count, 1);
  EXPECT_EQ(battle->Snapshot().players[1].block, 4);
  battle->Execute(Command::EndTurn(0));
  battle->Execute(Command::EndTurn(1));
  EXPECT_EQ(battle->Snapshot().enemies[0].strength, 0);
}

TEST(SlipMaster_UnbrokenSealGrantsBlockAndStrength) {
  auto battle = Content().CreateBattle({PlayerSetup{"seal_carver", {}, {}}},
                                       {"slip_master"}, 38);
  battle->Start();
  battle->Execute(Command::EndTurn(0));
  EXPECT_EQ(battle->Snapshot().enemies[0].strength, 2);
  EXPECT_EQ(battle->Snapshot().enemies[0].block, 18);
}
}  // namespace
