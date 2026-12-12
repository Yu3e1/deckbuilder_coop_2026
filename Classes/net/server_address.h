// 「在线联机」连的那台服务器的地址。
#ifndef CLASSES_NET_SERVER_ADDRESS_H_
#define CLASSES_NET_SERVER_ADDRESS_H_

#include <string>

namespace deckbuilder {

// 「在线联机」不让玩家填地址，游戏自己知道服务器在哪里：
//   - 默认用写在程序里的这个地址；
//   - 服务器搬了家，不用重新编译：在游戏的资源文件夹里放一个 server.txt，
//     里面写一行新地址，游戏就改连那里（见 ChooseServerAddress）。
// 界面上任何地方都不显示这个地址。
const char* BuiltInServerAddress();

// 换地址用的小文件叫这个名字。
extern const char kServerAddressFileName[];

// 从小文件的内容里取出地址：第一行不是空行、也不是 # 开头的说明的那一行。
// 只接受 IPv4 地址或域名里会出现的字符（字母、数字、点、短横线），最长
// 253 个字符；没有合用的一行时返回空字符串。
std::string ParseServerAddress(const std::string& file_text);

// 最后用哪个地址：file_text 里有合用的就用它，否则用写在程序里的。
// file_text 是小文件的内容，没有这个文件时传空字符串。
std::string ChooseServerAddress(const std::string& file_text);

}  // namespace deckbuilder

#endif  // CLASSES_NET_SERVER_ADDRESS_H_
