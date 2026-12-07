#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "glory/engine/render.h"

struct SDL_Renderer;
struct SDL_Texture;
struct stbtt_fontinfo;

namespace glory {

// 基于 stb_truetype 的轻量文字渲染：按需栅格化字形并缓存为纹理
class TextRenderer {
public:
    TextRenderer();
    ~TextRenderer();

    TextRenderer(const TextRenderer&) = delete;
    TextRenderer& operator=(const TextRenderer&) = delete;

    bool load(SDL_Renderer* renderer, const char* font_path, float pixel_height);
    void destroy();

    bool valid() const { return valid_; }
    float line_height() const { return line_height_; }

    float measure_text(const char* utf8, float scale = 1.0f) const;
    void draw_text(const char* utf8, float x, float y, Color color, float scale = 1.0f);

private:
    struct Glyph {
        SDL_Texture* texture = nullptr;
        int width = 0;
        int height = 0;
        int offset_x = 0;
        int offset_y = 0;
        float advance = 0.0f;
    };

    const Glyph* glyph_for(uint32_t codepoint);

    SDL_Renderer* renderer_ = nullptr;
    std::vector<uint8_t> font_data_;
    std::unique_ptr<stbtt_fontinfo> font_;
    std::unordered_map<uint32_t, Glyph> glyphs_;
    float pixel_height_ = 0.0f;
    float scale_ = 0.0f;
    float ascent_ = 0.0f;
    float line_height_ = 0.0f;
    bool valid_ = false;
};

} // namespace glory
