#include "glory/characters/gloryn/gloryn_client.h"

#include <algorithm>
#include <cmath>

#include "glory/shared/config.h"

namespace glory::characters::gloryn {
namespace {

constexpr float kPi2 = 6.28318530718f;
constexpr float kAttackSweepSeconds = glory::config::kNormalAttackSweepSeconds;

uint8_t clamp_alpha(float value) {
    return static_cast<uint8_t>((std::max)(0.0f, (std::min)(255.0f, value)));
}

} // namespace

// 技能图标：统一的圆形徽章，不同技能使用不同纹样与配色
void draw_skill_icon(glory::Renderer& renderer, glory::Vec2 center, float radius, int kind,
                     const glory::Color& accent) {
    renderer.fill_circle(center.x, center.y, radius, {15, 19, 28, 255});
    renderer.draw_circle(center.x, center.y, radius, accent, 48);
    renderer.draw_circle(center.x, center.y, radius - 4.5f, {42, 48, 62, 220}, 48);

    const float r = radius - 12.0f;
    if (kind == 0) {
        // 通用普通攻击图标：剑
        constexpr float kInvSqrt2 = 0.70710678f;
        const glory::Vec2 direction{kInvSqrt2, -kInvSqrt2};
        const glory::Vec2 perpendicular{kInvSqrt2, kInvSqrt2};
        const glory::Vec2 tip = center + direction * r;
        const glory::Vec2 hilt = center - direction * (r * 0.55f);
        for (int i = -1; i <= 1; ++i) {
            const glory::Vec2 offset = perpendicular * (static_cast<float>(i) * 1.6f);
            renderer.draw_line(tip.x + offset.x, tip.y + offset.y, hilt.x + offset.x,
                               hilt.y + offset.y, accent);
        }
        const glory::Vec2 guard = hilt - direction * 6.0f;
        renderer.draw_line(guard.x - perpendicular.x * 13.0f,
                           guard.y - perpendicular.y * 13.0f,
                           guard.x + perpendicular.x * 13.0f,
                           guard.y + perpendicular.y * 13.0f, accent);
        const glory::Vec2 pommel = guard - direction * 12.0f;
        renderer.draw_line(guard.x, guard.y, pommel.x, pommel.y, accent);
        renderer.fill_circle(pommel.x, pommel.y, 3.0f, accent);
    } else if (kind == 1) {
        // 法阵：同心圆 + 环绕火舌
        renderer.draw_circle(center.x, center.y, r * 0.85f, accent, 40);
        renderer.draw_circle(center.x, center.y, r * 0.58f, accent, 32);
        renderer.fill_circle(center.x, center.y, r * 0.16f, accent);
        for (int i = 0; i < 8; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 8.0f;
            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            const glory::Vec2 perpendicular{-direction.y, direction.x};
            const glory::Vec2 base = center + direction * (r * 0.88f);
            const glory::Vec2 tip = center + direction * (r * 1.12f);
            renderer.fill_triangle(tip.x, tip.y, base.x + perpendicular.x * 4.0f,
                                   base.y + perpendicular.y * 4.0f,
                                   base.x - perpendicular.x * 4.0f,
                                   base.y - perpendicular.y * 4.0f, accent);
        }
    } else if (kind == 2) {
        // 冲刺：饱满的前进箭头 + 速度线
        const auto thick_line = [&renderer, &accent](glory::Vec2 from, glory::Vec2 to,
                                                     float half_width) {
            const glory::Vec2 delta = to - from;
            const float length = delta.length();
            if (length <= 0.001f) {
                return;
            }
            const glory::Vec2 direction = delta * (1.0f / length);
            const glory::Vec2 perpendicular{-direction.y, direction.x};
            const glory::Vec2 a = from + perpendicular * half_width;
            const glory::Vec2 b = from - perpendicular * half_width;
            const glory::Vec2 c = to + perpendicular * half_width;
            const glory::Vec2 d = to - perpendicular * half_width;
            renderer.fill_triangle(a.x, a.y, b.x, b.y, c.x, c.y, accent);
            renderer.fill_triangle(b.x, b.y, d.x, d.y, c.x, c.y, accent);
        };

        thick_line({center.x - r * 0.78f, center.y - r * 0.34f},
                   {center.x - r * 0.24f, center.y - r * 0.34f}, r * 0.07f);
        thick_line({center.x - r * 0.78f, center.y + r * 0.34f},
                   {center.x - r * 0.24f, center.y + r * 0.34f}, r * 0.07f);

        const glory::Vec2 tip{center.x + r * 0.72f, center.y};
        const glory::Vec2 upper{center.x - r * 0.10f, center.y - r * 0.58f};
        const glory::Vec2 lower{center.x - r * 0.10f, center.y + r * 0.58f};
        const glory::Vec2 notch{center.x + r * 0.12f, center.y};
        renderer.fill_triangle(tip.x, tip.y, upper.x, upper.y, notch.x, notch.y, accent);
        renderer.fill_triangle(tip.x, tip.y, notch.x, notch.y, lower.x, lower.y, accent);
    } else {
        // 爆发：同心波环 + 放射线
        for (int ring = 0; ring < 3; ++ring) {
            const float ring_radius = r * (0.32f + 0.22f * static_cast<float>(ring));
            const auto alpha = static_cast<uint8_t>(230 - ring * 65);
            renderer.draw_circle(center.x, center.y, ring_radius,
                                 {accent.r, accent.g, accent.b, alpha}, 40);
        }
        renderer.fill_circle(center.x, center.y, r * 0.14f, accent);
        for (int i = 0; i < 8; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 8.0f;
            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            const glory::Vec2 from = center + direction * (r * 0.78f);
            const glory::Vec2 to = center + direction * (r * 0.98f);
            renderer.draw_line(from.x, from.y, to.x, to.y,
                               {accent.r, accent.g, accent.b, 190});
        }
    }
}

// 普通攻击轨迹：光柱柱身带火焰拖尾，火焰沿柱身向后剥离
void draw_attack_trail(glory::Renderer& renderer, glory::Vec2 center, float aim_angle,
                       float elapsed) {
    constexpr float kPi = 3.14159265359f;
    constexpr float kInnerRadius = glory::config::kPlayerRadius + 4.0f;
    constexpr float kOuterRadius = glory::config::kNormalAttackRange;

    if (elapsed >= kAttackSweepSeconds + kAttackFadeSeconds) {
        return;
    }

    const float half_span = glory::config::kNormalAttackArcDegrees * kPi / 360.0f;
    const float progress = (std::min)(elapsed / kAttackSweepSeconds, 1.0f);
    const float tail_angle = aim_angle - half_span;
    const float head_angle = tail_angle + 2.0f * half_span * progress;
    const float fade =
        elapsed <= kAttackSweepSeconds
            ? 1.0f
            : 1.0f - (elapsed - kAttackSweepSeconds) / kAttackFadeSeconds;

    const auto alpha = [](float value) {
        return static_cast<uint8_t>((std::max)(0.0f, (std::min)(255.0f, value)));
    };
    const auto point_at = [&center](float angle, float radius, float offset) {
        const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
        const glory::Vec2 perpendicular{-direction.y, direction.x};
        return glory::Vec2{center.x + direction.x * radius + perpendicular.x * offset,
                           center.y + direction.y * radius + perpendicular.y * offset};
    };
    const auto beam_half_width = [](float radius_fraction) {
        return 3.5f + 5.5f * radius_fraction;
    };

    // 1. 已扫过区域的余温：很淡的扇面，仅作背景
    const float trail_start = tail_angle + (head_angle - tail_angle) * 0.45f;
    constexpr int kSlices = 18;
    for (int i = 0; i < kSlices; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(kSlices);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(kSlices);
        const float a0 = trail_start + (head_angle - trail_start) * t0;
        const float a1 = trail_start + (head_angle - trail_start) * t1;
        const float strength = t1 * t1;
        const float outer =
            kInnerRadius + (kOuterRadius - kInnerRadius) * (0.35f + 0.65f * strength);

        const glory::Vec2 inner0{center.x + std::cos(a0) * kInnerRadius,
                                 center.y + std::sin(a0) * kInnerRadius};
        const glory::Vec2 outer0{center.x + std::cos(a0) * outer,
                                 center.y + std::sin(a0) * outer};
        const glory::Vec2 inner1{center.x + std::cos(a1) * kInnerRadius,
                                 center.y + std::sin(a1) * kInnerRadius};
        const glory::Vec2 outer1{center.x + std::cos(a1) * outer,
                                 center.y + std::sin(a1) * outer};

        const glory::Color color{185, 48, 12, alpha(42.0f * strength * fade)};
        renderer.fill_triangle(inner0.x, inner0.y, outer0.x, outer0.y, outer1.x, outer1.y,
                               color);
        renderer.fill_triangle(inner0.x, inner0.y, outer1.x, outer1.y, inner1.x, inner1.y,
                               color);
    }

    // 2. 光柱绘制：沿半径方向渐变，中心亮黄、两侧橙红
    const auto draw_beam = [&](float angle, float length, float intensity) {
        constexpr int kBands = 4;
        const float inner_half = beam_half_width(0.0f);
        const float outer_half = beam_half_width(1.0f);

        for (int band = 0; band < kBands; ++band) {
            const float f0 = -1.0f + 2.0f * static_cast<float>(band) / kBands;
            const float f1 = -1.0f + 2.0f * static_cast<float>(band + 1) / kBands;
            const float center_factor = 1.0f - std::fabs((f0 + f1) * 0.5f);
            const float hot = 0.35f + 0.65f * center_factor;

            const glory::Color inner_color{alpha(215.0f + 40.0f * hot),
                                           alpha(75.0f + 150.0f * hot),
                                           alpha(20.0f + 150.0f * hot),
                                           alpha((55.0f + 150.0f * hot) * intensity)};
            const glory::Color outer_color{alpha(190.0f + 50.0f * hot),
                                           alpha(55.0f + 100.0f * hot),
                                           alpha(12.0f + 80.0f * hot),
                                           alpha((20.0f + 65.0f * hot) * intensity)};

            const glory::Vec2 in0 = point_at(angle, kInnerRadius, inner_half * f0);
            const glory::Vec2 in1 = point_at(angle, kInnerRadius, inner_half * f1);
            const glory::Vec2 out0 = point_at(angle, length, outer_half * f0);
            const glory::Vec2 out1 = point_at(angle, length, outer_half * f1);

            renderer.fill_triangle_gradient(in0.x, in0.y, inner_color, in1.x, in1.y,
                                            inner_color, out1.x, out1.y, outer_color);
            renderer.fill_triangle_gradient(in0.x, in0.y, inner_color, out1.x, out1.y,
                                            outer_color, out0.x, out0.y, outer_color);
        }
    };

    // 头部后方的残影光柱，形成柱身拖尾
    for (int k = 3; k >= 1; --k) {
        const float angle = head_angle - 0.055f * static_cast<float>(k);
        const float length =
            kInnerRadius + (kOuterRadius - kInnerRadius) * (1.0f - 0.12f * k);
        draw_beam(angle, length, (0.42f - 0.09f * k) * fade);
    }
    draw_beam(head_angle, kOuterRadius, 0.95f * fade);

    // 柱身沿途的辉光
    for (int i = 0; i < 3; ++i) {
        const float radius_fraction = 0.3f + 0.25f * static_cast<float>(i);
        const glory::Vec2 position =
            point_at(head_angle,
                     kInnerRadius + (kOuterRadius - kInnerRadius) * radius_fraction, 0.0f);
        renderer.draw_glow(position.x, position.y, 20.0f + 16.0f * radius_fraction,
                           {255, 120, 40, alpha(60.0f * fade)});
    }

    // 3. 柱身火焰：沿半径多个站点，火舌从柱身向后剥离
    constexpr int kStations = 7;
    for (int station = 0; station < kStations; ++station) {
        const float radius_fraction =
            (static_cast<float>(station) + 0.6f) / static_cast<float>(kStations);
        const float radius =
            kInnerRadius + (kOuterRadius - kInnerRadius) * radius_fraction;

        for (int k = 0; k < 3; ++k) {
            const float lag = (0.045f + 0.055f * static_cast<float>(k)) *
                              (0.7f + 0.6f * radius_fraction);
            const float angle = head_angle - lag;
            const float flicker =
                0.65f + 0.35f * std::sin(elapsed * 70.0f +
                                         static_cast<float>(station) * 1.7f +
                                         static_cast<float>(k) * 2.3f);
            const float length =
                (7.0f + 26.0f * radius_fraction) * flicker * (1.0f - 0.2f * k);

            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            const glory::Vec2 backward{std::sin(angle), -std::cos(angle)};
            const glory::Vec2 base{center.x + direction.x * radius,
                                   center.y + direction.y * radius};
            const float side = 2.5f + 4.5f * radius_fraction;
            const glory::Vec2 tip{base.x + backward.x * length,
                                  base.y + backward.y * length};
            const glory::Vec2 left{base.x + direction.x * side,
                                   base.y + direction.y * side};
            const glory::Vec2 right{base.x - direction.x * side,
                                    base.y - direction.y * side};

            const uint8_t flame_alpha =
                alpha(205.0f * fade * flicker * (1.0f - 0.22f * k));
            renderer.fill_triangle_gradient(
                tip.x, tip.y, {185, 38, 10, 0}, left.x, left.y,
                {255, 215, 130, flame_alpha}, right.x, right.y,
                {255, 160, 55, flame_alpha});

            if (k == 0) {
                const glory::Vec2 core_tip{base.x + backward.x * length * 0.55f,
                                           base.y + backward.y * length * 0.55f};
                renderer.fill_triangle_gradient(
                    core_tip.x, core_tip.y, {255, 150, 40, 0}, left.x, left.y,
                    {255, 245, 205, flame_alpha}, right.x, right.y,
                    {255, 230, 170, flame_alpha});
            }
        }
    }

    // 4. 沿柱身飞散的火星
    constexpr int kEmbers = 22;
    for (int i = 0; i < kEmbers; ++i) {
        const float seed0 = std::sin(static_cast<float>(i) * 91.7f) * 43758.5453f;
        const float lane = seed0 - std::floor(seed0);
        const float seed1 = std::sin(static_cast<float>(i) * 47.3f) * 13758.113f;
        const float radius_fraction = 0.15f + 0.8f * (seed1 - std::floor(seed1));
        const float lag = (0.06f + 0.30f * lane) * (0.6f + 0.7f * radius_fraction);
        const float angle = head_angle - lag;
        const float radius =
            kInnerRadius + (kOuterRadius - kInnerRadius) * radius_fraction;
        const glory::Vec2 position = point_at(angle, radius, (lane - 0.5f) * 10.0f);
        renderer.fill_circle(position.x, position.y, 0.8f + 1.6f * lane,
                             {255, 205, 120, alpha(170.0f * (1.0f - lane) * fade)});
    }
}

// E 冲刺拖尾：多层光带 + 速度线 + 残影 + 飞散火星 + 起步冲击环
void draw_dash_trail(glory::Renderer& renderer, glory::Vec2 start, glory::Vec2 end,
                     float elapsed) {
    const float fade = 1.0f - elapsed / kDashTrailSeconds;
    if (fade <= 0.0f) {
        return;
    }

    const glory::Vec2 offset = end - start;
    const glory::Vec2 direction = offset.normalized();
    if (direction.length_squared() < 1e-6f) {
        return;
    }
    const glory::Vec2 perpendicular{-direction.y, direction.x};

    const auto draw_quad = [&](glory::Vec2 from, glory::Vec2 to, float half_width,
                               glory::Color color) {
        const glory::Vec2 a = from + perpendicular * half_width;
        const glory::Vec2 b = from - perpendicular * half_width;
        const glory::Vec2 c = to - perpendicular * half_width;
        const glory::Vec2 d = to + perpendicular * half_width;
        renderer.fill_triangle(a.x, a.y, b.x, b.y, c.x, c.y, color);
        renderer.fill_triangle(a.x, a.y, c.x, c.y, d.x, d.y, color);
    };

    // 主体光带：尾部淡出、宽度向头部扩张
    constexpr int kSegments = 16;
    for (int i = 0; i < kSegments; ++i) {
        const float t0 = static_cast<float>(i) / kSegments;
        const float t1 = static_cast<float>(i + 1) / kSegments;
        const float strength = t1 * t1;
        const float width_scale = 0.18f + 0.82f * t1;
        const glory::Vec2 from = start + offset * t0;
        const glory::Vec2 to = start + offset * t1;

        draw_quad(from, to, glory::config::kPlayerRadius * 1.5f * width_scale,
                  {120, 170, 255, clamp_alpha(40.0f * strength * fade)});
        draw_quad(from, to, glory::config::kPlayerRadius * width_scale,
                  {220, 235, 255, clamp_alpha(110.0f * strength * fade)});
        draw_quad(from, to, 6.0f * width_scale,
                  {255, 255, 255, clamp_alpha(220.0f * strength * fade)});
    }

    // 速度线：偏移在两侧的细长光条
    constexpr int kStreaks = 6;
    for (int i = 0; i < kStreaks; ++i) {
        const float lane = static_cast<float>(i) / static_cast<float>(kStreaks - 1) * 2.0f - 1.0f;
        const float side = lane * glory::config::kPlayerRadius * 1.15f;
        const float tail = 0.25f + 0.35f * (1.0f - std::fabs(lane));
        const glory::Vec2 from = start + offset * tail + perpendicular * side;
        const glory::Vec2 to = end + perpendicular * side;
        draw_quad(from, to, 1.5f, {235, 248, 255, clamp_alpha(130.0f * fade)});
    }

    // 残影：沿路径分布、逐渐变淡的身位圆
    for (int i = 0; i < 3; ++i) {
        const float t = 0.28f + 0.22f * static_cast<float>(i);
        const glory::Vec2 ghost = start + offset * t;
        const float ghost_fade = fade * (0.16f + 0.12f * static_cast<float>(i));
        const float ghost_radius =
            glory::config::kPlayerRadius * (0.75f - 0.15f * static_cast<float>(i));
        renderer.fill_circle(ghost.x, ghost.y, ghost_radius,
                             {210, 235, 255, clamp_alpha(60.0f * ghost_fade)});
        renderer.draw_circle(ghost.x, ghost.y, ghost_radius,
                             {240, 250, 255, clamp_alpha(120.0f * ghost_fade)}, 24);
    }

    // 飞散火星
    constexpr int kSparks = 12;
    for (int i = 0; i < kSparks; ++i) {
        const float seed = std::sin(static_cast<float>(i) * 127.1f) * 43758.5453f;
        const float lane = seed - std::floor(seed) - 0.5f;
        const float along = std::fmod(0.2f + std::fabs(lane) * 1.4f + elapsed * 2.2f, 1.0f);
        const glory::Vec2 position = start + offset * along +
                                     perpendicular *
                                         (lane * glory::config::kPlayerRadius * 2.0f);
        const float spark_fade = fade * (1.0f - along);
        renderer.fill_circle(position.x, position.y, 1.0f + 1.5f * (1.0f - along),
                             {255, 255, 255, clamp_alpha(200.0f * spark_fade)});
    }

    // 起步冲击环
    const float ring_progress = (std::min)(1.0f, elapsed / 0.12f);
    if (ring_progress < 1.0f) {
        const float ring_radius = glory::config::kPlayerRadius * (0.4f + 1.8f * ring_progress);
        renderer.draw_circle(start.x, start.y, ring_radius,
                             {220, 240, 255, clamp_alpha(200.0f * (1.0f - ring_progress))}, 32);
    }
}

// Q 主要技能：召唤法阵——冲击环、三层符文圈、五芒星、火舌与环绕光粒
void draw_fire_zone(glory::Renderer& renderer, glory::Vec2 center, float radius, float elapsed,
                    float duration) {
    const float progress = elapsed / duration;
    if (progress >= 1.0f) {
        return;
    }

    const float fade = 1.0f - progress;
    const float grow = (std::min)(1.0f, progress / 0.2f);
    const float current_radius = radius * (0.2f + 0.8f * grow);
    const float pulse = 0.8f + 0.2f * std::sin(elapsed * 24.0f);
    // 释放瞬间的亮度尖峰
    const float release = progress < 0.16f ? 1.0f + 0.8f * (0.16f - progress) / 0.16f : 1.0f;

    // 召唤冲击环
    const float shock = (std::min)(1.0f, progress / 0.3f);
    if (shock < 1.0f) {
        const float shock_radius = radius * (0.15f + 1.15f * shock);
        renderer.draw_circle(center.x, center.y, shock_radius,
                             {255, 220, 130, clamp_alpha(230.0f * (1.0f - shock))}, 56);
        renderer.draw_circle(center.x, center.y, shock_radius * 0.88f,
                             {255, 140, 50, clamp_alpha(150.0f * (1.0f - shock))}, 48);
    }

    // 地面光晕，多层叠加
    renderer.fill_circle(center.x, center.y, current_radius,
                         {255, 50, 15, clamp_alpha(55.0f * fade * pulse * release)});
    renderer.fill_circle(center.x, center.y, current_radius * 0.82f,
                         {255, 95, 30, clamp_alpha(75.0f * fade * pulse * release)});
    renderer.fill_circle(center.x, center.y, current_radius * 0.58f,
                         {255, 150, 55, clamp_alpha(90.0f * fade * release)});
    renderer.fill_circle(center.x, center.y, current_radius * 0.3f,
                         {255, 225, 140, clamp_alpha(115.0f * fade * release)});

    // 三层反向旋转的虚线符文圈
    const auto dashed_ring = [&](float ring_radius, int segments, float rotation,
                                 float dash_ratio, glory::Color color) {
        const float step = kPi2 / static_cast<float>(segments);
        for (int i = 0; i < segments; ++i) {
            const float a0 = rotation + step * static_cast<float>(i);
            const float a1 = a0 + step * dash_ratio;
            const glory::Vec2 from{center.x + std::cos(a0) * ring_radius,
                                   center.y + std::sin(a0) * ring_radius};
            const glory::Vec2 to{center.x + std::cos(a1) * ring_radius,
                                 center.y + std::sin(a1) * ring_radius};
            renderer.draw_line(from.x, from.y, to.x, to.y, color);
        }
    };

    dashed_ring(current_radius, 48, elapsed * 1.2f, 0.5f,
                {255, 210, 110, clamp_alpha(220.0f * fade)});
    dashed_ring(current_radius * 0.78f, 32, -elapsed * 1.9f, 0.45f,
                {255, 160, 60, clamp_alpha(190.0f * fade)});
    dashed_ring(current_radius * 0.54f, 20, elapsed * 2.6f, 0.4f,
                {255, 190, 90, clamp_alpha(160.0f * fade)});

    // 符文刻线：24 条细线 + 4 条主刻线
    for (int i = 0; i < 24; ++i) {
        const float angle = kPi2 * static_cast<float>(i) / 24.0f + elapsed * 1.1f;
        const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
        const glory::Vec2 from = center + direction * (current_radius * 0.84f);
        const glory::Vec2 to = center + direction * (current_radius * 0.94f);
        renderer.draw_line(from.x, from.y, to.x, to.y,
                           {255, 190, 90, clamp_alpha(170.0f * fade)});
    }
    for (int i = 0; i < 4; ++i) {
        const float angle = kPi2 * static_cast<float>(i) / 4.0f + elapsed * 0.6f;
        const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
        const glory::Vec2 from = center + direction * (current_radius * 0.8f);
        const glory::Vec2 to = center + direction * (current_radius * 0.98f);
        renderer.draw_line(from.x, from.y, to.x, to.y,
                           {255, 235, 160, clamp_alpha(230.0f * fade)});
    }

    // 旋转五芒星与顶点符文节点
    const float star_radius = current_radius * 0.5f;
    const float star_rotation = elapsed * 0.8f;
    const uint8_t star_alpha = clamp_alpha(170.0f * fade);
    glory::Vec2 star[5];
    for (int i = 0; i < 5; ++i) {
        const float angle = kPi2 * static_cast<float>(i) / 5.0f + star_rotation;
        star[i] = center + glory::Vec2{std::cos(angle), std::sin(angle)} * star_radius;
    }
    for (int i = 0; i < 5; ++i) {
        const glory::Vec2& a = star[i];
        const glory::Vec2& b = star[(i + 2) % 5];
        renderer.draw_line(a.x, a.y, b.x, b.y, {255, 175, 75, star_alpha});
        renderer.fill_circle(a.x, a.y, 3.0f,
                             {255, 220, 140, clamp_alpha(200.0f * fade)});
    }

    // 中心脉动核心
    const float core_radius = current_radius * (0.12f + 0.03f * std::sin(elapsed * 30.0f));
    renderer.fill_circle(center.x, center.y, core_radius,
                         {255, 245, 200, clamp_alpha(200.0f * fade)});

    // 双层火舌：外层与内层反向旋转
    const auto flames = [&](int count, float ring_ratio, float tip_extra, float rotation,
                            float phase, glory::Color color) {
        for (int i = 0; i < count; ++i) {
            const float angle =
                kPi2 * static_cast<float>(i) / static_cast<float>(count) + rotation;
            const float flicker =
                0.7f + 0.3f * std::sin(elapsed * 30.0f + phase + static_cast<float>(i) * 1.7f);
            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            const glory::Vec2 perpendicular{-direction.y, direction.x};
            const glory::Vec2 base = center + direction * (current_radius * ring_ratio);
            const glory::Vec2 left = base + perpendicular * (5.0f * flicker);
            const glory::Vec2 right = base - perpendicular * (5.0f * flicker);
            const glory::Vec2 tip = center + direction * (current_radius + tip_extra * flicker);
            renderer.fill_triangle(tip.x, tip.y, left.x, left.y, right.x, right.y, color);
        }
    };

    flames(20, 0.85f, 16.0f, elapsed * 3.4f, 0.0f,
           {255, 140, 45, clamp_alpha(180.0f * fade)});
    flames(12, 0.5f, 9.0f, -elapsed * 5.0f, 2.0f,
           {255, 220, 130, clamp_alpha(155.0f * fade)});

    // 向外飘散的火星
    constexpr int kEmbers = 22;
    for (int i = 0; i < kEmbers; ++i) {
        const float seed = static_cast<float>(i) * 0.61803398875f;
        const float angle = kPi2 * (seed + elapsed * 0.55f);
        const float climb = std::fmod(seed * 3.7f + elapsed * 1.8f, 1.0f);
        const float distance = current_radius * (0.15f + 0.95f * climb);
        const glory::Vec2 position =
            center + glory::Vec2{std::cos(angle), std::sin(angle)} * distance;
        const float ember_fade = fade * (1.0f - climb);
        renderer.fill_circle(position.x, position.y, 1.5f + 2.0f * (1.0f - climb),
                             {255, 215, 130, clamp_alpha(190.0f * ember_fade)});
    }

    // 环绕法阵的光粒
    constexpr int kOrbiters = 10;
    for (int i = 0; i < kOrbiters; ++i) {
        const float seed = static_cast<float>(i) * 0.61803398875f;
        const float orbit_radius = current_radius * (0.4f + 0.5f * seed);
        const float angle = kPi2 * (seed + elapsed * (1.2f + 0.5f * seed));
        const glory::Vec2 position =
            center + glory::Vec2{std::cos(angle), std::sin(angle)} * orbit_radius;
        renderer.fill_circle(position.x, position.y, 2.0f,
                             {255, 230, 160, clamp_alpha(170.0f * fade)});
        renderer.fill_circle(position.x, position.y, 4.0f,
                             {255, 180, 90, clamp_alpha(50.0f * fade)});
    }
}

// R 核心技能：深色火焰像海浪一样从内向外层层喷发
void draw_fire_burst(glory::Renderer& renderer, glory::Vec2 center, float radius, float elapsed,
                     float duration) {
    const float progress = elapsed / duration;
    if (progress >= 1.0f) {
        return;
    }

    const float fade = 1.0f - progress;

    // 地面灼烧
    renderer.fill_circle(center.x, center.y, radius * 1.05f,
                         {85, 6, 3, clamp_alpha(45.0f * fade)});

    // 中心余烬
    const float core_fade = fade * fade;
    renderer.fill_circle(center.x, center.y, radius * 0.22f,
                         {150, 25, 8, clamp_alpha(120.0f * core_fade)});
    renderer.fill_circle(center.x, center.y, radius * 0.1f,
                         {230, 70, 20, clamp_alpha(170.0f * core_fade)});

    // 四道依次出发的火浪
    constexpr int kWaves = 4;
    constexpr int kSegments = 64;
    constexpr int kBandRings = 5;
    constexpr float kWaveLife = 0.5f;

    for (int w = 0; w < kWaves; ++w) {
        const float local = elapsed - 0.07f * static_cast<float>(w);
        if (local <= 0.0f) {
            continue;
        }
        const float wave_progress = local / kWaveLife;
        if (wave_progress >= 1.0f) {
            continue;
        }

        const float wave_fade = 1.0f - wave_progress;
        const float expand = 1.0f - (1.0f - wave_progress) * (1.0f - wave_progress);
        const float outer = radius * (0.1f + 0.95f * expand);
        const float inner =
            (std::max)(0.0f, outer - radius * (0.18f + 0.24f * expand));
        const float wobble = radius * 0.035f * expand;

        // 浪身：从内到外逐层变亮，形成推进的浪带
        for (int band = 0; band < kBandRings; ++band) {
            const float t = static_cast<float>(band) / static_cast<float>(kBandRings - 1);
            const float ring_radius = inner + (outer - inner) * t;
            const float intensity = (0.25f + 0.75f * t) * wave_fade;
            const glory::Color color{static_cast<uint8_t>(150 + 105 * t),
                                     static_cast<uint8_t>(25 + 90 * t),
                                     static_cast<uint8_t>(8 + 20 * t),
                                     clamp_alpha(155.0f * intensity)};

            for (int s = 0; s < kSegments; ++s) {
                const float a0 = kPi2 * static_cast<float>(s) / kSegments;
                const float a1 = kPi2 * static_cast<float>(s + 1) / kSegments;
                const float r0 = ring_radius + wobble * std::sin(a0 * 5.0f + elapsed * 2.0f +
                                                                 static_cast<float>(w) * 1.7f);
                const float r1 = ring_radius + wobble * std::sin(a1 * 5.0f + elapsed * 2.0f +
                                                                 static_cast<float>(w) * 1.7f);
                const glory::Vec2 from{center.x + std::cos(a0) * r0,
                                       center.y + std::sin(a0) * r0};
                const glory::Vec2 to{center.x + std::cos(a1) * r1,
                                     center.y + std::sin(a1) * r1};
                renderer.draw_line(from.x, from.y, to.x, to.y, color);
            }
        }

        // 浪尖：高亮弧线
        for (int crest = 0; crest < 2; ++crest) {
            const float crest_radius = outer - 2.0f * static_cast<float>(crest);
            const glory::Color color{255, 150, 60, clamp_alpha(220.0f * wave_fade)};
            for (int s = 0; s < kSegments; ++s) {
                const float a0 = kPi2 * static_cast<float>(s) / kSegments;
                const float a1 = kPi2 * static_cast<float>(s + 1) / kSegments;
                const float r0 = crest_radius + wobble * std::sin(a0 * 5.0f + elapsed * 2.0f +
                                                                  static_cast<float>(w) * 1.7f);
                const float r1 = crest_radius + wobble * std::sin(a1 * 5.0f + elapsed * 2.0f +
                                                                  static_cast<float>(w) * 1.7f);
                const glory::Vec2 from{center.x + std::cos(a0) * r0,
                                       center.y + std::sin(a0) * r0};
                const glory::Vec2 to{center.x + std::cos(a1) * r1,
                                     center.y + std::sin(a1) * r1};
                renderer.draw_line(from.x, from.y, to.x, to.y, color);
            }
        }

        // 浪尖上的火舌
        constexpr int kFlames = 22;
        for (int i = 0; i < kFlames; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / kFlames + elapsed * 1.4f +
                                static_cast<float>(w) * 0.5f;
            const float flicker =
                0.7f + 0.3f * std::sin(elapsed * 36.0f + static_cast<float>(i) * 1.9f);
            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            const glory::Vec2 perpendicular{-direction.y, direction.x};

            const glory::Vec2 base = center + direction * (outer * 0.98f);
            const glory::Vec2 tip =
                center + direction * (outer + radius * 0.18f * flicker * expand);
            const glory::Vec2 left = base + perpendicular * (5.0f * flicker);
            const glory::Vec2 right = base - perpendicular * (5.0f * flicker);
            renderer.fill_triangle(tip.x, tip.y, left.x, left.y, right.x, right.y,
                                   {190, 40, 14, clamp_alpha(195.0f * wave_fade)});
        }

        // 浪尖前方飞散的碎火
        constexpr int kSparks = 14;
        for (int i = 0; i < kSparks; ++i) {
            const float seed =
                std::sin(static_cast<float>(i) * 47.3f + static_cast<float>(w) * 11.1f) *
                43758.5453f;
            const float lane = seed - std::floor(seed);
            const float angle = kPi2 * lane + elapsed * 1.2f;
            const float distance = outer + radius * 0.12f * lane * expand;
            const glory::Vec2 position =
                center + glory::Vec2{std::cos(angle), std::sin(angle)} * distance;
            renderer.fill_circle(position.x, position.y, 1.5f + 1.5f * lane,
                                 {255, 120, 45, clamp_alpha(190.0f * wave_fade)});
        }
    }
}

} // namespace glory::characters::gloryn
