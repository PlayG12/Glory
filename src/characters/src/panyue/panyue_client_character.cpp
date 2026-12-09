#include "glory/characters/panyue/panyue_client_character.h"

#include "glory/characters/panyue/panyue.h"
#include "glory/characters/panyue/panyue_client.h"

namespace glory::characters::panyue {
namespace {

class PanyueClientCharacter final : public CharacterClient {
public:
    const CharacterMetadata& metadata() const override {
        return glory::characters::panyue::metadata();
    }

    float skill_fx_duration(SkillSlot slot) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        return skill.fx_duration;
    }

    float attack_fade_seconds() const override { return 0.18f; }

    void draw_attack_trail(Renderer& renderer, Vec2 center, float aim_angle,
                           float elapsed) const override {
        glory::characters::panyue::draw_attack_smash(renderer, center, aim_angle, elapsed);
    }

    void draw_skill_fx(Renderer& renderer, SkillSlot slot,
                       const SkillFxContext& context) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        if (slot == SkillSlot::SkillQ) {
            glory::characters::panyue::draw_earth_wave(renderer, context.position,
                                                       context.end_position, skill.width,
                                                       context.elapsed, skill.fx_duration);
        } else if (slot == SkillSlot::SkillE) {
            glory::characters::panyue::draw_stone_bulwark(renderer, context.position,
                                                          skill.radius, context.elapsed,
                                                          skill.fx_duration);
        } else if (slot == SkillSlot::SkillR) {
            glory::characters::panyue::draw_earthquake(renderer, context.position, skill.radius,
                                                       context.elapsed, skill.fx_duration);
        }
    }

    void draw_skill_icon(Renderer& renderer, Vec2 center, float radius,
                         SkillSlot slot) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        const Color accent{skill.accent_r, skill.accent_g, skill.accent_b, 255};
        glory::characters::panyue::draw_skill_icon(renderer, center, radius, slot, accent);
    }
};

} // namespace

const CharacterClient& character_client() {
    static const PanyueClientCharacter kClient;
    return kClient;
}

} // namespace glory::characters::panyue
