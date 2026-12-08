#pragma once

namespace glory::stats {

// 数值公式的全部可调参数集中在这里，便于后续平衡
namespace tuning {

// 主属性 / 副属性 -> 攻击与防御
constexpr float kMainAttackPerPoint = 0.005f;      // 主属性 1 点 = 0.5% 攻击
constexpr float kSecondaryAttackPerPoint = 0.0025f; // 副属性 1 点 = 0.25% 攻击
constexpr float kSecondaryDefensePerPoint = 0.001f; // 副属性 1 点 = 0.1% 防御

// 力量 / 智识 -> 生命 / 法力
constexpr float kHealthPerStrength = 0.01f;   // 力量 1 点 = 1% 生命上限
constexpr float kManaPerIntellectFlat = 2.0f; // 智识 1 点 = +2 点法力上限

// 敏捷 -> 移动速度
constexpr float kMoveSpeedBonusCap = 0.60f;   // 最多 +60%，即 1.6 倍
constexpr float kMoveSpeedHalfPoint = 50.0f;  // 敏捷达到该值时获得上限的一半

// 敏捷 -> 技能冷却缩减（不含普通攻击）
constexpr float kCooldownReductionCap = 0.25f;
constexpr float kCooldownHalfPoint = 60.0f;

// 意志 -> 受疗加成与承伤减免
constexpr float kHealingBonusCap = 0.40f;
constexpr float kHealingHalfPoint = 80.0f;
constexpr float kDamageReductionCap = 0.35f;
constexpr float kDamageReductionHalfPoint = 120.0f;

// 智识 / 意志 -> 法力恢复效率（递减饱和曲线，无限接近上限）
constexpr float kManaRegenIntellectCap = 0.30f;      // 智识最多 +30%
constexpr float kManaRegenIntellectHalfPoint = 80.0f;
constexpr float kManaRegenWillCap = 0.15f;           // 意志最多 +15%
constexpr float kManaRegenWillHalfPoint = 80.0f;

// 伤害保底
constexpr float kMinDamage = 1.0f;

} // namespace tuning

struct Attributes {
    float strength = 0.0f;
    float agility = 0.0f;
    float intellect = 0.0f;
    float will = 0.0f;
};

enum class Attribute {
    Strength,
    Agility,
    Intellect,
    Will,
};

// 一个角色拥有主属性与副属性
struct AttributeRole {
    Attribute primary = Attribute::Strength;
    Attribute secondary = Attribute::Agility;
};

// 基础面板
struct BaseStats {
    float attack = 0.0f;
    float defense = 0.0f;
    float health = 0.0f;
    float mana = 0.0f;
    float mana_regen = 0.0f; // 每分钟基础法力恢复
    float move_speed = 0.0f;
};

// 来自装备、增益等额外来源
struct BonusStats {
    float attack_flat = 0.0f;
    float attack_ratio = 0.0f;
    float defense_flat = 0.0f;
    float defense_ratio = 0.0f;
    float health_flat = 0.0f;
    float health_ratio = 0.0f;
    float mana_flat = 0.0f;
    float mana_ratio = 0.0f;
    float mana_regen_ratio = 0.0f;
    float healing_received_ratio = 0.0f;
    float damage_reduction_ratio = 0.0f;
};

// 计算后的最终面板
struct CharacterStats {
    float attack_power = 0.0f;
    float defense_power = 0.0f;
    float max_health = 0.0f;
    float max_mana = 0.0f;
    float mana_regen = 0.0f; // 每分钟实际法力恢复
    float move_speed = 0.0f;
    float skill_cooldown_reduction = 0.0f;
    float healing_bonus = 0.0f;
    float damage_reduction = 0.0f;
};

// 角色定义：基础面板、主副属性与当前属性点
struct CharacterDefinition {
    const char* name = "";
    BaseStats base;
    AttributeRole role;
    Attributes attributes;
};

float attribute_value(const Attributes& attributes, Attribute attribute);

float attack_bonus_ratio(const Attributes& attributes, const AttributeRole& role,
                         float extra_ratio = 0.0f);
float defense_bonus_ratio(const Attributes& attributes, const AttributeRole& role,
                          float extra_ratio = 0.0f);

float compute_attack_power(const Attributes& attributes, const AttributeRole& role,
                           const BaseStats& base, const BonusStats& bonus);
float compute_defense_power(const Attributes& attributes, const AttributeRole& role,
                            const BaseStats& base, const BonusStats& bonus);
float compute_max_health(const Attributes& attributes, const BaseStats& base,
                         const BonusStats& bonus);
float compute_max_mana(const Attributes& attributes, const BaseStats& base,
                       const BonusStats& bonus);

// 法力恢复：基础恢复 ×（1 + 智识加成 + 意志加成 + 额外系数），单位每分钟
float compute_mana_regen(const Attributes& attributes, const BaseStats& base,
                         float extra_ratio = 0.0f);

float compute_move_speed(float base_speed, float agility);
float compute_skill_cooldown_reduction(float agility, float extra_reduction = 0.0f);
float compute_skill_cooldown(float base_cooldown, float agility, float extra_reduction = 0.0f);
float compute_healing_bonus(float will, float extra_bonus = 0.0f);
float compute_damage_reduction(float will, float extra_reduction = 0.0f);

float compute_base_damage(float attack_power, float target_defense, float base_damage_bonus);
float compute_final_damage(float base_damage, float target_damage_reduction, bool is_critical,
                           float crit_damage_multiplier);

CharacterStats compute_character_stats(const Attributes& attributes, const AttributeRole& role,
                                       const BaseStats& base, const BonusStats& bonus);
CharacterStats compute_character_stats(const CharacterDefinition& definition,
                                       const BonusStats& bonus = {});

} // namespace glory::stats
