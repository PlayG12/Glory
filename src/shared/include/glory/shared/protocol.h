#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

#include "glory/shared/config.h"
#include "glory/shared/math.h"

namespace glory::net {

// 客户端 -> 服务器：协议握手
// 服务器 -> 客户端：分配玩家 ID 与世界参数
// 客户端 -> 服务器：移动输入
// 服务器 -> 客户端：世界快照
// 客户端 -> 服务器：技能/攻击动作
// 服务器 -> 客户端：攻击表现事件
enum class MsgType : uint8_t {
    Hello = 1,
    Welcome = 2,
    Input = 3,
    Snapshot = 4,
    Action = 5,
    AttackEvent = 6,
    SkillEvent = 7,
    Surroundings = 8,
};

enum class ActionType : uint8_t {
    NormalAttack = 1,
    SkillQ = 2,
    SkillE = 3,
    SkillR = 4,
    SkillStop = 5, // 停止引导类技能
};

// 主界面附加特效（全服广播）
enum class SurroundingsType : uint8_t {
    None = 0,
    Fire = 1,
};

struct Hello {
    uint16_t version = config::kProtocolVersion;
    uint8_t character_id = 0; // 客户端选择的角色（注册表索引）
    uint8_t talent_id = 0;    // 客户端装备的天赋索引
};

struct Welcome {
    uint32_t player_id = 0;
    uint16_t tick_rate = config::kTickRate;
    float world_width = config::kWorldWidth;
    float world_height = config::kWorldHeight;
    uint8_t character_id = 0; // 服务器确认的角色
    uint8_t talent_id = 0;    // 服务器确认的天赋
};

struct Input {
    uint32_t seq = 0;
    float move_x = 0.0f;
    float move_y = 0.0f;
    float aim_angle = 0.0f; // 弧度，攻击方向
};

struct PlayerState {
    uint32_t id = 0;
    Vec2 position;
    float aim_angle = 0.0f; // 弧度，攻击方向
    uint8_t character_id = 0;
    float mana = 0.0f;
    float max_mana = 0.0f;
    float health = 0.0f;
    float max_health = 0.0f;
    bool channeling = false;
    // 实时角色数值（用于底部状态栏）
    float attack_power = 0.0f;
    float defense_power = 0.0f;
    float move_speed = 0.0f;
    float health_regen = 0.0f; // 每分钟
    float mana_regen = 0.0f;   // 每分钟
};

struct Snapshot {
    uint32_t tick = 0;
    std::vector<PlayerState> players;
    bool has_target = false;
    Vec2 target_position;
    float target_flash = 0.0f; // 靶子受击高亮剩余时间
    float target_health = 0.0f;
    float target_max_health = 0.0f;
    uint8_t target_electro_stacks = 0; // 靶子当前感电层数
    bool target_slowed = false;        // 靶子是否被减速
};

struct Action {
    ActionType action = ActionType::NormalAttack;
    float aim_angle = 0.0f;
    Vec2 cast_position; // 鼠标指向的世界坐标，供 Q 使用
};

struct AttackEvent {
    uint32_t player_id = 0;
    float aim_angle = 0.0f;
    uint8_t character_id = 0;
};

struct SkillEvent {
    uint32_t player_id = 0;
    ActionType action = ActionType::SkillQ;
    Vec2 position;     // 法阵中心 / 冲刺起点
    Vec2 end_position; // 冲刺终点；其他技能与 position 相同
    float aim_angle = 0.0f;
    uint8_t character_id = 0;
};

struct Surroundings {
    SurroundingsType type = SurroundingsType::Fire;
};

// 小端序二进制写入器
class Writer {
public:
    void u8(uint8_t value) { data_.push_back(value); }

    void u16(uint16_t value) {
        data_.push_back(static_cast<uint8_t>(value & 0xFF));
        data_.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    }

    void u32(uint32_t value) {
        for (int shift = 0; shift < 32; shift += 8) {
            data_.push_back(static_cast<uint8_t>((value >> shift) & 0xFF));
        }
    }

    void f32(float value) {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u32(bits);
    }

