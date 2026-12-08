#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>

#include "glory/engine/log.h"
#include "glory/engine/net.h"
#include "glory/engine/render.h"
#include "glory/engine/text.h"
#include "glory/shared/config.h"
#include "glory/shared/protocol.h"
#include "glory/shared/stats.h"

#include <SDL3/SDL.h>

namespace {

struct Options {
    std::string host = "127.0.0.1";
    uint16_t port = glory::config::kDefaultPort;
};

Options parse_args(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--host" && i + 1 < argc) {
            options.host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            options.port = static_cast<uint16_t>(std::atoi(argv[++i]));
        }
    }
    return options;
}

enum class AppState {
    Menu,
    CharacterSelect,
    CharacterDetail,
    Range,
};

enum class MenuAction {
    Lobby,
    Character,
    Range,
    Quit,
};

struct MenuEntry {
    const char* label;
    MenuAction action;
};

constexpr MenuEntry kMenuEntries[] = {
    {"大厅", MenuAction::Lobby},
    {"角色", MenuAction::Character},
    {"靶场", MenuAction::Range},
    {"退出游戏", MenuAction::Quit},
};
constexpr int kMenuEntryCount = static_cast<int>(sizeof(kMenuEntries) / sizeof(kMenuEntries[0]));

constexpr float kMenuButtonWidth = 320.0f;
constexpr float kMenuButtonHeight = 56.0f;
constexpr float kMenuButtonGap = 18.0f;
constexpr float kMenuButtonTop = 342.0f;
constexpr float kMenuButtonRadius = 12.0f;

struct MenuRect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

MenuRect menu_button_rect(int index) {
    const float x = (glory::config::kWorldWidth - kMenuButtonWidth) * 0.5f;
    const float y =
        kMenuButtonTop + static_cast<float>(index) * (kMenuButtonHeight + kMenuButtonGap);
    return {x, y, kMenuButtonWidth, kMenuButtonHeight};
}

bool point_in_rect(float x, float y, const MenuRect& rect) {
    return x >= rect.x && x <= rect.x + rect.width && y >= rect.y && y <= rect.y + rect.height;
}

void fill_rounded_rect(glory::Renderer& renderer, const MenuRect& rect, float radius,
                       glory::Color color) {
    const float r = (std::min)(radius, (std::min)(rect.width, rect.height) * 0.5f);
    renderer.fill_rect(rect.x + r, rect.y, rect.width - 2.0f * r, rect.height, color);
    renderer.fill_rect(rect.x, rect.y + r, rect.width, rect.height - 2.0f * r, color);
    renderer.fill_circle(rect.x + r, rect.y + r, r, color);
    renderer.fill_circle(rect.x + rect.width - r, rect.y + r, r, color);
    renderer.fill_circle(rect.x + r, rect.y + rect.height - r, r, color);
    renderer.fill_circle(rect.x + rect.width - r, rect.y + rect.height - r, r, color);
}

// ---------- 角色页面 ----------

struct CharacterCardInfo {
    const char* name;
    const char* subtitle;
    const char* hint;
    bool available;
};

constexpr CharacterCardInfo kCharacterCards[] = {
    {"格洛里恩", "力量 · 智识", "查看详情", true},
    {"待定角色", "即将登场", "敬请期待", false},
    {"待定角色", "即将登场", "敬请期待", false},
    {"待定角色", "即将登场", "敬请期待", false},
};
constexpr int kCharacterCardCount =
    static_cast<int>(sizeof(kCharacterCards) / sizeof(kCharacterCards[0]));

constexpr float kCharacterCardWidth = 250.0f;
constexpr float kCharacterCardHeight = 360.0f;
constexpr float kCharacterCardGap = 36.0f;
constexpr float kCharacterCardTop = 190.0f;

MenuRect character_card_rect(int index) {
    const float total = static_cast<float>(kCharacterCardCount) * kCharacterCardWidth +
                        static_cast<float>(kCharacterCardCount - 1) * kCharacterCardGap;
    const float x0 = (glory::config::kWorldWidth - total) * 0.5f;
    return {x0 + static_cast<float>(index) * (kCharacterCardWidth + kCharacterCardGap),
            kCharacterCardTop, kCharacterCardWidth, kCharacterCardHeight};
}

MenuRect back_button_rect() {
    return {24.0f, 22.0f, 96.0f, 42.0f};
}

// 技能说明：图标类型 0 普通攻击，1 主要技能，2 次要技能，3 核心技能
struct SkillDescription {
    const char* name;
    const char* line1;
    const char* line2;
    glory::Color accent;
    int icon;
};

constexpr SkillDescription kSkillDescriptions[] = {
    {"普通攻击", "向面朝方向挥出 150° 火焰横扫，刀锋实际扫过目标",
     "（覆盖其半径 1/3）即造成伤害，冷却 0.8 秒。", {220, 230, 245, 255}, 0},
    {"炽焰法阵", "在鼠标位置召唤半径 1.4 米的火焰法阵，最远 5 米，",
     "对法阵内所有目标造成伤害，冷却 5 秒。", {255, 150, 60, 255}, 1},
    {"流光冲袭", "朝面朝方向冲刺 4 米，撞击路径上的目标造成伤害，",
     "拖尾为白色流光，冷却 4 秒。", {170, 225, 255, 255}, 2},
    {"怒焰潮涌", "以自身为中心爆发半径 1.2 米的深色火焰，",
     "火焰自内向外如海浪般层层喷发，冷却 6 秒。", {255, 95, 55, 255}, 3},
};
constexpr int kSkillDescriptionCount =
    static_cast<int>(sizeof(kSkillDescriptions) / sizeof(kSkillDescriptions[0]));

// 角色详情页中间的技能图标布局，点击与绘制共用同一套坐标
constexpr float kDetailCenterX = 356.0f;
constexpr float kDetailCenterWidth = 580.0f;
constexpr float kDetailIconRadius = 40.0f;
constexpr float kDetailIconCenterY = 194.0f;

glory::Vec2 detail_skill_icon_center(int index) {
    const float column_width = kDetailCenterWidth / 4.0f;
    return {kDetailCenterX + column_width * (static_cast<float>(index) + 0.5f),
            kDetailIconCenterY};
}

