#pragma once

#include "model/command.hpp"
#include "model/navigator.hpp"
#include "model/row.hpp"
#include "gameplay/vehicle/catalog/search.hpp"
#include "gameplay/dump/dump.hpp"
#include "gameplay/online/players.hpp"
#include "input/navigation.hpp"
#include "settings/preferences.hpp"
#include "update/status.hpp"

#include <array>
#include <string_view>

namespace fast {

inline constexpr char erase_only = '\x7f';

struct Search {
    std::array<char, catalog::max_query + 1> text{};
    std::uint8_t length = 0;
    std::array<std::uint16_t, catalog::max_results> results{};
    std::uint8_t count = 0;

    std::string_view query() const noexcept { return {text.data(), length}; }
};

struct Menu {
    Navigator navigator;
    Preferences preferences;
    Prompts prompts = Prompts::keyboard;
    bool save_failed = false;
    std::uint8_t hour = 12;
    std::uint8_t location = 0;
    std::uint8_t place_category = 0;
    std::uint8_t weather = 0;
    ToolResult result = ToolResult::none;
    std::uint8_t progress = 0;
    std::uint16_t spawned = catalog::no_vehicle;
    // Controls page rebind: 255 = not capturing, otherwise the key index being rebound.
    std::uint8_t capturing = 255;
    Search search;
    update::Status update;
    bool update_offered = false;
    online::State online;
    dump::Report dump;

    PageId page() const noexcept { return navigator.page(); }
    int row() const noexcept { return navigator.row(); }
    int rows() const noexcept;
    int visible_rows() const noexcept { return rows() > Navigator::window ? Navigator::window : rows(); }
    Row selected() const noexcept;
    bool has_note() const noexcept;
    bool typing() const noexcept { return page().kind == PageKind::search; }
    bool car_list() const noexcept;
    bool enabled(Toggle toggle) const noexcept { return (preferences.toggles & bit(toggle)) != 0; }
    bool downloading() const noexcept
    {
        return page().kind == PageKind::update && update.stage == update::Stage::downloading;
    }

    void home() noexcept;
    void opened() noexcept;
    void set_update(const update::Status& status) noexcept;
    Command handle(Action action) noexcept;
    void type(char letter) noexcept;

private:
    Command choose(const Row& row) noexcept;
    void adjust(const Row& row, int step, bool cycle) noexcept;
    void adjust_aim(aim::Field field, int step, bool cycle) noexcept;
    void toggle_aim(aim::Field field) noexcept;
    void adjust_esp(esp::Field field, int step, bool cycle) noexcept;
    void toggle_esp(esp::Field field) noexcept;
    void pin(const Row& entry) noexcept;
    Command choose_update(const Row& row) noexcept;
    void open_update() noexcept;
    void refresh_search() noexcept;
};

}
