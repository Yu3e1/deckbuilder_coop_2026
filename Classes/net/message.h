// 联机消息：几台电脑之间传输的全部内容。
#ifndef CLASSES_NET_MESSAGE_H_
#define CLASSES_NET_MESSAGE_H_

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "adventure/adventure_run.h"
#include "adventure/coop_adventure.h"
#include "core/battle/battle_event.h"
#include "core/battle/battle_snapshot.h"
#include "core/battle/command.h"
#include "core/common/types.h"

namespace deckbuilder {

// 两边版本不同就拒绝连接，避免新旧程序互相发对方看不懂的消息。
// 版本 2：战斗事件新增「获得能量」，事件类型的编号变了。
// 版本 3：新增晕墨、纸裂、消耗、废牌、召唤：事件类型又多了几种，
// 快照里的卡牌、玩家、敌人和意图都加了字段。
// 版本 4：新增「成字」和「递牌」：命令多了递牌，拒绝原因和事件类型多了
// 几种，卡牌带笔画，玩家带「本回合是否递过牌」，快照带字帖。
// 版本 5：新增独立服务器：加入后主机先发 kWelcome 告诉对方坐哪个位置；
// 房间状态带上选中的对手和一句提示；客机可以发「选对手」和「返回房间」
// （只有连的是独立服务器时才会被采纳）。
// 版本 6：玩家快照带上抽牌堆、弃牌堆、消耗堆里每张牌的 id，界面可以
// 点开牌堆看里面有什么。
// 版本 7：新增一次性道具「墨丸」：命令多了「用墨丸」，拒绝原因和事件类型
// 各多一种，玩家快照带上身上的墨丸。
// 版本 8：多人联机。一个房间从 2 个位置变成 4 个；握手时带上房间号，
// 主机在 kWelcome 里回房间号，进不去时先回一条 kRefused 说明原因再断开；
// 给队友的牌和递牌可以指定给哪一名队友；事件类型多了「玩家离开战斗」。
// 版本 9：握手多一个「只加入」的标记：带着它的连接只进已经开着的房间，
// 房间号对不上就回 kRefused，不会新开一间（在线联机的「加入房间」用）。
// 版本 10：联机冒险。房间里把对手选成「冒险」，开的是一局几个人同走的
// 冒险：主机发 kAdventureStart（种子和每个人的角色）、kAdventureEnter
// （全队进了哪个节点）、kAdventureState（队伍状态）；客机发 kAdventureVote
// （投票选路）和 kAdventureOp（自己选了哪张奖励牌、买了什么……）。
// 版本 11：临时断线续传、地图存档与第三章。
// 版本 12：新增执灯人、衔月鲤和本回合出牌数。
// 版本 13：双方都需要认识角色专属卡牌和遗物的 id。
// 版本 14：支持在战后预览流派，主机同步本人的奖励候选。
// 版本 15：同步每张递牌的来源、角色援助和接牌者本回合的使用状态。
// 版本 16：同步已锁定的首领阶段和本回合封简的破印状态。
constexpr int kProtocolVersion = 16;
// 一场联机战斗至少要几个人。
constexpr int kMinOnlinePlayers = 2;
// 房间号是这么多位数字。
constexpr int kRoomCodeLength = 4;
constexpr std::uint16_t kDefaultPort = 47000;

enum class MessageType : std::uint8_t {
  kHello = 1,   // 客机 → 主机：加入房间，带协议版本和想进的房间号
  kLobbyState,  // 主机 → 客机：房间里每个位置的最新状态
  kSelectCharacter,  // 客机 → 主机：选择角色
  kSetReady,         // 客机 → 主机：准备 / 取消准备
  kBattleStart,  // 主机 → 客机：战斗开始，带开场事件和首个快照
  kCommand,      // 客机 → 主机：出牌、递牌或结束回合
  kStateUpdate,  // 主机 → 客机：一条命令处理后的新事件和快照
  kCommandRejected,  // 主机 → 客机：你的命令被拒绝及原因
  kWelcome,  // 主机 → 客机：版本检查通过，告诉对方坐几号位、这是不是独立服务器
  kSelectEncounter,  // 客机 → 服务器：选择对手
  kReturnToLobby,    // 客机 → 服务器：战斗结束后请求回到房间
  // 主机 → 客机：进不了房间（版本不同、房间满了、里面正在战斗……），
  // 带一句给玩家看的原因，随后连接断开。
  kRefused,
  // 主机 → 客机：一局联机冒险开始了，带种子、难度和每个位置选的角色。
  // 客机用它们建出自己那一局的副本（见 CoopAdventure::MakeMemberRun）。
  kAdventureStart,
  // 主机 → 客机：队伍里每个人现在的状态（生命、在做什么、投了哪条路）。
  kAdventureState,
  kAdventureVote,   // 客机 → 主机：我想走这个节点
  kAdventureEnter,  // 主机 → 客机：投票定了，全队进这个节点
  // 客机 → 主机：我做了一件只影响自己的事（选奖励、休整、奇遇、买东西）。
  kAdventureOp,
  kLink,  // 续传通道的序号、累计确认及消息正文
  kRoomList,  // 仅响应主动查询，普通协议 16 握手不会收到这一类型
};

// 上表里的「主机」指运行战斗规则的一方：房主的游戏，或者独立服务器。

// 房间里的一个位置。房主开的房间里 0 号是房主，其余是客机；独立服务器上
// 每个位置都是连进来的玩家，先到的坐 0 号。在房间里时，有人的位置总是
// 排在前面、中间没有空位（有人离开，后面的人往前挪）。
struct LobbySlot {
  bool connected = false;
  std::string character_id;  // 还没选时为空
  bool ready = false;
};

struct LobbyState {
  std::array<LobbySlot, kMaxPlayers> slots;
  // 选中的对手（GameContent 里一场固定战斗的 id）。
  std::string encounter_id;
  // 主机想让房间里的人看到的一句话，例如「无法开始战斗：……」
  // 「队友断开了连接」。没有时为空。
  std::string notice;