// 技能图标：统一的圆形徽章，不同技能使用不同纹样与配色
void draw_skill_icon(glory::Renderer& renderer, glory::Vec2 center, float radius, int kind,
                     const glory::Color& accent) {
    constexpr float kPi2 = 6.28318530718f;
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

struct PlayerView {
    glory::Vec2 position;
    glory::Vec2 target;
    float aim = 0.0f;
    float aim_target = 0.0f;
};

// 沿最短弧插值角度，避免在 ±pi 处翻转
float angle_lerp(float from, float to, float t) {
    constexpr float kPi = 3.14159265359f;
    constexpr float kTwoPi = 6.28318530718f;

    float delta = std::fmod(to - from + kPi, kTwoPi);
    if (delta < 0.0f) {
        delta += kTwoPi;
    }
    delta -= kPi;
    return from + delta * t;
}

// 半包圆的弧形箭头：弧线环绕玩家外侧，箭头指向攻击方向
void draw_attack_arrow(glory::Renderer& renderer, glory::Vec2 center, float body_radius,
                       float angle) {
    constexpr float kHalfSpan = 1.309f; // 75°，总计约 150° 的半包弧
    constexpr int kSegments = 18;
    const glory::Color color{135, 200, 255, 255};
    const float arc_radius = body_radius + 10.0f;

    float previous_x = center.x + std::cos(angle - kHalfSpan) * arc_radius;
    float previous_y = center.y + std::sin(angle - kHalfSpan) * arc_radius;
    for (int i = 1; i <= kSegments; ++i) {
        const float step =
            angle - kHalfSpan + (2.0f * kHalfSpan * static_cast<float>(i)) / kSegments;
        const float x = center.x + std::cos(step) * arc_radius;
        const float y = center.y + std::sin(step) * arc_radius;
        renderer.draw_line(previous_x, previous_y, x, y, color);
        previous_x = x;
        previous_y = y;
    }

    const glory::Vec2 direction{std::cos(angle), std::sin(angle)};
    const glory::Vec2 perpendicular{-direction.y, direction.x};
    const glory::Vec2 tip = center + direction * (body_radius + 22.0f);
    const glory::Vec2 base = center + direction * (body_radius + 6.0f);
    const glory::Vec2 left = base + perpendicular * 7.0f;
    const glory::Vec2 right = base - perpendicular * 7.0f;
    renderer.fill_triangle(tip.x, tip.y, left.x, left.y, right.x, right.y, color);
}

constexpr float kAttackSweepSeconds = glory::config::kNormalAttackSweepSeconds;
constexpr float kAttackFadeSeconds = 0.12f;

struct AttackAnim {
    float aim_angle = 0.0f;
    float elapsed = 0.0f;
};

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
    const auto make_color = [&alpha](float r, float g, float b, float a) {
        return glory::Color{alpha(r), alpha(g), alpha(b), alpha(a)};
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

// 单簇火焰：由底部宽基座收拢到摆动的水滴状火尖
// 火焰顶点批量收集：把大量渐变三角形合并为一次绘制
struct FireBatch {
    std::vector<SDL_Vertex> vertices;
    std::vector<int> indices;

    static SDL_FColor to_fcolor(glory::Color color) {
        return SDL_FColor{static_cast<float>(color.r) / 255.0f,
                          static_cast<float>(color.g) / 255.0f,
                          static_cast<float>(color.b) / 255.0f,
                          static_cast<float>(color.a) / 255.0f};
    }

    void triangle(float x1, float y1, glory::Color c1, float x2, float y2, glory::Color c2,
                  float x3, float y3, glory::Color c3) {
        const int base = static_cast<int>(vertices.size());
        vertices.push_back(SDL_Vertex{SDL_FPoint{x1, y1}, to_fcolor(c1), SDL_FPoint{0.0f, 0.0f}});
        vertices.push_back(SDL_Vertex{SDL_FPoint{x2, y2}, to_fcolor(c2), SDL_FPoint{0.0f, 0.0f}});
        vertices.push_back(SDL_Vertex{SDL_FPoint{x3, y3}, to_fcolor(c3), SDL_FPoint{0.0f, 0.0f}});
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
    }

    void flush(SDL_Renderer* renderer) {
        if (renderer != nullptr && !indices.empty()) {
            SDL_RenderGeometry(renderer, nullptr, vertices.data(),
                               static_cast<int>(vertices.size()), indices.data(),
                               static_cast<int>(indices.size()));
        }
        vertices.clear();
        indices.clear();
    }
};

// 单簇火焰：纵向渐变色 + 中心高温脊线 + 边缘冷却，形成立体火焰
void draw_flame(FireBatch& batch, float base_x, float base_y, float half_width,
                float flame_height, float sway, float base_alpha, float phase,
                float bulge = 1.0f) {
    if (flame_height <= 1.0f || half_width <= 0.0f || base_alpha <= 0.0f) {
        return;
    }

    constexpr int kSegments = 6;
    constexpr float kPi = 3.14159265359f;

    // 纵向温度渐变：底部亮黄 → 橙 → 红 → 暗红火尖
    const auto flame_color = [](float t, float alpha) {
        constexpr float kHot[3] = {255.0f, 248.0f, 215.0f};
        constexpr float kWarm[3] = {255.0f, 160.0f, 55.0f};
        constexpr float kRed[3] = {225.0f, 70.0f, 18.0f};
        constexpr float kDark[3] = {110.0f, 14.0f, 4.0f};

        float red = kHot[0];
        float green = kHot[1];
        float blue = kHot[2];

        if (t < 0.22f) {
            const float k = t / 0.22f;
            red = kHot[0] + (kWarm[0] - kHot[0]) * k;
            green = kHot[1] + (kWarm[1] - kHot[1]) * k;
            blue = kHot[2] + (kWarm[2] - kHot[2]) * k;
        } else if (t < 0.6f) {
            const float k = (t - 0.22f) / 0.38f;
            red = kWarm[0] + (kRed[0] - kWarm[0]) * k;
            green = kWarm[1] + (kRed[1] - kWarm[1]) * k;
            blue = kWarm[2] + (kRed[2] - kWarm[2]) * k;
        } else {
            const float k = (t - 0.6f) / 0.4f;
            red = kRed[0] + (kDark[0] - kRed[0]) * k;
            green = kRed[1] + (kDark[1] - kRed[1]) * k;
            blue = kRed[2] + (kDark[2] - kRed[2]) * k;
        }

        const float fade = 1.0f - std::pow(t, 1.45f);
        return glory::Color{static_cast<uint8_t>(red), static_cast<uint8_t>(green),
                            static_cast<uint8_t>(blue),
                            static_cast<uint8_t>((std::max)(0.0f, (std::min)(
                                255.0f, alpha * fade)))};
    };

    struct Sample {
        float center_x = 0.0f;
        float y = 0.0f;
        float half = 0.0f;
        glory::Color edge;
        glory::Color middle;
        glory::Color core;
    };

    const auto mix_color = [](glory::Color a, glory::Color b, float t) {
        const auto mix = [t](uint8_t x, uint8_t y) {
            return static_cast<uint8_t>(static_cast<float>(x) +
                                        (static_cast<float>(y) - static_cast<float>(x)) * t);
        };
        return glory::Color{mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a)};
    };

    const auto sample = [&](float t) {
        const float wobble =
            std::sin(phase + t * 7.3f) * half_width * 0.16f * std::sin(t * kPi);
        const float center_x = base_x + sway * std::pow(t, 1.7f) + wobble;
        const float y = base_y - flame_height * t;
        const float taper = std::pow(1.0f - t, 0.82f);
        const float belly = (0.75f + 0.45f * std::sin(t * kPi)) * bulge;
        float half = half_width * taper * belly / 0.75f;
        half *= 0.9f + 0.18f * std::sin(phase * 1.9f + t * 5.1f);

        Sample out;
        out.center_x = center_x;
        out.y = y;
        out.half = half;
        out.core = flame_color(t, base_alpha);
        out.core.g = static_cast<uint8_t>((std::min)(255, static_cast<int>(out.core.g) + 32));
        out.core.r = static_cast<uint8_t>((std::min)(255, static_cast<int>(out.core.r) + 6));
        out.core.b = static_cast<uint8_t>((std::min)(255, static_cast<int>(out.core.b) + 26));
        out.core.a = static_cast<uint8_t>((std::min)(255, static_cast<int>(out.core.a) + 22));

        out.edge = flame_color(t, base_alpha);
        out.edge.r = static_cast<uint8_t>(static_cast<float>(out.edge.r) * 0.78f);
        out.edge.g = static_cast<uint8_t>(static_cast<float>(out.edge.g) * 0.58f);
        out.edge.b = static_cast<uint8_t>(static_cast<float>(out.edge.b) * 0.5f);
        out.edge.a = static_cast<uint8_t>(static_cast<float>(out.edge.a) * 0.82f);

        out.middle = mix_color(out.edge, out.core, 0.62f);
        return out;
    };

    const auto draw_quad = [&](float x1, float y1, glory::Color c1, float x2, float y2,
                               glory::Color c2, float x3, float y3, glory::Color c3,
                               float x4, float y4, glory::Color c4) {
        batch.triangle(x1, y1, c1, x2, y2, c2, x3, y3, c3);
        batch.triangle(x1, y1, c1, x3, y3, c3, x4, y4, c4);
    };

    Sample previous = sample(0.0f);
    for (int segment = 1; segment <= kSegments; ++segment) {
        const float t = static_cast<float>(segment) / static_cast<float>(kSegments);
        const Sample current = sample(t);

        const float prev_left = previous.center_x - previous.half;
        const float prev_left_inner = previous.center_x - previous.half * 0.45f;
        const float prev_right_inner = previous.center_x + previous.half * 0.45f;
        const float prev_right = previous.center_x + previous.half;
        const float cur_left = current.center_x - current.half;
        const float cur_left_inner = current.center_x - current.half * 0.45f;
        const float cur_right_inner = current.center_x + current.half * 0.45f;
        const float cur_right = current.center_x + current.half;

        // 五个采样列：暗红边缘 → 橙色过渡 → 亮黄高温核心 → 对称回落
        draw_quad(prev_left, previous.y, previous.edge, prev_left_inner, previous.y,
                  previous.middle, cur_left_inner, current.y, current.middle, cur_left,
                  current.y, current.edge);
        draw_quad(prev_left_inner, previous.y, previous.middle, previous.center_x,
                  previous.y, previous.core, current.center_x, current.y, current.core,
                  cur_left_inner, current.y, current.middle);
        draw_quad(previous.center_x, previous.y, previous.core, prev_right_inner, previous.y,
                  previous.middle, cur_right_inner, current.y, current.middle,
                  current.center_x, current.y, current.core);
        draw_quad(prev_right_inner, previous.y, previous.middle, prev_right, previous.y,
                  previous.edge, cur_right, current.y, current.edge, cur_right_inner,
                  current.y, current.middle);

        previous = current;
    }
}

// 主界面底部向上燃烧的火焰
void draw_menu_fire(glory::Renderer& renderer, float width, float height, float time) {
    const auto alpha = [](float value) {
        return static_cast<uint8_t>((std::max)(0.0f, (std::min)(255.0f, value)));
    };
    const auto hash = [](float seed) {
        const float value = std::sin(seed * 127.1f) * 43758.5453f;
        return value - std::floor(value);
    };

    // 底部柔和热光：用光晕代替实体色带
    renderer.draw_glow(width * 0.5f, height + 30.0f, width * 0.62f,
                       {255, 88, 22, alpha(20.0f)});
    for (int i = 0; i < 15; ++i) {
        const float x = width * (static_cast<float>(i) + 0.5f) / 15.0f +
                        (hash(static_cast<float>(i) * 7.3f) - 0.5f) * 36.0f;
        const float flicker =
            0.65f + 0.35f * std::sin(time * 2.2f + static_cast<float>(i) * 1.7f);
        const float radius = 80.0f + 115.0f * hash(static_cast<float>(i) * 3.7f + 1.1f);
        renderer.draw_glow(x, height + 8.0f, radius,
                           {255, 105, 30, alpha(24.0f * flicker)});
    }

    // 火焰主体：外焰、中焰、内焰三层叠加，边缘自然过渡
    FireBatch batch;
    batch.vertices.reserve(14000);
    batch.indices.reserve(22000);

    // 远景热雾：大而淡的火焰，填补轮廓、柔化边缘
    constexpr int kHazeFlames = 20;
    for (int i = 0; i < kHazeFlames; ++i) {
        const float seed0 = hash(static_cast<float>(i) * 3.17f + 0.9f);
        const float seed1 = hash(static_cast<float>(i) * 6.43f + 2.7f);
        const float x =
            width * (static_cast<float>(i) + 0.5f) / static_cast<float>(kHazeFlames) +
            (seed0 - 0.5f) * 60.0f;
        const float sway =
            std::sin(time * (0.8f + seed1 * 0.9f) + seed0 * 6.2831853f) * 18.0f;
        const float flame_height =
            (55.0f + 95.0f * seed1) * (0.8f + 0.2f * std::sin(time * 0.7f + seed0 * 5.0f));
        draw_flame(batch, x, height + 16.0f, 26.0f + 30.0f * seed0, flame_height, sway,
                   12.0f, seed0 * 6.2831853f + time * 1.1f, 1.15f);
    }

    // 火焰主体：外焰、中焰、内焰三层叠加，边缘自然过渡
    const float base_y = height + 10.0f;
    constexpr int kFlames = 64;
    for (int i = 0; i < kFlames; ++i) {
        const float seed0 = hash(static_cast<float>(i) * 1.37f + 0.5f);
        const float seed1 = hash(static_cast<float>(i) * 4.91f + 2.0f);
        const float seed2 = hash(static_cast<float>(i) * 8.13f + 5.1f);
        const float base_x =
            width * (static_cast<float>(i) + 0.5f) / static_cast<float>(kFlames) +
            (seed0 - 0.5f) * 26.0f;
        const float phase = seed2 * 6.2831853f;
        const float wind = std::sin(time * 1.15f + base_x * 0.015f) * 7.0f;
        const float sway =
            wind + std::sin(time * (1.3f + seed0 * 1.7f) + phase) * (7.0f + 15.0f * seed1);
        const float pulse =
            0.6f + 0.4f * std::sin(time * (2.1f + seed1 * 2.2f) + phase * 1.6f);
        const float flame_height =
            (40.0f + 105.0f * seed0) * pulse *
            (0.8f + 0.25f * std::sin(time * 0.8f + seed0 * 6.2831853f));
        const float base_half = 10.0f + 18.0f * seed1;

        const float flame_alpha = 65.0f + 45.0f * pulse;
        const float flame_phase = phase + time * 1.4f;
        draw_flame(batch, base_x, base_y, base_half, flame_height, sway, flame_alpha,
                   flame_phase, 0.9f + 0.3f * seed2);
        if (seed2 > 0.45f) {
            const float side = seed0 > 0.5f ? 1.0f : -1.0f;
            draw_flame(batch, base_x + side * base_half * 1.05f, base_y,
                       base_half * 0.48f, flame_height * 0.55f,
                       sway * 0.8f + side * 6.0f, flame_alpha * 0.55f, flame_phase + 1.9f,
                       1.0f);
        }
    }

    // 底部炽白的火舌根部
    constexpr int kBaseFlames = 32;
    for (int i = 0; i < kBaseFlames; ++i) {
        const float seed = hash(static_cast<float>(i) * 2.71f + 4.0f);
        const float x =
            width * (static_cast<float>(i) + 0.5f) / static_cast<float>(kBaseFlames) +
            (seed - 0.5f) * 20.0f;
        const float flicker = 0.5f + 0.5f * std::sin(time * 6.0f + static_cast<float>(i) * 1.3f);
        draw_flame(batch, x, height + 2.0f, 2.5f + 3.5f * seed, 8.0f + 18.0f * flicker,
                   std::sin(time * 3.0f + static_cast<float>(i)) * 2.0f, 55.0f * flicker,
                   static_cast<float>(i) * 1.7f + time * 3.5f);
    }

    batch.flush(renderer.handle());

    // 上升火星
    constexpr int kEmbers = 90;
    for (int i = 0; i < kEmbers; ++i) {
        const float seed0 = hash(static_cast<float>(i) * 5.31f + 0.7f);
        const float seed1 = hash(static_cast<float>(i) * 9.17f + 3.3f);
        const float cycle = 2.4f + 3.4f * seed0;
        const float lifecycle = std::fmod(time + seed1 * cycle, cycle) / cycle;
        const float x = width * seed0 +
                        std::sin(time * 1.1f + static_cast<float>(i) * 0.7f) * 30.0f +
                        lifecycle * 40.0f * (seed1 - 0.5f);
        const float y = height + 12.0f - lifecycle * (140.0f + 260.0f * seed1);
        const float fade = (1.0f - lifecycle) *
                           (0.5f + 0.5f * std::sin(time * 6.0f + static_cast<float>(i) * 1.9f));
        renderer.fill_circle(x, y, 0.6f + 1.2f * seed0,
                             {255, 205, 125, alpha(170.0f * fade)});
        renderer.fill_circle(x, y, 2.0f + 2.5f * seed0,
                             {255, 120, 40, alpha(32.0f * fade)});
    }
}

constexpr float kDashTrailSeconds = 0.30f;
constexpr float kZoneFxSeconds = 0.80f;
constexpr float kUltimateFxSeconds = 0.70f;

struct SkillAnim {
    glory::net::ActionType action = glory::net::ActionType::SkillQ;
    glory::Vec2 position;
    glory::Vec2 end_position;
    float elapsed = 0.0f;
};

// 技能瞄准状态：按下技能键进入瞄准，再按鼠标左键释放
enum class AimSkill {
    None,
    SkillQ,
    SkillE,
    SkillR,
};

// 双击技能键的判定间隔（毫秒）
constexpr uint64_t kSkillDoubleTapMs = 300;

float skill_fx_duration(glory::net::ActionType action) {
    switch (action) {
    case glory::net::ActionType::SkillE:
        return kDashTrailSeconds;
    case glory::net::ActionType::SkillQ:
        return kZoneFxSeconds;
    case glory::net::ActionType::SkillR:
        return kUltimateFxSeconds;
    default:
        return 0.0f;
    }
}

uint8_t clamp_alpha(float value) {
    return static_cast<uint8_t>((std::max)(0.0f, (std::min)(255.0f, value)));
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
    constexpr float kPi2 = 6.28318530718f;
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
    constexpr float kPi2 = 6.28318530718f;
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

class GameClient {
public:
    bool initialize(const Options& options);
    void shutdown();
    int run();

private:
    void handle_net_event(const glory::NetEvent& event);
    void apply_snapshot(const glory::net::Snapshot& snapshot);
    void send_action(glory::net::ActionType action_type);
    void handle_skill_key(AimSkill skill);
    bool skill_ready(AimSkill skill) const;
    void start_skill_cooldown(AimSkill skill);
    void tick_skill_cooldowns(float dt);
    void begin_aiming(AimSkill skill);
    void cancel_aiming();
    void cast_aimed_skill();
    void draw_skill_indicator();
    void update(float dt);
    void update_menu(float dt);
    void render();
    void render_menu();
    void render_character_select();
    void render_character_detail();
    void draw_back_button(float mouse_x, float mouse_y);
    void draw_toast_overlay();
    void refresh_title(float dt);
    void enter_range();
    void leave_range(const char* reason = nullptr);
    void enter_character_select();
    void enter_character_detail();
    void handle_menu_click(float x, float y);
    void handle_character_select_click(float x, float y);
    void handle_character_detail_click(float x, float y);
    void show_toast(const char* text);

    glory::Renderer renderer_;
    glory::TextRenderer title_font_;
    glory::TextRenderer ui_font_;
    glory::TextRenderer body_font_;
    glory::NetHost net_;

    Options options_;
    AppState state_ = AppState::Menu;
    float menu_time_ = 0.0f;
    int hovered_menu_index_ = -1;
    int selected_skill_index_ = 0;
    std::string toast_;
    float toast_timer_ = 0.0f;

    std::unordered_map<uint32_t, PlayerView> players_;
    std::unordered_map<uint32_t, AttackAnim> attack_animations_;
    std::vector<SkillAnim> skill_animations_;
    bool has_target_ = false;
    glory::Vec2 target_position_;
    float target_flash_ = 0.0f;
    uint32_t local_player_id_ = 0;
    uint32_t server_peer_id_ = 0;
    uint32_t input_seq_ = 0;
    float local_aim_angle_ = 0.0f;
    AimSkill aiming_skill_ = AimSkill::None;
    AimSkill last_skill_key_ = AimSkill::None;
    uint64_t last_skill_key_ms_ = 0;
    float skill_cooldown_q_ = 0.0f;
    float skill_cooldown_e_ = 0.0f;
    float skill_cooldown_r_ = 0.0f;
    bool connected_ = false;
    bool connecting_ = false;
    bool running_ = true;
    glory::net::SurroundingsType surroundings_ = glory::net::SurroundingsType::Fire;

    float input_accumulator_ = 0.0f;
    float title_timer_ = 0.0f;
    float fps_timer_ = 0.0f;
    int fps_frames_ = 0;
    float fps_ = 0.0f;
};

bool GameClient::initialize(const Options& options) {
    options_ = options;

    if (!renderer_.create("Glory", glory::config::kWindowWidth, glory::config::kWindowHeight)) {
        return false;
    }

    if (!title_font_.load(renderer_.handle(), "C:/Windows/Fonts/msyhbd.ttc", 118.0f) &&
        !title_font_.load(renderer_.handle(), "C:/Windows/Fonts/msyh.ttc", 118.0f)) {
        glory::log_error("主标题字体加载失败");
        return false;
    }
    if (!ui_font_.load(renderer_.handle(), "C:/Windows/Fonts/msyh.ttc", 30.0f) &&
        !ui_font_.load(renderer_.handle(), "C:/Windows/Fonts/simhei.ttf", 30.0f)) {
        glory::log_error("界面字体加载失败");
        return false;
    }
    if (!body_font_.load(renderer_.handle(), "C:/Windows/Fonts/msyh.ttc", 20.0f) &&
        !body_font_.load(renderer_.handle(), "C:/Windows/Fonts/simhei.ttf", 20.0f)) {
        glory::log_error("正文字体加载失败");
        return false;
    }

    // 主界面也保持与服务器的连接，以便实时接收全服广播（如主界面附加特效）
    if (net_.start_client() && net_.connect(options_.host.c_str(), options_.port)) {
        connecting_ = true;
        glory::log_info("正在连接服务器 %s:%u", options_.host.c_str(),
                        static_cast<unsigned>(options_.port));
    } else {
        net_.stop();
        glory::log_warn("初始连接服务器失败，进入主界面（进入靶场时会重试）");
    }

    state_ = AppState::Menu;
    renderer_.set_title("Glory");
    glory::log_info("客户端启动完成，进入主界面（目标服务器 %s:%u）", options_.host.c_str(),
                    static_cast<unsigned>(options_.port));
    return true;
}

void GameClient::shutdown() {
    title_font_.destroy();
    ui_font_.destroy();
    body_font_.destroy();
    net_.stop();
    renderer_.destroy();
}

int GameClient::run() {
    using Clock = std::chrono::steady_clock;
    auto previous = Clock::now();

    while (running_) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running_ = false;
            } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                if (state_ == AppState::Range) {
                    if (event.button.button == SDL_BUTTON_LEFT) {
                        // 瞄准状态下左键释放技能，否则为普通攻击
                        if (aiming_skill_ != AimSkill::None) {
                            cast_aimed_skill();
                        } else {
                            send_action(glory::net::ActionType::NormalAttack);
                        }
                    } else if (event.button.button == SDL_BUTTON_RIGHT) {
                        // 右键取消瞄准
                        cancel_aiming();
                    }
                } else if (state_ == AppState::CharacterSelect) {
                    if (event.button.button == SDL_BUTTON_LEFT) {
                        handle_character_select_click(event.button.x, event.button.y);
                    }
                } else if (state_ == AppState::CharacterDetail) {
                    if (event.button.button == SDL_BUTTON_LEFT) {
                        handle_character_detail_click(event.button.x, event.button.y);
                    }
                } else if (event.button.button == SDL_BUTTON_LEFT) {
                    handle_menu_click(event.button.x, event.button.y);
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                if (state_ == AppState::Range) {
                    if (event.key.key == SDLK_ESCAPE) {
                        if (aiming_skill_ != AimSkill::None) {
                            cancel_aiming();
                        } else {
                            leave_range();
                        }
                    } else if (event.key.key == SDLK_Q) {
                        handle_skill_key(AimSkill::SkillQ);
                    } else if (event.key.key == SDLK_E) {
                        handle_skill_key(AimSkill::SkillE);
                    } else if (event.key.key == SDLK_R) {
                        handle_skill_key(AimSkill::SkillR);
                    }
                } else if (event.key.key == SDLK_ESCAPE) {
                    if (state_ == AppState::CharacterDetail) {
                        state_ = AppState::CharacterSelect;
                        renderer_.set_title("Glory | 选择角色");
                    } else if (state_ == AppState::CharacterSelect) {
                        state_ = AppState::Menu;
                        renderer_.set_title("Glory");
                    } else {
                        running_ = false;
                    }
                }
            }
        }

        glory::NetEvent net_event;
        while (net_.poll(net_event, 0)) {
            handle_net_event(net_event);
            if (!running_) {
                break;
            }
        }
        if (!running_) {
            break;
        }

        const auto now = Clock::now();
        float delta_time = std::chrono::duration<float>(now - previous).count();
        previous = now;
        delta_time = std::clamp(delta_time, 0.0f, 0.1f);

        // 冷却在主界面与靶场都持续推进，与服务器保持一致
        tick_skill_cooldowns(delta_time);

        if (toast_timer_ > 0.0f) {
            toast_timer_ = (std::max)(0.0f, toast_timer_ - delta_time);
        }

        if (state_ == AppState::Menu) {
            update_menu(delta_time);
            render_menu();
        } else if (state_ == AppState::Range) {
            update(delta_time);
            render();
        } else if (state_ == AppState::CharacterSelect) {
            render_character_select();
        } else {
            render_character_detail();
        }
    }

    return 0;
}

