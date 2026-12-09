#include "glory/characters/panyue/panyue_client.h"

#include <algorithm>
#include <cmath>

namespace glory::characters::panyue {
namespace {

constexpr float kPi2 = 6.28318530718f;

uint8_t a8(float value) {
    return static_cast<uint8_t>(std::clamp(value, 0.0f, 255.0f));
}

glory::Color earth(float alpha) {
    return {205, 170, 90, a8(alpha)};
}

glory::Color deep_earth(float alpha) {
    return {120, 88, 48, a8(alpha)};
}

glory::Color dust(float alpha) {
    return {190, 172, 135, a8(alpha)};
}

glory::Color light_stone(float alpha) {
    return {245, 225, 175, a8(alpha)};
}

// 稳定的伪随机，避免每帧跳动
float hash01(int value) {
    float x = std::sin(static_cast<float>(value) * 12.9898f) * 43758.5453f;
    return x - std::floor(x);
}

void draw_arc(glory::Renderer& renderer, glory::Vec2 center, float radius, float a0, float a1,
              glory::Color color, int segments) {
    for (int i = 0; i < segments; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(segments);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(segments);
        const float angle0 = a0 + (a1 - a0) * t0;
        const float angle1 = a0 + (a1 - a0) * t1;
        renderer.draw_line(center.x + std::cos(angle0) * radius,
                           center.y + std::sin(angle0) * radius,
                           center.x + std::cos(angle1) * radius,
                           center.y + std::sin(angle1) * radius, color);
    }
}

void draw_rock_shard(glory::Renderer& renderer, glory::Vec2 center, float angle, float length,
                     float width, glory::Color color) {
    const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
    const glory::Vec2 side{-direction.y, direction.x};
    const glory::Vec2 tip = center + direction * length;
    const glory::Vec2 a = center + side * width;
    const glory::Vec2 b = center - side * width;
    renderer.fill_triangle(tip.x, tip.y, a.x, a.y, b.x, b.y, color);
}

} // namespace

void draw_attack_smash(glory::Renderer& renderer, glory::Vec2 center, float aim_angle,
                       float elapsed) {
    constexpr float kLifetime = 0.18f;
    if (elapsed < 0.0f || elapsed > kLifetime) {
        return;
    }
    const float thrust = std::clamp(elapsed / 0.06f, 0.0f, 1.0f);
    const float fade =
        1.0f - std::clamp((elapsed - 0.07f) / (kLifetime - 0.07f), 0.0f, 1.0f);
    const glory::Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    const glory::Vec2 side{-direction.y, direction.x};
    const float reach = 22.0f + 52.0f * thrust;
    const glory::Vec2 front = center + direction * reach;

    // 盾牌本体：迎向目标的长方形盾面
    const float half_w = 30.0f;
    const float half_h = 18.0f;
    const glory::Vec2 a = front - direction * half_h + side * half_w;
    const glory::Vec2 b = front + direction * half_h + side * half_w;
    const glory::Vec2 c = front + direction * half_h - side * half_w;
    const glory::Vec2 d = front - direction * half_h - side * half_w;
    renderer.fill_triangle(a.x, a.y, b.x, b.y, c.x, c.y, earth(235.0f * fade));
    renderer.fill_triangle(a.x, a.y, c.x, c.y, d.x, d.y, deep_earth(235.0f * fade));
    renderer.draw_line(a.x, a.y, d.x, d.y, light_stone(220.0f * fade));
    renderer.draw_line(b.x, b.y, c.x, c.y, deep_earth(220.0f * fade));
    renderer.fill_circle(front.x, front.y, 8.0f, light_stone(235.0f * fade));
    renderer.fill_circle(front.x, front.y, 4.0f, earth(245.0f * fade));

    // 盾击冲击波
    const float impact = std::clamp((elapsed - 0.03f) / 0.12f, 0.0f, 1.0f);
    if (impact > 0.0f) {
        const glory::Vec2 burst = front + direction * 10.0f;
        const float ring = 14.0f + 30.0f * impact;
        draw_arc(renderer, burst, ring, aim_angle - 0.85f, aim_angle + 0.85f,
                 earth(210.0f * (1.0f - impact)), 12);
        draw_arc(renderer, burst, ring + 8.0f, aim_angle - 0.65f, aim_angle + 0.65f,
                 light_stone(140.0f * (1.0f - impact)), 10);
        for (int i = -2; i <= 2; ++i) {
            const float angle = aim_angle + static_cast<float>(i) * 0.28f;
            draw_rock_shard(renderer, burst, angle, 14.0f + 10.0f * (1.0f - impact), 4.5f,
                            earth(200.0f * (1.0f - impact)));
        }
    }

    // 前推尘浪
    for (int i = 0; i < 7; ++i) {
        const float t = hash01(i * 11 + 2) - 0.5f;
        const glory::Vec2 p =
            center + direction * (20.0f + 46.0f * thrust) + side * (t * 36.0f);
        renderer.fill_circle(p.x, p.y, 2.8f + 2.4f * hash01(i * 5 + 4), dust(120.0f * fade));
    }
}

void draw_earth_wave(glory::Renderer& renderer, glory::Vec2 start, glory::Vec2 end, float width,
                     float elapsed, float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const glory::Vec2 delta = end - start;
    const float length = delta.length();
    if (length <= 0.5f) {
        return;
    }
    const float progress = std::clamp(elapsed / duration, 0.0f, 1.0f);
    const glory::Vec2 direction = delta * (1.0f / length);
    const glory::Vec2 perpendicular{-direction.y, direction.x};
    const glory::Vec2 center = start + delta * progress;
    const float half = width * 0.5f;
    const float fade = 1.0f - progress * 0.55f;

    // 身后裂开的地面
    for (int i = 1; i <= 6; ++i) {
        const float back = static_cast<float>(i) * 16.0f;
        const float alpha = 90.0f * (1.0f - static_cast<float>(i) / 7.0f) * fade;
        const glory::Vec2 a = center - direction * back - perpendicular * half;
        const glory::Vec2 b = center - direction * back + perpendicular * half;
        renderer.draw_line(a.x, a.y, b.x, b.y, deep_earth(alpha));
    }

    // 波前岩刺
    for (int i = -3; i <= 3; ++i) {
        const float t = static_cast<float>(i) / 3.0f;
        const glory::Vec2 base = center + perpendicular * (half * t);
        const float spike = 18.0f + 12.0f * (1.0f - std::abs(t)) * (0.6f + 0.4f * fade);
        draw_rock_shard(renderer, base, std::atan2(direction.y, direction.x) + t * 0.3f, spike,
                        5.0f, earth(220.0f * fade));
        draw_rock_shard(renderer, base, std::atan2(direction.y, direction.x) - t * 0.3f,
                        spike * 0.65f, 3.5f, deep_earth(190.0f * fade));
    }

    // 尘浪
    for (int i = 0; i < 10; ++i) {
        const float t = hash01(i * 11 + 2) - 0.5f;
        const glory::Vec2 p = center + perpendicular * (half * 1.4f * t) -
                              direction * (8.0f + 18.0f * hash01(i * 5 + 4));
        renderer.fill_circle(p.x, p.y, 3.0f + 3.0f * hash01(i * 3 + 7),
                             dust(90.0f * fade));
    }

    // 中心光晕
    renderer.draw_glow(center.x, center.y, half * 1.2f, {205, 170, 90, a8(70.0f * fade)});
}

void draw_stone_bulwark(glory::Renderer& renderer, glory::Vec2 center, float radius,
                        float elapsed, float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const float progress = std::clamp(elapsed / duration, 0.0f, 1.0f);
    const float fade = 1.0f - progress * 0.35f;

    renderer.draw_glow(center.x, center.y, radius * 1.05f, {200, 165, 90, a8(70.0f * fade)});

    // 地面基环
    draw_arc(renderer, center, radius, 0.0f, kPi2, earth(200.0f * fade), 48);
    draw_arc(renderer, center, radius * 0.88f, 0.0f, kPi2, deep_earth(170.0f * fade), 44);

    // 环绕的立石
    for (int i = 0; i < 8; ++i) {
        const float angle = elapsed * 1.1f + kPi2 * static_cast<float>(i) / 8.0f;
        const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
        const glory::Vec2 base = center + direction * (radius * 0.82f);
        draw_rock_shard(renderer, base, angle, 16.0f, 5.0f, earth(210.0f * fade));
        renderer.fill_circle(base.x, base.y, 2.2f, light_stone(170.0f * fade));
    }

    // 周期性岩刺脉冲
    const float pulse = std::fmod(elapsed, 0.6f) / 0.6f;
    for (int i = 0; i < 8; ++i) {
        const float angle = kPi2 * static_cast<float>(i) / 8.0f + 0.3f;
        const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
        const glory::Vec2 base = center + direction * (radius * (0.55f + 0.2f * pulse));
        draw_rock_shard(renderer, base, angle, 10.0f + 18.0f * pulse, 4.0f,
                        dust(190.0f * (1.0f - pulse)));
    }
}

void draw_earthquake(glory::Renderer& renderer, glory::Vec2 center, float radius, float elapsed,
                     float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const float global = std::clamp(elapsed / duration, 0.0f, 1.0f);
    renderer.draw_glow(center.x, center.y, radius * 1.15f, {215, 175, 90, a8(85.0f * (1.0f - global * 0.5f))});

    // 三段地震波
    for (int pulse = 0; pulse < 3; ++pulse) {
        const float t = (elapsed - static_cast<float>(pulse) * 0.7f) / 0.9f;
        if (t < 0.0f || t > 1.0f) {
            continue;
        }
        const float ring_radius = radius * (0.22f + 0.86f * t);
        const float alpha = (1.0f - t) * (1.0f - global * 0.2f);
        renderer.draw_circle(center.x, center.y, ring_radius, earth(230.0f * alpha), 48);
        renderer.draw_circle(center.x, center.y, ring_radius * 0.9f, light_stone(140.0f * alpha),
                             44);
        renderer.draw_circle(center.x, center.y, ring_radius * 0.78f, deep_earth(180.0f * alpha),
                             40);
    }

    // 放射地裂
    for (int i = 0; i < 12; ++i) {
        const float angle = kPi2 * static_cast<float>(i) / 12.0f + 0.15f;
        const float inner = radius * (0.18f + 0.35f * global);
        const float outer = radius * (0.45f + 0.55f * global) *
                            (0.7f + 0.3f * hash01(i * 7 + 1));
        const glory::Vec2 a{center.x + std::cos(angle) * inner,
                            center.y + std::sin(angle) * inner};
        const glory::Vec2 b{center.x + std::cos(angle) * outer,
                            center.y + std::sin(angle) * outer};
        renderer.draw_line(a.x, a.y, b.x, b.y, deep_earth(190.0f * (1.0f - global * 0.5f)));
    }

    // 飞溅碎石
    for (int i = 0; i < 14; ++i) {
        const float angle = kPi2 * hash01(i * 13 + 3);
        const float distance = radius * (0.25f + 0.8f * global) *
                               (0.6f + 0.4f * hash01(i * 5 + 2));
        const glory::Vec2 p{center.x + std::cos(angle) * distance,
                            center.y + std::sin(angle) * distance};
        renderer.fill_circle(p.x, p.y, 2.2f + 2.5f * hash01(i * 3 + 9),
                             earth(180.0f * (1.0f - global)));
    }

    // 中央塌陷感
    if (global < 0.5f) {
        const float t = global / 0.5f;
        renderer.draw_circle(center.x, center.y, radius * (0.15f + 0.2f * t),
                             light_stone(160.0f * (1.0f - t)), 32);
    }
}

void draw_skill_icon(glory::Renderer& renderer, glory::Vec2 center, float radius, SkillSlot slot,
                     const glory::Color& accent) {
    renderer.fill_circle(center.x, center.y, radius, {20, 20, 24, 255});
    renderer.draw_circle(center.x, center.y, radius, accent, 40);
    renderer.draw_circle(center.x, center.y, radius - 4.5f, {48, 44, 36, 220}, 40);
    const float r = radius - 12.0f;

    if (slot == SkillSlot::NormalAttack) {
        // 重岩锤
        renderer.fill_rect(center.x - r * 0.12f, center.y - r * 0.15f, r * 0.24f, r * 1.05f,
                           deep_earth(230));
        renderer.fill_rect(center.x - r * 0.72f, center.y - r * 0.75f, r * 1.44f, r * 0.6f,
                           accent);
        renderer.fill_rect(center.x - r * 0.72f, center.y - r * 0.75f, r * 1.44f, r * 0.2f,
                           light_stone(210));
    } else if (slot == SkillSlot::SkillQ) {
        // 地裂波：地面裂纹 + 推进箭头
        for (int i = -1; i <= 1; ++i) {
            const float y = center.y + static_cast<float>(i) * r * 0.35f;
            renderer.draw_line(center.x - r * 0.85f, y, center.x + r * 0.55f,
                               y + static_cast<float>(i) * r * 0.12f, accent);
        }
        renderer.fill_triangle(center.x + r * 0.9f, center.y, center.x + r * 0.45f,
                               center.y - r * 0.28f, center.x + r * 0.45f,
                               center.y + r * 0.28f, accent);
        renderer.draw_line(center.x - r * 0.3f, center.y - r * 0.6f, center.x - r * 0.1f,
                           center.y + r * 0.6f, deep_earth(220));
    } else if (slot == SkillSlot::SkillE) {
        // 盾
        renderer.fill_triangle(center.x - r * 0.7f, center.y - r * 0.55f,
                               center.x + r * 0.7f, center.y - r * 0.55f, center.x,
                               center.y + r * 0.85f, accent);
        renderer.fill_triangle(center.x - r * 0.32f, center.y - r * 0.25f,
                               center.x + r * 0.32f, center.y - r * 0.25f, center.x,
                               center.y + r * 0.4f, light_stone(220));
    } else {
        // 大地震怒：多层环 + 放射裂纹
        renderer.draw_circle(center.x, center.y, r * 0.88f, accent, 36);
        renderer.draw_circle(center.x, center.y, r * 0.58f, accent, 30);
        renderer.draw_circle(center.x, center.y, r * 0.3f, accent, 24);
        for (int i = 0; i < 8; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 8.0f;
            const glory::Vec2 d{std::cos(angle), std::sin(angle)};
            const glory::Vec2 a = center + d * (r * 0.34f);
            const glory::Vec2 b = center + d * (r * 0.82f);
            renderer.draw_line(a.x, a.y, b.x, b.y, deep_earth(220));
        }
        renderer.fill_circle(center.x, center.y, r * 0.14f, light_stone(235));
    }
}

} // namespace glory::characters::panyue
