#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "glory/characters/client.h"
#include "glory/characters/registry.h"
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

constexpr int kCharacterCardCount = 4;

// 第一张卡来自角色注册表，其余为占位
CharacterCardInfo character_card(int index) {
    if (index >= 0 && index < glory::characters::character_count()) {
        const auto& meta = glory::characters::character_at(index).metadata();
        return {meta.name, meta.subtitle, "查看详情", true};
    }
    return {"待定角色", "即将登场", "敬请期待", false};
}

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

// ---------- 靶场角色切换面板 ----------

constexpr float kRangeCharPanelWidth = 420.0f;
constexpr float kRangeCharRowHeight = 56.0f;
constexpr float kRangeCharRowGap = 10.0f;
constexpr float kRangeCharHeader = 86.0f;
constexpr float kRangeCharFooter = 40.0f;

MenuRect range_char_panel_rect() {
    const int count = (std::max)(1, glory::characters::character_count());
    const float panel_height = kRangeCharHeader +
                               static_cast<float>(count) * (kRangeCharRowHeight + kRangeCharRowGap) +
                               kRangeCharFooter;
    return {(glory::config::kWorldWidth - kRangeCharPanelWidth) * 0.5f,
            (glory::config::kWorldHeight - panel_height) * 0.5f, kRangeCharPanelWidth,
            panel_height};
}

MenuRect range_char_row_rect(int index) {
    const MenuRect panel = range_char_panel_rect();
    return {panel.x + 24.0f,
            panel.y + kRangeCharHeader +
                static_cast<float>(index) * (kRangeCharRowHeight + kRangeCharRowGap),
            panel.width - 48.0f, kRangeCharRowHeight};
}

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

// 把角色技能元数据里的配色转换为渲染用颜色
glory::Color skill_accent(const glory::characters::SkillMetadata& skill) {
    return {skill.accent_r, skill.accent_g, skill.accent_b, 255};
}

// 角色详情页中部的技能说明 / 数值布局
struct DetailPanelLayout {
    float content_left = 0.0f;
    float content_right = 0.0f;
    float description_top = 0.0f;
    float description_bottom = 0.0f;
    float stats_top = 0.0f;
    float stats_bottom = 0.0f;
};

DetailPanelLayout detail_panel_layout() {
    constexpr float kCenterX = 356.0f;
    constexpr float kCenterY = 112.0f;
    constexpr float kCenterWidth = 580.0f;
    constexpr float kCenterHeight = 566.0f;
    const float top = kCenterY + 184.0f;
    const float bottom = kCenterY + kCenterHeight - 24.0f;
    const float total = bottom - top;
    const float desc_bottom = top + total / 3.0f;

    DetailPanelLayout layout;
    layout.content_left = kCenterX + 32.0f;
    layout.content_right = kCenterX + kCenterWidth - 28.0f;
    layout.description_top = top;
    layout.description_bottom = desc_bottom;
    layout.stats_top = desc_bottom + 14.0f;
    layout.stats_bottom = bottom;
    return layout;
}

// ---------- 角色详情页右侧天赋板块 ----------

constexpr float kDetailRightX = 956.0f;
constexpr float kDetailRightY = 112.0f;
constexpr float kDetailRightWidth = 288.0f;
constexpr float kDetailRightHeight = 566.0f;

MenuRect detail_talent_row_rect(int index) {
    return {kDetailRightX + 20.0f,
            kDetailRightY + 42.0f + static_cast<float>(index) * 38.0f,
            kDetailRightWidth - 40.0f, 36.0f};
}

glory::Vec2 detail_talent_icon_center(int index) {
    const MenuRect row = detail_talent_row_rect(index);
    return {row.x + 20.0f, row.y + row.height * 0.5f};
}

glory::Color talent_accent(const glory::characters::TalentMetadata& talent) {
    return {talent.accent_r, talent.accent_g, talent.accent_b, 255};
}

// 通用天赋图标：不依赖具体角色
void draw_talent_icon(glory::Renderer& renderer, glory::Vec2 center, float radius,
                      glory::characters::TalentIcon icon, glory::Color accent) {
    using glory::characters::TalentIcon;
    renderer.fill_circle(center.x, center.y, radius, {16, 22, 34, 255});
    renderer.draw_circle(center.x, center.y, radius, accent, 28);
    const float r = radius - 3.5f;
    const glory::Color light{240, 248, 255, 235};

    switch (icon) {
    case TalentIcon::Flame:
        renderer.fill_triangle(center.x, center.y - r, center.x - r * 0.6f,
                               center.y + r * 0.55f, center.x + r * 0.6f,
                               center.y + r * 0.55f, accent);
        renderer.fill_triangle(center.x, center.y - r * 0.15f, center.x - r * 0.28f,
                               center.y + r * 0.55f, center.x + r * 0.28f,
                               center.y + r * 0.55f, light);
        break;
    case TalentIcon::Burst:
        for (int i = 0; i < 8; ++i) {
            const float angle = 6.2831853f * static_cast<float>(i) / 8.0f;
            renderer.fill_circle(center.x + std::cos(angle) * r * 0.7f,
                                 center.y + std::sin(angle) * r * 0.7f, r * 0.2f, accent);
        }
        renderer.fill_circle(center.x, center.y, r * 0.4f, light);
        break;
    case TalentIcon::Shield:
        renderer.fill_triangle(center.x - r * 0.7f, center.y - r * 0.5f,
                               center.x + r * 0.7f, center.y - r * 0.5f, center.x,
                               center.y + r * 0.85f, accent);
        renderer.fill_triangle(center.x - r * 0.32f, center.y - r * 0.2f,
                               center.x + r * 0.32f, center.y - r * 0.2f, center.x,
                               center.y + r * 0.4f, light);
        break;
    case TalentIcon::Heart:
        renderer.fill_circle(center.x - r * 0.35f, center.y - r * 0.12f, r * 0.42f, accent);
        renderer.fill_circle(center.x + r * 0.35f, center.y - r * 0.12f, r * 0.42f, accent);
        renderer.fill_triangle(center.x - r * 0.72f, center.y - r * 0.05f,
                               center.x + r * 0.72f, center.y - r * 0.05f, center.x,
                               center.y + r * 0.8f, accent);
        break;
    case TalentIcon::Flow:
        for (int row = 0; row < 3; ++row) {
            const float y = center.y + (static_cast<float>(row) - 1.0f) * r * 0.45f;
            for (int i = 0; i < 6; ++i) {
                const float t0 = static_cast<float>(i) / 6.0f;
                const float t1 = static_cast<float>(i + 1) / 6.0f;
                const float x0 = center.x - r * 0.85f + r * 1.7f * t0;
                const float x1 = center.x - r * 0.85f + r * 1.7f * t1;
                const float w0 = std::sin(t0 * 9.42f + static_cast<float>(row)) * r * 0.16f;
                const float w1 = std::sin(t1 * 9.42f + static_cast<float>(row)) * r * 0.16f;
                renderer.draw_line(x0, y + w0, x1, y + w1, accent);
            }
        }
        break;
    case TalentIcon::Focus:
        renderer.draw_circle(center.x, center.y, r * 0.8f, accent, 24);
        renderer.draw_circle(center.x, center.y, r * 0.5f, accent, 20);
        renderer.fill_circle(center.x, center.y, r * 0.18f, light);
        break;
    case TalentIcon::Swift:
        for (int i = 0; i < 2; ++i) {
            const float x = center.x - r * 0.5f + static_cast<float>(i) * r * 0.5f;
            renderer.draw_line(x, center.y - r * 0.6f, x + r * 0.55f, center.y, accent);
            renderer.draw_line(x + r * 0.55f, center.y, x, center.y + r * 0.6f, accent);
        }
        break;
    case TalentIcon::Bolt:
        renderer.fill_triangle(center.x + r * 0.15f, center.y - r * 0.9f,
                               center.x - r * 0.55f, center.y + r * 0.15f,
                               center.x + r * 0.02f, center.y + r * 0.1f, light);
        renderer.fill_triangle(center.x + r * 0.15f, center.y - r * 0.9f,
                               center.x + r * 0.02f, center.y + r * 0.1f,
                               center.x + r * 0.55f, center.y - r * 0.15f, accent);
        renderer.fill_triangle(center.x + r * 0.55f, center.y - r * 0.15f,
                               center.x + r * 0.02f, center.y + r * 0.1f,
                               center.x - r * 0.15f, center.y + r * 0.9f, accent);
        break;
    case TalentIcon::Blade:
        renderer.draw_line(center.x - r * 0.65f, center.y + r * 0.65f,
                           center.x + r * 0.65f, center.y - r * 0.65f, accent);
        renderer.draw_line(center.x + r * 0.65f, center.y - r * 0.65f,
                           center.x + r * 0.2f, center.y - r * 0.05f, light);
        renderer.draw_line(center.x - r * 0.35f, center.y + r * 0.35f,
                           center.x + r * 0.1f, center.y + r * 0.8f, accent);
        break;
    }
}

