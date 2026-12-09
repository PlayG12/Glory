#include "glory/characters/raine/raine.h"

#include <algorithm>
#include <cmath>

#include "glory/characters/raine/raine_server.h"
#include "glory/shared/config.h"

namespace glory::characters::raine {
namespace {

// 雷恩的服务器行为：扇形雷刃判定 + Q 冲刺 / E 延迟雷牢 / R 瞬移爆发
class RaineCharacter final : public Character {
public:
    const CharacterMetadata& metadata() const override {
        return glory::characters::raine::metadata();
    }

    const stats::CharacterDefinition& definition() const override {
        return glory::characters::raine::definition();
    }

    float normal_attack_hit_delay(const SkillContext& context, Vec2 target) const override {
        const auto& skill = metadata().skills[static_cast<int>(SkillSlot::NormalAttack)];
        constexpr float kHalfArc = 0.610865f; // 70° 扇形的一半（35°）
        constexpr float kHitDelay = 0.06f;
        return compute_melee_arc_hit_delay(context.caster_position, context.aim_angle, target,
                                           skill.range, kHalfArc, kHitDelay);
    }

    SkillCast cast_skill(SkillSlot slot, const SkillContext& context, Vec2 target) const override {
        SkillCast result;
        result.position = context.caster_position;
        result.end_position = context.caster_position;

        const auto& skills = metadata().skills;
        if (slot == SkillSlot::SkillQ) {
            // 冲刺：沿朝向推进固定距离，路径扫过的目标结算伤害
            const auto& skill = skills[static_cast<int>(SkillSlot::SkillQ)];
            const Vec2 direction{std::cos(context.aim_angle), std::sin(context.aim_angle)};
            Vec2 end = context.caster_position + direction * skill.range;
            end.x = std::clamp(end.x, 0.0f, config::kWorldWidth);
            end.y = std::clamp(end.y, 0.0f, config::kWorldHeight);
            result.position = context.caster_position;
            result.end_position = end;
            result.moves_caster = true;
            result.hits_target = dash_hits_target(context.caster_position, end, skill.width,
                                                  target);
        } else if (slot == SkillSlot::SkillE) {
            // 雷牢落在鼠标位置，最远不超过施放距离
            const auto& skill = skills[static_cast<int>(SkillSlot::SkillE)];
            const Vec2 center = clamp_cast_point(context.caster_position, context.cast_position,
                                                 skill.range);
            result.position = center;
            result.end_position = center;
            result.hits_target = false; // 由延迟引爆时判定范围
        } else if (slot == SkillSlot::SkillR) {
            // 瞬移到鼠标位置，最远不超过瞬移距离
            const auto& skill = skills[static_cast<int>(SkillSlot::SkillR)];
            const Vec2 center = clamp_cast_point(context.caster_position, context.cast_position,
                                                 skill.range);
            result.position = center;
            result.end_position = center;
            result.moves_caster = true;
            result.hits_target = false; // 由瞬移爆发时判定范围
        }
        return result;
    }

private:
    static Vec2 clamp_cast_point(Vec2 caster, Vec2 cast_position, float range) {
        Vec2 offset = cast_position - caster;
        const float distance = offset.length();
        Vec2 center = cast_position;
        if (distance > range && distance > 0.001f) {
            center = caster + offset * (range / distance);
        }
        center.x = std::clamp(center.x, 0.0f, config::kWorldWidth);
        center.y = std::clamp(center.y, 0.0f, config::kWorldHeight);
        return center;
    }
};

} // namespace

const Character& character() {
    static const RaineCharacter kCharacter;
    return kCharacter;
}

} // namespace glory::characters::raine
