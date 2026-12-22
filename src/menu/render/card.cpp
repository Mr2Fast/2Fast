#include "card.hpp"

#include <array>

namespace veyron::ui {

namespace {

struct Badge {
    std::array<char, 32> text{};
    std::size_t length = 0;

    explicit Badge(std::string_view label) noexcept
    {
        for (const char c : label) {
            if (length + 1 >= text.size())
                break;
            text[length++] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
        }
    }

    std::string_view view() const noexcept { return {text.data(), length}; }
};

}

void car_card(const Drawing& d, const catalog::Vehicle& car, const preview::Photo& photo, float alpha) noexcept
{
    constexpr float middle = card_header / 2;
    constexpr float edge = 12;
    d.rect(3, 4, width + 1, card_height, {0.03f, 0.02f, 0.06f, 0.16f});
    d.gradient(0, 0, width, card_header, {0.227f, 0.157f, 0.278f, alpha}, {0.165f, 0.122f, 0.2f, alpha});

    const auto classes = catalog::classes();
    const Badge badge(car.type < classes.size() ? classes[car.type].label : std::string_view{});
    float badge_width = 0;
    if (badge.length) {
        badge_width = std::round(d.measure(badge.view(), 13, Face::display)) + 14;
        d.rect(width - edge - badge_width, middle - 11, badge_width, 22, {0.f, 0.f, 0.f, 0.4f});
        d.text(badge.view(), width - edge - 7, middle, 13, pink, VISE_TEXT_ALIGN_RIGHT, Face::display);
    }

    const float room = width - 2 * edge - badge_width - 10;
    const float size = d.measure(car.name, 20, Face::display) > room ? 16.f : 20.f;
    d.text(car.name, 14, middle, size, white, VISE_TEXT_ALIGN_LEFT, Face::display);
    d.rect(0, card_header, width, card_line, pink);

    const auto area = d.area(0, card_header + card_line, width, card_photo, true);
    photo.draw(d.api, area.x, area.y, area.w, area.h);
}

}