void GameClient::handle_net_event(const glory::NetEvent& event) {
    switch (event.type) {
    case glory::NetEvent::Type::Connected: {
        server_peer_id_ = event.peer_id;
        connected_ = true;
        connecting_ = false;

        glory::net::Hello hello;
        const std::vector<uint8_t> packet = glory::net::encode_hello(hello);
        net_.send(server_peer_id_, packet.data(), packet.size(), true,
                  glory::config::kChannelControl);
        glory::log_info("已连接服务器，发送协议握手");
        break;
    }
    case glory::NetEvent::Type::Disconnected: {
        if (event.peer_id == server_peer_id_ || (server_peer_id_ == 0 && connecting_)) {
            connected_ = false;
            connecting_ = false;
            server_peer_id_ = 0;
            local_player_id_ = 0;
            if (state_ == AppState::Range) {
                state_ = AppState::Menu;
                renderer_.set_title("Glory");
            }
            show_toast("与服务器断开连接");
            glory::log_warn("与服务器断开连接");
        }
        break;
    }
    case glory::NetEvent::Type::Received: {
        if (event.peer_id != server_peer_id_ || event.payload.empty()) {
            break;
        }

        glory::net::Reader reader(event.payload.data(), event.payload.size());
        const auto type = static_cast<glory::net::MsgType>(reader.u8());

        if (type == glory::net::MsgType::Welcome) {
            glory::net::Welcome welcome;
            if (!glory::net::decode_welcome(reader, welcome)) {
                glory::log_warn("收到损坏的 Welcome 包");
                break;
            }
            local_player_id_ = welcome.player_id;
            glory::log_info("已加入世界：玩家 ID %u，服务器 tick %u",
                            static_cast<unsigned>(welcome.player_id),
                            static_cast<unsigned>(welcome.tick_rate));
        } else if (type == glory::net::MsgType::Snapshot) {
            glory::net::Snapshot snapshot;
            if (!glory::net::decode_snapshot(reader, snapshot)) {
                glory::log_warn("收到损坏的快照包");
                break;
            }
            apply_snapshot(snapshot);
        } else if (type == glory::net::MsgType::AttackEvent) {
            if (state_ != AppState::Range) {
                break;
            }
            glory::net::AttackEvent attack;
            if (!glory::net::decode_attack_event(reader, attack)) {
                glory::log_warn("收到损坏的攻击事件包");
                break;
            }
            attack_animations_[attack.player_id] = AttackAnim{attack.aim_angle, 0.0f};
        } else if (type == glory::net::MsgType::SkillEvent) {
            if (state_ != AppState::Range) {
                break;
            }
            glory::net::SkillEvent skill;
            if (!glory::net::decode_skill_event(reader, skill)) {
                glory::log_warn("收到损坏的技能事件包");
                break;
            }
            skill_animations_.push_back(
                SkillAnim{skill.action, skill.position, skill.end_position, 0.0f});
        } else if (type == glory::net::MsgType::Surroundings) {
            glory::net::Surroundings surroundings;
            if (!glory::net::decode_surroundings(reader, surroundings)) {
                glory::log_warn("收到损坏的主界面特效包");
                break;
            }
            surroundings_ = surroundings.type;
            glory::log_info("主界面附加特效：%s",
                            surroundings.type == glory::net::SurroundingsType::Fire ? "火焰"
                                                                                    : "无");
        }
        break;
    }
    case glory::NetEvent::Type::None:
        break;
    }
}

