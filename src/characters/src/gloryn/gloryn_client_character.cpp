#include "glory/characters/gloryn/gloryn_client_character.h"

#include "glory/characters/gloryn/gloryn.h"
#include "glory/characters/gloryn/gloryn_client.h"

namespace glory::characters::gloryn {
namespace {

// 格洛里恩的客户端表现：技能图标、普攻拖尾、Q/E/R 特效
class GlorynClientCharacter final : public CharacterClient {
public:
    const CharacterMetadata& metadata() const override {
        return glory::characters::gloryn::metadata();
    }

    float skill_fx_duration(SkillSlot slot) const override {
        switch (slot) {
        case SkillSlot::SkillE:
            return kDashTrailSeconds;
        case SkillSlot::SkillQ:
            return kZoneFxSeconds;
        case SkillSlot::SkillR:
            return kUltimateFxSeconds;
        default:
            return 0.0f;
        }
    }

    float attack_fade_seconds() const override { return kAttackFadeSeconds; }

    void draw_attack_trail(Renderer& renderer, Vec2 center, float aim_angle,
                           float elapsed) const override {
        glory::characters::gloryn::draw_attack_trail(renderer, center, aim_angle, elapsed);
    }

    void draw_skill_fx(Renderer& renderer, SkillSlot slot,
                       const SkillFxContext& context) const override {
        const auto& skills = metadata().skills;
        if (slot == SkillSlot::SkillE) {
            glory::characters::gloryn::draw_dash_trail(renderer, context.position,
                                                       context.end_position, context.elapsed);
        } else if (slot == SkillSlot::SkillQ) {
            glory::characters::gloryn::draw_fire_zone(
                renderer, context.position, skills[static_cast<int>(SkillSlot::SkillQ)].radius,
                context.elapsed, kZoneFxSeconds);
        } else if (slot == SkillSlot::SkillR) {
            glory::characters::gloryn::draw_fire_burst(
                renderer, context.position, skills[static_cast<int>(SkillSlot::SkillR)].radius,
                context.elapsed, kUltimateFxSeconds);
        }
    }

    void draw_skill_icon(Renderer& renderer, Vec2 center, float radius,
                         SkillSlot slot) const override {
        const auto& skill = metadata().skills[static_cast<int>(slot)];
        const Color accent{skill.accent_r, skill.accent_g, skill.accent_b, 255};
        glory::characters::gloryn::draw_skill_icon(renderer, center, radius,
                                                   static_cast<int>(skill.icon), accent);
    }
};

} // namespace

const CharacterClient& character_client() {
    static const GlorynClientCharacter kClient;
    return kClient;
}

} // namespace glory::characters::gloryn