  // 房间里现在有几个人。
  int ConnectedCount() const;
  int ReadyCount() const;  // 只计已经选角并准备的在场玩家。
  // 可以开战了：至少 kMinOnlinePlayers 个人，并且在场的每个人都选了角色、
  // 点了准备。
  bool EveryoneReady() const;
};

// 一条消息。用一个结构体表示全部类型：type 决定哪些字段有意义，
// 其余字段保持默认值，编码时不会写入。
// 服务器只公布主动公开且仍可加入的房间，不发送角色、地址或重连凭据。
struct RoomListing {
  std::string code;
  int players = 0;
  std::string encounter;
};

constexpr char kBrowseRooms[] = "rooms-v1";
constexpr char kCreatePublicRoom[] = "open-v1";
constexpr std::size_t kMaxListings = 64;

struct Message {
  MessageType type = MessageType::kHello;

  std::vector<RoomListing> listings;
  int serial = 0;
  int ack = 0;
  int protocol_version = kProtocolVersion;  // kHello
  // kHello：想进的房间号，空着表示「随便给我开一间」。
  // kWelcome：实际进的房间号；房主开的房间没有房间号，是空的。
  std::string room_code;
  // kHello：只进已经开着的房间。房间号对不上时主机回 kRefused，不新开。
  bool join_only = false;
  LobbyState lobby;                         // kLobbyState
  std::string character_id;                 // kSelectCharacter
  bool ready = false;                       // kSetReady
  Command command;                          // kCommand
  std::vector<BattleEvent> events;          // kBattleStart, kStateUpdate
  BattleSnapshot snapshot;                  // kBattleStart, kStateUpdate
  RejectReason reject_reason = RejectReason::kNone;  // kCommandRejected
  int seat = 0;                                      // kWelcome
  bool dedicated = false;                            // kWelcome
  std::string encounter_id;                          // kSelectEncounter
  std::string text;                                  // kRefused
  std::uint32_t seed = 0;                            // kAdventureStart
  int difficulty = 0;                                // kAdventureStart
  std::vector<std::string> character_ids;            // kAdventureStart
  PartyState party;                                  // kAdventureState
  std::string node_id;  // kAdventureVote, kAdventureEnter
  RunOp op;             // kAdventureOp

  static Message Hello(const std::string& room_code = "",
                       bool join_only = false);
  static Message Lobby(const LobbyState& lobby);
  static Message SelectCharacter(const std::string& character_id);
  static Message SetReady(bool ready);
  static Message BattleStart(std::vector<BattleEvent> events,
                             BattleSnapshot snapshot);
  static Message PlayerCommand(const Command& command);
  static Message StateUpdate(std::vector<BattleEvent> events,
                             BattleSnapshot snapshot);
  static Message CommandRejected(RejectReason reason);
  static Message Welcome(int seat, bool dedicated,
                         const std::string& room_code = "");
  static Message SelectEncounter(const std::string& encounter_id);
  static Message ReturnToLobby();
  static Message Refused(const std::string& text);
  static Message AdventureStart(std::uint32_t seed, int difficulty,
                                std::vector<std::string> character_ids);
  static Message AdventureState(PartyState party);
  static Message AdventureVote(const std::string& node_id);
  static Message AdventureEnter(const std::string& node_id);
  static Message AdventureOp(const RunOp& op);
};

// 房间号合不合规矩：空的，或者正好 kRoomCodeLength 位数字。
bool IsValidRoomCode(const std::string& code);

// 把消息编码成字节（不含长度前缀，分帧见 frame_codec.h）。
std::string EncodeMessage(const Message& message);

// 解码。数据被截断、类型未知、枚举越界或有多余字节时抛出 DecodeError。
Message DecodeMessage(const std::string& payload);

}  // namespace deckbuilder

#endif  // CLASSES_NET_MESSAGE_H_