// 按最大宽度把 UTF-8 文本拆成多行（逐字符测量，兼容中文）
std::vector<std::string> wrap_utf8(const char* text, float max_width,
                                   const glory::TextRenderer& font) {
    std::vector<std::string> lines;
    if (text == nullptr) {
        return lines;
    }
    const std::string source(text);
    std::string current;
    size_t i = 0;
    while (i < source.size()) {
        const unsigned char lead = static_cast<unsigned char>(source[i]);
        size_t length = 1;
        if ((lead & 0x80) == 0) {
            length = 1;
        } else if ((lead & 0xE0) == 0xC0) {
            length = 2;
        } else if ((lead & 0xF0) == 0xE0) {
            length = 3;
        } else if ((lead & 0xF8) == 0xF0) {
            length = 4;
        }
        if (i + length > source.size()) {
            length = 1;
        }
        const std::string glyph = source.substr(i, length);
        const std::string candidate = current + glyph;
        if (!current.empty() && font.measure_text(candidate.c_str()) > max_width) {
            lines.push_back(current);
            current = glyph;
        } else {
            current = candidate;
        }
        i += length;
    }
    if (!current.empty()) {
        lines.push_back(current);
    }
    return lines;
}

// 按角色索引取对应的客户端表现实现
const glory::characters::CharacterClient& character_client_for(uint8_t index) {
    const auto& character = glory::characters::character_at(static_cast<int>(index));
    const auto* client = glory::characters::find_character_client(character.metadata().id);
    return client != nullptr ? *client : glory::characters::character_client_at(0);
}

// 技能“持续中”的有效时长：优先持续时间，其次增益持续时间，最后延迟引爆
float skill_active_seconds(const glory::characters::SkillMetadata& skill) {
    if (skill.duration > 0.0f) {
        return skill.duration;
    }
    if (skill.buff_duration > 0.0f) {
        return skill.buff_duration;
    }
    if (skill.effect == glory::characters::SkillEffectKind::DelayedBurst) {
        return skill.delay;
    }
    return 0.0f;
}

// 把网络动作映射到技能槽位
glory::characters::SkillSlot slot_from_action(glory::net::ActionType action) {
    switch (action) {
    case glory::net::ActionType::SkillQ:
        return glory::characters::SkillSlot::SkillQ;
    case glory::net::ActionType::SkillE:
        return glory::characters::SkillSlot::SkillE;
    case glory::net::ActionType::SkillR:
        return glory::characters::SkillSlot::SkillR;
    default:
        return glory::characters::SkillSlot::NormalAttack;
    }
}

struct PlayerView {
    glory::Vec2 position;
    glory::Vec2 target;
    float aim = 0.0f;
    float aim_target = 0.0f;
    float mana = 0.0f;
    float max_mana = 0.0f;
    float health = 0.0f;
    float max_health = 0.0f;
    float attack_power = 0.0f;
    float defense_power = 0.0f;
    float move_speed = 0.0f;
    float health_regen = 0.0f;
    float mana_regen = 0.0f;
    uint8_t character_index = 0;
    bool channeling = false;
};

// 单位血条：固定 0.8 米宽（80px = 1 米），每 1000 点生命一格
void draw_health_bar(glory::Renderer& renderer, glory::Vec2 center, float radius,
                     float health, float max_health, glory::Color color) {
    if (max_health <= 0.0f) {
        return;
    }
    constexpr float kBarWidth = 64.0f; // 0.8 米
    constexpr float kBarHeight = 6.0f;
    constexpr float kHealthPerSegment = 1000.0f;

    const float bar_x = center.x - kBarWidth * 0.5f;
    const float bar_y = center.y - radius - 14.0f;

    renderer.fill_rect(bar_x - 1.0f, bar_y - 1.0f, kBarWidth + 2.0f, kBarHeight + 2.0f,
                       {20, 24, 32, 220});
    renderer.fill_rect(bar_x, bar_y, kBarWidth, kBarHeight, {30, 34, 42, 220});

    const float ratio = std::clamp(health / max_health, 0.0f, 1.0f);
    renderer.fill_rect(bar_x, bar_y, kBarWidth * ratio, kBarHeight, color);

    // 每 1000 点生命一格的等分分隔线
    const int segments =
        (std::max)(1, static_cast<int>(std::ceil(max_health / kHealthPerSegment)));
    for (int i = 1; i < segments; ++i) {
        const float sx =
            bar_x + kBarWidth * (static_cast<float>(i) / static_cast<float>(segments));
        renderer.fill_rect(sx - 0.5f, bar_y, 1.0f, kBarHeight, {20, 24, 32, 255});
    }
}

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

struct AttackAnim {
    glory::Vec2 origin; // 发射瞬间的位置，之后不再随施法者移动
    float aim_angle = 0.0f;
    float elapsed = 0.0f;
    float duration = 0.0f;
    uint8_t character_index = 0;
};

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

struct SkillAnim {
    glory::characters::SkillSlot slot = glory::characters::SkillSlot::SkillQ;
    uint8_t character_index = 0;
    uint32_t owner_id = 0;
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

class GameClient {
public:
    bool initialize(const Options& options);
    void shutdown();
    int run();

private:
    void handle_net_event(const glory::NetEvent& event);
    void apply_snapshot(const glory::net::Snapshot& snapshot);
    void send_action(glory::net::ActionType action_type);
    void send_hello();
    void handle_skill_key(AimSkill skill);
    bool skill_ready(AimSkill skill) const;
    void start_skill_cooldown(AimSkill skill);
    void tick_skill_cooldowns(float dt);
    void begin_aiming(AimSkill skill);
    void cancel_aiming();
    void cast_aimed_skill();
    void stop_channel();
    void finish_channel_locally();
    void toggle_range_char_select();
    void handle_range_char_select_click(float x, float y);
    void select_character_in_range(int index);
    void render_range_char_select();
    void draw_player_hud();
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
    void enter_character_detail(int index);
    void handle_menu_click(float x, float y);
    void handle_character_select_click(float x, float y);
    void handle_character_detail_click(float x, float y);
    void handle_character_detail_wheel(float wheel);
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
    int selected_character_index_ = 0; // 详情页正在查看的角色
    std::vector<int> equipped_talents_; // 每个角色已装备的天赋索引（按角色索引）
    uint8_t local_character_index_ = 0; // 进入靶场时使用的角色
    float detail_desc_scroll_ = 0.0f;   // 技能说明滚动偏移
    float detail_stats_scroll_ = 0.0f;  // 数值说明滚动偏移
    std::string toast_;
    float toast_timer_ = 0.0f;

    std::unordered_map<uint32_t, PlayerView> players_;
    std::unordered_map<uint32_t, AttackAnim> attack_animations_;
    std::vector<SkillAnim> skill_animations_;
    bool has_target_ = false;
    glory::Vec2 target_position_;
    float target_flash_ = 0.0f;
    float target_health_ = 0.0f;
    float target_max_health_ = 0.0f;
    int target_electro_stacks_ = 0;
    bool target_slowed_ = false;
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
    float normal_attack_cooldown_ = 0.0f;
    float skill_active_q_ = 0.0f;
    float skill_active_e_ = 0.0f;
    float skill_active_r_ = 0.0f;
    // 引导类技能状态
    bool channeling_ = false;
    bool channel_server_active_ = false; // 是否已收到服务器确认的引导状态
    int channel_slot_ = 0;
    float channel_elapsed_ = 0.0f;
    float channel_visual_time_ = 0.0f;
    // 靶场内按 P 打开的角色切换面板
    bool range_char_select_ = false;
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

