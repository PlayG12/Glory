#include "game_server.h"

#include <cmath>

#include "glory/engine/log.h"
#include "glory/shared/config.h"

namespace glory {
namespace {

// 沿横扫扫过的角度逐步检测刀锋（从角色中心到射程的线段）是否触碰目标判定圆，
// 返回首次触碰的时刻（秒）；返回 <0 表示扫不到
float compute_target_hit_delay(Vec2 player_position, float aim_angle, Vec2 target_position) {
    constexpr float kPi = 3.14159265359f;
    constexpr int kSteps = 300; // 150° / 0.5°
    const float half_span = config::kNormalAttackArcDegrees * kPi / 360.0f;
    const float effective_radius = config::kTargetRadius * (1.0f - config::kTargetHitDepthRatio);
    const float effective_sq = effective_radius * effective_radius;
    const Vec2 to_target = target_position - player_position;

    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSteps);
        const float angle = aim_angle - half_span + 2.0f * half_span * t;
        const Vec2 direction{std::cos(angle), std::sin(angle)};

        float along = to_target.x * direction.x + to_target.y * direction.y;
        along = along < 0.0f
                    ? 0.0f
                    : (along > config::kNormalAttackRange ? config::kNormalAttackRange : along);

        const Vec2 closest = player_position + direction * along;
        const Vec2 offset = target_position - closest;
        if (offset.length_squared() <= effective_sq) {
            return t * config::kNormalAttackSweepSeconds;
        }
    }
    return -1.0f;
}

float target_judge_radius() {
    return config::kTargetRadius * (1.0f - config::kTargetHitDepthRatio);
}

bool circle_hits_target(Vec2 center, float radius, Vec2 target) {
    return (target - center).length() <= radius + target_judge_radius();
}

float point_segment_distance(Vec2 point, Vec2 start, Vec2 end) {
    const Vec2 segment = end - start;
    const float length_sq = segment.length_squared();
    float t = 0.0f;
    if (length_sq > 1e-6f) {
        t = ((point.x - start.x) * segment.x + (point.y - start.y) * segment.y) / length_sq;
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    }
    const Vec2 closest = start + segment * t;
    return (point - closest).length();
}

// 冲刺路径判定：与普通攻击一致，需覆盖目标半径的 1/3 才算命中
bool path_hits_target(Vec2 start, Vec2 end, Vec2 target) {
    return point_segment_distance(target, start, end) <=
           config::kPlayerRadius + target_judge_radius();
}

} // namespace

bool GameServer::start(uint16_t port, int max_clients) {
    if (!net_.start_server(port, max_clients)) {
        return false;
    }
    port_ = port;
    return true;
}

void GameServer::stop() {
    net_.stop();
}

bool GameServer::kick_player(uint32_t player_id) {
    if (players_.find(player_id) == players_.end()) {
        return false;
    }
    net_.disconnect(player_id);
    return true;
}

void GameServer::log_player_list() const {
    if (players_.empty()) {
        log_info("当前没有玩家在线");
        return;
    }

    log_info("在线玩家（%zu 人）：", players_.size());
    for (const auto& [id, player] : players_) {
        log_info("  #%u  位置 (%.1f, %.1f)  朝向 %.1f°", static_cast<unsigned>(id),
                 static_cast<double>(player.position.x),
                 static_cast<double>(player.position.y),
                 static_cast<double>(player.aim_angle * 180.0f / 3.14159265359f));
    }
}

void GameServer::set_surroundings(net::SurroundingsType type) {
    surroundings_ = type;
    broadcast_surroundings();
}

void GameServer::broadcast_surroundings() {
    const std::vector<uint8_t> packet =
        net::encode_surroundings(net::Surroundings{surroundings_});
    for (const auto& entry : players_) {
        net_.send(entry.first, packet.data(), packet.size(), true, config::kChannelControl);
    }
}

void GameServer::update(float dt) {
    NetEvent event;
    while (net_.poll(event, 0)) {
        handle_event(event);
    }

    // 推进玩家移动，move 已由客户端输入归一化到单位圆内
    for (auto& [id, player] : players_) {
        const Vec2 velocity = player.move * (config::kPlayerSpeed * dt);
        player.position = clamp_to_world(player.position + velocity, config::kPlayerRadius,
                                         config::kWorldWidth, config::kWorldHeight);
        player.attack_cooldown =
            player.attack_cooldown > dt ? player.attack_cooldown - dt : 0.0f;
        player.skill_q_cooldown =
            player.skill_q_cooldown > dt ? player.skill_q_cooldown - dt : 0.0f;
        player.skill_e_cooldown =
            player.skill_e_cooldown > dt ? player.skill_e_cooldown - dt : 0.0f;
        player.skill_r_cooldown =
            player.skill_r_cooldown > dt ? player.skill_r_cooldown - dt : 0.0f;

        // 横扫推进：刀锋扫到目标位置时才结算受击
        if (!player.attack_active) {
            continue;
        }
        player.attack_elapsed += dt;
        if (!player.attack_hit_done && player.attack_hit_delay >= 0.0f &&
            player.attack_elapsed >= player.attack_hit_delay) {
            player.attack_hit_done = true;
            target_hit_flash_ = config::kTargetHitFlash;
        }
        if (player.attack_elapsed >= config::kNormalAttackSweepSeconds) {
            player.attack_active = false;
        }
    }
    ++tick_;

    target_hit_flash_ = target_hit_flash_ > dt ? target_hit_flash_ - dt : 0.0f;

    snapshot_accumulator_ += dt;
    constexpr float kSnapshotInterval = 1.0f / static_cast<float>(config::kSnapshotRate);
    if (snapshot_accumulator_ >= kSnapshotInterval) {
        snapshot_accumulator_ -= kSnapshotInterval;
        broadcast_snapshot();
    }
}

