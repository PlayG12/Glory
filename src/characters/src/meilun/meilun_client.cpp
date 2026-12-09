#include "glory/characters/meilun/meilun_client.h"

#include <algorithm>
#include <cmath>

namespace glory::characters::meilun {
namespace {

constexpr float kPi2 = 6.28318530718f;

uint8_t a8(float value) {
    return static_cast<uint8_t>(std::clamp(value, 0.0f, 255.0f));
}

glory::Color water(float alpha) {
    return {120, 205, 255, a8(alpha)};
}

glory::Color deep_water(float alpha) {
    return {40, 120, 220, a8(alpha)};
}

glory::Color foam(float alpha) {
    return {225, 248, 255, a8(alpha)};
}

// 稳定的伪随机，避免每帧跳动
float hash01(int value) {
    float x = std::sin(static_cast<float>(value) * 12.9898f) * 43758.5453f;
    return x - std::floor(x);
}

void draw_dashed_ring(glory::Renderer& renderer, glory::Vec2 center, float radius,
                      float rotation, int segments, glory::Color color) {
    for (int i = 0; i < segments; ++i) {
        if (i % 2 != 0) {
            continue;
        }
        const float a0 = rotation + kPi2 * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 =
            a0 + kPi2 / static_cast<float>(segments) * 0.62f;
        const glory::Vec2 p0{center.x + std::cos(a0) * radius,
                             center.y + std::sin(a0) * radius};
        const glory::Vec2 p1{center.x + std::cos(a1) * radius,
                             center.y + std::sin(a1) * radius};
        renderer.draw_line(p0.x, p0.y, p1.x, p1.y, color);
    }
}

} // namespace

void draw_skill_icon(glory::Renderer& renderer, glory::Vec2 center, float radius,
                     SkillIcon kind, const glory::Color& accent) {
    renderer.fill_circle(center.x, center.y, radius, {13, 22, 30, 255});
    renderer.draw_circle(center.x, center.y, radius, accent, 48);
    renderer.draw_circle(center.x, center.y, radius - 4.5f, {36, 52, 66, 220}, 48);
    const float r = radius - 12.0f;

    if (kind == SkillIcon::Crystal) {
        // 水结晶：多面菱形 + 高光
        const glory::Vec2 top{center.x, center.y - r};
        const glory::Vec2 bottom{center.x, center.y + r};
        const glory::Vec2 left{center.x - r * 0.62f, center.y};
        const glory::Vec2 right{center.x + r * 0.62f, center.y};
        renderer.fill_triangle(top.x, top.y, left.x, left.y, right.x, right.y, accent);
        renderer.fill_triangle(bottom.x, bottom.y, left.x, left.y, right.x, right.y,
                               {accent.r, accent.g, accent.b, 140});
        const glory::Vec2 core{center.x, center.y};
        renderer.fill_triangle(top.x, top.y, core.x, core.y, left.x, left.y,
                               {240, 252, 255, 210});
        renderer.draw_line(core.x, top.y, core.x, bottom.y, {235, 250, 255, 230});
        renderer.fill_circle(center.x, center.y - r * 0.4f, 2.6f, {255, 255, 255, 240});
    } else if (kind == SkillIcon::Wave) {
        // 波浪墙：三层起伏水线 + 浪尖泡沫
        for (int row = -1; row <= 1; ++row) {
            const float y = center.y + static_cast<float>(row) * r * 0.42f;
            const float phase = static_cast<float>(row) * 0.7f;
            for (int i = 0; i < 12; ++i) {
                const float t0 = static_cast<float>(i) / 12.0f;
                const float t1 = static_cast<float>(i + 1) / 12.0f;
                const float x0 = center.x - r + 2.0f * r * t0;
                const float x1 = center.x - r + 2.0f * r * t1;
                const float w0 = std::sin(t0 * kPi2 * 1.6f + phase) * 4.2f;
                const float w1 = std::sin(t1 * kPi2 * 1.6f + phase) * 4.2f;
                renderer.draw_line(x0, y + w0, x1, y + w1, accent);
            }
        }
        // 浪尖
        for (int i = 0; i < 4; ++i) {
            const float t = static_cast<float>(i) / 3.0f;
            const float x = center.x - r * 0.6f + r * 1.2f * t;
            renderer.fill_circle(x, center.y - r * 0.55f, 2.6f, {235, 250, 255, 230});
        }
    } else if (kind == SkillIcon::Stream) {
        // 魔力波：三道流线 + 螺旋水珠
        for (int i = -1; i <= 1; ++i) {
            const float y = center.y + static_cast<float>(i) * r * 0.36f;
            renderer.draw_line(center.x - r * 0.9f, y, center.x + r * 0.5f, y, accent);
            renderer.fill_triangle(center.x + r * 0.92f, y, center.x + r * 0.45f, y - 6.0f,
                                   center.x + r * 0.45f, y + 6.0f, accent);
        }
        for (int i = 0; i < 5; ++i) {
            const float t = static_cast<float>(i) / 5.0f;
            const float x = center.x - r * 0.7f + r * 1.2f * t;
            const float y = center.y + std::sin(t * kPi2) * r * 0.45f;
            renderer.fill_circle(x, y, 1.8f, {235, 250, 255, 220});
        }
    } else if (kind == SkillIcon::Boomerang) {
        // 回澜水刃：新月刀身 + 回旋箭头
        const glory::Vec2 tip{center.x + r * 0.72f, center.y - r * 0.72f};
        const glory::Vec2 heel{center.x - r * 0.7f, center.y + r * 0.7f};
        const glory::Vec2 bulge{center.x + r * 0.35f, center.y + r * 0.35f};
        renderer.fill_triangle(tip.x, tip.y, heel.x, heel.y, bulge.x, bulge.y,
                               {accent.r, accent.g, accent.b, 235});
        renderer.fill_triangle(tip.x, tip.y, heel.x, heel.y, center.x - r * 0.1f,
                               center.y - r * 0.1f, {240, 252, 255, 210});
        const float arrow_radius = r * 0.72f;
        for (int i = 0; i < 2; ++i) {
            const float a0 = -0.9f + static_cast<float>(i) * 3.14159f;
            const float a1 = a0 + 1.3f;
            renderer.draw_line(center.x + std::cos(a0) * arrow_radius,
                               center.y + std::sin(a0) * arrow_radius,
                               center.x + std::cos(a1) * arrow_radius,
                               center.y + std::sin(a1) * arrow_radius, accent);
        }
        renderer.fill_circle(center.x, center.y, r * 0.1f, {235, 250, 255, 235});
    } else if (kind == SkillIcon::Burst) {
        // 潮涌新星：同心扩散环 + 放射水珠
        renderer.draw_circle(center.x, center.y, r * 0.9f, accent, 40);
        renderer.draw_circle(center.x, center.y, r * 0.62f, accent, 32);
        renderer.draw_circle(center.x, center.y, r * 0.34f, accent, 24);
        for (int i = 0; i < 8; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 8.0f;
            const glory::Vec2 d{std::cos(angle), std::sin(angle)};
            const glory::Vec2 p = center + d * (r * 0.88f);
            renderer.fill_circle(p.x, p.y, 2.2f, {235, 250, 255, 225});
        }
        renderer.fill_circle(center.x, center.y, r * 0.13f, accent);
    } else {
        // 法阵：多环 + 符文 + 中心漩涡
        renderer.draw_circle(center.x, center.y, r * 0.88f, accent, 40);
        renderer.draw_circle(center.x, center.y, r * 0.62f, accent, 32);
        renderer.draw_circle(center.x, center.y, r * 0.34f, accent, 24);
        for (int i = 0; i < 8; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 8.0f;
            const glory::Vec2 d{std::cos(angle), std::sin(angle)};
            const glory::Vec2 p0 = center + d * (r * 0.38f);
            const glory::Vec2 p1 = center + d * (r * 0.84f);
            renderer.draw_line(p0.x, p0.y, p1.x, p1.y, accent);
            renderer.fill_circle(p1.x, p1.y, 2.2f, accent);
        }
        renderer.fill_circle(center.x, center.y, r * 0.12f, accent);
    }
}

void draw_attack_crystal(glory::Renderer& renderer, glory::Vec2 center, float aim_angle,
                         float elapsed, float speed, float max_distance) {
    const glory::Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    const glory::Vec2 perpendicular{-direction.y, direction.x};
    const float travel = (std::min)(speed * elapsed, max_distance);
    const glory::Vec2 position = center + direction * travel;

    // 出膛涟漪
    if (elapsed < 0.24f) {
        const float t = elapsed / 0.24f;
        renderer.draw_circle(center.x, center.y, 8.0f + 28.0f * t, water(120.0f * (1.0f - t)),
                             28);
    }

    // 彗尾水珠
    constexpr int kTail = 10;
    for (int i = 1; i <= kTail; ++i) {
        const float f = static_cast<float>(i) / static_cast<float>(kTail);
        const float distance = travel - static_cast<float>(i) * 6.5f;
        if (distance < 0.0f) {
            continue;
        }
        const float wobble = std::sin(elapsed * 24.0f + static_cast<float>(i) * 1.7f) *
                             (2.0f + f * 3.0f);
        const glory::Vec2 point = center + direction * distance + perpendicular * wobble;
        renderer.fill_circle(point.x, point.y, 5.2f * (1.0f - f) + 1.2f,
                             water(150.0f * (1.0f - f) + 18.0f));
    }

    // 光晕与核心
    renderer.draw_glow(position.x, position.y, 26.0f, {120, 210, 255, 60});
    renderer.fill_circle(position.x, position.y, 11.0f, water(80));
    renderer.fill_circle(position.x, position.y, 7.0f, water(190));

    // 自旋的菱形晶体
    const float spin = elapsed * 9.0f;
    const glory::Vec2 axis_x{std::cos(spin), std::sin(spin)};
    const glory::Vec2 axis_y{-axis_x.y, axis_x.x};
    const glory::Vec2 top = position + axis_x * 9.5f;
    const glory::Vec2 bottom = position - axis_x * 9.5f;
    const glory::Vec2 left = position + axis_y * 5.4f;
    const glory::Vec2 right = position - axis_y * 5.4f;
    renderer.fill_triangle(top.x, top.y, left.x, left.y, position.x, position.y,
                           {200, 240, 255, 242});
    renderer.fill_triangle(top.x, top.y, right.x, right.y, position.x, position.y,
                           {150, 220, 255, 224});
    renderer.fill_triangle(bottom.x, bottom.y, left.x, left.y, position.x, position.y,
                           {90, 180, 255, 205});
    renderer.fill_triangle(bottom.x, bottom.y, right.x, right.y, position.x, position.y,
                           {60, 150, 240, 195});
    renderer.fill_circle(position.x, position.y, 2.2f, {250, 255, 255, 255});

    // 环绕碎晶
    for (int i = 0; i < 3; ++i) {
        const float angle = elapsed * 7.0f + static_cast<float>(i) * kPi2 / 3.0f;
        const glory::Vec2 offset{std::cos(angle), std::sin(angle)};
        const glory::Vec2 point =
            position + offset * 13.0f + direction * (std::sin(angle * 2.0f) * 2.0f);
        renderer.fill_circle(point.x, point.y, 2.4f, foam(200));
    }

    // 尾部细小水珠
    for (int i = 0; i < 6; ++i) {
        const float f = static_cast<float>(i) / 6.0f;
        const glory::Vec2 point = position - direction * (10.0f + f * 30.0f) +
                                  perpendicular * (std::sin(elapsed * 20.0f + i) * 4.0f);
        renderer.fill_circle(point.x, point.y, 1.4f, water(110.0f * (1.0f - f)));
    }
}

void draw_wave_wall(glory::Renderer& renderer, glory::Vec2 start, glory::Vec2 end,
                    float width, float elapsed, float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const float progress = std::clamp(elapsed / duration, 0.0f, 1.0f);
    const glory::Vec2 delta = end - start;
    const float length = delta.length();
    if (length <= 0.001f) {
        return;
    }
    const glory::Vec2 direction = delta * (1.0f / length);
    const glory::Vec2 perpendicular{-direction.y, direction.x};
    const glory::Vec2 center = start + delta * progress;
    const float half = width * 0.5f;
    const float fade = 1.0f - progress * 0.45f;

    // 后方水痕
    for (int i = 1; i <= 4; ++i) {
        const float back = static_cast<float>(i) * 11.0f;
        const float alpha = 55.0f * (1.0f - static_cast<float>(i) / 5.0f) * fade;
        const glory::Vec2 a = center - perpendicular * half - direction * back;
        const glory::Vec2 b = center + perpendicular * half - direction * back;
        renderer.draw_line(a.x, a.y, b.x, b.y, water(alpha));
    }

    // 墙体多层
    for (int layer = -3; layer <= 3; ++layer) {
        const float offset = static_cast<float>(layer) * 4.2f;
        const float alpha = (205.0f - std::abs(static_cast<float>(layer)) * 30.0f) * fade;
        const glory::Vec2 a = center - perpendicular * half + direction * offset;
        const glory::Vec2 b = center + perpendicular * half + direction * offset;
        renderer.draw_line(a.x, a.y, b.x, b.y, water(alpha));
    }

    // 浪面起伏与浪尖
    constexpr int kSlices = 20;
    for (int i = 0; i <= kSlices; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSlices);
        const glory::Vec2 point = center + perpendicular * (half * (t * 2.0f - 1.0f));
        const float wave = std::sin(t * kPi2 * 2.0f + elapsed * 8.0f) * 6.0f;
        const glory::Vec2 crest = point + direction * wave;
        const glory::Vec2 base = crest - direction * 7.0f;
        renderer.draw_line(crest.x, crest.y, base.x, base.y, deep_water(120.0f * fade));
        if (i % 2 == 0) {
            renderer.fill_circle(crest.x, crest.y, 3.0f, foam(185.0f * fade));
        }
    }

