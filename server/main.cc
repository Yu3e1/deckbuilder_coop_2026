// 《墨渊》独立服务器：一个不带画面的控制台程序，玩家各自用游戏连上来。
//
// 它只用到 Classes/core（战斗规则）、Classes/adventure（冒险流程）和
// Classes/net（联机），不依赖 Cocos2d-x 引擎，所以可以单独编译，放在任何一台电脑上运行：
//
//   cmake -S server -B build-server
//   cmake --build build-server --config Release
//
// 运行后在「在线联机」输入这台电脑的地址，一人建房，其他人按号加入。
// 一个服务器程序可以同时开很多个房间，每个房间 2 到 4 人，用 4 位数字的
// 房间号区分：几个朋友填同一个房间号就进同一间；不填房间号就新开一间，
// 房间里会显示服务器分配的号码。打完可以回房间再来；一个房间里的人都
// 走了，这个房间自动关掉。
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <exception>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "adventure/coop_adventure.h"
#include "core/content/game_content.h"
#include "net/message.h"
#include "net/online_session.h"
#include "net/server_address.h"
#include "net/checkpoint.h"
#include "net/room_server.h"
#include "net/socket.h"
#include "net/tcp_channel.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

using deckbuilder::GameContent;

// Ctrl+C 时置位，主循环看到后正常退出（连接在析构时关闭）。
std::atomic<bool> g_stop_requested(false);

void OnInterrupt(int /*signal*/) { g_stop_requested = true; }

// 当前时间，形如 14:03:27，写在每行运行记录前面。
std::string TimeText() {
  const std::time_t now = std::time(nullptr);
  char buffer[16] = "";
  // 两个平台各有一个把结果写进调用方缓冲区的版本，名字和参数顺序不同。
  std::tm local = {};
#ifdef _WIN32
  const bool ok = localtime_s(&local, &now) == 0;
#else
  const bool ok = localtime_r(&now, &local) != nullptr;
#endif
  if (ok) {
    std::strftime(buffer, sizeof(buffer), "%H:%M:%S", &local);
  }
  return buffer;
}

void PrintLine(const std::string& line) {
  std::cout << "[" << TimeText() << "] " << line << std::endl;
}

// 可以选的玩法：全部练习战，默认的那一场排在最前面；再加上联机冒险。
std::vector<std::string> EncounterIds(const GameContent& content) {
  std::vector<std::string> ids;
  ids.push_back(deckbuilder::kDefaultCoopEncounterId);
  ids.push_back(deckbuilder::kAdventureEncounterId);
  for (const deckbuilder::Encounter& encounter : content.encounters()) {
    if (encounter.id != deckbuilder::kDefaultCoopEncounterId) {
      ids.push_back(encounter.id);
    }
  }
  return ids;
}

std::unique_ptr<deckbuilder::Battle> CreateBattle(
    const std::vector<std::string>& character_ids,
    const std::string& encounter_id) {
  std::random_device device;
  // 有人选了同一个角色时，名字后面带上位置来区分。
  std::vector<std::string> seat_names;
  for (std::size_t i = 0; i < character_ids.size(); ++i) {
    seat_names.push_back(std::to_string(i + 1) + " 号位");
  }
  return GameContent::Instance().CreateEncounterBattle(
      character_ids, encounter_id, device(), seat_names);
}

