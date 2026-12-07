#pragma once

#include <cstdint>

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;

namespace glory {

struct Color {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;
};

class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool create(const char* title, int width, int height);
    void destroy();

    void clear(Color color);
    void present();

    void fill_rect(float x, float y, float width, float height, Color color);
    void draw_rect(float x, float y, float width, float height, Color color);
    void draw_line(float x1, float y1, float x2, float y2, Color color);

    void fill_circle(float center_x, float center_y, float radius, Color color);
    void draw_circle(float center_x, float center_y, float radius, Color color, int segments = 32);
    void fill_triangle(float x1, float y1, float x2, float y2, float x3, float y3, Color color);
    // 顶点颜色渐变三角形，用于火焰等连续渐变效果
    void fill_triangle_gradient(float x1, float y1, Color c1, float x2, float y2, Color c2,
                                float x3, float y3, Color c3);

    // 柔和径向光晕：使用预生成的径向渐变纹理，避免多层圆造成的分层感
    void draw_glow(float center_x, float center_y, float radius, Color color);

    void set_title(const char* title);

    SDL_Renderer* handle() const { return renderer_; }
    bool valid() const { return renderer_ != nullptr; }

private:
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* glow_texture_ = nullptr;
};

} // namespace glory