    // 前缘高光
    const glory::Vec2 front_a = center - perpendicular * half + direction * 2.0f;
    const glory::Vec2 front_b = center + perpendicular * half + direction * 2.0f;
    renderer.draw_line(front_a.x, front_a.y, front_b.x, front_b.y, foam(220.0f * fade));

    // 飞溅水花
    for (int i = 0; i < 16; ++i) {
        const float t = hash01(i * 7 + 1);
        const float phase = elapsed * 3.0f + hash01(i * 13 + 3) * kPi2;
        const float forward = 8.0f + std::abs(std::sin(phase)) * 15.0f;
        const glory::Vec2 point = center + perpendicular * ((t * 2.0f - 1.0f) * half) +
                                  direction * forward;
        renderer.fill_circle(point.x, point.y, 1.2f + hash01(i * 5 + 2) * 2.0f,
                             foam(160.0f * fade));
    }

    // 两端水花环
    for (int side = -1; side <= 1; side += 2) {
        const glory::Vec2 edge = center + perpendicular * (half * static_cast<float>(side));
        const float ripple =
            6.0f + std::fmod(elapsed * 30.0f + (side > 0 ? 13.0f : 0.0f), 18.0f);
        renderer.draw_circle(edge.x, edge.y, ripple, water(120.0f * fade), 20);
    }
}

