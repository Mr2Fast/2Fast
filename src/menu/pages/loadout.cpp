#include "pages.hpp"
#include "menu/menu.hpp"
#include "gameplay/loadout/catalog.hpp"

namespace fast::pages {

namespace lcat = ::fast::loadout::catalog;

PageView loadout_view(const Menu&) noexcept
{
    return {"Loadout", 2};
}

Row loadout_row(const Menu&, int index) noexcept
{
    if (index == 0) {
        Row row{.label = "Weapons", .icon = Icon::shield, .kind = RowKind::link,
                .target = {PageKind::weapon_groups}, .note = "Give yourself weapons."};
        format(row, "%d", static_cast<int>(lcat::weapons().size()));
        return row;
    }
    Row row{.label = "Items", .icon = Icon::save, .kind = RowKind::link,
            .target = {PageKind::item_groups}, .note = "Give yourself items."};
    format(row, "%d", static_cast<int>(lcat::items().size()));
    return row;
}

PageView weapon_groups_view(const Menu&) noexcept
{
    return {"Weapons", static_cast<int>(lcat::weapon_groups().size())};
}

Row weapon_groups_row(const Menu&, int index) noexcept
{
    const auto groups = lcat::weapon_groups();
    Row row{.icon = Icon::shield, .kind = RowKind::link};
    if (index >= 0 && index < static_cast<int>(groups.size())) {
        row.label = groups[index].label;
        row.target = {PageKind::weapon_list, static_cast<std::uint8_t>(index)};
        format(row, "%d", groups[index].count);
    }
    return row;
}

PageView weapon_list_view(const Menu&, int group) noexcept
{
    const auto groups = lcat::weapon_groups();
    if (group >= 0 && static_cast<std::size_t>(group) < groups.size())
        return {groups[group].label, 1 + static_cast<int>(groups[group].count)};
    return {"Weapons", 0};
}

Row weapon_list_row(const Menu&, int group, int index) noexcept
{
    const auto groups = lcat::weapon_groups();
    if (group < 0 || static_cast<std::size_t>(group) >= groups.size())
        return {};
    if (index == 0) {
        Row row{.label = "Give all", .icon = Icon::save, .kind = RowKind::action,
                .tool = Tool::give_all_weapons, .vehicle = static_cast<std::uint16_t>(group),
                .note = "Give every weapon in this group at once."};
        format(row, "%d", groups[group].count);
        return row;
    }
    Row row{.icon = Icon::shield, .kind = RowKind::action, .tool = Tool::give_weapon,
            .vehicle = static_cast<std::uint16_t>(groups[group].first + index - 1),
            .note = "Give it to yourself."};
    if (const auto* entry = lcat::weapon(row.vehicle))
        row.label = entry->name;
    return row;
}

PageView item_groups_view(const Menu&) noexcept
{
    return {"Items", static_cast<int>(lcat::item_groups().size())};
}

Row item_groups_row(const Menu&, int index) noexcept
{
    const auto groups = lcat::item_groups();
    Row row{.icon = Icon::save, .kind = RowKind::link};
    if (index >= 0 && index < static_cast<int>(groups.size())) {
        row.label = groups[index].label;
        row.target = {PageKind::item_list, static_cast<std::uint8_t>(index)};
        format(row, "%d", groups[index].count);
    }
    return row;
}

PageView item_list_view(const Menu&, int group) noexcept
{
    const auto groups = lcat::item_groups();
    if (group >= 0 && static_cast<std::size_t>(group) < groups.size())
        return {groups[group].label, 1 + static_cast<int>(groups[group].count)};
    return {"Items", 0};
}

Row item_list_row(const Menu&, int group, int index) noexcept
{
    const auto groups = lcat::item_groups();
    if (group < 0 || static_cast<std::size_t>(group) >= groups.size())
        return {};
    if (index == 0) {
        Row row{.label = "Give all", .icon = Icon::save, .kind = RowKind::action,
                .tool = Tool::give_all_items, .vehicle = static_cast<std::uint16_t>(group),
                .note = "Give every item in this group at once."};
        format(row, "%d", groups[group].count);
        return row;
    }
    Row row{.icon = Icon::save, .kind = RowKind::action, .tool = Tool::give_item,
            .vehicle = static_cast<std::uint16_t>(groups[group].first + index - 1),
            .note = "Give it to yourself."};
    if (const auto* entry = lcat::item(row.vehicle))
        row.label = entry->name;
    return row;
}

}