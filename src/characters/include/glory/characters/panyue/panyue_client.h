#pragma once

#include "glory/characters/character.h"
#include "glory/engine/render.h"

namespace glory::characters::panyue {

// 普通攻击：重岩横扫
void draw_attack_smash(Renderer& renderer, Vec2 center, float aim_angle, float elapsed);

// Q：地裂波
void draw_earth_wave(Renderer& renderer, Vec2 start, Vec2 end, float width, float elapsed,
                     float duration);

// E：磐石壁垒
void draw_stone_bulwark(Renderer& renderer, Vec2 center, float radius, float elapsed,
                        float duration);

// R：大地震怒
void draw_earthquake(Renderer& renderer, Vec2 center, float radius, float elapsed,
                     float duration);

// 技能图标
void draw_skill_icon(Renderer& renderer, Vec2 center, float radius, SkillSlot slot,
                     const Color& accent);

} // namespace glory::characters::panyue
