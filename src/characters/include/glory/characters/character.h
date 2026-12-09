#pragma once

#include <cstdint>

#include "glory/shared/math.h"
#include "glory/shared/stats.h"

namespace glory::characters {

// 技能槽位顺序固定为：普通攻击、主要技能 Q、次要技能 E、核心技能 R。
// 客户端详情页、选择页与服务器逻辑都按这个顺序索引角色技能表。
enum class SkillSlot : int {
    NormalAttack = 0,
    SkillQ = 1,
    SkillE = 2,
    SkillR = 3,
};

constexpr int kSkillSlotCount = 4;

// 技能图标的纹样类型，客户端据此绘制统一的圆形徽章
enum class SkillIcon : int {
    Sword = 0, // 普通攻击：剑
    Sigil = 1, // 法阵：同心圆 + 环绕火舌
    Dash = 2,  // 冲刺：前进箭头 + 速度线
    Burst = 3, // 爆发：同心波环 + 放射线
    Crystal = 4, // 水结晶
    Wave = 5,    // 波浪墙
    Stream = 6,  // 魔力波
    Field = 7,   // 魔力法阵
    Boomerang = 8, // 回旋水刃
    Quake = 9,     // 地裂波
    Shield = 10,   // 岩壁护盾
};

// 技能的作用形态：决定服务器如何生成与推进效果
enum class SkillEffectKind : int {
    Instant = 0,        // 施放瞬间一次性结算
    MovingWave = 1,     // 向前移动的墙，经过时命中一次
    ChannelBeam = 2,    // 引导光束，按住左键持续
    PersistentZone = 3, // 固定位置持续范围，周期性结算
    DelayedBurst = 4,   // 延迟引爆的一次性范围
    BlinkBurst = 5,     // 瞬移到落点并范围爆发
    DashStrike = 6,     // 向指定方向冲刺并对路径造成伤害
    Boomerang = 7,      // 去程 + 回程的回旋投射物
    PulseBurst = 8,     // 以自身为中心的多段脉冲爆发
};

// 天赋图标：角色补强项的通用图形
enum class TalentIcon : int {
    Flame = 0,
    Burst = 1,
    Shield = 2,
    Heart = 3,
    Flow = 4,
    Focus = 5,
    Swift = 6,
    Bolt = 7,
    Blade = 8,
};

// 单个天赋：展示名称、说明与图标样式
struct TalentMetadata {
    const char* name = "";
    const char* description = "";
    TalentIcon icon = TalentIcon::Blade;
    uint8_t accent_r = 255;
    uint8_t accent_g = 255;
    uint8_t accent_b = 255;
};

constexpr int kTalentCount = 3;

// 单个技能的元数据：展示文本、数值与图标样式。
// 冷却、射程、范围都由角色自身提供，服务器与客户端共用同一份数据。
struct SkillMetadata {
    static constexpr int kMaxStatLines = 9;

    const char* name = "";
    const char* description = "";
    float cooldown = 0.0f; // 秒
    float range = 0.0f;    // 主要作用距离（普攻距离 / 最远施法 / 冲刺距离 / 爆发半径）
    float radius = 0.0f;   // 范围技能的作用半径（法阵、爆发），非范围技能为 0
    float damage_ratio = 1.0f; // 伤害倍率（攻击力的百分比）
    float mana_cost = 0.0f;    // 施放消耗法力
    float duration = 0.0f;     // 持续时间；>0 表示持续型技能，冷却在持续时间结束后才开始
    float stun_duration = 0.0f;         // 命中造成的眩晕时间
    float secondary_damage_ratio = 0.0f; // 持续期间进出范围的二次伤害倍率
    float buff_attack_ratio = 0.0f;      // 持续期间自身攻击力提升
    float buff_defense_ratio = 0.0f;     // 持续期间自身防御力提升
    float buff_move_speed_ratio = 0.0f;  // 持续期间自身移动速度提升
    SkillEffectKind effect = SkillEffectKind::Instant;
    float width = 0.0f;         // 波浪 / 光束的横向宽度
    float speed = 0.0f;         // 波浪移动速度；普通攻击为投射物速度
    float tick_interval = 0.0f; // 持续伤害的结算间隔
    float mana_regen_debuff_ratio = 0.0f; // 命中后降低目标法力恢复速率
    float debuff_duration = 0.0f;

    // 扩展机制：感电 / 减速 / 斩杀 / 延迟引爆
    int electro_stacks = 0;           // 命中时附加的感电层数
    float electro_duration = 0.0f;    // 感电持续时间
    float consume_stack_bonus = 0.0f; // 普攻消耗 1 层感电时追加的伤害倍率
    float slow_ratio = 0.0f;          // 命中减速比例（0 表示不减速）
    float slow_duration = 0.0f;       // 减速持续时间
    float stack_damage_bonus = 0.0f;  // 每层感电追加的伤害倍率
    float execute_threshold = 0.0f;   // 斩杀生命阈值（0 表示无斩杀）
    float execute_bonus = 0.0f;       // 触发斩杀时追加的伤害倍率
    float delay = 0.0f;               // 延迟爆发技能的引爆延迟
    float fx_duration = 0.0f;         // 客户端特效时长（不参与服务器冷却）
    float buff_duration = 0.0f;       // 瞬时技能附带自身增益的持续时间
    // 引导类技能的分段每秒耗蓝
    static constexpr int kMaxManaPhases = 4;
    float mana_phase_seconds[kMaxManaPhases] = {};
    float mana_phase_per_second[kMaxManaPhases] = {};
    int mana_phase_count = 0;
    SkillIcon icon = SkillIcon::Sword;
    uint8_t accent_r = 255;
    uint8_t accent_g = 255;
    uint8_t accent_b = 255;

    int stat_count = 0;                 // 数值说明的行数
    const char* stat_lines[kMaxStatLines] = {};
};

// 一个角色的全部元数据：身份信息、四类技能与三个天赋
struct CharacterMetadata {
    const char* id = "";
    const char* name = "";
    const char* subtitle = "";
    const char* role_text = "";
    SkillMetadata skills[kSkillSlotCount] = {};
    TalentMetadata talents[kTalentCount] = {};
};

// 服务器结算一次技能所需的上下文
struct SkillContext {
    Vec2 caster_position; // 施法者当前位置
    Vec2 cast_position;   // 鼠标指向的世界坐标（用于指定施法点）
    float aim_angle = 0.0f;
};

// 一次技能结算的结果
struct SkillCast {
    Vec2 position;     // 特效中心 / 冲刺起点
    Vec2 end_position; // 冲刺终点；非位移技能与 position 相同
    bool hits_target = false;
    bool moves_caster = false; // 为 true 时把施法者移动到 end_position
};

// 角色在服务器/共享层的行为接口。
// 新增角色只需实现本接口并在注册表登记，服务器无需再改。
class Character {
public:
    virtual ~Character() = default;

    virtual const CharacterMetadata& metadata() const = 0;
    virtual const stats::CharacterDefinition& definition() const = 0;

    // 普通攻击：刀锋扫到目标判定圆的时刻（秒）；返回 <0 表示扫不到
    virtual float normal_attack_hit_delay(const SkillContext& context, Vec2 target) const = 0;

    // 技能 Q/E/R 的结算
    virtual SkillCast cast_skill(SkillSlot slot, const SkillContext& context, Vec2 target) const = 0;
};

} // namespace glory::characters
