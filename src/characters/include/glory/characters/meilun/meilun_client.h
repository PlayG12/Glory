#pragma once

#include "glory/characters/character.h"
#include "glory/engine/render.h"
#include "glory/shared/math.h"

namespace glory::characters::meilun {

// 技能图标：水主题的圆形徽章
void draw_skill_icon(Renderer& renderer, Vec2 center, float radius, SkillIcon kind,
                     const Color& accent);

// 普通攻击：向前飞行的水结晶
void draw_attack_crystal(Renderer& renderer, Vec2 center, float aim_angle, float elapsed,
                         float speed, float max_distance);

// Q：向前推进的波浪墙
void draw_wave_wall(Renderer& renderer, Vec2 start, Vec2 end, float width, float elapsed,
                    float duration);

// Q：去程 + 回程的回旋水刃
void draw_water_boomerang(Renderer& renderer, Vec2 origin, Vec2 end, float speed, float width,
                          float elapsed);

// E：以自身为中心的潮涌新星
void draw_tidal_nova(Renderer& renderer, Vec2 center, float radius, float elapsed,
                     float duration);

// R：地面魔力法阵
void draw_magic_zone(Renderer& renderer, Vec2 center, float radius, float elapsed,
                     float duration);

// E：引导水魔力波
void draw_channel_beam(Renderer& renderer, Vec2 origin, float aim_angle, float length,
                       float width, float time);

} // namespace glory::characters::meilun