void GameClient::apply_snapshot(const glory::net::Snapshot& snapshot) {
    std::unordered_map<uint32_t, PlayerView> next;
    next.reserve(snapshot.players.size());

    for (const glory::net::PlayerState& state : snapshot.players) {
        PlayerView view;
        const auto it = players_.find(state.id);
        if (it != players_.end()) {
            view = it->second;
        } else {
            view.position = state.position;
            view.aim = state.aim_angle;
        }
        view.target = state.position;
        view.aim_target = state.aim_angle;
        next.emplace(state.id, view);
    }

    players_ = std::move(next);

    has_target_ = snapshot.has_target;
    target_position_ = snapshot.target_position;
    target_flash_ = (std::max)(target_flash_, snapshot.target_flash);
}

void GameClient::enter_range() {
    attack_animations_.clear();
    skill_animations_.clear();
    input_accumulator_ = 0.0f;
    toast_timer_ = 0.0f;
    hovered_menu_index_ = -1;

    if (!connected_ && !connecting_) {
        if (!net_.start_client() || !net_.connect(options_.host.c_str(), options_.port)) {
            net_.stop();
            show_toast("无法连接服务器");
            return;
        }
        connecting_ = true;
    }

    state_ = AppState::Range;
    renderer_.set_title("Glory | 靶场");
    glory::log_info("进入靶场");
}

