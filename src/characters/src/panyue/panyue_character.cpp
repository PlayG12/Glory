#include "glory/characters/panyue/panyue.h"

#include <algorithm>
#include <cmath>

#include "glory/characters/panyue/panyue_server.h"
#include "glory/shared/config.h"

namespace glory::characters::panyue {
namespace {

// 磐岳的服务器行为：扇形重岩击 + Q 地裂波 / E 磐石壁垒 / R 大地震怒
class PanyueCharacter final : public Character {
public:
    const CharacterMetadata& metadata() const override {
        return glory::characters::panyue::metadata();
    }

    const stats::CharacterDefinition& definition() const override {
        return glory::characters::panyue::definition();
    }

    float normal_attack_hit_delay(const SkillContext& context, Vec2 target) const override {
        const auto& skill = metadata().skills[static_cast<int>(SkillSlot::NormalAttack)];
        constexpr float kHalfWidth = 36.0f; // 0.45 米
        constexpr float kHitDelay = 0.08f;
        return compute_shield_bash_hit_delay(context.caster_position, context.aim_angle, target,
                                             skill.range, kHalfWidth, kHitDelay);
    }

    SkillCast cast_skill(SkillSlot slot, const SkillContext& context, Vec2 target) const override {
        (void)target;
        SkillCast result;
        result.position = context.caster_position;
        result.end_position = context.caster_position;

        const auto& skills = metadata().skills;
        if (slot == SkillSlot::SkillQ) {
            // 地裂波沿朝向推进，伤害与眩晕由服务器的移动波效果结算
            const auto& skill = skills[static_cast<int>(SkillSlot::SkillQ)];
            const Vec2 direction{std::cos(context.aim_angle), std::sin(context.aim_angle)};
            result.end_position = context.caster_position + direction * skill.range;
            result.hits_target = false;
        } else if (slot == SkillSlot::SkillE) {
            // 磐石壁垒：以自身为中心的光环，由玩家光环状态逐次结算
            result.position = context.caster_position;
            result.end_position = context.caster_position;
            result.hits_target = false;
        } else if (slot == SkillSlot::SkillR) {
            // 大地震怒：以自身为中心的多段脉冲，由服务器生成三次延迟爆发
            result.position = context.caster_position;
            result.end_position = context.caster_position;
            result.hits_target = false;
        }
        return result;
    }
};

} // namespace

const Character& character() {
    static const PanyueCharacter kCharacter;
    return kCharacter;
}

} // namespace glory::characters::panyue
