#pragma once

#include "glory/characters/character.h"
#include "glory/engine/render.h"
#include "glory/shared/math.h"

namespace glory::characters::raine {

// 技能图标：紫电主题的圆形徽章
void draw_skill_icon(Renderer& renderer, Vec2 center, float radius, SkillSlot slot,
                     const Color& accent);

// 普通攻击：前方雷刃横扫
void draw_attack_slash(Renderer& renderer, Vec2 center, float aim_angle, float elapsed);

// Q：冲刺留下的雷电轨迹
void draw_dash_strike(Renderer& renderer, Vec2 start, Vec2 end, float width, float elapsed,
                      float duration);

// E：延迟引爆的雷牢法阵
void draw_lightning_prison(Renderer& renderer, Vec2 center, float radius, float elapsed,
                           float delay, float duration);

// R：瞬移落点的雷霆爆发
void draw_blink_burst(Renderer& renderer, Vec2 center, float radius, float elapsed,
                      float duration);

} // namespace glory::characters::raine
