#include "theme.hpp"

#include "util.hpp"

#include <algorithm>

namespace vitatwee::ui {

std::uint32_t rgba(std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha) {
    return (static_cast<std::uint32_t>(alpha) << 24) |
           (static_cast<std::uint32_t>(red) << 16) |
           (static_cast<std::uint32_t>(green) << 8) |
           static_cast<std::uint32_t>(blue);
}

Theme::Theme()
    : primary(rgba(208, 188, 255)),
      on_primary(rgba(56, 30, 114)),
      primary_container(rgba(79, 55, 139)),
      on_primary_container(rgba(234, 221, 255)),
      surface(rgba(20, 18, 24)),
      surface_container(rgba(33, 31, 38)),
      surface_container_high(rgba(43, 41, 48)),
      on_surface(rgba(230, 224, 233)),
      on_surface_variant(rgba(202, 196, 208)),
      outline(rgba(147, 143, 153)),
      error(rgba(242, 184, 181)) {
}

void rounded_rect(float x, float y, float width, float height, float radius, std::uint32_t color) {
    radius = std::max(0.0f, std::min(radius, std::min(width, height) / 2.0f));
    vita2d_draw_rectangle(x + radius, y, width - radius * 2.0f, height, color);
    vita2d_draw_rectangle(x, y + radius, width, height - radius * 2.0f, color);
    vita2d_draw_fill_circle(x + radius, y + radius, radius, color);
    vita2d_draw_fill_circle(x + width - radius, y + radius, radius, color);
    vita2d_draw_fill_circle(x + radius, y + height - radius, radius, color);
    vita2d_draw_fill_circle(x + width - radius, y + height - radius, radius, color);
}

void draw_text_centered(vita2d_font* font, float x, float y, float width, unsigned int size, std::uint32_t color, const std::string& text) {
    const int text_width = vita2d_font_text_width(font, size, text.c_str());
    vita2d_font_draw_text(font, static_cast<int>(x + (width - text_width) / 2.0f), static_cast<int>(y), color, size, text.c_str());
}

void draw_button(vita2d_font* font, float x, float y, float width, float height, const std::string& label, std::uint32_t fill, std::uint32_t text_color) {
    rounded_rect(x, y, width, height, height / 2.0f, fill);
    draw_text_centered(font, x, y + (height - 22.0f) / 2.0f, width, 20, text_color, label);
}

std::string ellipsize(vita2d_font* font, unsigned int size, const std::string& text, float max_width) {
    if (vita2d_font_text_width(font, size, text.c_str()) <= max_width) return text;
    std::string shortened = text;
    while (!shortened.empty() && vita2d_font_text_width(font, size, (shortened + "...").c_str()) > max_width) {
        std::size_t position = shortened.size() - 1;
        while (position > 0 && (static_cast<unsigned char>(shortened[position]) & 0xC0) == 0x80) {
            --position;
        }
        shortened.erase(position);
    }
    return shortened + "...";
}

std::vector<std::string> wrap_text(vita2d_font* font, unsigned int size, const std::string& text, float max_width, std::size_t max_lines) {
    std::vector<std::string> lines;
    for (const std::string& paragraph : split(text, '\n')) {
        std::string line;
        for (const std::string& word : split(paragraph, ' ')) {
            if (word.empty()) continue;
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (vita2d_font_text_width(font, size, candidate.c_str()) <= max_width) {
                line = candidate;
                continue;
            }
            if (!line.empty()) {
                lines.push_back(line);
                line.clear();
            }
            if (vita2d_font_text_width(font, size, word.c_str()) <= max_width) {
                line = word;
            } else {
                lines.push_back(ellipsize(font, size, word, max_width));
            }
        }
        lines.push_back(line);
    }
    if (max_lines > 0 && lines.size() > max_lines) {
        lines.resize(max_lines);
        lines.back() = ellipsize(font, size, lines.back(), max_width);
    }
    return lines;
}

}