// 在回环地址的临时端口上走一遍真实建房、按号加入、选角和开战流程。
// 不占用正式端口，不读取或写入存档。
bool CheckServer(deckbuilder::RoomServer& server, std::uint16_t port) {
  using deckbuilder::OnlineSession;
  using deckbuilder::SessionState;
  using deckbuilder::TcpChannel;
  const std::string host = "127.0.0.1";
  auto first = OnlineSession::CreateGuest(TcpChannel::ConnectWithRetry(host, port));
  std::shared_ptr<OnlineSession> second;
  bool selected = false;
  bool ready = false;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (std::chrono::steady_clock::now() < deadline) {
    server.Update();
    first->Update();
    if (second) second->Update();
    if (!second && first->state() == SessionState::kLobby) {
      if (first->room_code().empty()) return false;
      second = OnlineSession::CreateGuest(TcpChannel::ConnectWithRetry(host, port),
                                          first->room_code(), true);
    }
    if (!selected && second && second->state() == SessionState::kLobby &&
        first->lobby().ConnectedCount() == 2) {
      if (first->room_code() != second->room_code() || second->local_slot() != 1)
        return false;
      first->SelectEncounter("floor1");
      first->SelectCharacter("inkguard");
      second->SelectCharacter("blightscribe");
      selected = true;
    }
    if (ready && first->state() == SessionState::kInBattle &&
        second->state() == SessionState::kInBattle) {
      return server.room_count() == 1 && server.player_count() == 2;
    }
    if (selected && !ready && first->lobby().slots[1].character_id == "blightscribe" &&
        second->lobby().slots[0].character_id == "inkguard") {
      first->SetReady(true);
      second->SetReady(true);
      ready = true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return false;
}

void PrintBanner(const std::string& bind_ip) {
  std::cout << "《墨渊》独立服务器    " << deckbuilder::NetworkVersion() << "\n"
            << "端口 " << deckbuilder::kDefaultPort << "，本机地址：";
  const std::vector<std::string> addresses = bind_ip.empty()
      ? deckbuilder::LocalIpv4Addresses() : std::vector<std::string>{bind_ip};
  if (addresses.empty()) {
    std::cout << "没有找到局域网地址（同一台电脑上可以用 127.0.0.1）";
  }
  for (std::size_t i = 0; i < addresses.size(); ++i) {
    std::cout << (i == 0 ? "" : "、") << addresses[i];
  }
  std::cout << "\n玩家选「在线联机」，使用同一台服务器。自建服可点「更多设置」填写地址。\n"
               "一人创建房间，其他人输入同一地址和四位房间号加入。每间 2 到 4 人。\n"
               "指定存档房由首位玩家填号后点「按号开房」。只在可信网络内使用。\n"
               "127.0.0.1 仅限本机。按 Ctrl+C 关闭服务器。\n"
            << std::endl;
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
  // 源码和输出都是 UTF-8；不设置的话中文在控制台里是乱码。
  SetConsoleOutputCP(CP_UTF8);
#endif
  std::signal(SIGINT, OnInterrupt);
  std::signal(SIGTERM, OnInterrupt);

  std::string bind_ip;
  std::string code;
  const bool check = argc == 2 && std::string(argv[1]) == "--check";
  for (int i = 1; !check && i < argc; i += 2) {
    const std::string option = argv[i];
    const std::string value = i + 1 < argc ? argv[i + 1] : "";
    if (option == "--bind" && bind_ip.empty() && deckbuilder::IsGameIpv4(value)) {
      bind_ip = value;
    } else if (option == "--save-room" && code.empty() &&
               !value.empty() && deckbuilder::IsValidRoomCode(value)) {
      code = value;
    } else {
      std::cerr << "用法：DeckbuilderServer [--bind 本机IPv4] [--save-room 四位房间号] 或 --check\n";
      return 2;
    }
  }
  try {
    const GameContent& content = GameContent::Instance();
    auto listener = std::make_unique<deckbuilder::TcpListener>(
        check ? std::uint16_t{0} : deckbuilder::kDefaultPort, check ? "127.0.0.1" : bind_ip);
    const auto port = listener->port();
    std::random_device device;
    deckbuilder::RoomServer server(std::move(listener), CreateBattle,
                                   EncounterIds(content), device());
    if (check) {
      const bool ok = CheckServer(server, port);
      std::cout << deckbuilder::NetworkVersion()
                << (ok ? "  双人建房、加入和开战检查通过" : "  联机自检失败")
                << std::endl;
      return ok ? 0 : 1;
    }
    server.set_logger(PrintLine);
    if (!code.empty()) {
      server.EnableCheckpoints(code, deckbuilder::CheckpointFile(
          "moyuan-party-" + code + ".sav"));
      PrintLine("已启用全队地图存档，请按原座位顺序进入房间 " + code);
    }

    PrintBanner(bind_ip);
    PrintLine("服务器已启动，等待玩家加入");
    while (!g_stop_requested) {
      server.Update();
      // 所有网络操作都不阻塞，所以每一轮之间歇几毫秒，不占满一个 CPU 核。
      // 对回合制游戏来说这点延迟感觉不到。
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    PrintLine("服务器已关闭");
  } catch (const std::exception& error) {
    // 最常见的原因：端口已经被占用（游戏里开着房间，或者服务器开了两次）。
    std::cerr << "服务器无法运行：" << error.what() << std::endl;
    return 1;
  }
  return 0;
}
