#pragma once

#include <vita2d.h>

#include <cstdint>
#include <string>
#include <vector>

namespace vitatwee::ui {

constexpr int kScreenWidth = 960;
constexpr int kScreenHeight = 544;

std::uint32_t rgba(std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha = 255);

struct Theme {
    std::uint32_t primary;
    std::uint32_t on_primary;
    std::uint32_t primary_container;
    std::uint32_t on_primary_container;
    std::uint32_t surface;
    std::uint32_t surface_container;
    std::uint32_t surface_container_high;
    std::uint32_t on_surface;
    std::uint32_t on_surface_variant;
    std::uint32_t outline;
    std::uint32_t error;

    Theme();
};

void rounded_rect(float x, float y, float width, float height, float radius, std::uint32_t color);
void draw_text_centered(vita2d_font* font, float x, float y, float width, unsigned int size, std::uint32_t color, const std::string& text);
void draw_button(vita2d_font* font, float x, float y, float width, float height, const std::string& label, std::uint32_t fill, std::uint32_t text_color);
std::string ellipsize(vita2d_font* font, unsigned int size, const std::string& text, float max_width);
std::vector<std::string> wrap_text(vita2d_font* font, unsigned int size, const std::string& text, float max_width, std::size_t max_lines = 0);

}
