#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <thread>

#include "console.h"
#include "game_server.h"
#include "glory/engine/log.h"
#include "glory/shared/config.h"

namespace {

std::string trim(const std::string& text) {
    const auto begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const auto end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

void print_help() {
    glory::log_info("可用服务器指令：");
    glory::log_info("  help                 显示指令列表");
    glory::log_info("  status               查看运行状态");
    glory::log_info("  players              列出在线玩家");
    glory::log_info("  kick <玩家ID>        踢出指定玩家");
    glory::log_info("  /surroundings fire|none  设置主界面附加特效（全服广播）");
    glory::log_info("  stop / quit / exit   关闭服务器");
}

} // namespace

int main(int argc, char** argv) {
    uint16_t port = glory::config::kDefaultPort;
    int max_clients = glory::config::kMaxClients;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--port" && i + 1 < argc) {
            port = static_cast<uint16_t>(std::atoi(argv[++i]));
        } else if (arg == "--max-clients" && i + 1 < argc) {
            max_clients = std::atoi(argv[++i]);
        }
    }

    glory::log_info("Glory 服务器启动（离线开发模式）");

    glory::GameServer server;
    if (!server.start(port, max_clients)) {
        return 1;
    }

    glory::Console console;
    glory::log_info("控制台已启用，输入 help 查看服务器指令");

    using Clock = std::chrono::steady_clock;
    const auto start_time = Clock::now();
    const double tick_seconds = 1.0 / static_cast<double>(glory::config::kTickRate);
    const auto tick_duration =
        std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(tick_seconds));

    bool running = true;
    auto next_tick = Clock::now();

    while (running) {
        std::string raw_command;
        while (console.poll(raw_command)) {
            std::string line = trim(raw_command);
            if (line.empty()) {
                continue;
            }

            std::string command = line;
            std::string argument;
            const auto space = line.find(' ');
            if (space != std::string::npos) {
                command = line.substr(0, space);
                argument = trim(line.substr(space + 1));
            }
            std::transform(command.begin(), command.end(), command.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            std::transform(argument.begin(), argument.end(), argument.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (!command.empty() && command.front() == '/') {
                command.erase(command.begin());
            }

            if (command == "help" || command == "?") {
                print_help();
            } else if (command == "status") {
                const double uptime =
                    std::chrono::duration<double>(Clock::now() - start_time).count();
                glory::log_info("运行时长 %.0f 秒 | tick %llu | 在线 %zu 人 | 端口 %u",
                                uptime, static_cast<unsigned long long>(server.tick_count()),
                                server.player_count(), static_cast<unsigned>(server.port()));
            } else if (command == "players") {
                server.log_player_list();
            } else if (command == "kick") {
                char* end = nullptr;
                const unsigned long player_id =
                    argument.empty() ? 0 : std::strtoul(argument.c_str(), &end, 10);
                if (argument.empty() || end == argument.c_str() || *end != '\0') {
                    glory::log_warn("用法：kick <玩家ID>");
                } else if (server.kick_player(static_cast<uint32_t>(player_id))) {
                    glory::log_info("已踢出玩家 %lu", player_id);
                } else {
                    glory::log_warn("玩家 %lu 不在线", player_id);
                }
            } else if (command == "surroundings") {
                if (argument == "fire") {
                    server.set_surroundings(glory::net::SurroundingsType::Fire);
                    glory::log_info("主界面附加特效已设为：火焰（已全服广播）");
                } else if (argument == "none") {
                    server.set_surroundings(glory::net::SurroundingsType::None);
                    glory::log_info("主界面附加特效已设为：无（已全服广播）");
                } else {
                    glory::log_warn("用法：/surroundings fire|none");
                }
            } else if (command == "stop" || command == "quit" || command == "exit") {
                glory::log_info("正在关闭服务器……");
                running = false;
            } else {
                glory::log_warn("未知指令：%s，输入 help 查看可用指令", command.c_str());
            }
        }

        if (!running) {
            break;
        }

        server.update(static_cast<float>(tick_seconds));

        next_tick += tick_duration;
        const auto now = Clock::now();
        if (next_tick > now) {
            std::this_thread::sleep_until(next_tick);
        } else {
            // 落后太多时放弃追帧，避免螺旋卡死
            next_tick = now;
        }
    }

    server.stop();
    glory::log_info("服务器已停止");
    return 0;
}
