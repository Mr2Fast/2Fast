#include "preferences.hpp"
#include "platform/platform.hpp"
#include "gameplay/toggles.hpp"
#include "gameplay/vehicle/catalog/vehicles.hpp"

#include <windows.h>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>

namespace fast {

static bool parse_value(std::string_view text, int minimum, int maximum, std::uint8_t& value)
{
    int number = 0;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, number);
    if (result.ec != std::errc{} || result.ptr != end ||
        number < minimum || number > maximum || number % 5 != 0)
        return false;
    value = static_cast<std::uint8_t>(number);
    return true;
}

static bool parse_small(std::string_view text, std::uint8_t& value, std::uint8_t maximum)
{
    if (text.size() != 1 || text[0] < '0' || text[0] > '9')
        return false;
    const std::uint8_t number = static_cast<std::uint8_t>(text[0] - '0');
    if (number > maximum)
        return false;
    value = number;
    return true;
}

static bool parse_span(std::string_view text, std::uint8_t& value, int minimum, int maximum)
{
    int number = 0;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, number);
    if (result.ec != std::errc{} || result.ptr != end || number < minimum || number > maximum)
        return false;
    value = static_cast<std::uint8_t>(number);
    return true;
}

static constexpr std::pair<std::string_view, Toggle> toggle_names[] = {
    {"god_mode", Toggle::god_mode},
    {"never_wanted", Toggle::never_wanted},
    {"infinite_stamina", Toggle::infinite_stamina},
    {"vehicle_god_mode", Toggle::vehicle_god_mode},
    {"auto_flip", Toggle::auto_flip},
    {"no_ragdoll", Toggle::no_ragdoll},
    {"infinite_ammo", Toggle::infinite_ammo},
    {"fast_run", Toggle::fast_run},
    {"explosive_ammo", Toggle::explosive_ammo}
};

static bool parse_toggles(std::string_view text, std::uint16_t& toggles)
{
    toggles = 0;
    while (!text.empty()) {
        const auto comma = text.find(',');
        const auto name = text.substr(0, comma);
        const auto match = std::find_if(std::begin(toggle_names), std::end(toggle_names),
                                        [&](const auto& entry) { return entry.first == name; });
        if (match == std::end(toggle_names) || (toggles & bit(match->second)))
            return false;
        toggles |= bit(match->second);
        if (comma == std::string_view::npos)
            break;
        text.remove_prefix(comma + 1);
        if (text.empty())
            return false;
    }
    return true;
}

static std::string toggle_list(std::uint16_t toggles)
{
    std::string list;
    for (const auto& [name, toggle] : toggle_names) {
        if (!(toggles & bit(toggle)))
            continue;
        if (!list.empty())
            list += ',';
        list += name;
    }
    return list;
}

template <typename Visit>
static void each_name(std::string_view text, Visit&& visit)
{
    while (!text.empty()) {
        const auto comma = text.find(',');
        visit(text.substr(0, comma));
        if (comma == std::string_view::npos)
            break;
        text.remove_prefix(comma + 1);
    }
}

static constexpr std::pair<std::string_view, SpawnOption> option_names[] = {
    {"warp_in", SpawnOption::warp_in},
    {"delete_previous", SpawnOption::delete_previous},
    {"ready", SpawnOption::ready},
    {"remove_tracker", SpawnOption::remove_tracker}
};

static std::uint8_t parse_options(std::string_view text)
{
    std::uint8_t options = 0;
    each_name(text, [&](std::string_view name) {
        for (const auto& [known, option] : option_names) {
            if (known == name)
                options |= bit(option);
        }
    });
    return options;
}

static std::string option_list(std::uint8_t options)
{
    std::string list;
    for (const auto& [name, option] : option_names) {
        if (!(options & bit(option)))
            continue;
        if (!list.empty())
            list += ',';
        list += name;
    }
    return list;
}

static void parse_keys(std::string_view text, std::array<std::uint8_t, 8>& keys)
{
    keys = default_keys;
    std::size_t slot = 0;
    each_name(text, [&](std::string_view value) {
        if (slot >= keys.size())
            return;
        int number = 0;
        const auto end = value.data() + value.size();
        const auto result = std::from_chars(value.data(), end, number, 16);
        if (result.ec == std::errc{} && result.ptr == end && number >= 0 && number <= 255)
            keys[slot++] = static_cast<std::uint8_t>(number);
    });
}