void draw_magic_zone(glory::Renderer& renderer, glory::Vec2 center, float radius,
                     float elapsed, float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const float progress = std::clamp(elapsed / duration, 0.0f, 1.0f);
    const float fade = 1.0f - progress * 0.3f;

    // 底部光晕
    renderer.draw_glow(center.x, center.y, radius * 1.18f, {60, 150, 255, 50});
    renderer.fill_circle(center.x, center.y, radius, {30, 100, 210, a8(60.0f * fade)});
    renderer.fill_circle(center.x, center.y, radius * 0.72f, {40, 130, 230, a8(42.0f * fade)});

    // 外环与虚线环
    renderer.draw_circle(center.x, center.y, radius, water(210.0f * fade), 64);
    renderer.draw_circle(center.x, center.y, radius * 0.92f, water(120.0f * fade), 56);
    draw_dashed_ring(renderer, center, radius * 0.78f, elapsed * 0.8f, 26,
                     water(170.0f * fade));
    draw_dashed_ring(renderer, center, radius * 0.55f, -elapsed * 1.25f, 18,
                     water(140.0f * fade));

    // 放射线与符文
    for (int i = 0; i < 12; ++i) {
        const float angle = elapsed * 0.35f + kPi2 * static_cast<float>(i) / 12.0f;
        const glory::Vec2 d{std::cos(angle), std::sin(angle)};
        const glory::Vec2 inner = center + d * (radius * 0.32f);
        const glory::Vec2 outer = center + d * (radius * 0.88f);
        renderer.draw_line(inner.x, inner.y, outer.x, outer.y, water(90.0f * fade));
        const glory::Vec2 rune = center + d * (radius * 0.68f);
        renderer.fill_circle(rune.x, rune.y, 2.6f, foam(180.0f * fade));
    }

    // 中心漩涡旋臂
    for (int arm = 0; arm < 6; ++arm) {
        const float base = elapsed * 1.5f + static_cast<float>(arm) * kPi2 / 6.0f;
        glory::Vec2 previous = center;
        for (int segment = 1; segment <= 6; ++segment) {
            const float rr = radius * 0.10f * static_cast<float>(segment);
            const float angle = base + static_cast<float>(segment) * 0.45f;
            const glory::Vec2 point{center.x + std::cos(angle) * rr,
                                    center.y + std::sin(angle) * rr};
            if (segment > 1) {
                renderer.draw_line(previous.x, previous.y, point.x, point.y,
                                   water((160.0f - static_cast<float>(segment) * 18.0f) * fade));
            }
            previous = point;
        }
    }
    renderer.fill_circle(center.x, center.y, radius * 0.07f, foam(220.0f * fade));

    // 扩散涟漪
    for (int i = 0; i < 3; ++i) {
        const float t = std::fmod(elapsed * 0.7f + static_cast<float>(i) * 0.33f, 1.0f);
        const float rr = radius * 0.15f + radius * 0.85f * t;
        renderer.draw_circle(center.x, center.y, rr, water(110.0f * (1.0f - t) * fade), 40);
    }

    // 上升气泡
    for (int i = 0; i < 20; ++i) {
        const float phase = std::fmod(elapsed * 0.5f + hash01(i * 3 + 1), 1.0f);
        const float angle = hash01(i * 7 + 2) * kPi2 + elapsed * 0.3f;
        const float rr = radius * 0.15f + radius * 0.8f * hash01(i * 11 + 5);
        const glory::Vec2 point{center.x + std::cos(angle) * rr,
                                center.y + std::sin(angle) * rr - 10.0f * phase};
        renderer.fill_circle(point.x, point.y, 1.2f + 2.2f * hash01(i * 5 + 4),
                             foam(150.0f * (1.0f - phase) * fade));
    }
}

