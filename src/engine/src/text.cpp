#include "glory/engine/text.h"

#include <cstdio>

#include "glory/engine/log.h"

#include <SDL3/SDL.h>

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4244 4456 4100 4189)
#endif
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace glory {
namespace {

uint32_t decode_utf8(const char*& cursor) {
    const unsigned char lead = static_cast<unsigned char>(*cursor);
    if (lead < 0x80) {
        ++cursor;
        return lead;
    }

    int extra = 0;
    uint32_t codepoint = 0;
    if ((lead & 0xE0) == 0xC0) {
        extra = 1;
        codepoint = lead & 0x1F;
    } else if ((lead & 0xF0) == 0xE0) {
        extra = 2;
        codepoint = lead & 0x0F;
    } else if ((lead & 0xF8) == 0xF0) {
        extra = 3;
        codepoint = lead & 0x07;
    } else {
        ++cursor;
        return 0xFFFD;
    }

    ++cursor;
    for (int i = 0; i < extra; ++i) {
        if (*cursor == '\0' || (static_cast<unsigned char>(*cursor) & 0xC0) != 0x80) {
            return 0xFFFD;
        }
        codepoint = (codepoint << 6) | (static_cast<unsigned char>(*cursor) & 0x3F);
        ++cursor;
    }
    return codepoint;
}

} // namespace

TextRenderer::TextRenderer() = default;

TextRenderer::~TextRenderer() {
    destroy();
}

bool TextRenderer::load(SDL_Renderer* renderer, const char* font_path, float pixel_height) {
    destroy();
    if (renderer == nullptr || font_path == nullptr || pixel_height <= 0.0f) {
        return false;
    }

    std::FILE* file = nullptr;
#if defined(_MSC_VER)
    if (fopen_s(&file, font_path, "rb") != 0) {
        file = nullptr;
    }
#else
    file = std::fopen(font_path, "rb");
#endif
    if (file == nullptr) {
        log_error("无法打开字体文件: %s", font_path);
        return false;
    }

    std::fseek(file, 0, SEEK_END);
    const long file_size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    if (file_size <= 0) {
        std::fclose(file);
        log_error("字体文件为空: %s", font_path);
        return false;
    }

    font_data_.resize(static_cast<size_t>(file_size));
    const size_t read_size = std::fread(font_data_.data(), 1, font_data_.size(), file);
    std::fclose(file);
    if (read_size != font_data_.size()) {
        font_data_.clear();
        log_error("读取字体失败: %s", font_path);
        return false;
    }

    const int font_offset = stbtt_GetFontOffsetForIndex(font_data_.data(), 0);
    if (font_offset < 0) {
        font_data_.clear();
        log_error("字体索引无效: %s", font_path);
        return false;
    }

    font_ = std::make_unique<stbtt_fontinfo>();
    if (!stbtt_InitFont(font_.get(), font_data_.data(), font_offset)) {
        font_.reset();
        font_data_.clear();
        log_error("字体初始化失败: %s", font_path);
        return false;
    }

    scale_ = stbtt_ScaleForPixelHeight(font_.get(), pixel_height);
    int ascent = 0;
    int descent = 0;
    int line_gap = 0;
    stbtt_GetFontVMetrics(font_.get(), &ascent, &descent, &line_gap);
    ascent_ = static_cast<float>(ascent) * scale_;
    line_height_ = static_cast<float>(ascent - descent + line_gap) * scale_;
    pixel_height_ = pixel_height;
    renderer_ = renderer;
    valid_ = true;

    log_info("字体已加载: %s (%.0fpx)", font_path, static_cast<double>(pixel_height));
    return true;
}

void TextRenderer::destroy() {
    for (auto& [codepoint, glyph] : glyphs_) {
        if (glyph.texture != nullptr) {
            SDL_DestroyTexture(glyph.texture);
        }
    }
    glyphs_.clear();
    font_.reset();
    font_data_.clear();
    renderer_ = nullptr;
    valid_ = false;
}

const TextRenderer::Glyph* TextRenderer::glyph_for(uint32_t codepoint) {
    const auto existing = glyphs_.find(codepoint);
    if (existing != glyphs_.end()) {
        return &existing->second;
    }

    Glyph glyph;

    int advance = 0;
    int left_side_bearing = 0;
    stbtt_GetCodepointHMetrics(font_.get(), static_cast<int>(codepoint), &advance,
                               &left_side_bearing);
    glyph.advance = static_cast<float>(advance) * scale_;

    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    stbtt_GetCodepointBitmapBox(font_.get(), static_cast<int>(codepoint), scale_, scale_, &x0,
                                &y0, &x1, &y1);
    glyph.width = x1 - x0;
    glyph.height = y1 - y0;
    glyph.offset_x = x0;
    glyph.offset_y = y0;

    if (glyph.width > 0 && glyph.height > 0) {
        std::vector<uint8_t> bitmap(static_cast<size_t>(glyph.width) *
                                    static_cast<size_t>(glyph.height));
        stbtt_MakeCodepointBitmap(font_.get(), bitmap.data(), glyph.width, glyph.height,
                                  glyph.width, scale_, scale_, static_cast<int>(codepoint));

        std::vector<uint8_t> rgba(bitmap.size() * 4);
        for (size_t i = 0; i < bitmap.size(); ++i) {
            rgba[i * 4 + 0] = 255;
            rgba[i * 4 + 1] = 255;
            rgba[i * 4 + 2] = 255;
            rgba[i * 4 + 3] = bitmap[i];
        }

        glyph.texture =
            SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                              glyph.width, glyph.height);
        if (glyph.texture != nullptr) {
            SDL_UpdateTexture(glyph.texture, nullptr, rgba.data(), glyph.width * 4);
            SDL_SetTextureBlendMode(glyph.texture, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(glyph.texture, SDL_SCALEMODE_LINEAR);
        }
    }

    const auto inserted = glyphs_.emplace(codepoint, glyph);
    return &inserted.first->second;
}

float TextRenderer::measure_text(const char* utf8, float scale) const {
    if (!valid_ || utf8 == nullptr) {
        return 0.0f;
    }

    float width = 0.0f;
    const char* cursor = utf8;
    while (*cursor != '\0') {
        const uint32_t codepoint = decode_utf8(cursor);
        int advance = 0;
        stbtt_GetCodepointHMetrics(font_.get(), static_cast<int>(codepoint), &advance, nullptr);
        width += static_cast<float>(advance) * scale_ * scale;
    }
    return width;
}

void TextRenderer::draw_text(const char* utf8, float x, float y, Color color, float scale) {
    if (!valid_ || utf8 == nullptr) {
        return;
    }

    const float baseline = y + ascent_ * scale;
    float pen_x = x;
    const char* cursor = utf8;
    while (*cursor != '\0') {
        const uint32_t codepoint = decode_utf8(cursor);
        const Glyph* glyph = glyph_for(codepoint);
        if (glyph == nullptr) {
            continue;
        }

        if (glyph->texture != nullptr) {
            const SDL_FRect destination{
                pen_x + static_cast<float>(glyph->offset_x) * scale,
                baseline + static_cast<float>(glyph->offset_y) * scale,
                static_cast<float>(glyph->width) * scale,
                static_cast<float>(glyph->height) * scale,
            };
            SDL_SetTextureColorMod(glyph->texture, color.r, color.g, color.b);
            SDL_SetTextureAlphaMod(glyph->texture, color.a);
            SDL_RenderTexture(renderer_, glyph->texture, nullptr, &destination);
        }

        pen_x += glyph->advance * scale;
    }
}

} // namespace glory