void GameServer::handle_event(const NetEvent& event) {
    switch (event.type) {
    case NetEvent::Type::Connected: {
        Player player;
        player.position = spawn_position(event.peer_id);
        players_[event.peer_id] = player;

        net::Welcome welcome;
        welcome.player_id = event.peer_id;
        welcome.tick_rate = static_cast<uint16_t>(config::kTickRate);
        welcome.world_width = config::kWorldWidth;
        welcome.world_height = config::kWorldHeight;

        const std::vector<uint8_t> packet = net::encode_welcome(welcome);
        net_.send(event.peer_id, packet.data(), packet.size(), true, config::kChannelControl);

        const std::vector<uint8_t> surroundings_packet =
            net::encode_surroundings(net::Surroundings{surroundings_});
        net_.send(event.peer_id, surroundings_packet.data(), surroundings_packet.size(), true,
                  config::kChannelControl);

        log_info("玩家 %u 已连接（在线 %zu 人），出生点 (%.0f, %.0f)",
                 static_cast<unsigned>(event.peer_id), players_.size(),
                 static_cast<double>(player.position.x), static_cast<double>(player.position.y));
        break;
    }
    case NetEvent::Type::Disconnected: {
        if (players_.erase(event.peer_id) > 0) {
            log_info("玩家 %u 已断开（在线 %zu 人）", static_cast<unsigned>(event.peer_id),
                     players_.size());
        }
        break;
    }
    case NetEvent::Type::Received: {
        handle_packet(event.peer_id, event.payload.data(), event.payload.size());
        break;
    }
    case NetEvent::Type::None:
        break;
    }
}

void GameServer::handle_packet(uint32_t peer_id, const uint8_t* data, size_t size) {
    if (data == nullptr || size == 0) {
        return;
    }

    net::Reader reader(data, size);
    const auto type = static_cast<net::MsgType>(reader.u8());

    if (type == net::MsgType::Hello) {
        net::Hello hello;
        if (!net::decode_hello(reader, hello)) {
            log_warn("玩家 %u 发送了无效的握手包", static_cast<unsigned>(peer_id));
            return;
        }
        if (hello.version != config::kProtocolVersion) {
            log_warn("玩家 %u 协议版本不匹配：客户端 %u，服务器 %u",
                     static_cast<unsigned>(peer_id), static_cast<unsigned>(hello.version),
                     static_cast<unsigned>(config::kProtocolVersion));
            net_.disconnect(peer_id);
        }
        return;
    }

    if (type == net::MsgType::Action) {
        handle_action(peer_id, reader);
        return;
    }

    if (type != net::MsgType::Input) {
        return;
    }

    net::Input input;
    if (!net::decode_input(reader, input)) {
        log_warn("玩家 %u 发送了无效输入包", static_cast<unsigned>(peer_id));
        return;
    }

    const auto it = players_.find(peer_id);
    if (it == players_.end()) {
        return;
    }

    // 丢弃过期的乱序输入
    if (input.seq < it->second.last_input_seq) {
        return;
    }
    it->second.last_input_seq = input.seq;

    Vec2 move{input.move_x, input.move_y};
    if (!std::isfinite(move.x) || !std::isfinite(move.y)) {
        move = Vec2{};
    } else if (move.length_squared() > 1.0f) {
        move = move.normalized();
    }
    it->second.move = move;

    if (std::isfinite(input.aim_angle)) {
        // 归一化到 [-pi, pi]，便于客户端插值
        it->second.aim_angle =
            std::atan2(std::sin(input.aim_angle), std::cos(input.aim_angle));
    }
}

