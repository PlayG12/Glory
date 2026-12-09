#include "glory/characters/raine/raine_client.h"

#include <algorithm>
#include <cmath>

#include "glory/shared/config.h"

namespace glory::characters::raine {
namespace {

constexpr float kPi2 = 6.28318530718f;

uint8_t a8(float value) {
    return static_cast<uint8_t>(std::clamp(value, 0.0f, 255.0f));
}

glory::Color purple(float alpha) {
    return {158, 118, 255, a8(alpha)};
}

glory::Color cyan(float alpha) {
    return {140, 224, 255, a8(alpha)};
}

glory::Color white(float alpha) {
    return {240, 248, 255, a8(alpha)};
}

// 稳定的伪随机，避免每帧抖动
float hash01(int value) {
    float x = std::sin(static_cast<float>(value) * 12.9898f) * 43758.5453f;
    return x - std::floor(x);
}

// 折线闪电：从 a 到 b，按垂直方向抖动
void draw_bolt(glory::Renderer& renderer, glory::Vec2 a, glory::Vec2 b, int seed,
               glory::Color color, float jitter, int segments = 6) {
    const glory::Vec2 delta = b - a;
    const float length = delta.length();
    if (length <= 0.5f || segments <= 0) {
        return;
    }
    const glory::Vec2 direction = delta * (1.0f / length);
    const glory::Vec2 perpendicular{-direction.y, direction.x};
    glory::Vec2 previous = a;
    for (int i = 1; i <= segments; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(segments);
        glory::Vec2 point = a + delta * t;
        if (i < segments) {
            const float noise = hash01(seed * 977 + i * 37) - 0.5f;
            point += perpendicular * (noise * 2.0f * jitter);
        }
        renderer.draw_line(previous.x, previous.y, point.x, point.y, color);
        previous = point;
    }
}

// 双色闪电：外圈柔光 + 内部高亮
void draw_glow_bolt(glory::Renderer& renderer, glory::Vec2 a, glory::Vec2 b, int seed,
                    float jitter, float intensity) {
    draw_bolt(renderer, a, b, seed, purple(70.0f * intensity), jitter * 1.6f, 7);
    draw_bolt(renderer, a, b, seed, cyan(120.0f * intensity), jitter, 6);
    draw_bolt(renderer, a, b, seed + 13, white(210.0f * intensity), jitter * 0.55f, 6);
}

// 沿圆弧的闪电弧
void draw_arc(glory::Renderer& renderer, glory::Vec2 center, float radius, float start_angle,
              float end_angle, glory::Color color, int segments) {
    if (segments <= 0) {
        return;
    }
    glory::Vec2 previous{center.x + std::cos(start_angle) * radius,
                         center.y + std::sin(start_angle) * radius};
    for (int i = 1; i <= segments; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(segments);
        const float angle = start_angle + (end_angle - start_angle) * t;
        const glory::Vec2 point{center.x + std::cos(angle) * radius,
                                center.y + std::sin(angle) * radius};
        renderer.draw_line(previous.x, previous.y, point.x, point.y, color);
        previous = point;
    }
}

// 虚线圆环（符文环）
void draw_dashed_ring(glory::Renderer& renderer, glory::Vec2 center, float radius, float rotation,
                      int segments, glory::Color color) {
    for (int i = 0; i < segments; ++i) {
        if (i % 2 != 0) {
            continue;
        }
        const float a0 = rotation + kPi2 * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = a0 + kPi2 / static_cast<float>(segments) * 0.6f;
        renderer.draw_line(center.x + std::cos(a0) * radius, center.y + std::sin(a0) * radius,
                           center.x + std::cos(a1) * radius, center.y + std::sin(a1) * radius,
                           color);
    }
}

// 向外的放射闪电
void draw_radial_bolts(glory::Renderer& renderer, glory::Vec2 center, float inner_radius,
                       float outer_radius, int count, int seed, float intensity) {
    for (int i = 0; i < count; ++i) {
        const float angle = kPi2 * static_cast<float>(i) / static_cast<float>(count) +
                            hash01(seed + i) * 0.5f;
        const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
        const glory::Vec2 a = center + direction * inner_radius;
        const glory::Vec2 b = center + direction * outer_radius;
        draw_glow_bolt(renderer, a, b, seed * 131 + i * 17, 7.0f, intensity);
    }
}

// 火花粒子
void draw_sparks(glory::Renderer& renderer, glory::Vec2 center, float spread, int count,
                 int seed, float intensity) {
    for (int i = 0; i < count; ++i) {
        const float angle = hash01(seed * 59 + i * 7) * kPi2;
        const float distance = spread * (0.25f + hash01(seed * 31 + i * 13));
        const float size = 1.2f + hash01(seed * 17 + i) * 2.2f;
        const glory::Vec2 point{center.x + std::cos(angle) * distance,
                                center.y + std::sin(angle) * distance};
        renderer.fill_circle(point.x, point.y, size, cyan(200.0f * intensity));
        renderer.fill_circle(point.x, point.y, size * 1.9f, purple(60.0f * intensity));
    }
}

} // namespace

void draw_skill_icon(glory::Renderer& renderer, glory::Vec2 center, float radius, SkillSlot slot,
                     const glory::Color& accent) {
    renderer.fill_circle(center.x, center.y, radius, {11, 15, 28, 255});
    renderer.draw_circle(center.x, center.y, radius, accent, 48);
    renderer.draw_circle(center.x, center.y, radius - 4.5f, {40, 50, 78, 220}, 48);
    const float r = radius - 12.0f;

    if (slot == SkillSlot::NormalAttack) {
        // 雷刃：斜向锯齿刀锋
        const glory::Vec2 heel{center.x - r * 0.62f, center.y + r * 0.62f};
        const glory::Vec2 tip{center.x + r * 0.72f, center.y - r * 0.72f};
        draw_bolt(renderer, heel, tip, 3, accent, 3.5f, 7);
        draw_bolt(renderer, heel, tip, 9, white(230), 1.6f, 7);
        // 护手
        const glory::Vec2 guard{center.x - r * 0.35f, center.y + r * 0.35f};
        renderer.draw_line(guard.x - r * 0.28f, guard.y + r * 0.1f, guard.x + r * 0.1f,
                           guard.y - r * 0.28f, accent);
        // 刃尖高光
        renderer.fill_circle(tip.x, tip.y, 2.4f, white(250));
    } else if (slot == SkillSlot::SkillQ) {
        // 冲刺：三重箭头 + 速度线
        for (int i = 0; i < 3; ++i) {
            const float x = center.x - r * 0.65f + static_cast<float>(i) * r * 0.45f;
            const float alpha = 255.0f - static_cast<float>(i) * 55.0f;
            renderer.draw_line(x, center.y - r * 0.5f, x + r * 0.35f, center.y,
                               glory::Color{accent.r, accent.g, accent.b, a8(alpha)});
            renderer.draw_line(x + r * 0.35f, center.y, x, center.y + r * 0.5f,
                               glory::Color{accent.r, accent.g, accent.b, a8(alpha)});
        }
        for (int i = -1; i <= 1; ++i) {
            const float y = center.y + static_cast<float>(i) * r * 0.42f;
            renderer.draw_line(center.x - r * 0.85f, y, center.x - r * 0.2f, y, white(140));
        }
        renderer.fill_circle(center.x + r * 0.72f, center.y, 2.6f, white(240));
    } else if (slot == SkillSlot::SkillE) {
        // 雷牢：同心环 + 向内落雷
        renderer.draw_circle(center.x, center.y, r * 0.9f, accent, 40);
        renderer.draw_circle(center.x, center.y, r * 0.58f, accent, 32);
        renderer.draw_circle(center.x, center.y, r * 0.3f, white(200), 24);
        for (int i = 0; i < 4; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 4.0f + 0.4f;
            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            draw_bolt(renderer, center + direction * (r * 0.95f),
                      center + direction * (r * 0.24f), i + 5,
                      glory::Color{accent.r, accent.g, accent.b, 220}, 3.0f, 4);
        }
        renderer.fill_circle(center.x, center.y, r * 0.13f, white(255));
    } else {
        // 瞬狱雷杀：符文环 + 中央雷柱
        draw_dashed_ring(renderer, center, r * 0.92f, 0.3f, 16, accent);
        draw_dashed_ring(renderer, center, r * 0.66f, -0.5f, 12, accent);
        for (int i = 0; i < 8; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 8.0f;
            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            renderer.fill_circle(center.x + direction.x * r * 0.92f,
                                 center.y + direction.y * r * 0.92f, 2.2f,
                                 glory::Color{accent.r, accent.g, accent.b, 240});
        }
        draw_bolt(renderer, glory::Vec2{center.x, center.y - r}, glory::Vec2{center.x, center.y + r},
                  21, white(230), 4.0f, 6);
        renderer.fill_circle(center.x, center.y, r * 0.16f, white(255));
    }
}

void draw_attack_slash(glory::Renderer& renderer, glory::Vec2 center, float aim_angle,
                       float elapsed) {
    constexpr float kLifetime = 0.16f;
    if (elapsed < 0.0f || elapsed > kLifetime) {
        return;
    }
    const float progress = std::clamp(elapsed / 0.09f, 0.0f, 1.0f);
    const float fade =
        1.0f - std::clamp((elapsed - 0.07f) / (kLifetime - 0.07f), 0.0f, 1.0f);
    constexpr float kHalfArc = 0.61f; // 35°
    constexpr float kRadius = 108.0f;

    const float start_angle = aim_angle - kHalfArc;
    const float end_angle = aim_angle + kHalfArc;
    const float leading = start_angle + (end_angle - start_angle) * progress;

    // 扇形能量拖影
    for (int layer = 0; layer < 3; ++layer) {
        const float radius = kRadius - static_cast<float>(layer) * 12.0f;
        const float alpha = (90.0f - static_cast<float>(layer) * 24.0f) * fade;
        draw_arc(renderer, center, radius, start_angle, leading,
                 purple(alpha), 20);
    }

    // 刀锋主弧 + 高亮
    draw_arc(renderer, center, kRadius, start_angle, leading, purple(210.0f * fade), 22);
    draw_arc(renderer, center, kRadius, start_angle, leading, cyan(150.0f * fade), 22);
    renderer.draw_glow(center.x + std::cos(leading) * kRadius,
                       center.y + std::sin(leading) * kRadius, 26.0f,
                       {170, 150, 255, a8(110.0f * fade)});

    // 弧上跳动的电弧
    for (int i = 0; i < 5; ++i) {
        const float t = static_cast<float>(i) / 5.0f;
        const float angle = start_angle + (leading - start_angle) * t;
        const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
        const glory::Vec2 a = center + direction * (kRadius - 6.0f);
        const glory::Vec2 b = center + direction * (kRadius + 26.0f + hash01(i * 31) * 18.0f);
        draw_glow_bolt(renderer, a, b, 100 + i, 5.0f, fade);
    }

    // 刀尖火花
    const glory::Vec2 tip{center.x + std::cos(leading) * kRadius,
                          center.y + std::sin(leading) * kRadius};
    draw_sparks(renderer, tip, 26.0f, 8, 17, fade);
}

void draw_dash_strike(glory::Renderer& renderer, glory::Vec2 start, glory::Vec2 end, float width,
                      float elapsed, float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const glory::Vec2 delta = end - start;
    const float length = delta.length();
    if (length <= 0.5f) {
        return;
    }
    const glory::Vec2 direction = delta * (1.0f / length);
    const glory::Vec2 perpendicular{-direction.y, direction.x};
    const float fade = 1.0f - std::clamp(elapsed / duration, 0.0f, 1.0f);
    const float half = width * 0.5f;

    // 冲刺走廊
    for (int layer = -2; layer <= 2; ++layer) {
        const float offset = static_cast<float>(layer) * half * 0.42f;
        const float alpha = (70.0f - std::abs(static_cast<float>(layer)) * 16.0f) * fade;
        renderer.draw_line(start.x + perpendicular.x * offset, start.y + perpendicular.y * offset,
                           end.x + perpendicular.x * offset, end.y + perpendicular.y * offset,
                           purple(alpha));
    }

    // 三道交错雷电
    for (int i = 0; i < 3; ++i) {
        const float offset = (static_cast<float>(i) - 1.0f) * half * 0.5f;
        const glory::Vec2 a = start + perpendicular * offset;
        const glory::Vec2 b = end + perpendicular * offset;
        draw_glow_bolt(renderer, a, b, 300 + i * 41, 12.0f * (1.0f - fade * 0.4f), fade);
    }

    // 冲刺残影
    const float travel = std::clamp(elapsed / (duration * 0.45f), 0.0f, 1.0f);
    const glory::Vec2 head = start + delta * travel;
    for (int i = 1; i <= 4; ++i) {
        const float t = travel - static_cast<float>(i) * 0.09f;
        if (t < 0.0f) {
            continue;
        }
        const glory::Vec2 point = start + delta * t;
        const float alpha = (120.0f - static_cast<float>(i) * 22.0f) * fade;
        renderer.fill_circle(point.x, point.y, 14.0f - static_cast<float>(i) * 2.0f,
                             purple(alpha));
    }

    // 冲刺头部
    if (travel < 1.0f) {
        renderer.draw_glow(head.x, head.y, 34.0f, {170, 150, 255, a8(120.0f * fade)});
        renderer.fill_circle(head.x, head.y, 10.0f, cyan(180.0f * fade));
        renderer.fill_circle(head.x, head.y, 4.5f, white(240.0f * fade));
        draw_sparks(renderer, head, 30.0f, 6, 71, fade);
    }

    // 落点冲击
    if (elapsed > duration * 0.42f) {
        const float t = std::clamp((elapsed - duration * 0.42f) / (duration * 0.58f), 0.0f, 1.0f);
        const float ring_fade = (1.0f - t) * fade;
        renderer.draw_circle(end.x, end.y, 10.0f + 46.0f * t, purple(200.0f * ring_fade), 32);
        renderer.draw_circle(end.x, end.y, 5.0f + 26.0f * t, cyan(150.0f * ring_fade), 28);
        draw_radial_bolts(renderer, end, 6.0f, 26.0f + 40.0f * t, 5, 88, ring_fade);
        draw_sparks(renderer, end, 34.0f, 8, 33, ring_fade);
    }
}

void draw_lightning_prison(glory::Renderer& renderer, glory::Vec2 center, float radius,
                           float elapsed, float delay, float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const float safe_delay = (std::max)(delay, 0.05f);

    if (elapsed < safe_delay) {
        // 蓄能阶段：地面符文环逐渐变亮，电弧向内收束
        const float charge = std::clamp(elapsed / safe_delay, 0.0f, 1.0f);
        const float pulse = 0.65f + 0.35f * std::sin(elapsed * 26.0f);
        const float intensity = (0.35f + 0.65f * charge) * pulse;

        renderer.draw_glow(center.x, center.y, radius * 1.15f,
                           {150, 120, 255, a8(45.0f * intensity)});
        draw_dashed_ring(renderer, center, radius * 0.95f, elapsed * 1.6f, 28,
                         purple(200.0f * intensity));
        renderer.draw_circle(center.x, center.y, radius, cyan(90.0f * intensity), 44);
        draw_dashed_ring(renderer, center, radius * 0.62f, -elapsed * 2.4f, 20,
                         cyan(160.0f * intensity));

        // 符文刻度
        for (int i = 0; i < 8; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 8.0f + elapsed * 0.8f;
            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            renderer.draw_line(center.x + direction.x * radius * 0.72f,
                               center.y + direction.y * radius * 0.72f,
                               center.x + direction.x * radius * 0.96f,
                               center.y + direction.y * radius * 0.96f,
                               purple(170.0f * intensity));
        }

        // 向内收束的电弧
        for (int i = 0; i < 6; ++i) {
            const float angle = kPi2 * static_cast<float>(i) / 6.0f + elapsed * 1.3f;
            const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
            const glory::Vec2 a = center + direction * radius * 1.05f;
            const glory::Vec2 b = center + direction * (radius * 0.2f);
            draw_glow_bolt(renderer, a, b, 500 + i * 23, 9.0f, intensity);
        }

        // 中心预警脉冲
        const float core = 0.5f + 0.5f * charge;
        renderer.fill_circle(center.x, center.y, 5.0f + 9.0f * charge,
                             white(200.0f * core));
        renderer.fill_circle(center.x, center.y, 2.5f, purple(220.0f * core));
        return;
    }

    // 引爆阶段
    const float t = std::clamp((elapsed - safe_delay) / (std::max)(duration - safe_delay, 0.05f),
                               0.0f, 1.0f);
    const float fade = 1.0f - t;

    renderer.draw_glow(center.x, center.y, radius * 1.5f,
                       {190, 170, 255, a8(120.0f * fade)});

    // 扩散冲击环
    for (int i = 0; i < 3; ++i) {
        const float phase = std::clamp(t - static_cast<float>(i) * 0.12f, 0.0f, 1.0f);
        if (phase <= 0.0f) {
            continue;
        }
        const float ring_radius = radius * (0.4f + 0.9f * phase);
        const float alpha = (1.0f - phase) * fade;
        renderer.draw_circle(center.x, center.y, ring_radius, purple(210.0f * alpha), 40);
        renderer.draw_circle(center.x, center.y, ring_radius * 0.86f, cyan(140.0f * alpha), 36);
    }

    // 放射雷电
    draw_radial_bolts(renderer, center, radius * 0.3f, radius * (0.9f + 0.5f * t), 9, 611,
                      fade);

    // 中心雷柱
    const glory::Vec2 top{center.x, center.y - radius * (1.1f - 0.6f * t)};
    const glory::Vec2 bottom{center.x, center.y + radius * (1.1f - 0.6f * t)};
    draw_glow_bolt(renderer, top, bottom, 733, 12.0f, fade);
    renderer.fill_circle(center.x, center.y, radius * 0.32f * (1.0f - t * 0.5f),
                         white(190.0f * fade));
    draw_sparks(renderer, center, radius * 1.2f, 12, 44, fade);
}

void draw_blink_burst(glory::Renderer& renderer, glory::Vec2 center, float radius, float elapsed,
                      float duration) {
    if (duration <= 0.0f) {
        return;
    }
    const float t = std::clamp(elapsed / duration, 0.0f, 1.0f);
    const float fade = 1.0f - t;

    // 入场雷柱：先于冲击波出现，快速收束
    const float pillar = std::clamp(elapsed / 0.18f, 0.0f, 1.0f);
    if (pillar < 1.0f) {
        const float pillar_alpha = (1.0f - pillar) * fade;
        const float height = radius * (1.6f + 1.2f * pillar);
        const glory::Vec2 top{center.x, center.y - height};
        const glory::Vec2 bottom{center.x, center.y + height};
        renderer.draw_glow(center.x, center.y, radius * 1.4f,
                           {190, 170, 255, a8(130.0f * pillar_alpha)});
        draw_glow_bolt(renderer, top, bottom, 801, 16.0f, pillar_alpha);
        draw_glow_bolt(renderer, top, bottom, 809, 9.0f, pillar_alpha);
    }

    // 地面符文
    draw_dashed_ring(renderer, center, radius * 0.9f, elapsed * 3.0f, 32,
                     purple(180.0f * fade));
    renderer.draw_circle(center.x, center.y, radius, cyan(110.0f * fade), 48);

    // 多重冲击波
    for (int i = 0; i < 4; ++i) {
        const float phase = std::clamp(t * 1.4f - static_cast<float>(i) * 0.14f, 0.0f, 1.0f);
        if (phase <= 0.0f) {
            continue;
        }
        const float ring_radius = radius * (0.25f + 1.0f * phase);
        const float alpha = (1.0f - phase) * fade;
        renderer.draw_circle(center.x, center.y, ring_radius, purple(220.0f * alpha), 44);
        renderer.draw_circle(center.x, center.y, ring_radius * 0.84f, cyan(150.0f * alpha), 40);
    }

    // 放射雷电
    draw_radial_bolts(renderer, center, radius * 0.25f, radius * (1.0f + 0.6f * t), 11, 901,
                      fade);

    // 中心白热核心
    const float core = std::clamp(1.0f - elapsed / 0.25f, 0.0f, 1.0f);
    if (core > 0.0f) {
        renderer.fill_circle(center.x, center.y, radius * 0.45f * core, white(210.0f * core));
        renderer.fill_circle(center.x, center.y, radius * 0.2f * core, purple(240.0f * core));
    }

    // 环绕残留电弧
    for (int i = 0; i < 6; ++i) {
        const float angle = elapsed * 4.0f + kPi2 * static_cast<float>(i) / 6.0f;
        const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
        const glory::Vec2 a = center + direction * radius * 0.5f;
        const glory::Vec2 b = center + direction * radius * (0.9f + 0.3f * t);
        draw_glow_bolt(renderer, a, b, 1000 + i * 29, 10.0f, fade);
    }

    draw_sparks(renderer, center, radius * 1.3f, 14, 77, fade);
}

} // namespace glory::characters::raine
