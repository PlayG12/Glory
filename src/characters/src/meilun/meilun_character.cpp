#include "glory/characters/meilun/meilun.h"

#include <algorithm>
#include <cmath>

#include "glory/characters/meilun/meilun_server.h"
#include "glory/shared/config.h"

namespace glory::characters::meilun {
namespace {

// 梅伦的服务器行为：结晶投射物判定 + Q/E/R 的形态交由服务器效果系统推进
class MeilunCharacter final : public Character {
public:
    const CharacterMetadata& metadata() const override {
        return glory::characters::meilun::metadata();
    }

    const stats::CharacterDefinition& definition() const override {
        return glory::characters::meilun::definition();
    }

    float normal_attack_hit_delay(const SkillContext& context, Vec2 target) const override {
        const auto& skill = metadata().skills[static_cast<int>(SkillSlot::NormalAttack)];
        return compute_projectile_hit_delay(context.caster_position, context.aim_angle, target,
                                            skill.range, skill.width, skill.speed);
    }

    SkillCast cast_skill(SkillSlot slot, const SkillContext& context, Vec2 target) const override {
        SkillCast result;
        result.position = context.caster_position;
        result.end_position = context.caster_position;

        const auto& skills = metadata().skills;
        if (slot == SkillSlot::SkillQ) {
            // 波浪墙从施法者位置向前推进；伤害由服务器的移动墙效果结算
            const Vec2 direction{std::cos(context.aim_angle), std::sin(context.aim_angle)};
            const float range = skills[static_cast<int>(SkillSlot::SkillQ)].range;
            result.end_position = context.caster_position + direction * range;
            result.hits_target = false;
        } else if (slot == SkillSlot::SkillR) {
            // 阵法落在鼠标位置，最远不超过射程
            const float range = skills[static_cast<int>(SkillSlot::SkillR)].range;
            Vec2 offset = context.cast_position - context.caster_position;
            const float distance = offset.length();
            Vec2 center = context.cast_position;
            if (distance > range) {
                center = context.caster_position + offset * (range / distance);
            }
            center.x = std::clamp(center.x, 0.0f, config::kWorldWidth);
            center.y = std::clamp(center.y, 0.0f, config::kWorldHeight);
            result.position = center;
            result.end_position = center;
            result.hits_target = false;
        }
        (void)target;
        return result;
    }
};

} // namespace

const Character& character() {
    static const MeilunCharacter kCharacter;
    return kCharacter;
}

} // namespace glory::characters::meilun