    // 每个角色默认装备第一个天赋
    equipped_talents_.assign((std::max)(1, glory::characters::character_count()), 0);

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
                    if (range_char_select_) {
                        // 切换面板打开时，左键用于选择角色
                        if (event.button.button == SDL_BUTTON_LEFT) {
                            handle_range_char_select_click(event.button.x, event.button.y);
                        }
                    } else if (event.button.button == SDL_BUTTON_LEFT) {
                        // 瞄准状态下左键释放技能，否则为普通攻击
                        if (aiming_skill_ != AimSkill::None) {
                            cast_aimed_skill();
                        } else {
                            send_action(glory::net::ActionType::NormalAttack);
                        }
                    } else if (event.button.button == SDL_BUTTON_RIGHT) {
                        // 右键取消引导或瞄准
                        if (channeling_) {
                            stop_channel();
                        } else {
                            cancel_aiming();
                        }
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
            } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
                // 松开左键停止引导
                if (state_ == AppState::Range && channeling_ &&
                    event.button.button == SDL_BUTTON_LEFT) {
                    stop_channel();
                }
            } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                if (state_ == AppState::CharacterDetail) {
                    handle_character_detail_wheel(static_cast<float>(event.wheel.y));
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                if (state_ == AppState::Range) {
                    if (event.key.key == SDLK_P) {
                        toggle_range_char_select();
                    } else if (range_char_select_) {
                        // 面板打开时只响应关闭
                        if (event.key.key == SDLK_ESCAPE) {
                            range_char_select_ = false;
                        }
                    } else if (event.key.key == SDLK_ESCAPE) {
                        if (channeling_) {
                            stop_channel();
                        } else if (aiming_skill_ != AimSkill::None) {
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

        send_hello();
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
            glory::log_info("已加入世界：玩家 ID %u，角色索引 %u，服务器 tick %u",
                            static_cast<unsigned>(welcome.player_id),
                            static_cast<unsigned>(welcome.character_id),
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
            AttackAnim anim;
            anim.aim_angle = attack.aim_angle;
            anim.character_index = attack.character_id;
            if (const auto player_it = players_.find(attack.player_id);
                player_it != players_.end()) {
                anim.origin = player_it->second.position;
            }
            const auto& normal_skill =
                glory::characters::character_at(attack.character_id)
                    .metadata()
                    .skills[static_cast<int>(glory::characters::SkillSlot::NormalAttack)];
            // 默认横扫轨迹：固定横扫时长 + 淡出
            float duration = glory::config::kNormalAttackSweepSeconds +
                             character_client_for(attack.character_id).attack_fade_seconds();
            if (normal_skill.speed > 0.0f) {
                // 投射物：按命中点或最大射程决定消失时间
                float travel = normal_skill.range;
                if (has_target_) {
                    const glory::Vec2 direction{std::cos(attack.aim_angle),
                                                std::sin(attack.aim_angle)};
                    const glory::Vec2 to_target = target_position_ - anim.origin;
                    const float along =
                        to_target.x * direction.x + to_target.y * direction.y;
                    if (along >= 0.0f && along <= normal_skill.range) {
                        const glory::Vec2 closest = anim.origin + direction * along;
                        const float judge = glory::config::kTargetRadius *
                                            (1.0f - glory::config::kTargetHitDepthRatio);
                        if ((target_position_ - closest).length() <=
                            normal_skill.width * 0.5f + judge) {
                            travel = along;
                        }
                    }
                }
                duration = (std::max)(0.05f, travel / normal_skill.speed);
            }
            anim.duration = duration;
            attack_animations_[attack.player_id] = anim;
        } else if (type == glory::net::MsgType::SkillEvent) {
            if (state_ != AppState::Range) {
                break;
            }
            glory::net::SkillEvent skill;
            if (!glory::net::decode_skill_event(reader, skill)) {
                glory::log_warn("收到损坏的技能事件包");
                break;
            }
            SkillAnim anim;
            anim.slot = slot_from_action(skill.action);
            anim.character_index = skill.character_id;
            anim.owner_id = skill.player_id;
            anim.position = skill.position;
            anim.end_position = skill.end_position;
            skill_animations_.push_back(anim);

            // 本地玩家的冲刺 / 瞬移直接吸附，避免被快照插值成滑行
            if (skill.player_id == local_player_id_) {
                const auto& meta =
                    glory::characters::character_at(skill.character_id).metadata();
                const int slot_index = static_cast<int>(slot_from_action(skill.action));
                const auto effect = meta.skills[slot_index].effect;
                if (effect == glory::characters::SkillEffectKind::DashStrike ||
                    effect == glory::characters::SkillEffectKind::BlinkBurst) {
                    if (const auto it = players_.find(local_player_id_); it != players_.end()) {
                        const glory::Vec2 destination =
                            effect == glory::characters::SkillEffectKind::BlinkBurst
                                ? skill.position
                                : skill.end_position;
                        it->second.position = destination;
                        it->second.target = destination;
                    }
                }
            }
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
        view.mana = state.mana;
        view.max_mana = state.max_mana;
        view.health = state.health;
        view.max_health = state.max_health;
        view.attack_power = state.attack_power;
        view.defense_power = state.defense_power;
        view.move_speed = state.move_speed;
        view.health_regen = state.health_regen;
        view.mana_regen = state.mana_regen;
        view.character_index = state.character_id;
        view.channeling = state.channeling;
        // 以服务器状态为准结束本地引导（正常松开左键时本地已先行结束）
        if (state.id == local_player_id_) {
            if (state.channeling) {
                channel_server_active_ = true;
            } else if (channeling_ && channel_server_active_) {
                finish_channel_locally();
            }
        }
        next.emplace(state.id, view);
    }

    players_ = std::move(next);

    has_target_ = snapshot.has_target;
    target_position_ = snapshot.target_position;
    target_flash_ = (std::max)(target_flash_, snapshot.target_flash);
    target_health_ = snapshot.target_health;
    target_max_health_ = snapshot.target_max_health;
    target_electro_stacks_ = snapshot.target_electro_stacks;
    target_slowed_ = snapshot.target_slowed;
}

void GameClient::enter_range() {
    attack_animations_.clear();
    skill_animations_.clear();
    input_accumulator_ = 0.0f;
    toast_timer_ = 0.0f;
    hovered_menu_index_ = -1;

    local_character_index_ = static_cast<uint8_t>(selected_character_index_);

    if (!connected_ && !connecting_) {
        if (!net_.start_client() || !net_.connect(options_.host.c_str(), options_.port)) {
            net_.stop();
            show_toast("无法连接服务器");
            return;
        }
        connecting_ = true;
    } else if (connected_) {
        // 已连接时重新握手，把当前选择的角色同步给服务器
        send_hello();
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

void GameClient::enter_character_detail(int index) {
    state_ = AppState::CharacterDetail;
    selected_character_index_ = index;
    selected_skill_index_ = 0;
    detail_desc_scroll_ = 0.0f;
    detail_stats_scroll_ = 0.0f;
    const auto& meta = glory::characters::character_at(index).metadata();
    renderer_.set_title((std::string("Glory | ") + meta.name).c_str());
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
        if (character_card(i).available) {
            enter_character_detail(i);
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
    for (int i = 0; i < glory::characters::kSkillSlotCount; ++i) {
        if ((click - detail_skill_icon_center(i)).length() <= kDetailIconRadius + 12.0f) {
            selected_skill_index_ = i;
            detail_desc_scroll_ = 0.0f;
            detail_stats_scroll_ = 0.0f;
            return;
        }
    }

    // 点击天赋：切换下方说明并装备该天赋
    if (selected_character_index_ >= 0 &&
        selected_character_index_ < static_cast<int>(equipped_talents_.size())) {
        for (int i = 0; i < glory::characters::kTalentCount; ++i) {
            if (point_in_rect(x, y, detail_talent_row_rect(i))) {
                equipped_talents_[selected_character_index_] = i;
                return;
            }
        }
    }
}

void GameClient::handle_character_detail_wheel(float wheel) {
    if (wheel == 0.0f) {
        return;
    }
    const auto layout = detail_panel_layout();
    const auto& skill = glory::characters::character_at(selected_character_index_)
                            .metadata()
                            .skills[selected_skill_index_];

    const auto desc_lines =
        wrap_utf8(skill.description, layout.content_right - layout.content_left, body_font_);
    const float desc_line_h = body_font_.line_height() + 6.0f;
    const float desc_content_h = static_cast<float>(desc_lines.size()) * desc_line_h;
    const float desc_view_h = layout.description_bottom - layout.description_top;
    const float desc_max = (std::max)(0.0f, desc_content_h - desc_view_h);

    const float stats_line_h = body_font_.line_height() + 10.0f;
    const float stats_content_h = static_cast<float>(skill.stat_count) * stats_line_h;
    const float stats_view_h = layout.stats_bottom - layout.stats_top;
    const float stats_max = (std::max)(0.0f, stats_content_h - stats_view_h);

    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);
    const bool in_left = mouse_x >= layout.content_left && mouse_x <= layout.content_right;
    const bool over_desc =
        in_left && mouse_y >= layout.description_top && mouse_y <= layout.description_bottom;
    const bool over_stats =
        in_left && mouse_y >= layout.stats_top && mouse_y <= layout.stats_bottom;

    constexpr float kStep = 26.0f;
    if (over_desc && desc_max > 0.0f) {
        detail_desc_scroll_ = std::clamp(detail_desc_scroll_ - wheel * kStep, 0.0f, desc_max);
    } else if (over_stats && stats_max > 0.0f) {
        detail_stats_scroll_ = std::clamp(detail_stats_scroll_ - wheel * kStep, 0.0f, stats_max);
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
        const CharacterCardInfo info = character_card(i);
        const bool hovered = point_in_rect(mouse_x, mouse_y, card);
        const bool available = info.available;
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
        const float name_width = ui_font_.measure_text(info.name);
        ui_font_.draw_text(info.name, center_x - name_width * 0.5f,
                           card.y + 186.0f, name_color);

        const float card_subtitle_width = body_font_.measure_text(info.subtitle);
        body_font_.draw_text(info.subtitle,
                             center_x - card_subtitle_width * 0.5f, card.y + 232.0f,
                             {132, 142, 160, 255});

        renderer_.fill_rect(card.x + 32.0f, card.y + 286.0f, card.width - 64.0f, 1.0f,
                            {60, 68, 86, 220});

        const glory::Color hint_color =
            available ? (hovered ? glory::Color{255, 206, 130, 255}
                                 : glory::Color{214, 176, 108, 230})
                      : glory::Color{96, 104, 120, 200};
        const float hint_width = body_font_.measure_text(info.hint);
        body_font_.draw_text(info.hint, center_x - hint_width * 0.5f,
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
    const MenuRect right{kDetailRightX, kDetailRightY, kDetailRightWidth, kDetailRightHeight};
    draw_panel(left);
    draw_panel(center);
    draw_panel(right);

    // 左侧：角色基础数据（来自注册表，支持任意已登记角色）
    const auto& character = glory::characters::character_at(selected_character_index_);
    const auto& character_meta = character.metadata();
    const auto& definition = character.definition();
    const auto& character_client =
        character_client_for(static_cast<uint8_t>(selected_character_index_));
    const auto character_stats = glory::stats::compute_character_stats(definition);
    const float left_center = left.x + left.width * 0.5f;

    renderer_.draw_glow(left_center, left.y + 92.0f, 96.0f, {90, 170, 255, 42});
    renderer_.fill_circle(left_center, left.y + 92.0f, 52.0f, {90, 170, 255, 255});
    renderer_.draw_circle(left_center, left.y + 92.0f, 52.0f, {235, 245, 255, 255}, 48);

    const float name_width = ui_font_.measure_text(character_meta.name);
    ui_font_.draw_text(character_meta.name, left_center - name_width * 0.5f, left.y + 158.0f,
                       {240, 244, 252, 255});
    const float role_width = body_font_.measure_text(character_meta.role_text);
    body_font_.draw_text(character_meta.role_text, left_center - role_width * 0.5f,
                         left.y + 204.0f, {150, 160, 180, 255});

    renderer_.fill_rect(left.x + 24.0f, left.y + 244.0f, left.width - 48.0f, 1.0f,
                        {60, 68, 86, 220});

    struct StatRow {
        const char* label;
        float value;
    };
    const StatRow rows[] = {
        {"生命上限", character_stats.max_health},
        {"法力上限", character_stats.max_mana},
        {"法力恢复/分", character_stats.mana_regen},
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
    for (int i = 0; i < glory::characters::kSkillSlotCount; ++i) {
        const auto& skill = character_meta.skills[i];
        const glory::Color accent = skill_accent(skill);
        const glory::Vec2 icon_center = detail_skill_icon_center(i);
        const bool selected = i == selected_skill_index_;
        const bool hovered =
            (glory::Vec2{mouse_x, mouse_y} - icon_center).length() <= kDetailIconRadius + 8.0f;

        if (selected) {
            renderer_.draw_glow(icon_center.x, icon_center.y, kDetailIconRadius * 2.2f,
                                {accent.r, accent.g, accent.b, 34});
        }
        character_client.draw_skill_icon(renderer_, icon_center, kDetailIconRadius,
                                         static_cast<glory::characters::SkillSlot>(i));
        if (selected) {
            renderer_.draw_circle(icon_center.x, icon_center.y, kDetailIconRadius + 4.0f,
                                  accent, 48);
        } else if (hovered) {
            renderer_.draw_circle(icon_center.x, icon_center.y, kDetailIconRadius + 3.0f,
                                  {255, 255, 255, 120}, 48);
        }

        const float skill_name_width = body_font_.measure_text(skill.name);
        const glory::Color name_color =
            selected ? accent : glory::Color{225, 230, 240, 255};
        body_font_.draw_text(skill.name, icon_center.x - skill_name_width * 0.5f,
                             icon_center.y + kDetailIconRadius + 14.0f, name_color);
    }

    renderer_.fill_rect(center.x + 24.0f, center.y + 172.0f, center.width - 48.0f, 1.0f,
                        {60, 68, 86, 220});

    // 下方：技能说明（上 1/3）+ 数值说明（下 2/3），内容溢出时可滚动
    const auto& selected_skill = character_meta.skills[selected_skill_index_];
    const auto layout = detail_panel_layout();

    const auto desc_lines = wrap_utf8(selected_skill.description,
                                      layout.content_right - layout.content_left, body_font_);
    const float desc_line_h = body_font_.line_height() + 6.0f;
    const float desc_content_h = static_cast<float>(desc_lines.size()) * desc_line_h;
    const float desc_view_h = layout.description_bottom - layout.description_top;
    const float desc_max = (std::max)(0.0f, desc_content_h - desc_view_h);
    detail_desc_scroll_ = std::clamp(detail_desc_scroll_, 0.0f, desc_max);

    SDL_Rect desc_clip{static_cast<int>(layout.content_left),
                       static_cast<int>(layout.description_top),
                       static_cast<int>(layout.content_right - layout.content_left),
                       static_cast<int>(desc_view_h)};
    SDL_SetRenderClipRect(renderer_.handle(), &desc_clip);
    float desc_y = layout.description_top - detail_desc_scroll_;
    for (const auto& line : desc_lines) {
        body_font_.draw_text(line.c_str(), layout.content_left, desc_y, {176, 184, 200, 255});
        desc_y += desc_line_h;
    }
    SDL_SetRenderClipRect(renderer_.handle(), nullptr);

    // 两个板块之间：与图标栏目下方样式一致的横线
    renderer_.fill_rect(center.x + 24.0f, layout.description_bottom, center.width - 48.0f, 1.0f,
                        {60, 68, 86, 220});

    const float stats_line_h = body_font_.line_height() + 10.0f;
    const float stats_content_h = static_cast<float>(selected_skill.stat_count) * stats_line_h;
    const float stats_view_h = layout.stats_bottom - layout.stats_top;
    const float stats_max = (std::max)(0.0f, stats_content_h - stats_view_h);
    detail_stats_scroll_ = std::clamp(detail_stats_scroll_, 0.0f, stats_max);

    SDL_Rect stats_clip{static_cast<int>(layout.content_left),
                        static_cast<int>(layout.stats_top),
                        static_cast<int>(layout.content_right - layout.content_left),
                        static_cast<int>(stats_view_h)};
    SDL_SetRenderClipRect(renderer_.handle(), &stats_clip);
    float stats_y = layout.stats_top - detail_stats_scroll_;
    for (int i = 0; i < selected_skill.stat_count; ++i) {
        body_font_.draw_text(selected_skill.stat_lines[i], layout.content_left, stats_y,
                             {200, 208, 224, 255});
        stats_y += stats_line_h;
    }
    SDL_SetRenderClipRect(renderer_.handle(), nullptr);

    // 隐藏滚动条：内容溢出且鼠标位于该板块时才显示
    float detail_mouse_x = 0.0f;
    float detail_mouse_y = 0.0f;
    SDL_GetMouseState(&detail_mouse_x, &detail_mouse_y);
    const bool over_left =
        detail_mouse_x >= layout.content_left && detail_mouse_x <= layout.content_right;
    if (desc_max > 0.0f && over_left && detail_mouse_y >= layout.description_top &&
        detail_mouse_y <= layout.description_bottom) {
        const float thumb_h = (std::max)(24.0f, desc_view_h * desc_view_h / desc_content_h);
        const float thumb_y =
            layout.description_top + (desc_view_h - thumb_h) * (detail_desc_scroll_ / desc_max);
        renderer_.fill_rect(layout.content_right - 2.0f, layout.description_top, 3.0f, desc_view_h,
                            {40, 46, 60, 160});
        renderer_.fill_rect(layout.content_right - 2.0f, thumb_y, 3.0f, thumb_h,
                            {120, 132, 156, 200});
    }
    if (stats_max > 0.0f && over_left && detail_mouse_y >= layout.stats_top &&
        detail_mouse_y <= layout.stats_bottom) {
        const float thumb_h = (std::max)(24.0f, stats_view_h * stats_view_h / stats_content_h);
        const float thumb_y =
            layout.stats_top + (stats_view_h - thumb_h) * (detail_stats_scroll_ / stats_max);
        renderer_.fill_rect(layout.content_right - 2.0f, layout.stats_top, 3.0f, stats_view_h,
                            {40, 46, 60, 160});
        renderer_.fill_rect(layout.content_right - 2.0f, thumb_y, 3.0f, thumb_h,
                            {120, 132, 156, 200});
    }

    // 右侧：天赋板块（上层天赋列表 + 下层说明）
    {
        int talent_index = 0;
        if (selected_character_index_ >= 0 &&
            selected_character_index_ < static_cast<int>(equipped_talents_.size())) {
            talent_index = std::clamp(equipped_talents_[selected_character_index_], 0,
                                      glory::characters::kTalentCount - 1);
        }

        body_font_.draw_text("天赋", right.x + 24.0f, right.y + 12.0f,
                             {200, 208, 224, 255});

        for (int i = 0; i < glory::characters::kTalentCount; ++i) {
            const auto& talent = character_meta.talents[i];
            const MenuRect row = detail_talent_row_rect(i);
            const glory::Vec2 icon_center = detail_talent_icon_center(i);
            const bool selected = i == talent_index;
            const bool hovered = point_in_rect(mouse_x, mouse_y, row);
            const glory::Color accent = talent_accent(talent);

            if (selected) {
                fill_rounded_rect(renderer_, row, 8.0f,
                                  {accent.r, accent.g, accent.b, 26});
                renderer_.draw_glow(icon_center.x, icon_center.y, 24.0f,
                                    {accent.r, accent.g, accent.b, 30});
            } else if (hovered) {
                fill_rounded_rect(renderer_, row, 8.0f, {255, 255, 255, 14});
            }

            draw_talent_icon(renderer_, icon_center, 15.0f, talent.icon, accent);
            if (selected) {
                renderer_.draw_circle(icon_center.x, icon_center.y, 17.0f, accent, 32);
            } else if (hovered) {
                renderer_.draw_circle(icon_center.x, icon_center.y, 17.0f,
                                      {255, 255, 255, 120}, 32);
            }

            body_font_.draw_text(talent.name, row.x + 44.0f, row.y + 8.0f,
                                 selected ? accent : glory::Color{225, 230, 240, 255});
        }

        // 与技能板块一致的分隔线
        renderer_.fill_rect(right.x + 24.0f, right.y + 172.0f, right.width - 48.0f, 1.0f,
                            {60, 68, 86, 220});

        // 下层：当前天赋说明
        const auto& talent = character_meta.talents[talent_index];
        const auto talent_lines =
            wrap_utf8(talent.description, right.width - 48.0f, body_font_);
        const float talent_line_h = body_font_.line_height() + 6.0f;
        float talent_y = right.y + 190.0f;
        for (const auto& line : talent_lines) {
            body_font_.draw_text(line.c_str(), right.x + 24.0f, talent_y,
                                 {176, 184, 200, 255});
            talent_y += talent_line_h;
        }
    }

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

    // 普通攻击的本地冷却，用于底部状态栏倒计时；冷却期间点击不重置显示
    if (action_type == glory::net::ActionType::NormalAttack &&
        normal_attack_cooldown_ <= 0.0f) {
        const auto& normal =
            glory::characters::character_at(local_character_index_)
                .metadata()
                .skills[static_cast<int>(glory::characters::SkillSlot::NormalAttack)];
        normal_attack_cooldown_ = normal.cooldown;
    }

    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);
    action.cast_position = {mouse_x, mouse_y};

    // 动作走可靠信道，避免点击丢失
    const std::vector<uint8_t> packet = glory::net::encode_action(action);
    net_.send(server_peer_id_, packet.data(), packet.size(), true,
              glory::config::kChannelControl);
}

void GameClient::send_hello() {
    if (!connected_) {
        return;
    }
    glory::net::Hello hello;
    hello.character_id = local_character_index_;
    if (static_cast<size_t>(local_character_index_) < equipped_talents_.size()) {
        hello.talent_id =
            static_cast<uint8_t>(equipped_talents_[static_cast<size_t>(local_character_index_)]);
    }
    const std::vector<uint8_t> packet = glory::net::encode_hello(hello);
    net_.send(server_peer_id_, packet.data(), packet.size(), true,
              glory::config::kChannelControl);
}

void GameClient::handle_skill_key(AimSkill skill) {
    // 引导中不允许再次触发技能
    if (channeling_) {
        return;
    }
    // 冷却中不允许瞄准，也不允许双击快速释放
    if (!skill_ready(skill)) {
        return;
    }

    const uint64_t now = SDL_GetTicks();
    const auto& skills =
        glory::characters::character_at(local_character_index_).metadata().skills;
    const int slot = skill == AimSkill::SkillQ
                         ? static_cast<int>(glory::characters::SkillSlot::SkillQ)
                         : (skill == AimSkill::SkillE
                                ? static_cast<int>(glory::characters::SkillSlot::SkillE)
                                : static_cast<int>(glory::characters::SkillSlot::SkillR));
    const bool channeled =
        skills[slot].effect == glory::characters::SkillEffectKind::ChannelBeam;

    // 短时间内再次按下同一技能键：快速释放（引导技能必须按住左键，不参与快放）
    if (!channeled && skill == last_skill_key_ && now - last_skill_key_ms_ <= kSkillDoubleTapMs) {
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

void GameClient::stop_channel() {
    if (!channeling_) {
        return;
    }
    channeling_ = false;
    channel_server_active_ = false;
    if (connected_) {
        send_action(glory::net::ActionType::SkillStop);
    }
    // 引导结束后才开始冷却倒计时
    const auto& skill = glory::characters::character_at(local_character_index_)
                            .metadata()
                            .skills[channel_slot_];
    if (channel_slot_ == static_cast<int>(glory::characters::SkillSlot::SkillE)) {
        skill_cooldown_e_ = skill.cooldown;
    }
    aiming_skill_ = AimSkill::None;
    last_skill_key_ = AimSkill::None;
    last_skill_key_ms_ = 0;
}

// 服务器已结束引导（蓝耗尽 / 到时 / 被停止）时，本地同步收尾
void GameClient::finish_channel_locally() {
    if (!channeling_) {
        return;
    }
    channeling_ = false;
    channel_server_active_ = false;
    const auto& skill = glory::characters::character_at(local_character_index_)
                            .metadata()
                            .skills[channel_slot_];
    if (channel_slot_ == static_cast<int>(glory::characters::SkillSlot::SkillE)) {
        skill_cooldown_e_ = skill.cooldown;
    }
    aiming_skill_ = AimSkill::None;
    last_skill_key_ = AimSkill::None;
    last_skill_key_ms_ = 0;
}

void GameClient::toggle_range_char_select() {
    range_char_select_ = !range_char_select_;
    if (range_char_select_) {
        if (channeling_) {
            stop_channel();
        }
        cancel_aiming();
    }
}

void GameClient::select_character_in_range(int index) {
    if (index < 0 || index >= glory::characters::character_count()) {
        return;
    }
    range_char_select_ = false;
    if (channeling_) {
        stop_channel();
    }
    cancel_aiming();
    // 切换角色后本地冷却清零，服务器会在重新握手时重置面板与状态
    skill_cooldown_q_ = 0.0f;
    skill_cooldown_e_ = 0.0f;
    skill_cooldown_r_ = 0.0f;
    normal_attack_cooldown_ = 0.0f;
    skill_active_q_ = 0.0f;
    skill_active_e_ = 0.0f;
    skill_active_r_ = 0.0f;
    local_character_index_ = static_cast<uint8_t>(index);
    selected_character_index_ = index;
    send_hello();
    glory::log_info("靶场切换角色：%s", glory::characters::character_at(index).metadata().name);
}

void GameClient::handle_range_char_select_click(float x, float y) {
    for (int i = 0; i < glory::characters::character_count(); ++i) {
        if (point_in_rect(x, y, range_char_row_rect(i))) {
            select_character_in_range(i);
            return;
        }
    }
}

void GameClient::render_range_char_select() {
    constexpr float kWidth = glory::config::kWorldWidth;
    constexpr float kHeight = glory::config::kWorldHeight;

    // 半透明遮罩 + 面板
    renderer_.fill_rect(0.0f, 0.0f, kWidth, kHeight, {0, 0, 0, 150});
    const MenuRect panel = range_char_panel_rect();
    fill_rounded_rect(renderer_, panel, 16.0f, {26, 30, 42, 246});
    renderer_.draw_rect(panel.x, panel.y, panel.width, panel.height, {95, 110, 140, 255});

    ui_font_.draw_text("切换角色", panel.x + 24.0f, panel.y + 18.0f, {255, 238, 205, 255});
    body_font_.draw_text("点击角色立即切换 · P / Esc 关闭", panel.x + 24.0f, panel.y + 54.0f,
                         {140, 150, 170, 255});

    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    SDL_GetMouseState(&mouse_x, &mouse_y);

    for (int i = 0; i < glory::characters::character_count(); ++i) {
        const auto& meta = glory::characters::character_at(i).metadata();
        const MenuRect row = range_char_row_rect(i);
        const bool hovered = point_in_rect(mouse_x, mouse_y, row);
        const bool current = i == static_cast<int>(local_character_index_);
        const glory::Color fill =
            hovered ? glory::Color{48, 58, 78, 245} : glory::Color{36, 42, 56, 235};
        fill_rounded_rect(renderer_, row, 10.0f, fill);
        const glory::Color border = current ? glory::Color{236, 192, 110, 255}
                                            : glory::Color{70, 80, 100, 220};
        renderer_.draw_rect(row.x, row.y, row.width, row.height, border);

        body_font_.draw_text(meta.name, row.x + 18.0f, row.y + 15.0f,
                             current ? glory::Color{255, 220, 150, 255}
                                     : glory::Color{235, 240, 250, 255});
        const float subtitle_width = body_font_.measure_text(meta.subtitle);
        body_font_.draw_text(meta.subtitle, row.x + row.width - subtitle_width - 18.0f,
                             row.y + 16.0f, {150, 160, 180, 255});
    }

    const char* hint = "P 打开 / 关闭角色切换";
    const float hint_width = body_font_.measure_text(hint);
    body_font_.draw_text(hint, panel.x + (panel.width - hint_width) * 0.5f,
                         panel.y + panel.height - 32.0f, {130, 140, 160, 255});
}

void GameClient::cast_aimed_skill() {
    // 瞄准期间状态可能变化（如法力被消耗），释放前再校验一次
    if (aiming_skill_ == AimSkill::None || !skill_ready(aiming_skill_)) {
        cancel_aiming();
        return;
    }

    const auto& skills =
        glory::characters::character_at(local_character_index_).metadata().skills;
    const int slot = aiming_skill_ == AimSkill::SkillQ
                         ? static_cast<int>(glory::characters::SkillSlot::SkillQ)
                         : (aiming_skill_ == AimSkill::SkillE
                                ? static_cast<int>(glory::characters::SkillSlot::SkillE)
                                : static_cast<int>(glory::characters::SkillSlot::SkillR));

    // 引导技能：按下后进入持续引导，直到松开左键 / 达到最大时间
    if (skills[slot].effect == glory::characters::SkillEffectKind::ChannelBeam) {
        channeling_ = true;
        channel_server_active_ = false;
        channel_slot_ = slot;
        channel_elapsed_ = 0.0f;
        // 目前引导技能固定在 E 槽
        send_action(glory::net::ActionType::SkillE);
        aiming_skill_ = AimSkill::None;
        last_skill_key_ = AimSkill::None;
        last_skill_key_ms_ = 0;
        return;
    }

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
    int slot = -1;
    switch (skill) {
    case AimSkill::SkillQ:
        if (skill_cooldown_q_ > 0.0f) {
            return false;
        }
        slot = static_cast<int>(glory::characters::SkillSlot::SkillQ);
        break;
    case AimSkill::SkillE:
        if (skill_cooldown_e_ > 0.0f) {
            return false;
        }
        slot = static_cast<int>(glory::characters::SkillSlot::SkillE);
        break;
    case AimSkill::SkillR:
        if (skill_cooldown_r_ > 0.0f) {
            return false;
        }
        slot = static_cast<int>(glory::characters::SkillSlot::SkillR);
        break;
    default:
        return true;
    }

    // 法力不足时同样不允许进入瞄准或释放
    const auto& skill_meta =
        glory::characters::character_at(local_character_index_).metadata().skills[slot];
    const auto it = players_.find(local_player_id_);
    const float mana = it != players_.end() ? it->second.mana : 0.0f;
    if (skill_meta.effect == glory::characters::SkillEffectKind::ChannelBeam) {
        // 引导技能需要至少一点法力才能开始
        return mana > 0.001f;
    }
    return mana + 0.001f >= skill_meta.mana_cost;
}

void GameClient::start_skill_cooldown(AimSkill skill) {
    const auto& skills =
        glory::characters::character_at(local_character_index_).metadata().skills;
    switch (skill) {
    case AimSkill::SkillQ: {
        const auto& s = skills[static_cast<int>(glory::characters::SkillSlot::SkillQ)];
        float cooldown = s.cooldown + s.duration;
        // 雷恩「疾风步」：Q 冷却 -15%，与服务器保持一致
        const auto& meta = glory::characters::character_at(local_character_index_).metadata();
        const int talent = static_cast<size_t>(local_character_index_) < equipped_talents_.size()
                               ? equipped_talents_[static_cast<size_t>(local_character_index_)]
                               : 0;
        if (std::string_view(meta.id) == "raine" && talent == 1) {
            cooldown *= 0.85f;
        }
        skill_cooldown_q_ = cooldown;
        skill_active_q_ = skill_active_seconds(s);
        break;
    }
    case AimSkill::SkillE: {
        const auto& s = skills[static_cast<int>(glory::characters::SkillSlot::SkillE)];
        // 引导技能在结束后单独计冷却，这里不额外叠加持续时间
        skill_cooldown_e_ =
            s.effect == glory::characters::SkillEffectKind::ChannelBeam ? s.cooldown
                                                                        : s.cooldown + s.duration;
        skill_active_e_ = skill_active_seconds(s);
        break;
    }
    case AimSkill::SkillR: {
        const auto& s = skills[static_cast<int>(glory::characters::SkillSlot::SkillR)];
        skill_cooldown_r_ = s.cooldown + s.duration;
        skill_active_r_ = skill_active_seconds(s);
        break;
    }
    default:
        break;
    }
}

void GameClient::tick_skill_cooldowns(float dt) {
    skill_cooldown_q_ = (std::max)(0.0f, skill_cooldown_q_ - dt);
    skill_cooldown_e_ = (std::max)(0.0f, skill_cooldown_e_ - dt);
    skill_cooldown_r_ = (std::max)(0.0f, skill_cooldown_r_ - dt);
    normal_attack_cooldown_ = (std::max)(0.0f, normal_attack_cooldown_ - dt);
    skill_active_q_ = (std::max)(0.0f, skill_active_q_ - dt);
    skill_active_e_ = (std::max)(0.0f, skill_active_e_ - dt);
    skill_active_r_ = (std::max)(0.0f, skill_active_r_ - dt);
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

    const auto& skills =
        glory::characters::character_at(local_character_index_).metadata().skills;
    const auto& q_skill = skills[static_cast<int>(glory::characters::SkillSlot::SkillQ)];
    const auto& e_skill = skills[static_cast<int>(glory::characters::SkillSlot::SkillE)];
    const auto& r_skill = skills[static_cast<int>(glory::characters::SkillSlot::SkillR)];

    if (aiming_skill_ == AimSkill::SkillQ) {
        glory::Vec2 offset = cursor - origin;
        if (offset.length_squared() <= 1.0f) {
            offset = {1.0f, 0.0f};
        }
        glory::Vec2 direction = offset.normalized();
        if (q_skill.effect == glory::characters::SkillEffectKind::MovingWave) {
            // 波浪墙：瞄准时直接显示完整推进走廊，方向跟随鼠标
            const glory::Vec2 end = origin + direction * q_skill.range;
            const glory::Vec2 perpendicular{-direction.y, direction.x};
            const float half = q_skill.width * 0.5f;
            renderer_.draw_line(origin.x + perpendicular.x * half, origin.y + perpendicular.y * half,
                                end.x + perpendicular.x * half, end.y + perpendicular.y * half,
                                range_outline);
            renderer_.draw_line(origin.x - perpendicular.x * half, origin.y - perpendicular.y * half,
                                end.x - perpendicular.x * half, end.y - perpendicular.y * half,
                                range_outline);
            renderer_.draw_line(end.x + perpendicular.x * half, end.y + perpendicular.y * half,
                                end.x - perpendicular.x * half, end.y - perpendicular.y * half,
                                outline);
        } else if (q_skill.effect == glory::characters::SkillEffectKind::DashStrike) {
            // 冲刺：显示完整走廊与前进箭头
            const glory::Vec2 end = clamp_world(origin + direction * q_skill.range);
            const glory::Vec2 perpendicular{-direction.y, direction.x};
            const float half = q_skill.width * 0.5f;
            renderer_.draw_line(origin.x + perpendicular.x * half,
                                origin.y + perpendicular.y * half,
                                end.x + perpendicular.x * half,
                                end.y + perpendicular.y * half, range_outline);
            renderer_.draw_line(origin.x - perpendicular.x * half,
                                origin.y - perpendicular.y * half,
                                end.x - perpendicular.x * half,
                                end.y - perpendicular.y * half, range_outline);
            renderer_.draw_line(origin.x, origin.y, end.x, end.y, range_outline);
            const glory::Vec2 back = end - direction * 18.0f;
            renderer_.fill_triangle(end.x, end.y, back.x + perpendicular.x * 10.0f,
                                    back.y + perpendicular.y * 10.0f,
                                    back.x - perpendicular.x * 10.0f,
                                    back.y - perpendicular.y * 10.0f, outline);
        } else if (q_skill.effect == glory::characters::SkillEffectKind::Boomerang) {
            // 回旋水刃：显示去程走廊与最远点，并提示会原路返回
            const glory::Vec2 end = clamp_world(origin + direction * q_skill.range);
            const glory::Vec2 perpendicular{-direction.y, direction.x};
            const float half = q_skill.width * 0.5f;
            renderer_.draw_line(origin.x + perpendicular.x * half,
                                origin.y + perpendicular.y * half,
                                end.x + perpendicular.x * half,
                                end.y + perpendicular.y * half, range_outline);
            renderer_.draw_line(origin.x - perpendicular.x * half,
                                origin.y - perpendicular.y * half,
                                end.x - perpendicular.x * half,
                                end.y - perpendicular.y * half, range_outline);
            renderer_.draw_circle(end.x, end.y, 5.0f, outline);
            const glory::Vec2 tip = end - direction * 24.0f;
            renderer_.fill_triangle(tip.x, tip.y,
                                    tip.x + direction.x * 12.0f + perpendicular.x * 8.0f,
                                    tip.y + direction.y * 12.0f + perpendicular.y * 8.0f,
                                    tip.x + direction.x * 12.0f - perpendicular.x * 8.0f,
                                    tip.y + direction.y * 12.0f - perpendicular.y * 8.0f,
                                    range_outline);
        } else {
            renderer_.draw_circle(origin.x, origin.y, q_skill.range, range_outline);
            const float distance = offset.length();
            glory::Vec2 center = cursor;
            if (distance > q_skill.range) {
                center = origin + direction * q_skill.range;
            }
            center = clamp_world(center);
            renderer_.fill_circle(center.x, center.y, q_skill.radius, fill);
            renderer_.draw_circle(center.x, center.y, q_skill.radius, outline);
            renderer_.fill_circle(center.x, center.y, 3.0f, outline);
        }
    } else if (aiming_skill_ == AimSkill::SkillE) {
        glory::Vec2 offset = cursor - origin;
        if (offset.length_squared() <= 1.0f) {
            offset = {1.0f, 0.0f};
        }
        const glory::Vec2 direction = offset.normalized();
        const glory::Vec2 end = clamp_world(origin + direction * e_skill.range);
        const glory::Vec2 perpendicular{-direction.y, direction.x};
        if (e_skill.effect == glory::characters::SkillEffectKind::ChannelBeam) {
            // 引导光束：显示固定宽度的光束预览
            const float half = e_skill.width * 0.5f;
            renderer_.draw_line(origin.x + perpendicular.x * half, origin.y + perpendicular.y * half,
                                end.x + perpendicular.x * half, end.y + perpendicular.y * half,
                                outline);
            renderer_.draw_line(origin.x - perpendicular.x * half, origin.y - perpendicular.y * half,
                                end.x - perpendicular.x * half, end.y - perpendicular.y * half,
                                outline);
            renderer_.draw_line(end.x + perpendicular.x * half, end.y + perpendicular.y * half,
                                end.x - perpendicular.x * half, end.y - perpendicular.y * half,
                                outline);
        } else if (e_skill.effect == glory::characters::SkillEffectKind::DelayedBurst) {
            // 延迟雷牢：在鼠标位置显示作用范围，受最大施放距离限制
            renderer_.draw_circle(origin.x, origin.y, e_skill.range, range_outline);
            const float distance = offset.length();
            glory::Vec2 center = cursor;
            if (distance > e_skill.range && distance > 0.001f) {
                center = origin + direction * e_skill.range;
            }
            center = clamp_world(center);
            renderer_.fill_circle(center.x, center.y, e_skill.radius, fill);
            renderer_.draw_circle(center.x, center.y, e_skill.radius, outline);
            renderer_.draw_circle(center.x, center.y, e_skill.radius * 0.6f, range_outline);
            renderer_.fill_circle(center.x, center.y, 3.0f, outline);
        } else if (e_skill.radius > 0.0f) {
            // 自身范围爆发（潮涌新星）：以施法者为中心显示作用范围
            renderer_.fill_circle(origin.x, origin.y, e_skill.radius, fill);
            renderer_.draw_circle(origin.x, origin.y, e_skill.radius, outline);
            renderer_.draw_circle(origin.x, origin.y, e_skill.radius * 0.6f, range_outline);
            renderer_.fill_circle(origin.x, origin.y, 3.0f, outline);
        } else {
            for (int i = -1; i <= 1; ++i) {
                const float side = static_cast<float>(i) * 5.0f;
                renderer_.draw_line(origin.x + perpendicular.x * side,
                                    origin.y + perpendicular.y * side,
                                    end.x + perpendicular.x * side,
                                    end.y + perpendicular.y * side, outline);
            }
            const glory::Vec2 back = end - direction * 16.0f;
            renderer_.fill_triangle(end.x, end.y, back.x + perpendicular.x * 9.0f,
                                    back.y + perpendicular.y * 9.0f,
                                    back.x - perpendicular.x * 9.0f,
                                    back.y - perpendicular.y * 9.0f, outline);
        }
    } else if (aiming_skill_ == AimSkill::SkillR) {
        if (r_skill.effect == glory::characters::SkillEffectKind::PersistentZone ||
            r_skill.effect == glory::characters::SkillEffectKind::BlinkBurst ||
            r_skill.effect == glory::characters::SkillEffectKind::PulseBurst) {
            // 固定法阵：在鼠标位置显示作用范围，受最大施法距离限制
            const glory::Vec2 offset = cursor - origin;
            const float distance = offset.length();
            glory::Vec2 center = cursor;
            if (distance > r_skill.range && distance > 0.001f) {
                center = origin + offset * (r_skill.range / distance);
            }
            center = clamp_world(center);
            renderer_.fill_circle(center.x, center.y, r_skill.radius, fill);
            renderer_.draw_circle(center.x, center.y, r_skill.radius, outline);
            renderer_.fill_circle(center.x, center.y, 3.0f, outline);
        } else {
            renderer_.fill_circle(origin.x, origin.y, r_skill.radius, fill);
            renderer_.draw_circle(origin.x, origin.y, r_skill.radius, outline);
        }
    }
}

void GameClient::update(float dt) {
    if (state_ != AppState::Range) {
        return;
    }

    channel_visual_time_ += dt;
    if (channeling_) {
        channel_elapsed_ += dt;
        const auto& skill = glory::characters::character_at(local_character_index_)
                                .metadata()
                                .skills[channel_slot_];
        if (channel_elapsed_ >= skill.duration) {
            stop_channel();
        } else if (!channel_server_active_ && channel_elapsed_ >= 0.5f) {
            // 服务器迟迟未确认引导（可能被拒绝），本地收尾避免卡住特效
            stop_channel();
        } else {
            const auto it = players_.find(local_player_id_);
            const float mana = it != players_.end() ? it->second.mana : 0.0f;
            // 蓝量不足以支撑下一次引导消耗时停止（兜底，正常由服务器状态同步）
            if (mana < 0.5f) {
                stop_channel();
            }
        }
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
    // 角色切换面板打开时停止移动
    if (range_char_select_) {
        move = glory::Vec2{};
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
        if (it->second.elapsed >= it->second.duration) {
            it = attack_animations_.erase(it);
        } else {
            ++it;
        }
    }

    target_flash_ = (std::max)(0.0f, target_flash_ - dt);

    // 推进技能特效
    for (auto it = skill_animations_.begin(); it != skill_animations_.end();) {
        it->elapsed += dt;
        if (it->elapsed >= character_client_for(it->character_index).skill_fx_duration(it->slot)) {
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

void GameClient::draw_player_hud() {
    constexpr float kHudHeight = 160.0f; // 约两格网格
    constexpr float kWidth = glory::config::kWorldWidth;
    const float top = glory::config::kWorldHeight - kHudHeight;
    constexpr float kRightX = 812.0f;
    constexpr float kRightWidth = 448.0f;

    renderer_.fill_rect(0.0f, top, kWidth, kHudHeight, {12, 16, 24, 236});
    renderer_.draw_line(0.0f, top, kWidth, top, {68, 80, 102, 255});

    // 左侧状态面板与分栏线
    renderer_.fill_rect(20.0f, top + 12.0f, 332.0f, kHudHeight - 24.0f, {17, 21, 30, 190});
    renderer_.draw_rect(20.0f, top + 12.0f, 332.0f, kHudHeight - 24.0f, {50, 60, 78, 150});
    renderer_.draw_line(368.0f, top + 12.0f, 368.0f, top + kHudHeight - 12.0f,
                        {50, 60, 78, 150});

    // 右侧：角色数值面板与分栏线
    renderer_.fill_rect(kRightX, top + 12.0f, kRightWidth, kHudHeight - 24.0f,
                        {17, 21, 30, 190});
    renderer_.draw_rect(kRightX, top + 12.0f, kRightWidth, kHudHeight - 24.0f,
                        {50, 60, 78, 150});
    renderer_.draw_line(800.0f, top + 12.0f, 800.0f, top + kHudHeight - 12.0f,
                        {50, 60, 78, 150});

    const auto player_it = players_.find(local_player_id_);
    if (player_it != players_.end()) {
        const auto& view = player_it->second;
        struct BarSpec {
            float y; // 条的位置，文本绘制在条的上方
            float value;
            float max;
            float regen; // 每分钟恢复，0 时隐藏
            glory::Color fill;
            glory::Color text;
            const char* label;
        };
        const BarSpec bars[2] = {
            {top + 44.0f, view.health, view.max_health, view.health_regen,
             {110, 200, 115, 255}, {185, 235, 185, 255}, "生命"},
            {top + 98.0f, view.mana, view.max_mana, view.mana_regen,
             {80, 150, 240, 255}, {170, 205, 255, 255}, "法力"},
        };
        constexpr float kBarX = 36.0f;
        constexpr float kBarWidth = 300.0f;
        constexpr float kBarHeight = 16.0f;
        for (const auto& bar : bars) {
            const float text_y = bar.y - 24.0f;
            // 标签在左，数值在右，均位于血条/法力条上方
            renderer_.fill_circle(kBarX + 5.0f, text_y + 8.0f, 3.5f, bar.text);
            body_font_.draw_text(bar.label, kBarX + 14.0f, text_y, bar.text);
            // 恢复效率：位于名称与数值之间，没有恢复则隐藏
            if (bar.regen > 0.5f) {
                char regen_text[32];
                std::snprintf(regen_text, sizeof(regen_text), "%.0f/min", bar.regen);
                body_font_.draw_text(regen_text, kBarX + 58.0f, text_y,
                                     {145, 158, 180, 255});
            }
            char text[64];
            std::snprintf(text, sizeof(text), "%.0f / %.0f", bar.value, bar.max);
            const float text_width = body_font_.measure_text(text);
            body_font_.draw_text(text, kBarX + kBarWidth - text_width, text_y,
                                 {232, 240, 250, 255});

            // 条形本体：暗色底槽 + 填充 + 顶部高光 + 描边
            renderer_.fill_rect(kBarX, bar.y, kBarWidth, kBarHeight, {24, 28, 36, 255});
            const float ratio =
                bar.max > 0.0f ? std::clamp(bar.value / bar.max, 0.0f, 1.0f) : 0.0f;
            const float fill_width = kBarWidth * ratio;
            renderer_.fill_rect(kBarX, bar.y, fill_width, kBarHeight, bar.fill);
            renderer_.fill_rect(kBarX, bar.y, fill_width, 2.0f, {255, 255, 255, 80});
            renderer_.draw_rect(kBarX, bar.y, kBarWidth, kBarHeight, {72, 84, 104, 255});
        }

        // 右侧：四大属性 + 主要数值，全部实时读取快照
        const auto& attributes =
            glory::characters::character_at(local_character_index_).definition().attributes;
        const float attribute_values[4] = {attributes.strength, attributes.agility,
                                           attributes.intellect, attributes.will};
        const char* attribute_labels[4] = {"力量", "敏捷", "智识", "意志"};
        const float attr_inner_x = kRightX + 16.0f;
        const float attr_cell = (kRightWidth - 32.0f) * 0.25f;
        for (int i = 0; i < 4; ++i) {
            const float cell_center =
                attr_inner_x + attr_cell * (static_cast<float>(i) + 0.5f);
            char text[32];
            std::snprintf(text, sizeof(text), "%s %.0f", attribute_labels[i],
                          static_cast<double>(attribute_values[i]));
            const float width = body_font_.measure_text(text);
            body_font_.draw_text(text, cell_center - width * 0.5f, top + 24.0f,
                                 {222, 214, 190, 255});
        }
        renderer_.draw_line(kRightX + 16.0f, top + 50.0f, kRightX + kRightWidth - 16.0f,
                            top + 50.0f, {50, 60, 78, 150});

        struct StatSpec {
            const char* label;
            float value;
        };
        const StatSpec left_stats[3] = {
            {"攻击力", view.attack_power},
            {"防御力", view.defense_power},
            {"移动速度", view.move_speed},
        };
        const StatSpec right_stats[3] = {
            {"生命上限", view.max_health},
            {"法力上限", view.max_mana},
            {"法力恢复/分", view.mana_regen},
        };
        const float kStatRowStart = top + 60.0f;
        constexpr float kStatRowGap = 24.0f;
        constexpr float kStatColWidth = 192.0f;
        const float col1_x = kRightX + 16.0f;
        const float col2_x = kRightX + 16.0f + 208.0f;
        for (int i = 0; i < 3; ++i) {
            const float row_y = kStatRowStart + kStatRowGap * static_cast<float>(i);
            body_font_.draw_text(left_stats[i].label, col1_x, row_y,
                                 {155, 164, 184, 255});
            char value[32];
            std::snprintf(value, sizeof(value), "%.0f",
                          static_cast<double>(left_stats[i].value));
            const float width = body_font_.measure_text(value);
            body_font_.draw_text(value, col1_x + kStatColWidth - width, row_y,
                                 {235, 228, 208, 255});
        }
        for (int i = 0; i < 3; ++i) {
            const float row_y = kStatRowStart + kStatRowGap * static_cast<float>(i);
            body_font_.draw_text(right_stats[i].label, col2_x, row_y,
                                 {155, 164, 184, 255});
            char value[32];
            std::snprintf(value, sizeof(value), "%.0f",
                          static_cast<double>(right_stats[i].value));
            const float width = body_font_.measure_text(value);
            body_font_.draw_text(value, col2_x + kStatColWidth - width, row_y,
                                 {235, 228, 208, 255});
        }
    }

    // 中间：普通攻击 + 三个技能的图标
    const auto& character_client = character_client_for(local_character_index_);
    constexpr float kIconRadius = 28.0f;
    constexpr float kIconGap = 88.0f;
    const float center_y = top + 60.0f;
    const float middle_center = (368.0f + 800.0f) * 0.5f;
    const float start_x = middle_center - kIconGap * 1.5f;

    const glory::characters::SkillSlot slots[4] = {
        glory::characters::SkillSlot::NormalAttack,
        glory::characters::SkillSlot::SkillQ,
        glory::characters::SkillSlot::SkillE,
        glory::characters::SkillSlot::SkillR,
    };
    const float cooldowns[4] = {normal_attack_cooldown_, skill_cooldown_q_, skill_cooldown_e_,
                                skill_cooldown_r_};

    for (int i = 0; i < 4; ++i) {
        const glory::Vec2 center{start_x + kIconGap * static_cast<float>(i), center_y};
        character_client.draw_skill_icon(renderer_, center, kIconRadius, slots[i]);

        float active = 0.0f;
        if (slots[i] == glory::characters::SkillSlot::SkillQ) {
            active = skill_active_q_;
        } else if (slots[i] == glory::characters::SkillSlot::SkillE) {
            active = skill_active_e_;
        } else if (slots[i] == glory::characters::SkillSlot::SkillR) {
            active = skill_active_r_;
        }
        if (slots[i] != glory::characters::SkillSlot::NormalAttack && channeling_ &&
            channel_slot_ == static_cast<int>(slots[i])) {
            const auto& skill =
                character_client.metadata().skills[static_cast<int>(slots[i])];
            active = (std::max)(active, skill.duration - channel_elapsed_);
        }

        char text[32];
        if (active > 0.01f) {
            renderer_.draw_circle(center.x, center.y, kIconRadius + 3.0f,
                                  {120, 230, 140, 210}, 36);
            std::snprintf(text, sizeof(text), "%.1f", active);
            const float text_width = body_font_.measure_text(text);
            body_font_.draw_text(text, center.x - text_width * 0.5f, center.y - 9.0f,
                                 {130, 245, 150, 255});
        } else if (cooldowns[i] > 0.01f) {
            renderer_.fill_circle(center.x, center.y, kIconRadius, {6, 8, 12, 165});
            std::snprintf(text, sizeof(text), "%.1f", cooldowns[i]);
            const float text_width = body_font_.measure_text(text);
            body_font_.draw_text(text, center.x - text_width * 0.5f, center.y - 9.0f,
                                 {245, 248, 255, 255});
        }
    }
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
        const auto& character_client = character_client_for(anim.character_index);
        glory::Vec2 position = anim.position;
        // 磐岳的磐石壁垒是跟随自身的光环，绘制时使用施法者当前位置
        if (anim.slot == glory::characters::SkillSlot::SkillE &&
            std::string_view(character_client.metadata().id) == "panyue") {
            if (const auto owner = players_.find(anim.owner_id); owner != players_.end()) {
                position = owner->second.position;
            }
        }
        character_client.draw_skill_fx(
            renderer_, anim.slot,
            glory::characters::SkillFxContext{position, anim.end_position, anim.elapsed});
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

        // 感电：靶子周身缠绕的电弧与层数光点
        if (target_electro_stacks_ > 0) {
            const float time = channel_visual_time_;
            for (int i = 0; i < target_electro_stacks_ * 4; ++i) {
                const float angle = time * 3.4f + static_cast<float>(i) * 1.5708f;
                const float r0 = radius + 4.0f + std::sin(time * 16.0f + i) * 2.5f;
                const float r1 = r0 + 10.0f;
                const glory::Vec2 a{target_position_.x + std::cos(angle) * r0,
                                    target_position_.y + std::sin(angle) * r0};
                const glory::Vec2 b{target_position_.x + std::cos(angle + 0.55f) * r1,
                                    target_position_.y + std::sin(angle + 0.55f) * r1};
                renderer_.draw_line(a.x, a.y, b.x, b.y, {120, 90, 255, 210});
                renderer_.draw_line(a.x, a.y, b.x, b.y, {210, 235, 255, 130});
            }
            for (int i = 0; i < target_electro_stacks_; ++i) {
                const float angle = time * 2.0f + 2.0943951f * static_cast<float>(i);
                const float distance = radius + 10.0f;
                const glory::Vec2 point{target_position_.x + std::cos(angle) * distance,
                                        target_position_.y + std::sin(angle) * distance};
                renderer_.fill_circle(point.x, point.y, 3.0f, {180, 150, 255, 230});
                renderer_.fill_circle(point.x, point.y, 1.4f, {240, 248, 255, 240});
            }
        }

        // 减速：脚下的迟缓力场
        if (target_slowed_) {
            const float pulse = 0.6f + 0.4f * std::sin(channel_visual_time_ * 6.0f);
            renderer_.draw_circle(target_position_.x, target_position_.y, radius + 9.0f,
                                  {110, 200, 255, static_cast<uint8_t>(170.0f * pulse)}, 40);
            renderer_.draw_circle(target_position_.x, target_position_.y, radius + 14.0f,
                                  {150, 220, 255, 90}, 40);
        }

        // 靶子血条：敌军红色
        draw_health_bar(renderer_, target_position_, radius, target_health_, target_max_health_,
                        {235, 90, 70, 255});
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

        // 单位血条：我方/友军浅绿色
        draw_health_bar(renderer_, view.position, radius, view.health, view.max_health,
                        {150, 230, 150, 255});

        // 引导光束：跟随玩家位置与当前朝向
        if (view.channeling || (is_local && channeling_)) {
            const auto& skill =
                glory::characters::character_at(view.character_index)
                    .metadata()
                    .skills[static_cast<int>(glory::characters::SkillSlot::SkillE)];
            const glory::characters::ChannelFxContext context{
                view.position, view.aim, channel_visual_time_, skill.range, skill.width};
            character_client_for(view.character_index).draw_channel(renderer_, context);
        }
    }

    // 绘制普通攻击轨迹：以发射瞬间的位置为锚点，不随施法者移动
    for (const auto& [id, anim] : attack_animations_) {
        character_client_for(anim.character_index)
            .draw_attack_trail(renderer_, anim.origin, anim.aim_angle, anim.elapsed);
    }

    // 底部玩家状态栏
    draw_player_hud();

    // 靶场角色切换面板（最上层）
    if (range_char_select_) {
        render_range_char_select();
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