void draw_channel_beam(glory::Renderer& renderer, glory::Vec2 origin, float aim_angle,
                       float length, float width, float time) {
    const glory::Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    const glory::Vec2 perpendicular{-direction.y, direction.x};
    const glory::Vec2 end = origin + direction * length;
    const float half = width * 0.5f;
    const float pulse = 0.75f + 0.25f * std::sin(time * 18.0f);

    // 起点光晕
    renderer.draw_glow(origin.x, origin.y, 18.0f, {120, 210, 255, 70});

    // 光束主体
    for (int layer = -4; layer <= 4; ++layer) {
        const float offset = static_cast<float>(layer) * (half / 4.0f);
        const float alpha =
            (200.0f - std::abs(static_cast<float>(layer)) * 35.0f) * pulse;
        const glory::Vec2 a = origin + perpendicular * offset;
        const glory::Vec2 b = end + perpendicular * offset;
        renderer.draw_line(a.x, a.y, b.x, b.y, water(alpha));
    }
    renderer.draw_line(origin.x, origin.y, end.x, end.y, foam(230.0f * pulse));

    // 螺旋水流
    for (int i = 0; i < 24; ++i) {
        const float t = static_cast<float>(i) / 24.0f;
        const float base = time * 7.0f + t * 10.0f;
        const float side = std::sin(base) * half * 0.9f;
        const float depth = std::cos(base) * half * 0.35f;
        const glory::Vec2 point =
            origin + direction * (length * t) + perpendicular * side + direction * depth;
        const float radius = 1.0f + 2.2f * (0.5f + 0.5f * std::sin(base * 1.7f));
        renderer.fill_circle(point.x, point.y, radius, foam(180.0f * pulse));
    }

    // 向前流动的水滴
    for (int i = 0; i < 12; ++i) {
        const float phase = std::fmod(time * 2.2f + static_cast<float>(i) * 0.0833f, 1.0f);
        const float side = std::sin(time * 6.0f + static_cast<float>(i) * 1.3f) * half * 0.7f;
        const glory::Vec2 point = origin + direction * (length * phase) + perpendicular * side;
        renderer.fill_circle(point.x, point.y, 2.6f, water(200));
    }

    // 沿途涟漪
    for (int i = 1; i <= 5; ++i) {
        const float t = static_cast<float>(i) / 6.0f;
        const glory::Vec2 point = origin + direction * (length * t);
        const float rr = 4.0f + 2.0f * std::sin(time * 10.0f + static_cast<float>(i));
        renderer.draw_circle(point.x, point.y, rr, water(80), 16);
    }

    // 末端爆发
    renderer.draw_glow(end.x, end.y, 22.0f, {140, 225, 255, 90});
    renderer.fill_circle(end.x, end.y, 7.0f, foam(220));
    for (int i = 0; i < 10; ++i) {
        const float angle = time * 3.0f + static_cast<float>(i) * kPi2 / 10.0f;
        const float rr =
            10.0f + std::fmod(time * 40.0f + static_cast<float>(i) * 3.0f, 16.0f);
        const glory::Vec2 point{end.x + std::cos(angle) * rr, end.y + std::sin(angle) * rr};
        renderer.fill_circle(point.x, point.y, 1.8f, foam(160));
    }

    // 光束边缘
    const glory::Vec2 edge_a = origin + perpendicular * half;
    const glory::Vec2 edge_b = end + perpendicular * half;
    const glory::Vec2 edge_c = origin - perpendicular * half;
    const glory::Vec2 edge_d = end - perpendicular * half;
    renderer.draw_line(edge_a.x, edge_a.y, edge_b.x, edge_b.y, water(120.0f * pulse));
    renderer.draw_line(edge_c.x, edge_c.y, edge_d.x, edge_d.y, water(120.0f * pulse));
}