    const std::vector<uint8_t>& data() const { return data_; }
    std::vector<uint8_t> take() { return std::move(data_); }

private:
    std::vector<uint8_t> data_;
};

// 越界访问后 ok() 变为 false，调用方统一检查
class Reader {
public:
    Reader(const uint8_t* data, size_t size) : data_(data), size_(size) {}

    bool ok() const { return ok_; }
    size_t remaining() const { return size_ - offset_; }

    uint8_t u8() {
        if (!require(1)) {
            return 0;
        }
        return data_[offset_++];
    }

    uint16_t u16() {
        if (!require(2)) {
            return 0;
        }
        const uint16_t value = static_cast<uint16_t>(data_[offset_]) |
                               static_cast<uint16_t>(data_[offset_ + 1] << 8);
        offset_ += 2;
        return value;
    }

    uint32_t u32() {
        if (!require(4)) {
            return 0;
        }
        uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            value |= static_cast<uint32_t>(data_[offset_ + i]) << (i * 8);
        }
        offset_ += 4;
        return value;
    }

    float f32() {
        const uint32_t bits = u32();
        if (!ok_) {
            return 0.0f;
        }
        float value = 0.0f;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

private:
    bool require(size_t count) {
        if (!ok_ || offset_ + count > size_) {
            ok_ = false;
            return false;
        }
        return true;
    }

    const uint8_t* data_ = nullptr;
    size_t size_ = 0;
    size_t offset_ = 0;
    bool ok_ = true;
};

inline std::vector<uint8_t> encode_hello(const Hello& message) {
    Writer writer;
    writer.u8(static_cast<uint8_t>(MsgType::Hello));
    writer.u16(message.version);
    writer.u8(message.character_id);
    writer.u8(message.talent_id);
    return writer.take();
}

inline bool decode_hello(Reader& reader, Hello& message) {
    message.version = reader.u16();
    message.character_id = reader.u8();
    message.talent_id = reader.u8();
    return reader.ok();
}

inline std::vector<uint8_t> encode_welcome(const Welcome& message) {
    Writer writer;
    writer.u8(static_cast<uint8_t>(MsgType::Welcome));
    writer.u32(message.player_id);
    writer.u16(message.tick_rate);
    writer.f32(message.world_width);
    writer.f32(message.world_height);
    writer.u8(message.character_id);
    writer.u8(message.talent_id);
    return writer.take();
}

inline bool decode_welcome(Reader& reader, Welcome& message) {
    message.player_id = reader.u32();
    message.tick_rate = reader.u16();
    message.world_width = reader.f32();
    message.world_height = reader.f32();
    message.character_id = reader.u8();
    message.talent_id = reader.u8();
    return reader.ok();
}

inline std::vector<uint8_t> encode_input(const Input& message) {
    Writer writer;
    writer.u8(static_cast<uint8_t>(MsgType::Input));
    writer.u32(message.seq);
    writer.f32(message.move_x);
    writer.f32(message.move_y);
    writer.f32(message.aim_angle);
    return writer.take();
}

inline bool decode_input(Reader& reader, Input& message) {
    message.seq = reader.u32();
    message.move_x = reader.f32();
    message.move_y = reader.f32();
    message.aim_angle = reader.f32();
    return reader.ok();
}

inline std::vector<uint8_t> encode_snapshot(const Snapshot& message) {
    Writer writer;
    writer.u8(static_cast<uint8_t>(MsgType::Snapshot));
    writer.u32(message.tick);
    writer.u16(static_cast<uint16_t>(message.players.size()));
    for (const PlayerState& player : message.players) {
        writer.u32(player.id);
        writer.f32(player.position.x);
        writer.f32(player.position.y);
        writer.f32(player.aim_angle);
        writer.u8(player.character_id);
        writer.f32(player.mana);
        writer.f32(player.max_mana);
        writer.f32(player.health);
        writer.f32(player.max_health);
        writer.u8(player.channeling ? 1 : 0);
        writer.f32(player.attack_power);
        writer.f32(player.defense_power);
        writer.f32(player.move_speed);
        writer.f32(player.health_regen);
        writer.f32(player.mana_regen);
    }
    writer.u8(message.has_target ? 1 : 0);
    if (message.has_target) {
        writer.f32(message.target_position.x);
        writer.f32(message.target_position.y);
        writer.f32(message.target_flash);
        writer.f32(message.target_health);
        writer.f32(message.target_max_health);
        writer.u8(message.target_electro_stacks);
        writer.u8(message.target_slowed ? 1 : 0);
    }
    return writer.take();
}

inline bool decode_snapshot(Reader& reader, Snapshot& message) {
    message.tick = reader.u32();
    const uint16_t count = reader.u16();
    if (!reader.ok() || count > config::kMaxPlayers) {
        return false;
    }

    message.players.clear();
    message.players.reserve(count);
    for (uint16_t i = 0; i < count; ++i) {
        PlayerState player;
        player.id = reader.u32();
        player.position.x = reader.f32();
        player.position.y = reader.f32();
        player.aim_angle = reader.f32();
        player.character_id = reader.u8();
        player.mana = reader.f32();
        player.max_mana = reader.f32();
        player.health = reader.f32();
        player.max_health = reader.f32();
        player.channeling = reader.u8() != 0;
        player.attack_power = reader.f32();
        player.defense_power = reader.f32();
        player.move_speed = reader.f32();
        player.health_regen = reader.f32();
        player.mana_regen = reader.f32();
        if (!reader.ok()) {
            return false;
        }
        message.players.push_back(player);
    }

    message.has_target = reader.u8() != 0;
    if (message.has_target) {
        message.target_position.x = reader.f32();
        message.target_position.y = reader.f32();
        message.target_flash = reader.f32();
        message.target_health = reader.f32();
        message.target_max_health = reader.f32();
        message.target_electro_stacks = reader.u8();
        message.target_slowed = reader.u8() != 0;
    }
    return reader.ok();
}

inline std::vector<uint8_t> encode_action(const Action& message) {
    Writer writer;
    writer.u8(static_cast<uint8_t>(MsgType::Action));
    writer.u8(static_cast<uint8_t>(message.action));
    writer.f32(message.aim_angle);
    writer.f32(message.cast_position.x);
    writer.f32(message.cast_position.y);
    return writer.take();
}

inline bool decode_action(Reader& reader, Action& message) {
    message.action = static_cast<ActionType>(reader.u8());
    message.aim_angle = reader.f32();
    message.cast_position.x = reader.f32();
    message.cast_position.y = reader.f32();
    return reader.ok();
}

inline std::vector<uint8_t> encode_attack_event(const AttackEvent& message) {
    Writer writer;
    writer.u8(static_cast<uint8_t>(MsgType::AttackEvent));
    writer.u32(message.player_id);
    writer.f32(message.aim_angle);
    writer.u8(message.character_id);
    return writer.take();
}

inline bool decode_attack_event(Reader& reader, AttackEvent& message) {
    message.player_id = reader.u32();
    message.aim_angle = reader.f32();
    message.character_id = reader.u8();
    return reader.ok();
}

inline std::vector<uint8_t> encode_skill_event(const SkillEvent& message) {
    Writer writer;
    writer.u8(static_cast<uint8_t>(MsgType::SkillEvent));
    writer.u32(message.player_id);
    writer.u8(static_cast<uint8_t>(message.action));
    writer.f32(message.position.x);
    writer.f32(message.position.y);
    writer.f32(message.end_position.x);
    writer.f32(message.end_position.y);
    writer.f32(message.aim_angle);
    writer.u8(message.character_id);
    return writer.take();
}

inline bool decode_skill_event(Reader& reader, SkillEvent& message) {
    message.player_id = reader.u32();
    message.action = static_cast<ActionType>(reader.u8());
    message.position.x = reader.f32();
    message.position.y = reader.f32();
    message.end_position.x = reader.f32();
    message.end_position.y = reader.f32();
    message.aim_angle = reader.f32();
    message.character_id = reader.u8();
    return reader.ok();
}

inline std::vector<uint8_t> encode_surroundings(const Surroundings& message) {
    Writer writer;
    writer.u8(static_cast<uint8_t>(MsgType::Surroundings));
    writer.u8(static_cast<uint8_t>(message.type));
    return writer.take();
}

inline bool decode_surroundings(Reader& reader, Surroundings& message) {
    message.type = static_cast<SurroundingsType>(reader.u8());
    return reader.ok();
}

} // namespace glory::net
