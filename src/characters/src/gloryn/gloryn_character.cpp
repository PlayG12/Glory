#include "glory/characters/gloryn/gloryn.h"

#include "glory/characters/gloryn/gloryn_server.h"

namespace glory::characters::gloryn {
namespace {

// 格洛里恩的服务器行为：普通攻击横扫判定 + Q/E/R 技能结算
class GlorynCharacter final : public Character {
public:
    const CharacterMetadata& metadata() const override {
        return glory::characters::gloryn::metadata();
    }

    const stats::CharacterDefinition& definition() const override {
        return glory::characters::gloryn::definition();
    }

    float normal_attack_hit_delay(const SkillContext& context, Vec2 target) const override {
        return compute_target_hit_delay(context.caster_position, context.aim_angle, target);
    }

    SkillCast cast_skill(SkillSlot slot, const SkillContext& context, Vec2 target) const override {
        SkillCast result;
        result.position = context.caster_position;
        result.end_position = context.caster_position;

        const auto& skills = metadata().skills;
        if (slot == SkillSlot::SkillQ) {
            const Vec2 center =
                compute_zone_center(context.caster_position, context.cast_position);
            result.position = center;
            result.end_position = center;
            result.hits_target = circle_hits_target(
                center, skills[static_cast<int>(SkillSlot::SkillQ)].radius, target);
        } else if (slot == SkillSlot::SkillE) {
            const Vec2 end = compute_dash_end(context.caster_position, context.aim_angle);
            result.end_position = end;
            result.moves_caster = true;
            result.hits_target = path_hits_target(context.caster_position, end, target);
        } else if (slot == SkillSlot::SkillR) {
            const Vec2 center = context.caster_position;
            result.hits_target = circle_hits_target(
                center, skills[static_cast<int>(SkillSlot::SkillR)].radius, target);
        }
        return result;
    }
};

} // namespace

const Character& character() {
    static const GlorynCharacter kCharacter;
    return kCharacter;
}

} // namespace glory::characters::gloryn