void GameClient::leave_range(const char* reason) {
    // 断开前先把移动输入归零，避免角色在主界面后台继续移动
    if (connected_) {
        glory::net::Input input;
        input.seq = ++input_seq_;
        input.aim_angle = local_aim_angle_;
        const std::vector<uint8_t> packet = glory::net::encode_input(input);
        net_.send(server_peer_id_, packet.data(), packet.size(), false,
                  glory::config::kChannelState);
    }

    attack_animations_.clear();
    skill_animations_.clear();
    aiming_skill_ = AimSkill::None;
    last_skill_key_ = AimSkill::None;
    last_skill_key_ms_ = 0;
    input_accumulator_ = 0.0f;
    state_ = AppState::Menu;
    renderer_.set_title("Glory");
    if (reason != nullptr) {
        show_toast(reason);
    }
    glory::log_info("返回主界面");
}

void GameClient::show_toast(const char* text) {
    toast_ = text != nullptr ? text : "";
    toast_timer_ = 2.0f;
}

void GameClient::handle_menu_click(float x, float y) {
    for (int i = 0; i < kMenuEntryCount; ++i) {
        if (!point_in_rect(x, y, menu_button_rect(i))) {
            continue;
        }

        switch (kMenuEntries[i].action) {
        case MenuAction::Range:
            enter_range();
            break;
        case MenuAction::Quit:
            running_ = false;
            break;
        case MenuAction::Character:
            enter_character_select();
            break;
        case MenuAction::Lobby:
            show_toast("敬请期待");
            break;
        }
        return;
    }
}

void GameClient::update_menu(float dt) {
    menu_time_ += dt;

    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);

    hovered_menu_index_ = -1;
    for (int i = 0; i < kMenuEntryCount; ++i) {
        if (point_in_rect(mouse_x, mouse_y, menu_button_rect(i))) {
            hovered_menu_index_ = i;
        }
    }
}

void GameClient::render_menu() {
    constexpr float kWidth = glory::config::kWorldWidth;
    constexpr float kHeight = glory::config::kWorldHeight;

    renderer_.clear({8, 10, 16, 255});

    // 背景漂浮光尘
    for (int i = 0; i < 36; ++i) {
        const float seed = std::sin(static_cast<float>(i) * 12.9898f) * 43758.5453f;
        const float rand_x = seed - std::floor(seed);
        const float seed2 = std::sin(static_cast<float>(i) * 78.233f) * 12543.1234f;
        const float rand_y = seed2 - std::floor(seed2);
        const float speed = 6.0f + 16.0f * rand_x;
        const float y = std::fmod(rand_y * kHeight + kHeight - menu_time_ * speed, kHeight);
        const float alpha =
            18.0f + 26.0f * (0.5f + 0.5f * std::sin(menu_time_ * 1.7f + i));
        renderer_.fill_circle(rand_x * kWidth, y, 0.8f + 1.4f * rand_y,
                              {255, 200, 140, static_cast<uint8_t>(alpha)});
    }

    // 主界面附加特效（由服务器全服广播控制）
    if (surroundings_ == glory::net::SurroundingsType::Fire) {
        draw_menu_fire(renderer_, kWidth, kHeight, menu_time_);
    }

    // 标题光晕
    const char* title = "GLORY";
    const float title_width = title_font_.measure_text(title);
    const float title_x = (kWidth - title_width) * 0.5f;
    const float title_y = 148.0f;
    const float center_x = kWidth * 0.5f;
    const float center_y = title_y + title_font_.line_height() * 0.5f;
    const float pulse = 0.8f + 0.2f * std::sin(menu_time_ * 2.0f);

    // 标题光晕：径向渐变叠加，柔和过渡
    renderer_.draw_glow(center_x, center_y, 420.0f,
                        {255, 160, 75, static_cast<uint8_t>(80.0f * pulse)});
    renderer_.draw_glow(center_x, center_y, 260.0f,
                        {255, 160, 75, static_cast<uint8_t>(60.0f * pulse)});
    renderer_.draw_glow(center_x, center_y, 150.0f,
                        {255, 175, 95, static_cast<uint8_t>(45.0f * pulse)});

    for (int ring = 1; ring <= 2; ++ring) {
        const float distance = 4.0f * static_cast<float>(ring);
        const uint8_t glow_alpha = ring == 1 ? 22 : 10;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) {
                    continue;
                }
                title_font_.draw_text(
                    title, title_x + static_cast<float>(dx) * distance,
                    title_y + static_cast<float>(dy) * distance,
                    {255, 160, 70, glow_alpha});
            }
        }
    }
    title_font_.draw_text(title, title_x, title_y, {255, 238, 205, 255});

    // 菜单按钮
    for (int i = 0; i < kMenuEntryCount; ++i) {
        const MenuRect base = menu_button_rect(i);
        const bool hovered = i == hovered_menu_index_;
        const glory::Color border = hovered ? glory::Color{236, 192, 110, 255}
                                            : glory::Color{86, 96, 118, 220};
        const glory::Color fill = hovered ? glory::Color{42, 50, 68, 245}
                                          : glory::Color{24, 28, 40, 230};

        fill_rounded_rect(renderer_,
                          {base.x - 1.0f, base.y - 1.0f, base.width + 2.0f,
                           base.height + 2.0f},
                          kMenuButtonRadius + 1.0f, border);
        fill_rounded_rect(renderer_, base, kMenuButtonRadius, fill);

        if (hovered) {
            renderer_.fill_rect(base.x + 1.0f, base.y + 10.0f, 3.0f, base.height - 20.0f,
                                {236, 192, 110, 220});
        }

        const float label_width = ui_font_.measure_text(kMenuEntries[i].label);
        const float label_x = base.x + (base.width - label_width) * 0.5f;
        const float label_y = base.y + (base.height - ui_font_.line_height()) * 0.5f;
        const glory::Color label_color =
            hovered ? glory::Color{255, 236, 200, 255} : glory::Color{200, 208, 224, 255};
        ui_font_.draw_text(kMenuEntries[i].label, label_x, label_y, label_color);
    }

    draw_toast_overlay();

    renderer_.present();
}

void GameClient::draw_toast_overlay() {
    if (toast_timer_ <= 0.0f || toast_.empty()) {
        return;
    }

    constexpr float kWidth = glory::config::kWorldWidth;
    const float fade = (std::min)(1.0f, toast_timer_ / 0.4f);
    const float text_width = ui_font_.measure_text(toast_.c_str());
    const float text_x = (kWidth - text_width) * 0.5f;
    const float text_y = 646.0f;

    fill_rounded_rect(renderer_,
                      {text_x - 18.0f, text_y - 8.0f, text_width + 36.0f,
                       ui_font_.line_height() + 16.0f},
                      10.0f, {16, 18, 26, static_cast<uint8_t>(190.0f * fade)});
    ui_font_.draw_text(toast_.c_str(), text_x, text_y,
                       {255, 190, 120, static_cast<uint8_t>(255.0f * fade)});
}

void GameClient::enter_character_select() {
    state_ = AppState::CharacterSelect;
    renderer_.set_title("Glory | 选择角色");
    toast_timer_ = 0.0f;
}