static std::string key_list(const std::array<std::uint8_t, 8>& keys)
{
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string text;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (i)
            text += ',';
        text += hex[keys[i] >> 4];
        text += hex[keys[i] & 0xF];
    }
    return text;
}

template <typename List>
static List parse_vehicles(std::string_view text)
{
    List list;
    each_name(text, [&](std::string_view model) { list.add(catalog::find_model(model)); });
    return list;
}

template <typename List>
static std::string vehicle_list(const List& list)
{
    std::string text;
    for (std::size_t i = 0; i < list.count; ++i) {
        if (const auto* vehicle = catalog::vehicle(list[i])) {
            if (!text.empty())
                text += ',';
            text += vehicle->model;
        }
    }
    return text;
}

static std::string skipped_version(update::Version version)
{
    if (version.empty())
        return {};
    char buffer[24];
    const int length = update::format_version(version, buffer, sizeof(buffer));
    return length > 0 ? std::string(buffer, static_cast<std::size_t>(length)) : std::string{};
}

static bool parse_switch(std::string_view text, bool& value)
{
    if (text != "0" && text != "1")
        return false;
    value = text == "1";
    return true;
}

Preferences load_preferences() noexcept
{
    try {
        std::ifstream file(settings_path());
        std::string line;
        Preferences result;
        bool scale = false;
        bool opacity = false;
        bool remember = false;
        bool toggles = false;
        bool options = false;
        bool favorites = false;
        bool recent = false;
        bool photos = false;
        bool updates = false;
        bool online_scan = false;
        bool skipped = false;
        bool keys = false;
        if (!std::getline(file, line) || line != "[2Fast]")
            return {};
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            const std::string_view entry(line);
            if (entry.starts_with("scale=") && !scale)
                scale = parse_value(entry.substr(6), 80, 125, result.scale);
            else if (entry.starts_with("opacity=") && !opacity)
                opacity = parse_value(entry.substr(8), 60, 100, result.opacity);
            else if (entry.starts_with("remember_toggles=") && !remember && parse_switch(entry.substr(17), result.remember_toggles))
                remember = true;
            else if (entry.starts_with("toggles=") && !toggles && parse_toggles(entry.substr(8), result.toggles))
                toggles = true;
            else if (entry.starts_with("spawn_options=") && !options) {
                result.spawn_options = parse_options(entry.substr(14));
                options = true;
            } else if (entry.starts_with("keys=") && !keys) {
                parse_keys(entry.substr(5), result.keys);
                keys = true;
            } else if (entry.starts_with("favorites=") && !favorites) {
                result.favorites = parse_vehicles<Favorites>(entry.substr(10));
                favorites = true;
            } else if (entry.starts_with("recent=") && !recent) {
                result.recent = parse_vehicles<Recent>(entry.substr(7));
                recent = true;
            } else if (entry.starts_with("photos=") && !photos) {
                parse_switch(entry.substr(7), result.photos);
                photos = true;
            } else if (entry.starts_with("updates=") && !updates) {
                parse_switch(entry.substr(8), result.updates);
                updates = true;
            } else if (entry.starts_with("online_scan=") && !online_scan) {
                parse_switch(entry.substr(12), result.online_scan);
                online_scan = true;
            } else if (entry.starts_with("skip_update=") && !skipped) {
                if (const auto version = update::parse_version(entry.substr(12)))
                    result.skip_update = *version;
                skipped = true;
            } else if (entry.starts_with("aim_on=")) {
                parse_switch(entry.substr(7), result.aim.enabled);
            } else if (entry.starts_with("aim_aiming=")) {
                parse_switch(entry.substr(11), result.aim.only_aiming);
            } else if (entry.starts_with("aim_prediction=")) {
                parse_switch(entry.substr(15), result.aim.prediction);
            } else if (entry.starts_with("aim_fire=")) {
                parse_switch(entry.substr(9), result.aim.auto_fire);
            } else if (entry.starts_with("aim_bone=")) {
                parse_small(entry.substr(9), result.aim.bone, static_cast<std::uint8_t>(aim::bone_count - 1));
            } else if (entry.starts_with("aim_filter=")) {
                parse_small(entry.substr(11), result.aim.filter, static_cast<std::uint8_t>(aim::filter_count - 1));
            } else if (entry.starts_with("aim_smooth=")) {
                parse_span(entry.substr(11), result.aim.smooth, 0, 100);
            } else if (entry.starts_with("aim_range=")) {
                parse_span(entry.substr(10), result.aim.range, 5, 200);
            } else if (entry.starts_with("aim_priority=")) {
                parse_small(entry.substr(13), result.aim.priority,
                            static_cast<std::uint8_t>(aim::priority_count - 1));
            } else if (entry.starts_with("aim_fov=")) {
                parse_span(entry.substr(8), result.aim.fov, 10, 90);
            } else if (entry.starts_with("aim_los=")) {
                parse_switch(entry.substr(8), result.aim.los);
            } else if (entry.starts_with("esp_on=")) {
                parse_switch(entry.substr(7), result.esp.enabled);
            } else if (entry.starts_with("esp_players=")) {
                parse_switch(entry.substr(12), result.esp.players);
            } else if (entry.starts_with("esp_tags=")) {
                parse_switch(entry.substr(9), result.esp.tags);
            } else if (entry.starts_with("esp_distance=")) {
                parse_switch(entry.substr(13), result.esp.distance);
            } else if (entry.starts_with("esp_health=")) {
                parse_switch(entry.substr(11), result.esp.health);
            } else if (entry.starts_with("esp_style=")) {
                parse_small(entry.substr(10), result.esp.style,
                            static_cast<std::uint8_t>(esp::style_count - 1));
            } else if (!entry.empty()) {
                return {};
            }
        }
        if (file.eof() && !file.bad() && scale && opacity) {
            if (!result.remember_toggles)
                result.toggles = 0;
            return result;
        }
    } catch (...) {
        return {};
    }
    return {};
}