void draw_water_boomerang(glory::Renderer& renderer, glory::Vec2 origin, glory::Vec2 end,
                          float speed, float width, float elapsed) {
    const glory::Vec2 delta = end - origin;
    const float length = delta.length();
    if (length <= 0.5f || speed <= 0.0f) {
        return;
    }
    const float out_duration = length / speed;
    const float total = out_duration * 2.0f;
    if (elapsed < 0.0f || elapsed > total) {
        return;
    }
    const glory::Vec2 direction = delta * (1.0f / length);
    const float half = width * 0.5f;

    // 计算当前水刃位置：去程到最远点后原路返回
    glory::Vec2 position;
    bool returning = false;
    if (elapsed <= out_duration) {
        position = origin + delta * (elapsed / out_duration);
    } else {
        position = end - delta * ((elapsed - out_duration) / out_duration);
        returning = true;
    }

    // 拖尾水痕
    constexpr int kTrail = 7;
    for (int i = 1; i <= kTrail; ++i) {
        const float t = elapsed - static_cast<float>(i) * 0.035f;
        if (t < 0.0f) {
            continue;
        }
        glory::Vec2 p;
        if (t <= out_duration) {
            p = origin + delta * (t / out_duration);
        } else {
            p = end - delta * ((t - out_duration) / out_duration);
        }
        const float fade = 1.0f - static_cast<float>(i) / static_cast<float>(kTrail + 1);
        renderer.fill_circle(p.x, p.y, half * 0.28f * fade + 1.5f, water(120.0f * fade));
    }

    // 光晕
    renderer.draw_glow(position.x, position.y, half * 1.6f,
                       returning ? glory::Color{120, 225, 255, 95}
                                 : glory::Color{120, 205, 255, 85});

    // 旋转新月刀身
    const float spin = elapsed * (returning ? -20.0f : 20.0f);
    for (int arm = 0; arm < 2; ++arm) {
        const float base = spin + static_cast<float>(arm) * 3.14159265f;
        const glory::Vec2 d{std::cos(base), std::sin(base)};
        const glory::Vec2 tip = position + d * (half * 0.95f);
        const glory::Vec2 side{-d.y, d.x};
        const glory::Vec2 c0 = position + side * (half * 0.32f);
        const glory::Vec2 c1 = position - side * (half * 0.32f);
        renderer.fill_triangle(position.x, position.y, tip.x, tip.y, c0.x, c0.y, foam(210));
        renderer.fill_triangle(position.x, position.y, tip.x, tip.y, c1.x, c1.y, water(190));
    }
    renderer.fill_circle(position.x, position.y, half * 0.36f, water(150));
    renderer.fill_circle(position.x, position.y, half * 0.16f, foam(240));

    // 环绕水珠
    for (int i = 0; i < 4; ++i) {
        const float angle = spin * 0.6f + static_cast<float>(i) * 1.5707963f;
        const glory::Vec2 d{std::cos(angle), std::sin(angle)};
        const glory::Vec2 p = position + d * (half * 1.05f);
        renderer.fill_circle(p.x, p.y, 1.8f, foam(200));
    }

    // 最远点折返涟漪
    if (std::abs(elapsed - out_duration) < 0.08f) {
        const float t = std::abs(elapsed - out_duration) / 0.08f;
        renderer.draw_circle(end.x, end.y, half * (0.6f + 0.6f * t),
                             water(120.0f * (1.0f - t)), 24);
    }
}