void GameClient::enter_character_detail() {
    state_ = AppState::CharacterDetail;
    selected_skill_index_ = 0;
    renderer_.set_title("Glory | 格洛里恩");
}

void GameClient::handle_character_select_click(float x, float y) {
    if (point_in_rect(x, y, back_button_rect())) {
        state_ = AppState::Menu;
        renderer_.set_title("Glory");
        toast_timer_ = 0.0f;
        return;
    }

    for (int i = 0; i < kCharacterCardCount; ++i) {
        if (!point_in_rect(x, y, character_card_rect(i))) {
            continue;
        }
        if (kCharacterCards[i].available) {
            enter_character_detail();
        } else {
            show_toast("敬请期待");
        }
        return;
    }
}

void GameClient::handle_character_detail_click(float x, float y) {
    if (point_in_rect(x, y, back_button_rect())) {
        state_ = AppState::CharacterSelect;
        renderer_.set_title("Glory | 选择角色");
        toast_timer_ = 0.0f;
        return;
    }

    // 点击技能图标，切换到对应的技能说明
    const glory::Vec2 click{x, y};
    for (int i = 0; i < kSkillDescriptionCount; ++i) {
        if ((click - detail_skill_icon_center(i)).length() <= kDetailIconRadius + 12.0f) {
            selected_skill_index_ = i;
            return;
        }
    }
}

void GameClient::draw_back_button(float mouse_x, float mouse_y) {
    const MenuRect rect = back_button_rect();
    const bool hovered = point_in_rect(mouse_x, mouse_y, rect);
    const glory::Color border =
        hovered ? glory::Color{236, 192, 110, 255} : glory::Color{86, 96, 118, 220};
    const glory::Color fill =
        hovered ? glory::Color{42, 50, 68, 245} : glory::Color{24, 28, 40, 230};
    const glory::Color foreground =
        hovered ? glory::Color{255, 236, 200, 255} : glory::Color{200, 208, 224, 255};

    fill_rounded_rect(renderer_,
                      {rect.x - 1.0f, rect.y - 1.0f, rect.width + 2.0f, rect.height + 2.0f},
                      11.0f, border);
    fill_rounded_rect(renderer_, rect, 10.0f, fill);

    const float arrow_x = rect.x + 26.0f;
    const float arrow_y = rect.y + rect.height * 0.5f;
    renderer_.draw_line(arrow_x + 6.0f, arrow_y - 7.0f, arrow_x - 1.0f, arrow_y, foreground);
    renderer_.draw_line(arrow_x - 1.0f, arrow_y, arrow_x + 6.0f, arrow_y + 7.0f, foreground);
    body_font_.draw_text("返回", rect.x + 40.0f,
                         rect.y + (rect.height - body_font_.line_height()) * 0.5f, foreground);
}

void GameClient::render_character_select() {
    constexpr float kWidth = glory::config::kWorldWidth;

    renderer_.clear({8, 10, 16, 255});
    renderer_.draw_glow(kWidth * 0.5f, 120.0f, 520.0f, {255, 150, 70, 26});

    const char* title = "选择角色";
    const float title_width = ui_font_.measure_text(title);
    ui_font_.draw_text(title, (kWidth - title_width) * 0.5f, 44.0f, {255, 238, 205, 255});
    const char* subtitle = "请选择要查看的角色";
    const float subtitle_width = body_font_.measure_text(subtitle);
    body_font_.draw_text(subtitle, (kWidth - subtitle_width) * 0.5f, 92.0f,
                         {138, 148, 168, 255});

    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);
    draw_back_button(mouse_x, mouse_y);

    for (int i = 0; i < kCharacterCardCount; ++i) {
        const MenuRect card = character_card_rect(i);
        const bool hovered = point_in_rect(mouse_x, mouse_y, card);
        const bool available = kCharacterCards[i].available;
        const glory::Color border = hovered && available
                                        ? glory::Color{236, 192, 110, 255}
                                        : glory::Color{70, 80, 100, 220};
        const glory::Color fill = hovered && available ? glory::Color{40, 48, 64, 245}
                                                       : glory::Color{22, 26, 38, 232};

        fill_rounded_rect(renderer_,
                          {card.x - 1.0f, card.y - 1.0f, card.width + 2.0f,
                           card.height + 2.0f},
                          15.0f, border);
        fill_rounded_rect(renderer_, card, 14.0f, fill);

        const float center_x = card.x + card.width * 0.5f;
        const float avatar_y = card.y + 108.0f;
        if (available) {
            renderer_.draw_glow(center_x, avatar_y, 92.0f, {90, 170, 255, 40});
            renderer_.fill_circle(center_x, avatar_y, 54.0f, {90, 170, 255, 255});
            renderer_.draw_circle(center_x, avatar_y, 54.0f, {235, 245, 255, 255}, 48);
            renderer_.draw_circle(center_x, avatar_y, 40.0f, {190, 220, 255, 160}, 40);
        } else {
            renderer_.fill_circle(center_x, avatar_y, 54.0f, {38, 42, 54, 255});
            renderer_.draw_circle(center_x, avatar_y, 54.0f, {80, 88, 104, 255}, 48);
            const char* question = "?";
            const float question_width = ui_font_.measure_text(question);
            ui_font_.draw_text(question, center_x - question_width * 0.5f,
                               avatar_y - ui_font_.line_height() * 0.5f,
                               {96, 104, 120, 255});
        }

        const glory::Color name_color =
            available ? glory::Color{240, 244, 252, 255} : glory::Color{120, 128, 145, 255};
        const float name_width = ui_font_.measure_text(kCharacterCards[i].name);
        ui_font_.draw_text(kCharacterCards[i].name, center_x - name_width * 0.5f,
                           card.y + 186.0f, name_color);

        const float card_subtitle_width = body_font_.measure_text(kCharacterCards[i].subtitle);
        body_font_.draw_text(kCharacterCards[i].subtitle,
                             center_x - card_subtitle_width * 0.5f, card.y + 232.0f,
                             {132, 142, 160, 255});

        renderer_.fill_rect(card.x + 32.0f, card.y + 286.0f, card.width - 64.0f, 1.0f,
                            {60, 68, 86, 220});

        const glory::Color hint_color =
            available ? (hovered ? glory::Color{255, 206, 130, 255}
                                 : glory::Color{214, 176, 108, 230})
                      : glory::Color{96, 104, 120, 200};
        const float hint_width = body_font_.measure_text(kCharacterCards[i].hint);
        body_font_.draw_text(kCharacterCards[i].hint, center_x - hint_width * 0.5f,
                             card.y + 312.0f, hint_color);
    }

    draw_toast_overlay();
    renderer_.present();
}

