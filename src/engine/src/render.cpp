#include "glory/engine/render.h"

#include <array>
#include <cmath>
#include <vector>

#include "glory/engine/log.h"

#include <SDL3/SDL.h>

namespace glory {
namespace {

SDL_FColor to_fcolor(Color color) {
    return SDL_FColor{color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, color.a / 255.0f};
}

} // namespace

Renderer::~Renderer() {
    destroy();
}

bool Renderer::create(const char* title, int width, int height) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        log_error("SDL 初始化失败: %s", SDL_GetError());
        return false;
    }

    // 未获得焦点时也允许鼠标点击生效（切回窗口时无需点两次）
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");

    if (!SDL_CreateWindowAndRenderer(title, width, height, 0, &window_, &renderer_)) {
        log_error("创建窗口失败: %s", SDL_GetError());
        return false;
    }

    // 垂直同步失败不算致命错误
    SDL_SetRenderVSync(renderer_, 1);
    // 开启混合，攻击轨迹等半透明效果才能正确叠加
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    log_info("窗口已创建: %dx%d", width, height);
    return true;
}

void Renderer::destroy() {
    if (glow_texture_ != nullptr) {
        SDL_DestroyTexture(glow_texture_);
        glow_texture_ = nullptr;
    }
    if (renderer_ != nullptr) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_ != nullptr) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    SDL_Quit();
}

void Renderer::clear(Color color) {
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    SDL_RenderClear(renderer_);
}

void Renderer::present() {
    SDL_RenderPresent(renderer_);
}

void Renderer::fill_rect(float x, float y, float width, float height, Color color) {
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    const SDL_FRect rect{x, y, width, height};
    SDL_RenderFillRect(renderer_, &rect);
}

void Renderer::draw_rect(float x, float y, float width, float height, Color color) {
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    const SDL_FRect rect{x, y, width, height};
    SDL_RenderRect(renderer_, &rect);
}

void Renderer::draw_line(float x1, float y1, float x2, float y2, Color color) {
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    SDL_RenderLine(renderer_, x1, y1, x2, y2);
}

void Renderer::fill_circle(float center_x, float center_y, float radius, Color color) {
    constexpr int kSegments = 32;
    const SDL_FColor vertex_color = to_fcolor(color);

    std::array<SDL_Vertex, kSegments + 2> vertices{};
    vertices[0].position = SDL_FPoint{center_x, center_y};
    vertices[0].color = vertex_color;
    vertices[0].tex_coord = SDL_FPoint{0.0f, 0.0f};

    for (int i = 0; i <= kSegments; ++i) {
        const float angle = 6.28318530718f * static_cast<float>(i) / static_cast<float>(kSegments);
        SDL_Vertex& vertex = vertices[static_cast<size_t>(i + 1)];
        vertex.position = SDL_FPoint{center_x + std::cos(angle) * radius,
                                     center_y + std::sin(angle) * radius};
        vertex.color = vertex_color;
        vertex.tex_coord = SDL_FPoint{0.0f, 0.0f};
    }

    std::array<int, kSegments * 3> indices{};
    for (int i = 0; i < kSegments; ++i) {
        indices[static_cast<size_t>(i * 3 + 0)] = 0;
        indices[static_cast<size_t>(i * 3 + 1)] = i + 1;
        indices[static_cast<size_t>(i * 3 + 2)] = i + 2;
    }

    SDL_RenderGeometry(renderer_, nullptr, vertices.data(), kSegments + 2, indices.data(),
                       kSegments * 3);
}

void Renderer::draw_circle(float center_x, float center_y, float radius, Color color,
                           int segments) {
    const int steps = segments < 3 ? 3 : segments;
    float previous_x = center_x + radius;
    float previous_y = center_y;

    for (int i = 1; i <= steps; ++i) {
        const float angle = 6.28318530718f * static_cast<float>(i) / static_cast<float>(steps);
        const float x = center_x + std::cos(angle) * radius;
        const float y = center_y + std::sin(angle) * radius;
        draw_line(previous_x, previous_y, x, y, color);
        previous_x = x;
        previous_y = y;
    }
}

void Renderer::fill_triangle(float x1, float y1, float x2, float y2, float x3, float y3,
                             Color color) {
    const SDL_FColor vertex_color = to_fcolor(color);
    const SDL_Vertex vertices[3] = {
        {SDL_FPoint{x1, y1}, vertex_color, SDL_FPoint{0.0f, 0.0f}},
        {SDL_FPoint{x2, y2}, vertex_color, SDL_FPoint{0.0f, 0.0f}},
        {SDL_FPoint{x3, y3}, vertex_color, SDL_FPoint{0.0f, 0.0f}},
    };
    SDL_RenderGeometry(renderer_, nullptr, vertices, 3, nullptr, 0);
}

void Renderer::fill_triangle_gradient(float x1, float y1, Color c1, float x2, float y2,
                                      Color c2, float x3, float y3, Color c3) {
    const SDL_Vertex vertices[3] = {
        {SDL_FPoint{x1, y1}, to_fcolor(c1), SDL_FPoint{0.0f, 0.0f}},
        {SDL_FPoint{x2, y2}, to_fcolor(c2), SDL_FPoint{0.0f, 0.0f}},
        {SDL_FPoint{x3, y3}, to_fcolor(c3), SDL_FPoint{0.0f, 0.0f}},
    };
    SDL_RenderGeometry(renderer_, nullptr, vertices, 3, nullptr, 0);
}

void Renderer::draw_glow(float center_x, float center_y, float radius, Color color) {
    if (renderer_ == nullptr || radius <= 0.0f) {
        return;
    }

    if (glow_texture_ == nullptr) {
        constexpr int kSize = 256;
        std::vector<uint32_t> pixels(static_cast<size_t>(kSize) * kSize, 0);
        const float half = static_cast<float>(kSize) * 0.5f;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float nx = (static_cast<float>(x) + 0.5f - half) / half;
                const float ny = (static_cast<float>(y) + 0.5f - half) / half;
                const float distance = std::sqrt(nx * nx + ny * ny);
                const float t = (std::min)(distance, 1.0f);
                // 平滑衰减：中心亮、边缘完全透明
                const float falloff = std::pow(1.0f - t, 2.4f);
                const uint32_t alpha =
                    static_cast<uint32_t>(255.0f * falloff) & 0xFFu;
                pixels[static_cast<size_t>(y) * kSize + x] =
                    255u | (255u << 8) | (255u << 16) | (alpha << 24);
            }
        }

        glow_texture_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32,
                                          SDL_TEXTUREACCESS_STATIC, kSize, kSize);
        if (glow_texture_ == nullptr) {
            return;
        }
        SDL_UpdateTexture(glow_texture_, nullptr, pixels.data(), kSize * 4);
        SDL_SetTextureBlendMode(glow_texture_, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(glow_texture_, SDL_SCALEMODE_LINEAR);
    }

    SDL_SetTextureColorMod(glow_texture_, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(glow_texture_, color.a);
    const SDL_FRect destination{center_x - radius, center_y - radius, radius * 2.0f,
                                radius * 2.0f};
    SDL_RenderTexture(renderer_, glow_texture_, nullptr, &destination);
}

void Renderer::set_title(const char* title) {
    if (window_ != nullptr) {
        SDL_SetWindowTitle(window_, title);
    }
}

} // namespace glory
