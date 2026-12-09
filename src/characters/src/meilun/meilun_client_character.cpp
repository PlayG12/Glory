#include "glory/characters/meilun/meilun_client_character.h"

#include "glory/characters/meilun/meilun.h"
#include "glory/characters/meilun/meilun_client.h"

namespace glory::characters::meilun {
namespace {

class MeilunClientCharacter final : public CharacterClient {
public:
    const CharacterMetadata& metadata() const override {
        return glory::characters::meilun::metadata();
    }

    float skill_fx_duration(SkillSlot slot) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        if (slot == SkillSlot::SkillQ || slot == SkillSlot::SkillE) {
            return skill.fx_duration;
        }
        if (slot == SkillSlot::SkillR) {
            return skill.duration;
        }
        return 0.0f; // 普通攻击不产生独立特效动画
    }

    float attack_fade_seconds() const override {
        const auto& skill = metadata().skills[static_cast<int>(SkillSlot::NormalAttack)];
        if (skill.speed <= 0.0f) {
            return 0.0f;
        }
        return skill.range / skill.speed;
    }

    void draw_attack_trail(Renderer& renderer, Vec2 center, float aim_angle,
                           float elapsed) const override {
        const auto& skill = metadata().skills[static_cast<int>(SkillSlot::NormalAttack)];
        glory::characters::meilun::draw_attack_crystal(renderer, center, aim_angle, elapsed,
                                                      skill.speed, skill.range);
    }

    void draw_skill_fx(Renderer& renderer, SkillSlot slot,
                       const SkillFxContext& context) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        if (slot == SkillSlot::SkillQ) {
            glory::characters::meilun::draw_water_boomerang(
                renderer, context.position, context.end_position, skill.speed, skill.width,
                context.elapsed);
        } else if (slot == SkillSlot::SkillE) {
            glory::characters::meilun::draw_tidal_nova(renderer, context.position, skill.radius,
                                                       context.elapsed, skill.fx_duration);
        } else if (slot == SkillSlot::SkillR) {
            glory::characters::meilun::draw_magic_zone(renderer, context.position, skill.radius,
                                                       context.elapsed, skill.duration);
        }
    }

    void draw_skill_icon(Renderer& renderer, Vec2 center, float radius,
                         SkillSlot slot) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        const Color accent{skill.accent_r, skill.accent_g, skill.accent_b, 255};
        glory::characters::meilun::draw_skill_icon(renderer, center, radius, skill.icon, accent);
    }

    void draw_channel(Renderer& renderer, const ChannelFxContext& context) const override {
        const auto& skill = metadata().skills[static_cast<int>(SkillSlot::SkillE)];
        glory::characters::meilun::draw_channel_beam(renderer, context.position,
                                                     context.aim_angle, skill.range, skill.width,
                                                     context.time);
    }
};

} // namespace

const CharacterClient& character_client() {
    static const MeilunClientCharacter kClient;
    return kClient;
}

} // namespace glory::characters::meilun
