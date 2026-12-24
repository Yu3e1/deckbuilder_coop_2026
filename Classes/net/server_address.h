// 「在线联机」连的那台服务器的地址。
#ifndef CLASSES_NET_SERVER_ADDRESS_H_
#define CLASSES_NET_SERVER_ADDRESS_H_

#include <string>
#include <vector>

namespace deckbuilder {

// 默认地址可由 Resources/server.txt 指定，也可在本次联机时手动更换。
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

// 手输地址只接受十进制 IPv4。配置文件还允许主机名。
bool IsGameIpv4(const std::string& address);
bool IsServerHost(const std::string& address);

// 去重，常见的局域网地址优先。虚拟组网仍可手动选用。
std::vector<std::string> OrderedLocalAddresses(
    const std::vector<std::string>& addresses);

std::string NetworkVersion();
std::string ProtocolMismatch(int client_protocol);
std::string ConnectionRefusal(const std::string& reason);

}  // namespace deckbuilder

#endif  // CLASSES_NET_SERVER_ADDRESS_H_
