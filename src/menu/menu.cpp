#include "menu.hpp"
#include "pages/pages.hpp"
#include "gameplay/travel/landmarks.hpp"

#include <algorithm>

namespace fast {

int Menu::rows() const noexcept
{
    return pages::view(*this, page()).rows;
}

Row Menu::selected() const noexcept
{
    return pages::row(*this, page(), row());
}

bool Menu::has_note() const noexcept
{
    return result != ToolResult::none || !selected().note.empty();
}

bool Menu::car_list() const noexcept
{
    switch (page().kind) {
    case PageKind::class_cars:
    case PageKind::favorites:
    case PageKind::recent:
        return true;
    default:
        return false;
    }
}

void Menu::home() noexcept
{
    navigator.reset();
    result = ToolResult::none;
    capturing = 255;
}

void Menu::opened() noexcept
{
    home();
    if (update_offered || !preferences.updates || update.stage != update::Stage::available ||
        update.latest == preferences.skip_update)
        return;
    update_offered = true;
    open_update();
}

void Menu::open_update() noexcept
{
    if (navigator.open({PageKind::update}))
        navigator.select(1, rows());
}

static ToolResult update_result(update::Problem problem) noexcept
{
    switch (problem) {
    case update::Problem::cancelled: return ToolResult::update_cancelled;
    case update::Problem::damaged: return ToolResult::update_damaged;
    case update::Problem::blocked: return ToolResult::update_blocked;
    case update::Problem::network: return ToolResult::update_failed;
    default: return ToolResult::none;
    }
}

void Menu::set_update(const update::Status& status) noexcept
{
    const auto before = update;
    update = status;
    if (page().kind != PageKind::update)
        return;
    if (status.stage == update::Stage::downloading) {
        result = ToolResult::downloading;
        progress = status.progress;
    } else if (status.stage == update::Stage::installed && before.stage != update::Stage::installed) {
        result = ToolResult::update_installed;
    } else if (status.problem != update::Problem::none && status.problem != before.problem) {
        result = update_result(status.problem);
    } else if (result == ToolResult::downloading) {
        result = ToolResult::none;
    }
    navigator.select(row(), rows());
}

Command Menu::handle(Action action) noexcept
{
    const auto current = selected();
    switch (action) {
    case Action::none:
        return {};
    case Action::back:
        if (capturing != 255) {
            capturing = 255;
            result = ToolResult::none;
            return {};
        }
        if (downloading())
            return {Command::Kind::cancel_update};
        result = ToolResult::none;
        if (!navigator.back())
            return {Command::Kind::close};
        return {};
    case Action::up:
    case Action::down:
        if (rows() > 1) {
            result = ToolResult::none;
            navigator.move(action == Action::up ? -1 : 1, rows(), true);
        }
        return {};
    case Action::left:
    case Action::right:
        adjust(current, action == Action::left ? -1 : 1, false);
        return {};
    case Action::pin:
        pin(current);
        return {};
    case Action::select:
        return choose(current);
    }
    return {};
}

Command Menu::choose(const Row& row) noexcept
{
    switch (row.kind) {
    case RowKind::close:
        return {Command::Kind::close};
    case RowKind::link:
        if (row.target.kind == PageKind::search && prompts != Prompts::keyboard) {
            result = ToolResult::needs_keyboard;
            return {};
        }
        result = ToolResult::none;
        if (row.target.kind == PageKind::update) {
            open_update();
            return {};
        }
        if (navigator.open(row.target) && row.target.kind == PageKind::search)
            refresh_search();
        return {};
    case RowKind::car:
        return {Command::Kind::spawn, Tool::none, 0, row.vehicle};
    case RowKind::binding:
        capturing = row.binding;
        result = ToolResult::none;
        return {};
    case RowKind::toggle:
        if (row.aim != aim::Field::none) {
            toggle_aim(row.aim);
            return {};
        }
        if (row.esp != esp::Field::none) {
            toggle_esp(row.esp);
            return {};
        }
        if (row.toggle != Toggle::none)
            preferences.toggles ^= bit(row.toggle);
        else if (row.option != SpawnOption::none)
            preferences.spawn_options ^= bit(row.option);
        else if (row.setting == Setting::remember)
            preferences.remember_toggles = !preferences.remember_toggles;
        else if (row.setting == Setting::photos)
            preferences.photos = !preferences.photos;
        else if (row.setting == Setting::updates)
            preferences.updates = !preferences.updates;
        else if (row.setting == Setting::online)
            preferences.online_scan = !preferences.online_scan;
        return {};
    default:
        break;
    }
    if (row.aim != aim::Field::none) {
        adjust(row, 1, true);
        return {};
    }
    if (row.esp != esp::Field::none) {
        adjust(row, 1, true);
        return {};
    }
    if (row.update != UpdateChoice::none)
        return choose_update(row);
    if (row.setting == Setting::reset) {
        auto kept = Preferences{};
        kept.toggles = preferences.toggles;
        kept.favorites = preferences.favorites;
        kept.recent = preferences.recent;
        preferences = kept;
        return {};
    }
    if (row.setting == Setting::scale || row.setting == Setting::opacity) {
        adjust(row, 1, true);
        return {};
    }
    if (row.tool == Tool::give_weapon || row.tool == Tool::give_all_weapons ||
        row.tool == Tool::give_item || row.tool == Tool::give_all_items)
        return {Command::Kind::give, row.tool, row.vehicle};
    if (row.tool == Tool::teleport_player)
        return {Command::Kind::tool, row.tool, row.vehicle};
    if (row.tool != Tool::none) {
        const int tool_choice = row.tool == Tool::location
            ? static_cast<int>(place_categories[place_category].first + location)
            : row.tool == Tool::weather ? static_cast<int>(weather)
            : static_cast<int>(hour);
        return {Command::Kind::tool, row.tool, tool_choice};
    }
    return {};
}

void Menu::adjust(const Row& row, int step, bool cycle) noexcept
{
    if (row.aim != aim::Field::none) {
        adjust_aim(row.aim, step, cycle);
        return;
    }
    if (row.esp != esp::Field::none) {
        adjust_esp(row.esp, step, cycle);
        return;
    }
    if (row.tool == Tool::set_time) {
        hour = static_cast<std::uint8_t>((hour + 24 + step) % 24);
        result = ToolResult::none;
    } else if (row.tool == Tool::place_category) {
        place_category = static_cast<std::uint8_t>((place_category + static_cast<int>(place_categories.size()) + step)
                               % static_cast<int>(place_categories.size()));
        location = 0;
        result = ToolResult::none;
    } else if (row.tool == Tool::location) {
        const auto count = static_cast<int>(place_categories[place_category].count);
        location = static_cast<std::uint8_t>((location + count + step) % count);
        result = ToolResult::none;
    } else if (row.tool == Tool::weather) {
        weather = static_cast<std::uint8_t>((weather + weather_count + step) % weather_count);
        result = ToolResult::none;
    } else if (row.setting == Setting::scale || row.setting == Setting::opacity) {
        const bool scale = row.setting == Setting::scale;
        auto& value = scale ? preferences.scale : preferences.opacity;
        const int minimum = scale ? 80 : 60;
        const int maximum = scale ? 125 : 100;
        const int next = value + 5 * step;
        value = static_cast<std::uint8_t>(cycle && next > maximum ? minimum : std::clamp(next, minimum, maximum));
    } else if (car_list() || (typing() && row.kind == RowKind::car)) {
        result = ToolResult::none;
        navigator.move(step * Navigator::window, rows(), false);
    }
}

Command Menu::choose_update(const Row& row) noexcept
{
    switch (row.update) {
    case UpdateChoice::install:
        if (update.stage != update::Stage::available)
            return {};
        result = ToolResult::downloading;
        progress = 0;
        return {Command::Kind::update};
    case UpdateChoice::skip:
        preferences.skip_update = update.latest;
        [[fallthrough]];
    case UpdateChoice::later:
        result = ToolResult::none;
        navigator.back();
        return {};
    default:
        return {};
    }
}

void Menu::adjust_aim(aim::Field field, int step, bool cycle) noexcept
{
    auto& aim = preferences.aim;
    switch (field) {
    case aim::Field::bone:
        aim.bone = static_cast<std::uint8_t>((aim.bone + aim::bone_count + step) % aim::bone_count);
        break;
    case aim::Field::filter:
        aim.filter = static_cast<std::uint8_t>((aim.filter + aim::filter_count + step) % aim::filter_count);
        break;
    case aim::Field::priority:
        aim.priority = static_cast<std::uint8_t>((aim.priority + aim::priority_count + step) % aim::priority_count);
        break;
    case aim::Field::fov: {
        const int next = static_cast<int>(aim.fov) + 5 * step;
        aim.fov = static_cast<std::uint8_t>(cycle && next > 90 ? 10 : std::clamp(next, 10, 90));
        break;
    }
    case aim::Field::range: {
        const int next = static_cast<int>(aim.range) + 5 * step;
        aim.range = static_cast<std::uint8_t>(cycle && next > 200 ? 5 : std::clamp(next, 5, 200));
        break;
    }
    case aim::Field::smooth: {
        const int next = static_cast<int>(aim.smooth) + 5 * step;
        aim.smooth = static_cast<std::uint8_t>(cycle && next > 100 ? 0 : std::clamp(next, 0, 100));
        break;
    }
    default:
        break;
    }
    result = ToolResult::none;
}

void Menu::toggle_aim(aim::Field field) noexcept
{
    auto& aim = preferences.aim;
    switch (field) {
    case aim::Field::enabled: aim.enabled = !aim.enabled; break;
    case aim::Field::only_aiming: aim.only_aiming = !aim.only_aiming; break;
    case aim::Field::prediction: aim.prediction = !aim.prediction; break;
    case aim::Field::auto_fire: aim.auto_fire = !aim.auto_fire; break;
    case aim::Field::los: aim.los = !aim.los; break;
    default:
        break;
    }
    result = ToolResult::none;
}

void Menu::adjust_esp(esp::Field field, int step, bool cycle) noexcept
{
    (void)cycle;
    auto& esp = preferences.esp;
    switch (field) {
    case esp::Field::style:
        esp.style = static_cast<std::uint8_t>((esp.style + esp::style_count + step) % esp::style_count);
        break;
    default:
        break;
    }
    result = ToolResult::none;
}

void Menu::toggle_esp(esp::Field field) noexcept
{
    auto& esp = preferences.esp;
    switch (field) {
    case esp::Field::enabled: esp.enabled = !esp.enabled; break;
    case esp::Field::players: esp.players = !esp.players; break;
    case esp::Field::tags: esp.tags = !esp.tags; break;
    case esp::Field::distance: esp.distance = !esp.distance; break;
    case esp::Field::health: esp.health = !esp.health; break;
    default:
        break;
    }
    result = ToolResult::none;
}

void Menu::pin(const Row& entry) noexcept
{
    if (entry.kind != RowKind::car)
        return;
    auto& favorites = preferences.favorites;
    if (favorites.remove(entry.vehicle)) {
        result = ToolResult::unpinned;
        if (page().kind == PageKind::favorites)
            navigator.select(row(), rows());
    } else {
        result = favorites.add(entry.vehicle) ? ToolResult::pinned : ToolResult::favorites_full;
    }
}

void Menu::type(char letter) noexcept
{
    if (!typing())
        return;
    auto& query = search;
    if (letter == '\b' || letter == erase_only) {
        if (!query.length) {
            if (letter == '\b') {
                navigator.back();
                result = ToolResult::none;
            }
            return;
        }
        query.text[--query.length] = 0;
    } else if (query.length < catalog::max_query) {
        query.text[query.length++] = letter;
    } else {
        return;
    }
    refresh_search();
}

void Menu::refresh_search() noexcept
{
    search.count = static_cast<std::uint8_t>(catalog::search(search.query(), search.results));
    result = ToolResult::none;
    navigator.select(search.count ? 1 : 0, rows());
}

}