void GameServer::handle_action(uint32_t peer_id, net::Reader& reader) {
    net::Action action;
    if (!net::decode_action(reader, action)) {
        log_warn("玩家 %u 发送了无效动作包", static_cast<unsigned>(peer_id));
        return;
    }

    const auto it = players_.find(peer_id);
    if (it == players_.end()) {
        return;
    }

    float aim_angle = it->second.aim_angle;
    if (std::isfinite(action.aim_angle)) {
        aim_angle = std::atan2(std::sin(action.aim_angle), std::cos(action.aim_angle));
    }

    switch (action.action) {
    case net::ActionType::NormalAttack: {
        // 冷却由服务器权威判定，客户端无法绕过
        if (it->second.attack_cooldown > 0.0f) {
            return;
        }
        it->second.attack_cooldown = config::kNormalAttackCooldown;

        // 计算刀锋扫到目标判定圆的时刻，受击在横扫过程中结算
        it->second.attack_active = true;
        it->second.attack_elapsed = 0.0f;
        it->second.attack_hit_done = false;
        it->second.attack_hit_delay = compute_target_hit_delay(
            it->second.position, aim_angle, target_position_);

        net::AttackEvent event{peer_id, aim_angle};
        const std::vector<uint8_t> packet = net::encode_attack_event(event);
        for (const auto& [id, player] : players_) {
            net_.send(id, packet.data(), packet.size(), true, config::kChannelControl);
        }
        break;
    }
    case net::ActionType::SkillQ: {
        if (it->second.skill_q_cooldown > 0.0f) {
            return;
        }
        it->second.skill_q_cooldown = config::kSkillZoneCooldown;

        Vec2 center = action.cast_position;
        if (!std::isfinite(center.x) || !std::isfinite(center.y)) {
            center = it->second.position;
        }
        // 超过最远释放距离时，落在朝鼠标方向的最大距离处
        const Vec2 offset = center - it->second.position;
        const float cast_distance = offset.length();
        if (cast_distance > config::kSkillZoneMaxCastDistance) {
            center = it->second.position +
                     offset * (config::kSkillZoneMaxCastDistance / cast_distance);
        }
        center.x = clampf(center.x, 0.0f, config::kWorldWidth);
        center.y = clampf(center.y, 0.0f, config::kWorldHeight);

        if (circle_hits_target(center, config::kSkillZoneRadius, target_position_)) {
            target_hit_flash_ = config::kTargetHitFlash;
        }

        net::SkillEvent event{peer_id, net::ActionType::SkillQ, center, center, aim_angle};
        broadcast_skill_event(event);
        break;
    }
    case net::ActionType::SkillE: {
        if (it->second.skill_e_cooldown > 0.0f) {
            return;
        }
        it->second.skill_e_cooldown = config::kSkillDashCooldown;

        const Vec2 start = it->second.position;
        const Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
        const Vec2 end =
            clamp_to_world(start + direction * config::kSkillDashDistance, config::kPlayerRadius,
                           config::kWorldWidth, config::kWorldHeight);
        it->second.position = end;

        if (path_hits_target(start, end, target_position_)) {
            target_hit_flash_ = config::kTargetHitFlash;
        }

        net::SkillEvent event{peer_id, net::ActionType::SkillE, start, end, aim_angle};
        broadcast_skill_event(event);
        break;
    }
    case net::ActionType::SkillR: {
        if (it->second.skill_r_cooldown > 0.0f) {
            return;
        }
        it->second.skill_r_cooldown = config::kUltimateCooldown;

        const Vec2 center = it->second.position;
        if (circle_hits_target(center, config::kUltimateRadius, target_position_)) {
            target_hit_flash_ = config::kTargetHitFlash;
        }

        net::SkillEvent event{peer_id, net::ActionType::SkillR, center, center, aim_angle};
        broadcast_skill_event(event);
        break;
    }
    }
}

void GameServer::broadcast_snapshot() {    if (players_.empty()) {
        return;
    }

    net::Snapshot snapshot;
    snapshot.tick = tick_;
    snapshot.players.reserve(players_.size());
    for (const auto& [id, player] : players_) {
        snapshot.players.push_back(net::PlayerState{id, player.position, player.aim_angle});
    }
    snapshot.has_target = true;
    snapshot.target_position = target_position_;
    snapshot.target_flash = target_hit_flash_;

    const std::vector<uint8_t> packet = net::encode_snapshot(snapshot);
    for (const auto& [id, player] : players_) {
        net_.send(id, packet.data(), packet.size(), false, config::kChannelState);
    }
}

void GameServer::broadcast_skill_event(const net::SkillEvent& event) {
    const std::vector<uint8_t> packet = net::encode_skill_event(event);
    for (const auto& [id, player] : players_) {
        net_.send(id, packet.data(), packet.size(), true, config::kChannelControl);
    }
}

Vec2 GameServer::spawn_position(uint32_t player_id) const {
    constexpr int kColumns = 4;
    const uint32_t index = player_id > 0 ? player_id - 1 : 0;
    const float cell_width = config::kWorldWidth / static_cast<float>(kColumns);
    const float column = static_cast<float>(index % kColumns);
    const float row = static_cast<float>((index / kColumns) % 3);

    const Vec2 position{cell_width * (column + 0.5f), config::kWorldHeight * (0.3f + row * 0.2f)};
    return clamp_to_world(position, config::kPlayerRadius, config::kWorldWidth,
                          config::kWorldHeight);
}

} // namespace glory