void GameClient::render_character_detail() {
    constexpr float kWidth = glory::config::kWorldWidth;

    renderer_.clear({8, 10, 16, 255});
    renderer_.draw_glow(kWidth * 0.5f, 120.0f, 520.0f, {255, 150, 70, 22});

    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);
    draw_back_button(mouse_x, mouse_y);

    const char* title = "角色详情";
    const float title_width = ui_font_.measure_text(title);
    ui_font_.draw_text(title, (kWidth - title_width) * 0.5f, 44.0f, {255, 238, 205, 255});

    const auto draw_panel = [this](const MenuRect& panel) {
        fill_rounded_rect(renderer_,
                          {panel.x - 1.0f, panel.y - 1.0f, panel.width + 2.0f,
                           panel.height + 2.0f},
                          13.0f, {70, 80, 100, 220});
        fill_rounded_rect(renderer_, panel, 12.0f, {22, 26, 38, 235});
    };

    const MenuRect left{36.0f, 112.0f, 300.0f, 566.0f};
    const MenuRect center{356.0f, 112.0f, 580.0f, 566.0f};
    const MenuRect right{956.0f, 112.0f, 288.0f, 566.0f};
    draw_panel(left);
    draw_panel(center);
    draw_panel(right);

    // 左侧：角色基础数据
    const auto& definition = glory::stats::gloryn();
    const auto character_stats = glory::stats::compute_character_stats(definition);
    const float left_center = left.x + left.width * 0.5f;

    renderer_.draw_glow(left_center, left.y + 92.0f, 96.0f, {90, 170, 255, 42});
    renderer_.fill_circle(left_center, left.y + 92.0f, 52.0f, {90, 170, 255, 255});
    renderer_.draw_circle(left_center, left.y + 92.0f, 52.0f, {235, 245, 255, 255}, 48);

    const float name_width = ui_font_.measure_text(definition.name);
    ui_font_.draw_text(definition.name, left_center - name_width * 0.5f, left.y + 158.0f,
                       {240, 244, 252, 255});
    const char* role_text = "主属性 力量 · 副属性 智识";
    const float role_width = body_font_.measure_text(role_text);
    body_font_.draw_text(role_text, left_center - role_width * 0.5f, left.y + 204.0f,
                         {150, 160, 180, 255});

    renderer_.fill_rect(left.x + 24.0f, left.y + 244.0f, left.width - 48.0f, 1.0f,
                        {60, 68, 86, 220});

    struct StatRow {
        const char* label;
        float value;
    };
    const StatRow rows[] = {
        {"生命上限", character_stats.max_health},
        {"法力上限", character_stats.max_mana},
        {"攻击力", character_stats.attack_power},
        {"防御力", character_stats.defense_power},
        {"移动速度", character_stats.move_speed},
    };
    float row_y = left.y + 272.0f;
    for (const StatRow& row : rows) {
        body_font_.draw_text(row.label, left.x + 30.0f, row_y, {168, 176, 194, 255});
        char value_text[32] = {};
        std::snprintf(value_text, sizeof(value_text), "%.0f", static_cast<double>(row.value));
        const float value_width = body_font_.measure_text(value_text);
        body_font_.draw_text(value_text, left.x + left.width - 30.0f - value_width, row_y,
                             {245, 232, 205, 255});
        row_y += 44.0f;
    }

    // 中间：技能图标，点击图标切换下方说明
    for (int i = 0; i < kSkillDescriptionCount; ++i) {
        const glory::Vec2 icon_center = detail_skill_icon_center(i);
        const bool selected = i == selected_skill_index_;
        const bool hovered =
            (glory::Vec2{mouse_x, mouse_y} - icon_center).length() <= kDetailIconRadius + 8.0f;

        if (selected) {
            renderer_.draw_glow(icon_center.x, icon_center.y, kDetailIconRadius * 2.2f,
                                {kSkillDescriptions[i].accent.r, kSkillDescriptions[i].accent.g,
                                 kSkillDescriptions[i].accent.b, 34});
        }
        draw_skill_icon(renderer_, icon_center, kDetailIconRadius,
                        kSkillDescriptions[i].icon, kSkillDescriptions[i].accent);
        if (selected) {
            renderer_.draw_circle(icon_center.x, icon_center.y, kDetailIconRadius + 4.0f,
                                  kSkillDescriptions[i].accent, 48);
        } else if (hovered) {
            renderer_.draw_circle(icon_center.x, icon_center.y, kDetailIconRadius + 3.0f,
                                  {255, 255, 255, 120}, 48);
        }

        const float skill_name_width = body_font_.measure_text(kSkillDescriptions[i].name);
        const glory::Color name_color =
            selected ? kSkillDescriptions[i].accent : glory::Color{225, 230, 240, 255};
        body_font_.draw_text(kSkillDescriptions[i].name,
                             icon_center.x - skill_name_width * 0.5f,
                             icon_center.y + kDetailIconRadius + 14.0f, name_color);
    }

    renderer_.fill_rect(center.x + 24.0f, center.y + 172.0f, center.width - 48.0f, 1.0f,
                        {60, 68, 86, 220});

    // 下方只显示当前选中技能的说明
    const auto& selected_skill = kSkillDescriptions[selected_skill_index_];
    renderer_.fill_circle(center.x + 32.0f, center.y + 204.0f, 6.0f, selected_skill.accent);
    ui_font_.draw_text(selected_skill.name, center.x + 50.0f, center.y + 186.0f,
                       selected_skill.accent);
    renderer_.fill_rect(center.x + 50.0f, center.y + 230.0f, 72.0f, 2.0f,
                        selected_skill.accent);
    body_font_.draw_text(selected_skill.line1, center.x + 50.0f, center.y + 252.0f,
                         {176, 184, 200, 255});
    body_font_.draw_text(selected_skill.line2, center.x + 50.0f, center.y + 282.0f,
                         {176, 184, 200, 255});

    const char* switch_hint = "点击上方图标查看对应技能说明";
    const float switch_hint_width = body_font_.measure_text(switch_hint);
    body_font_.draw_text(switch_hint, center.x + (center.width - switch_hint_width) * 0.5f,
                         center.y + center.height - 48.0f, {96, 104, 120, 255});

    // 右侧：暂时留空
    const char* empty_text = "暂无内容";
    const float empty_width = body_font_.measure_text(empty_text);
    body_font_.draw_text(empty_text, right.x + (right.width - empty_width) * 0.5f,
                         right.y + right.height * 0.5f - body_font_.line_height() * 0.5f,
                         {100, 108, 124, 255});

    draw_toast_overlay();
    renderer_.present();
}

void GameClient::send_action(glory::net::ActionType action_type) {
    if (!connected_) {
        return;
    }

    glory::net::Action action;
    action.action = action_type;
    action.aim_angle = local_aim_angle_;

    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);
    action.cast_position = {mouse_x, mouse_y};

    // 动作走可靠信道，避免点击丢失
    const std::vector<uint8_t> packet = glory::net::encode_action(action);
    net_.send(server_peer_id_, packet.data(), packet.size(), true,
              glory::config::kChannelControl);
}

void GameClient::handle_skill_key(AimSkill skill) {
    // 冷却中不允许瞄准，也不允许双击快速释放
    if (!skill_ready(skill)) {
        return;
    }

    const uint64_t now = SDL_GetTicks();
    // 短时间内再次按下同一技能键：快速释放
    if (skill == last_skill_key_ && now - last_skill_key_ms_ <= kSkillDoubleTapMs) {
        aiming_skill_ = skill;
        cast_aimed_skill();
        last_skill_key_ = AimSkill::None;
        last_skill_key_ms_ = 0;
        return;
    }

    last_skill_key_ = skill;
    last_skill_key_ms_ = now;
    // 单击技能键只进入瞄准，等待鼠标左键确认释放
    begin_aiming(skill);
}

void GameClient::begin_aiming(AimSkill skill) {
    aiming_skill_ = skill;
}

void GameClient::cancel_aiming() {
    aiming_skill_ = AimSkill::None;
    last_skill_key_ = AimSkill::None;
    last_skill_key_ms_ = 0;
}

void GameClient::cast_aimed_skill() {
    switch (aiming_skill_) {
    case AimSkill::SkillQ:
        send_action(glory::net::ActionType::SkillQ);
        break;
    case AimSkill::SkillE:
        send_action(glory::net::ActionType::SkillE);
        break;
    case AimSkill::SkillR:
        send_action(glory::net::ActionType::SkillR);
        break;
    default:
        break;
    }
    if (connected_) {
        start_skill_cooldown(aiming_skill_);
    }
    aiming_skill_ = AimSkill::None;
    last_skill_key_ = AimSkill::None;
    last_skill_key_ms_ = 0;
}

bool GameClient::skill_ready(AimSkill skill) const {
    switch (skill) {
    case AimSkill::SkillQ:
        return skill_cooldown_q_ <= 0.0f;
    case AimSkill::SkillE:
        return skill_cooldown_e_ <= 0.0f;
    case AimSkill::SkillR:
        return skill_cooldown_r_ <= 0.0f;
    default:
        return true;
    }
}

void GameClient::start_skill_cooldown(AimSkill skill) {
    switch (skill) {
    case AimSkill::SkillQ:
        skill_cooldown_q_ = glory::config::kSkillZoneCooldown;
        break;
    case AimSkill::SkillE:
        skill_cooldown_e_ = glory::config::kSkillDashCooldown;
        break;
    case AimSkill::SkillR:
        skill_cooldown_r_ = glory::config::kUltimateCooldown;
        break;
    default:
        break;
    }
}

void GameClient::tick_skill_cooldowns(float dt) {
    skill_cooldown_q_ = (std::max)(0.0f, skill_cooldown_q_ - dt);
    skill_cooldown_e_ = (std::max)(0.0f, skill_cooldown_e_ - dt);
    skill_cooldown_r_ = (std::max)(0.0f, skill_cooldown_r_ - dt);
}

