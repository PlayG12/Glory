#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "glory/engine/net.h"
#include "glory/shared/protocol.h"

namespace glory {

class GameServer {
public:
    bool start(uint16_t port, int max_clients);
    void stop();

    // 由固定步长循环驱动：处理网络事件、推进模拟、按频率广播快照
    void update(float dt);

    uint32_t tick_count() const { return tick_; }
    size_t player_count() const { return players_.size(); }
    uint16_t port() const { return port_; }

    // 控制台指令
    bool kick_player(uint32_t player_id);
    void log_player_list() const;
    void set_surroundings(net::SurroundingsType type);

private:
    struct Player {
        Vec2 position;
        Vec2 move;
        float aim_angle = 0.0f;
        float attack_cooldown = 0.0f;
        float skill_q_cooldown = 0.0f;
        float skill_e_cooldown = 0.0f;
        float skill_r_cooldown = 0.0f;
        uint32_t last_input_seq = 0;

        // 正在进行的横扫攻击：刀锋扫到目标时才结算受击
        bool attack_active = false;
        float attack_elapsed = 0.0f;
        float attack_hit_delay = -1.0f; // 秒；<0 表示本次攻击不会命中
        bool attack_hit_done = false;
    };

    void handle_event(const NetEvent& event);
    void handle_packet(uint32_t peer_id, const uint8_t* data, size_t size);
    void handle_action(uint32_t peer_id, net::Reader& reader);
    void broadcast_snapshot();
    void broadcast_skill_event(const net::SkillEvent& event);
    void broadcast_surroundings();
    Vec2 spawn_position(uint32_t player_id) const;

    NetHost net_;
    std::unordered_map<uint32_t, Player> players_;
    // 地图中心的无限生命靶子
    Vec2 target_position_{config::kWorldWidth * 0.5f, config::kWorldHeight * 0.5f};
    float target_hit_flash_ = 0.0f;
    net::SurroundingsType surroundings_ = net::SurroundingsType::Fire;
    uint32_t tick_ = 0;
    uint16_t port_ = 0;
    float snapshot_accumulator_ = 0.0f;
};

} // namespace glory
