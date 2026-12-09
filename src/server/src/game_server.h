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
        uint8_t character_id = 0; // 角色注册表索引
        uint8_t talent_id = 0;    // 已装备的天赋索引
        float attack_cooldown = 0.0f;
        float skill_q_cooldown = 0.0f;
        float skill_e_cooldown = 0.0f;
        float skill_r_cooldown = 0.0f;
        float mana = 0.0f;
        float max_mana = 0.0f;
        float health = 0.0f;
        float max_health = 0.0f;
        float mana_regen_per_second = 0.0f;
        uint32_t last_input_seq = 0;

        // 基础面板缓存：持续增益下的伤害与移速以此为基数
        float base_attack_power = 0.0f;
        float base_defense_power = 0.0f;
        float base_move_speed = 0.0f;

        // Q 持续法阵
        float zone_remaining = 0.0f;
        Vec2 zone_center;
        float zone_radius = 0.0f;
        float zone_secondary_ratio = 0.0f;
        bool zone_target_inside = false;

        // R 自身增益
        float buff_remaining = 0.0f;
        float buff_attack_ratio = 0.0f;
        float buff_defense_ratio = 0.0f;
        float buff_move_speed_ratio = 0.0f;

        // 引导类技能（如梅伦 E）
        bool channeling = false;
        int channel_slot = 0;
        float channel_elapsed = 0.0f;
        float channel_tick_timer = 0.0f;

        // 正在进行的横扫攻击：刀锋扫到目标时才结算受击
        bool attack_active = false;
        float attack_elapsed = 0.0f;
        float attack_hit_delay = -1.0f; // 秒；<0 表示本次攻击不会命中
        bool attack_hit_done = false;

        // 磐岳：岩甲层数
        int rock_stacks = 0;
        float rock_remaining = 0.0f;

        // 磐岳：磐石壁垒光环（跟随施法者）
        float aura_remaining = 0.0f;
        float aura_tick_timer = 0.0f;
        float aura_tick_interval = 0.0f;
        float aura_radius = 0.0f;
        float aura_damage_ratio = 0.0f;
        float aura_slow_ratio = 0.0f;
        float aura_slow_duration = 0.0f;
    };

    // 服务器推进中的技能效果：移动墙 / 固定持续范围
    struct ActiveEffect {
        enum class Kind { Wave, Zone, Boomerang };
        Kind kind = Kind::Wave;
        Vec2 position;
        float aim_angle = 0.0f;
        float width = 0.0f;
        float length = 0.0f;
        float radius = 0.0f;
        float speed = 0.0f;
        float traveled = 0.0f;
        float remaining = 0.0f;
        float tick_interval = 0.0f;
        float tick_timer = 0.0f;
        float attack_power = 0.0f;
        float damage_ratio = 0.0f;
        bool hit_done = false;
        float mana_regen_debuff_ratio = 0.0f;
        float debuff_duration = 0.0f;
        // 扩展机制：结算时附加的感电与减速
        int electro_stacks = 0;
        float electro_duration = 0.0f;
        int electro_max_stacks = config::kElectroMaxStacks;
        float electro_per_stack = config::kElectroDamagePerStack;
        float slow_ratio = 0.0f;
        float slow_duration = 0.0f;
        float stun_duration = 0.0f;
        // 天赋附加：命中时施加减速 / 回旋水刃归属者
        bool tidal_slow_on_hit = false;
        uint32_t owner_id = 0;
        // 回旋投射物
        Vec2 origin;
        bool returning = false;
        bool outbound_hit_done = false;
        bool return_hit_done = false;
    };

    void handle_event(const NetEvent& event);
    void handle_packet(uint32_t peer_id, const uint8_t* data, size_t size);
    void handle_action(uint32_t peer_id, net::Reader& reader);
    void broadcast_snapshot();
    void broadcast_skill_event(const net::SkillEvent& event);
    void broadcast_surroundings();
    Vec2 spawn_position(uint32_t player_id) const;

    // 按玩家当前（含增益）攻击力结算一次技能伤害并扣除靶子血量
    float effective_attack(const Player& player) const;
    float compute_damage_from_attack(float attack_power, float damage_ratio,
                                     float extra_multiplier = 1.0f) const;
    float compute_skill_damage(const Player& player, float damage_ratio) const;
    void apply_damage_from_attack(float attack_power, float damage_ratio,
                                  float extra_multiplier = 1.0f);
    void apply_target_damage(const Player& player, float damage_ratio,
                             float extra_multiplier = 1.0f);

    // 感电层数带来的伤害增幅倍率
    float electro_multiplier() const;
    // 给靶子叠加感电 / 施加减速
    void apply_electro(int stacks, float duration, int max_stacks, float per_stack);
    void apply_slow(float ratio, float duration);
    // 直接对靶子造成固定伤害（天赋附加效果）
    void apply_flat_damage(float amount);

    // 天赋相关
    bool has_talent(const Player& player, const char* character_id, int talent_index) const;
    float skill_damage_multiplier(const Player& player) const;
    float talent_q_cooldown_multiplier(const Player& player) const;
    int talent_electro_max_stacks(const Player& player) const;
    float talent_electro_per_stack(const Player& player) const;
    // 技能命中后的天赋附加效果（如梅伦减速）
    void on_skill_hit(const Player& player);

    // 角色判定与磐岳岩甲
    bool is_character(const Player& player, const char* character_id) const;
    int rock_max_stacks(const Player& player) const;
    void gain_rock_stack(Player& player);

    // 结束引导并开始冷却
    void end_channel(Player& player);

    // 按角色同步玩家的法力上限、当前法力与恢复速度
    void apply_character_to_player(Player& player);

    NetHost net_;
    std::unordered_map<uint32_t, Player> players_;
    std::vector<ActiveEffect> effects_;
    // 地图中心的无限生命靶子
    Vec2 target_position_{config::kWorldWidth * 0.5f, config::kWorldHeight * 0.5f};
    float target_hit_flash_ = 0.0f;
    float target_stun_remaining_ = 0.0f;
    float target_health_ = config::kTargetMaxHealth;
    // 靶子的法力恢复减益（当前靶子没有法力，保留以满足技能语义）
    float target_mana_regen_debuff_remaining_ = 0.0f;
    float target_mana_regen_multiplier_ = 1.0f;
    // 靶子的感电与减速状态
    int target_electro_stacks_ = 0;
    float target_electro_remaining_ = 0.0f;
    float target_electro_per_stack_ = config::kElectroDamagePerStack;
    float target_slow_remaining_ = 0.0f;
    float target_slow_ratio_ = 0.0f;
    net::SurroundingsType surroundings_ = net::SurroundingsType::Fire;
    uint32_t tick_ = 0;
    uint16_t port_ = 0;
    float snapshot_accumulator_ = 0.0f;
};

} // namespace glory