// 瞄准指示器：Q 显示最大射程与落点法阵，E 显示冲刺方向与距离，R 显示自身爆发范围
void GameClient::draw_skill_indicator() {
    if (aiming_skill_ == AimSkill::None) {
        return;
    }
    const auto player_it = players_.find(local_player_id_);
    if (player_it == players_.end()) {
        return;
    }

    const glory::Vec2 origin = player_it->second.position;
    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);
    const glory::Vec2 cursor{mouse_x, mouse_y};

    const glory::Color fill{255, 255, 255, 38};
    const glory::Color outline{255, 255, 255, 230};
    const glory::Color range_outline{255, 255, 255, 110};
    const auto clamp_world = [](glory::Vec2 position) {
        return glory::Vec2{std::clamp(position.x, 0.0f, glory::config::kWorldWidth),
                           std::clamp(position.y, 0.0f, glory::config::kWorldHeight)};
    };

    if (aiming_skill_ == AimSkill::SkillQ) {
        renderer_.draw_circle(origin.x, origin.y, glory::config::kSkillZoneMaxCastDistance,
                              range_outline);
        const glory::Vec2 offset = cursor - origin;
        const float distance = offset.length();
        glory::Vec2 center = cursor;
        if (distance > glory::config::kSkillZoneMaxCastDistance) {
            center = origin +
                     offset * (glory::config::kSkillZoneMaxCastDistance / distance);
        }
        center = clamp_world(center);
        renderer_.fill_circle(center.x, center.y, glory::config::kSkillZoneRadius, fill);
        renderer_.draw_circle(center.x, center.y, glory::config::kSkillZoneRadius, outline);
        renderer_.fill_circle(center.x, center.y, 3.0f, outline);
    } else if (aiming_skill_ == AimSkill::SkillE) {
        glory::Vec2 direction = cursor - origin;
        if (direction.length_squared() <= 1.0f) {
            direction = {1.0f, 0.0f};
        }
        direction = direction.normalized();
        const glory::Vec2 end = clamp_world(origin + direction * glory::config::kSkillDashDistance);
        const glory::Vec2 perpendicular{-direction.y, direction.x};
        for (int i = -1; i <= 1; ++i) {
            const float side = static_cast<float>(i) * 5.0f;
            renderer_.draw_line(origin.x + perpendicular.x * side,
                                origin.y + perpendicular.y * side,
                                end.x + perpendicular.x * side,
                                end.y + perpendicular.y * side, outline);
        }
        const glory::Vec2 back = end - direction * 16.0f;
        renderer_.fill_triangle(end.x, end.y, back.x + perpendicular.x * 9.0f,
                                back.y + perpendicular.y * 9.0f, back.x - perpendicular.x * 9.0f,
                                back.y - perpendicular.y * 9.0f, outline);
    } else if (aiming_skill_ == AimSkill::SkillR) {
        renderer_.fill_circle(origin.x, origin.y, glory::config::kUltimateRadius, fill);
        renderer_.draw_circle(origin.x, origin.y, glory::config::kUltimateRadius, outline);
    }
}

void GameClient::update(float dt) {
    if (state_ != AppState::Range) {
        return;
    }

    float move_x = 0.0f;
    float move_y = 0.0f;

    if (const bool* keys = SDL_GetKeyboardState(nullptr)) {
        if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]) {
            move_x -= 1.0f;
        }
        if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) {
            move_x += 1.0f;
        }
        if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP]) {
            move_y -= 1.0f;
        }
        if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN]) {
            move_y += 1.0f;
        }
    }

    glory::Vec2 move{move_x, move_y};
    if (move.length_squared() > 1.0f) {
        move = move.normalized();
    }

    // 简单平滑，隐藏 30Hz 快照带来的抖动
    const float smoothing = (std::min)(1.0f, dt * 18.0f);
    for (auto& [id, view] : players_) {
        view.position += (view.target - view.position) * smoothing;
        view.aim = angle_lerp(view.aim, view.aim_target, smoothing);
    }

    // 鼠标指向即攻击方向，本地玩家立即生效，不走快照平滑
    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);
    if (const auto it = players_.find(local_player_id_); it != players_.end()) {
        const glory::Vec2 to_mouse{mouse_x - it->second.position.x,
                                   mouse_y - it->second.position.y};
        if (to_mouse.length_squared() > 1.0f) {
            local_aim_angle_ = std::atan2(to_mouse.y, to_mouse.x);
        }
        it->second.aim = local_aim_angle_;
        it->second.aim_target = local_aim_angle_;
    }

    // 推进攻击轨迹动画
    for (auto it = attack_animations_.begin(); it != attack_animations_.end();) {
        it->second.elapsed += dt;
        if (it->second.elapsed >= kAttackSweepSeconds + kAttackFadeSeconds) {
            it = attack_animations_.erase(it);
        } else {
            ++it;
        }
    }

    target_flash_ = (std::max)(0.0f, target_flash_ - dt);

    // 推进技能特效
    for (auto it = skill_animations_.begin(); it != skill_animations_.end();) {
        it->elapsed += dt;
        if (it->elapsed >= skill_fx_duration(it->action)) {
            it = skill_animations_.erase(it);
        } else {
            ++it;
        }
    }

    // 固定 60Hz 发送输入，避免高刷新率下重复发包
    input_accumulator_ += dt;
    constexpr float kInputInterval = 1.0f / 60.0f;
    while (input_accumulator_ >= kInputInterval) {
        input_accumulator_ -= kInputInterval;
        if (!connected_) {
            continue;
        }

        glory::net::Input input;
        input.seq = ++input_seq_;
        input.move_x = move.x;
        input.move_y = move.y;
        input.aim_angle = local_aim_angle_;

        const std::vector<uint8_t> packet = glory::net::encode_input(input);
        net_.send(server_peer_id_, packet.data(), packet.size(), false,
                  glory::config::kChannelState);
    }

    refresh_title(dt);
}

void GameClient::refresh_title(float dt) {
    fps_timer_ += dt;
    ++fps_frames_;
    if (fps_timer_ >= 0.5f) {
        fps_ = static_cast<float>(fps_frames_) / fps_timer_;
        fps_timer_ = 0.0f;
        fps_frames_ = 0;
    }

    title_timer_ += dt;
    if (title_timer_ < 0.25f) {
        return;
    }
    title_timer_ = 0.0f;

    char title[256] = {};
    std::snprintf(title, sizeof(title), "Glory | FPS %.0f | 在线 %zu | 本地ID %u | %s",
                  static_cast<double>(fps_), players_.size(),
                  static_cast<unsigned>(local_player_id_), connected_ ? "已连接" : "连接中");
    renderer_.set_title(title);
}

void GameClient::render() {
    constexpr float kWidth = glory::config::kWorldWidth;
    constexpr float kHeight = glory::config::kWorldHeight;

    renderer_.clear({20, 22, 30, 255});

    constexpr float kGridSize = 80.0f;
    const glory::Color grid_color{34, 38, 50, 255};
    for (float x = 0.0f; x <= kWidth; x += kGridSize) {
        renderer_.draw_line(x, 0.0f, x, kHeight, grid_color);
    }
    for (float y = 0.0f; y <= kHeight; y += kGridSize) {
        renderer_.draw_line(0.0f, y, kWidth, y, grid_color);
    }

    renderer_.draw_rect(0.5f, 0.5f, kWidth - 1.0f, kHeight - 1.0f, {70, 80, 100, 255});

    // 技能瞄准指示器
    draw_skill_indicator();

    // 技能特效（绘制在角色下方）
    for (const auto& anim : skill_animations_) {
        if (anim.action == glory::net::ActionType::SkillE) {
            draw_dash_trail(renderer_, anim.position, anim.end_position, anim.elapsed);
        } else if (anim.action == glory::net::ActionType::SkillQ) {
            draw_fire_zone(renderer_, anim.position, glory::config::kSkillZoneRadius,
                           anim.elapsed, kZoneFxSeconds);
        } else if (anim.action == glory::net::ActionType::SkillR) {
            draw_fire_burst(renderer_, anim.position, glory::config::kUltimateRadius,
                            anim.elapsed, kUltimateFxSeconds);
        }
    }

    // 地图中心的无限生命靶子
    if (has_target_) {
        const float radius = glory::config::kTargetRadius;
        const bool flashing = target_flash_ > 0.0f;
        const glory::Color body = flashing ? glory::Color{255, 150, 90, 255}
                                           : glory::Color{165, 78, 60, 255};
        const glory::Color ring = flashing ? glory::Color{255, 225, 190, 255}
                                           : glory::Color{230, 150, 120, 255};

        renderer_.fill_circle(target_position_.x, target_position_.y, radius, body);
        renderer_.draw_circle(target_position_.x, target_position_.y, radius, ring);
        renderer_.draw_circle(target_position_.x, target_position_.y, radius * 0.55f, ring);
        renderer_.fill_circle(target_position_.x, target_position_.y, radius * 0.16f, ring);
    }

    for (const auto& [id, view] : players_) {
        const float radius = glory::config::kPlayerRadius;
        const bool is_local = id == local_player_id_;
        const glory::Color body =
            is_local ? glory::Color{90, 170, 255, 255} : glory::Color{60, 120, 210, 255};
        const glory::Color outline =
            is_local ? glory::Color{235, 245, 255, 255} : glory::Color{190, 210, 235, 255};

        renderer_.fill_circle(view.position.x, view.position.y, radius, body);
        renderer_.draw_circle(view.position.x, view.position.y, radius, outline);
        draw_attack_arrow(renderer_, view.position, radius, view.aim);
    }

    // 绘制普通攻击横扫轨迹
    for (const auto& [id, anim] : attack_animations_) {
        const auto player_it = players_.find(id);
        if (player_it == players_.end()) {
            continue;
        }
        draw_attack_trail(renderer_, player_it->second.position, anim.aim_angle, anim.elapsed);
    }

    renderer_.present();
}

} // namespace

int main(int argc, char** argv) {
    const Options options = parse_args(argc, argv);

    GameClient client;
    if (!client.initialize(options)) {
        client.shutdown();
        return 1;
    }

    const int exit_code = client.run();
    client.shutdown();
    return exit_code;
}