bool save_preferences(const Preferences& preferences) noexcept
{
    try {
        const auto path = settings_path();
        if (path.empty())
            return false;
        auto temp = path;
        temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        const auto saved = toggle_list(preferences.remember_toggles ? preferences.toggles : 0);
        const std::string text = "[2Fast]\r\nscale=" + std::to_string(preferences.scale) +
                                 "\r\nopacity=" + std::to_string(preferences.opacity) +
                                 "\r\nremember_toggles=" + (preferences.remember_toggles ? "1" : "0") +
                                 "\r\ntoggles=" + saved +
                                 "\r\nspawn_options=" + option_list(preferences.spawn_options) +
                                 "\r\nfavorites=" + vehicle_list(preferences.favorites) +
                                 "\r\nrecent=" + vehicle_list(preferences.recent) +
                                 "\r\nphotos=" + (preferences.photos ? "1" : "0") +
                                 "\r\nupdates=" + (preferences.updates ? "1" : "0") +
                                 "\r\nonline_scan=" + (preferences.online_scan ? "1" : "0") +
                                 "\r\nskip_update=" + skipped_version(preferences.skip_update) +
                                 "\r\naim_on=" + (preferences.aim.enabled ? "1" : "0") +
                                 "\r\naim_aiming=" + (preferences.aim.only_aiming ? "1" : "0") +
                                 "\r\naim_prediction=" + (preferences.aim.prediction ? "1" : "0") +
                                 "\r\naim_fire=" + (preferences.aim.auto_fire ? "1" : "0") +
                                 "\r\naim_bone=" + std::to_string(preferences.aim.bone) +
                                 "\r\naim_filter=" + std::to_string(preferences.aim.filter) +
                                 "\r\naim_smooth=" + std::to_string(preferences.aim.smooth) +
                                 "\r\naim_range=" + std::to_string(preferences.aim.range) +
                                 "\r\naim_priority=" + std::to_string(preferences.aim.priority) +
                                 "\r\naim_fov=" + std::to_string(preferences.aim.fov) +
                                 "\r\naim_los=" + (preferences.aim.los ? "1" : "0") +
                                 "\r\nesp_on=" + (preferences.esp.enabled ? "1" : "0") +
                                 "\r\nesp_players=" + (preferences.esp.players ? "1" : "0") +
                                 "\r\nesp_tags=" + (preferences.esp.tags ? "1" : "0") +
                                 "\r\nesp_distance=" + (preferences.esp.distance ? "1" : "0") +
                                 "\r\nesp_health=" + (preferences.esp.health ? "1" : "0") +
                                 "\r\nesp_style=" + std::to_string(preferences.esp.style) +
                                 "\r\nkeys=" + key_list(preferences.keys) + "\r\n";
        const auto length = static_cast<DWORD>(text.size());
        HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        DWORD written = 0;
        const bool complete = WriteFile(file, text.data(), length, &written, nullptr) && written == length;
        const bool closed = CloseHandle(file) != 0;
        if (complete && closed && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
            return true;
        DeleteFileW(temp.c_str());
    } catch (...) {
        return false;
    }
    return false;
}

}
