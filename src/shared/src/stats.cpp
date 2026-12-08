#include "glory/shared/stats.h"

#include <algorithm>
#include <cmath>

namespace glory::stats {

namespace {

// 递减饱和曲线：cap * value / (value + half_point)，永远不超过 cap
float saturating_curve(float value, float half_point, float cap) {
    const float positive = (std::max)(0.0f, value);
    if (positive <= 0.0f || half_point <= 0.0f) {
        return positive > 0.0f ? cap : 0.0f;
    }
    return cap * positive / (positive + half_point);
}

// 面板与伤害数值向下取整，不保留小数
float floored(float value) {
    return std::floor(value);
}

} // namespace

float attribute_value(const Attributes& attributes, Attribute attribute) {
    switch (attribute) {
    case Attribute::Strength:
        return attributes.strength;
    case Attribute::Agility:
        return attributes.agility;
    case Attribute::Intellect:
        return attributes.intellect;
    case Attribute::Will:
        return attributes.will;
    }
    return 0.0f;
}

float attack_bonus_ratio(const Attributes& attributes, const AttributeRole& role,
                         float extra_ratio) {
    const float primary_value = attribute_value(attributes, role.primary);
    const float secondary_value = attribute_value(attributes, role.secondary);
    return tuning::kMainAttackPerPoint * primary_value +
           tuning::kSecondaryAttackPerPoint * secondary_value + extra_ratio;
}

float defense_bonus_ratio(const Attributes& attributes, const AttributeRole& role,
                          float extra_ratio) {
    const float secondary_value = attribute_value(attributes, role.secondary);
    return tuning::kSecondaryDefensePerPoint * secondary_value + extra_ratio;
}

float compute_attack_power(const Attributes& attributes, const AttributeRole& role,
                           const BaseStats& base, const BonusStats& bonus) {
    const float multiplier = 1.0f + attack_bonus_ratio(attributes, role, bonus.attack_ratio);
    return floored((std::max)(0.0f, base.attack * multiplier + bonus.attack_flat));
}

float compute_defense_power(const Attributes& attributes, const AttributeRole& role,
                            const BaseStats& base, const BonusStats& bonus) {
    const float multiplier = 1.0f + defense_bonus_ratio(attributes, role, bonus.defense_ratio);
    return floored((std::max)(0.0f, base.defense * multiplier + bonus.defense_flat));
}

float compute_max_health(const Attributes& attributes, const BaseStats& base,
                         const BonusStats& bonus) {
    const float ratio = tuning::kHealthPerStrength * attributes.strength + bonus.health_ratio;
    return floored((std::max)(0.0f, base.health * (1.0f + ratio) + bonus.health_flat));
}

float compute_max_mana(const Attributes& attributes, const BaseStats& base,
                       const BonusStats& bonus) {
    // 智识每点提供固定法力上限，不再按百分比叠加
    const float flat = tuning::kManaPerIntellectFlat * attributes.intellect;
    return floored(
        (std::max)(0.0f, base.mana * (1.0f + bonus.mana_ratio) + flat + bonus.mana_flat));
}

float compute_mana_regen(const Attributes& attributes, const BaseStats& base,
                         float extra_ratio) {
    const float intellect_bonus =
        saturating_curve(attributes.intellect, tuning::kManaRegenIntellectHalfPoint,
                         tuning::kManaRegenIntellectCap);
    const float will_bonus = saturating_curve(
        attributes.will, tuning::kManaRegenWillHalfPoint, tuning::kManaRegenWillCap);
    const float ratio = 1.0f + intellect_bonus + will_bonus + (std::max)(0.0f, extra_ratio);
    return (std::max)(0.0f, base.mana_regen * ratio);
}

float compute_move_speed(float base_speed, float agility) {
    const float bonus = saturating_curve(agility, tuning::kMoveSpeedHalfPoint,
                                         tuning::kMoveSpeedBonusCap);
    const float speed = (std::max)(0.0f, base_speed) * (1.0f + bonus);
    const float cap = (std::max)(0.0f, base_speed) * (1.0f + tuning::kMoveSpeedBonusCap);
    return floored((std::min)(speed, cap));
}

float compute_skill_cooldown_reduction(float agility, float extra_reduction) {
    const float reduction = saturating_curve(agility, tuning::kCooldownHalfPoint,
                                             tuning::kCooldownReductionCap) +
                            (std::max)(0.0f, extra_reduction);
    return (std::min)(tuning::kCooldownReductionCap, reduction);
}

float compute_skill_cooldown(float base_cooldown, float agility, float extra_reduction) {
    const float reduction = compute_skill_cooldown_reduction(agility, extra_reduction);
    return (std::max)(0.0f, base_cooldown * (1.0f - reduction));
}

float compute_healing_bonus(float will, float extra_bonus) {
    const float bonus = saturating_curve(will, tuning::kHealingHalfPoint,
                                         tuning::kHealingBonusCap) +
                        (std::max)(0.0f, extra_bonus);
    return (std::min)(tuning::kHealingBonusCap, bonus);
}

float compute_damage_reduction(float will, float extra_reduction) {
    const float will_reduction =
        saturating_curve(will, tuning::kDamageReductionHalfPoint, tuning::kDamageReductionCap);
    const float extra = std::clamp(extra_reduction, 0.0f, 1.0f);
    // 多来源减伤按乘法合并，再统一截断
    const float combined = 1.0f - (1.0f - will_reduction) * (1.0f - extra);
    return (std::min)(tuning::kDamageReductionCap, combined);
}

float compute_base_damage(float attack_power, float target_defense, float base_damage_bonus) {
    const float raw = (attack_power - target_defense) * (1.0f + base_damage_bonus);
    return floored((std::max)(tuning::kMinDamage, raw));
}

float compute_final_damage(float base_damage, float target_damage_reduction, bool is_critical,
                           float crit_damage_multiplier) {
    const float reduction =
        std::clamp(target_damage_reduction, 0.0f, tuning::kDamageReductionCap);
    const float crit = is_critical ? (std::max)(1.0f, crit_damage_multiplier) : 1.0f;
    const float raw = base_damage * crit * (1.0f - reduction);
    return floored((std::max)(tuning::kMinDamage, raw));
}

CharacterStats compute_character_stats(const Attributes& attributes, const AttributeRole& role,
                                       const BaseStats& base, const BonusStats& bonus) {
    CharacterStats result;
    result.attack_power = compute_attack_power(attributes, role, base, bonus);
    result.defense_power = compute_defense_power(attributes, role, base, bonus);
    result.max_health = compute_max_health(attributes, base, bonus);
    result.max_mana = compute_max_mana(attributes, base, bonus);
    result.mana_regen = compute_mana_regen(attributes, base, bonus.mana_regen_ratio);
    result.move_speed = compute_move_speed(base.move_speed, attributes.agility);
    result.skill_cooldown_reduction = compute_skill_cooldown_reduction(attributes.agility);
    result.healing_bonus = compute_healing_bonus(attributes.will, bonus.healing_received_ratio);
    result.damage_reduction =
        compute_damage_reduction(attributes.will, bonus.damage_reduction_ratio);
    return result;
}

CharacterStats compute_character_stats(const CharacterDefinition& definition,
                                       const BonusStats& bonus) {
    return compute_character_stats(definition.attributes, definition.role, definition.base,
                                   bonus);
}

} // namespace glory::stats
