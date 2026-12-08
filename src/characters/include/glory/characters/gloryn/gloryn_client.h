#pragma once

#include "glory/engine/render.h"
#include "glory/shared/math.h"

namespace glory::characters::gloryn {

// 技能特效时长（秒），供客户端推进动画与回收使用
constexpr float kAttackFadeSeconds = 0.12f;
constexpr float kDashTrailSeconds = 0.30f;
constexpr float kZoneFxSeconds = 5.00f; // 与法阵持续时间一致
constexpr float kUltimateFxSeconds = 0.70f;

// 技能图标：统一的圆形徽章，不同技能使用不同纹样与配色
void draw_skill_icon(Renderer& renderer, Vec2 center, float radius, int kind,
                     const Color& accent);

// 普通攻击轨迹：光柱柱身带火焰拖尾，火焰沿柱身向后剥离
void draw_attack_trail(Renderer& renderer, Vec2 center, float aim_angle, float elapsed);

// E 冲刺拖尾：多层光带 + 速度线 + 残影 + 飞散火星 + 起步冲击环
void draw_dash_trail(Renderer& renderer, Vec2 start, Vec2 end, float elapsed);

// Q 主要技能：召唤法阵——冲击环、三层符文圈、五芒星、火舌与环绕光粒
void draw_fire_zone(Renderer& renderer, Vec2 center, float radius, float elapsed,
                    float duration);

// R 核心技能：深色火焰像海浪一样从内向外层层喷发
void draw_fire_burst(Renderer& renderer, Vec2 center, float radius, float elapsed,
                     float duration);

} // namespace glory::characters::gloryn
