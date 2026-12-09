#include "glory/characters/raine/raine_client_character.h"

#include "glory/characters/raine/raine.h"
#include "glory/characters/raine/raine_client.h"

namespace glory::characters::raine {
namespace {

class RaineClientCharacter final : public CharacterClient {
public:
    const CharacterMetadata& metadata() const override {
        return glory::characters::raine::metadata();
    }

    float skill_fx_duration(SkillSlot slot) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        return skill.fx_duration;
    }

    float attack_fade_seconds() const override { return 0.16f; }

    void draw_attack_trail(Renderer& renderer, Vec2 center, float aim_angle,
                           float elapsed) const override {
        glory::characters::raine::draw_attack_slash(renderer, center, aim_angle, elapsed);
    }

    void draw_skill_fx(Renderer& renderer, SkillSlot slot,
                       const SkillFxContext& context) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        if (slot == SkillSlot::SkillQ) {
            glory::characters::raine::draw_dash_strike(renderer, context.position,
                                                       context.end_position, skill.width,
                                                       context.elapsed, skill.fx_duration);
        } else if (slot == SkillSlot::SkillE) {
            glory::characters::raine::draw_lightning_prison(
                renderer, context.position, skill.radius, context.elapsed, skill.delay,
                skill.fx_duration);
        } else if (slot == SkillSlot::SkillR) {
            glory::characters::raine::draw_blink_burst(renderer, context.position, skill.radius,
                                                       context.elapsed, skill.fx_duration);
        }
    }

    void draw_skill_icon(Renderer& renderer, Vec2 center, float radius,
                         SkillSlot slot) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        const Color accent{skill.accent_r, skill.accent_g, skill.accent_b, 255};
        glory::characters::raine::draw_skill_icon(renderer, center, radius, slot, accent);
    }
};

} // namespace

const CharacterClient& character_client() {
    static const RaineClientCharacter kClient;
    return kClient;
}

} // namespace glory::characters::raine
