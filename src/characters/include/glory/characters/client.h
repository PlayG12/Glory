#pragma once

#include "glory/characters/character.h"
#include "glory/engine/render.h"

namespace glory::characters {

// 客户端绘制一次技能特效所需的上下文
struct SkillFxContext {
    Vec2 position;
    Vec2 end_position;
    float elapsed = 0.0f;
};

// 引导类技能的绘制上下文（跟随施法者位置与朝向）
struct ChannelFxContext {
    Vec2 position;
    float aim_angle = 0.0f;
    float time = 0.0f; // 持续累计的动画时间
    float length = 0.0f;
    float width = 0.0f;
};

// 角色在客户端的表现接口（特效、图标、动画时长）。
// 仅客户端链接，新增角色实现本接口并在 client 注册表登记即可。
class CharacterClient {
public:
    virtual ~CharacterClient() = default;

    virtual const CharacterMetadata& metadata() const = 0;

    virtual float skill_fx_duration(SkillSlot slot) const = 0;
    virtual float attack_fade_seconds() const = 0;

    virtual void draw_attack_trail(Renderer& renderer, Vec2 center, float aim_angle,
                                   float elapsed) const = 0;
    virtual void draw_skill_fx(Renderer& renderer, SkillSlot slot,
                               const SkillFxContext& context) const = 0;
    virtual void draw_skill_icon(Renderer& renderer, Vec2 center, float radius,
                                 SkillSlot slot) const = 0;

    // 引导光束（可选）：默认不绘制
    virtual void draw_channel(Renderer&, const ChannelFxContext&) const {}
};

// 客户端角色表现注册表
int character_client_count();
const CharacterClient& character_client_at(int index);
const CharacterClient* find_character_client(const char* id);

} // namespace glory::characters