void draw_tidal_nova(glory::Renderer& renderer, glory::Vec2 center, float radius, float elapsed,
                     float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const float progress = std::clamp(elapsed / duration, 0.0f, 1.0f);
    const float fade = 1.0f - progress;

    // 底部光晕
    renderer.draw_glow(center.x, center.y, radius * (0.9f + 0.4f * progress),
                       {110, 210, 255, a8(95.0f * fade)});

    // 扩散主环
    for (int i = 0; i < 3; ++i) {
        const float phase =
            std::clamp(progress * 1.3f - static_cast<float>(i) * 0.12f, 0.0f, 1.0f);
        if (phase <= 0.0f) {
            continue;
        }
        const float rr = radius * (0.2f + 0.85f * phase);
        const float alpha = (1.0f - phase) * fade;
        renderer.draw_circle(center.x, center.y, rr, water(220.0f * alpha), 48);
        renderer.draw_circle(center.x, center.y, rr * 0.9f, foam(130.0f * alpha), 44);
    }

    // 中心水花
    renderer.fill_circle(center.x, center.y, radius * 0.28f * fade, water(120.0f * fade));
    renderer.fill_circle(center.x, center.y, radius * 0.12f * fade, foam(200.0f * fade));

    // 放射水珠
    for (int i = 0; i < 16; ++i) {
        const float angle = kPi2 * static_cast<float>(i) / 16.0f + 0.2f;
        const glory::Vec2 d{std::cos(angle), std::sin(angle)};
        const float distance = radius * (0.25f + 0.85f * progress);
        const glory::Vec2 p = center + d * distance;
        renderer.fill_circle(p.x, p.y, 2.2f * fade + 0.8f, water(190.0f * fade));
        if (i % 2 == 0) {
            const glory::Vec2 p2 = center + d * (distance * 0.82f);
            renderer.fill_circle(p2.x, p2.y, 1.6f, foam(150.0f * fade));
        }
    }

    // 上升水汽
    for (int i = 0; i < 10; ++i) {
        const float angle = hash01(i * 7 + 1) * kPi2 + elapsed * 1.2f;
        const float rr = radius * (0.2f + 0.7f * hash01(i * 11 + 3));
        const float rise = 22.0f * progress;
        const glory::Vec2 p{center.x + std::cos(angle) * rr,
                            center.y + std::sin(angle) * rr - rise};
        renderer.fill_circle(p.x, p.y, 1.4f + 2.0f * hash01(i * 5 + 2),
                             foam(120.0f * fade));
    }
}

} // namespace glory::characters::meilun
