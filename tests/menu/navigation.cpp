#include "menu/menu.hpp"
#include "menu/pages/pages.hpp"
#include "gameplay/travel/landmarks.hpp"

#include <cstdio>
#include <cstdlib>

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

namespace {

using namespace fast;

void go(Menu& menu, int row)
{
    while (menu.row() != row)
        menu.handle(menu.row() < row ? Action::down : Action::up);
    CHECK(menu.handle(Action::select).kind == Command::Kind::none);
}

void test_tree()
{
    Menu menu;
    CHECK(menu.page().kind == PageKind::home && menu.rows() == 12);
    CHECK(menu.handle(Action::back).kind == Command::Kind::close);
    menu.handle(Action::up);
    CHECK(menu.row() == 11 && menu.handle(Action::select).kind == Command::Kind::close);
    menu.home();
    go(menu, 7);
    CHECK(menu.page().kind == PageKind::esp && menu.rows() == 6 && menu.selected().label == "Esp");
    menu.handle(Action::select);
    CHECK(menu.preferences.esp.enabled);
    menu.handle(Action::back);
    go(menu, 6);
    CHECK(menu.page().kind == PageKind::aim && menu.rows() == 11);
    go(menu, 8);
    CHECK(menu.preferences.aim.priority == 1);
    menu.handle(Action::left);
    CHECK(menu.preferences.aim.priority == 0);
    menu.handle(Action::back);
    go(menu, 1);
    CHECK(menu.page().kind == PageKind::vehicle && menu.selected().label == "Spawn vehicle");
    go(menu, 0);
    CHECK(menu.page().kind == PageKind::spawn && menu.rows() == 5);
    go(menu, 3);
    CHECK(menu.page().kind == PageKind::classes && menu.rows() == 25);
    go(menu, 1);
    CHECK(menu.page() == (PageId{PageKind::class_cars, 1}) && menu.rows() == 30);
    CHECK(pages::view(menu, menu.page()).title == "Sports" && menu.navigator.levels_open() == 5);
    CHECK(menu.car_list() && menu.selected().kind == RowKind::car);

    menu.handle(Action::right);
    CHECK(menu.row() == 11 && menu.navigator.first() == 1);
    for (int i = 0; i < 10; ++i)
        menu.handle(Action::right);
    CHECK(menu.row() == 29 && menu.navigator.first() == 19);
    menu.handle(Action::down);
    CHECK(menu.row() == 0 && menu.navigator.first() == 0);
    menu.handle(Action::left);
    CHECK(menu.row() == 0);
    menu.handle(Action::up);
    CHECK(menu.row() == 29);

    const auto car = menu.selected();
    const auto command = menu.handle(Action::select);
    CHECK(command.kind == Command::Kind::spawn && command.vehicle == car.vehicle);
    CHECK(catalog::vehicle(car.vehicle)->type == 1);

    menu.handle(Action::back);
    CHECK(menu.page().kind == PageKind::classes && menu.row() == 1);
    menu.handle(Action::back);
    CHECK(menu.page().kind == PageKind::spawn && menu.row() == 3);
    menu.handle(Action::back);
    CHECK(menu.page().kind == PageKind::vehicle && menu.row() == 0);
    menu.handle(Action::back);
    CHECK(menu.page().kind == PageKind::home && menu.row() == 1);
}

void test_favorites()
{
    Menu menu;
    go(menu, 1);
    go(menu, 0);
    go(menu, 3);
    go(menu, 0);
    const auto first = menu.selected().vehicle;
    menu.handle(Action::pin);
    CHECK(menu.result == ToolResult::pinned && menu.selected().pinned);
    menu.handle(Action::down);
    CHECK(menu.result == ToolResult::none);
    const auto second = menu.selected().vehicle;
    menu.handle(Action::pin);
    CHECK(menu.preferences.favorites.count == 2 && menu.preferences.favorites[1] == second);
    menu.handle(Action::back);
    menu.handle(Action::back);
    go(menu, 1);
    CHECK(menu.page().kind == PageKind::favorites && menu.rows() == 2 && menu.selected().vehicle == first);
    menu.handle(Action::down);
    menu.handle(Action::pin);
    CHECK(menu.result == ToolResult::unpinned && menu.rows() == 1 && menu.row() == 0);
    menu.handle(Action::pin);
    CHECK(menu.rows() == 1 && menu.selected().kind == RowKind::info);
    menu.handle(Action::pin);
    CHECK(menu.handle(Action::select).kind == Command::Kind::none && menu.preferences.favorites.count == 0);
    menu.handle(Action::back);
    go(menu, 2);
    CHECK(menu.page().kind == PageKind::recent && menu.selected().kind == RowKind::info);
    menu.preferences.recent.push_front(first);
    CHECK(menu.rows() == 1 && menu.selected().vehicle == first);
    CHECK(menu.handle(Action::select).kind == Command::Kind::spawn);
}

void test_search()
{
    Menu menu;
    go(menu, 1);
    go(menu, 0);
    menu.prompts = Prompts::playstation;
    go(menu, 0);
    CHECK(menu.page().kind == PageKind::spawn && menu.result == ToolResult::needs_keyboard);
    menu.prompts = Prompts::keyboard;
    go(menu, 0);
    CHECK(menu.typing() && menu.rows() == 1 && menu.selected().kind == RowKind::field);
    for (const char letter : std::string_view("gro"))
        menu.type(letter);
    CHECK(menu.search.query() == "gro" && menu.rows() == 6 && menu.row() == 1);
    CHECK(menu.selected().kind == RowKind::car && !menu.selected().detail.empty());
    CHECK(menu.handle(Action::select).kind == Command::Kind::spawn);
    menu.type('\b');
    CHECK(menu.search.query() == "gr" && menu.typing());
    menu.type(erase_only);
    menu.type(erase_only);
    menu.type(erase_only);
    CHECK(menu.search.query().empty() && menu.typing() && menu.rows() == 1 && menu.row() == 0);
    menu.type('x');
    menu.type('q');
    CHECK(menu.rows() == 1 && menu.row() == 0);
    for (int i = 0; i < 40; ++i)
        menu.type('a');
    CHECK(menu.search.query().size() == catalog::max_query && menu.search.query().starts_with("xqa"));
    for (int i = 0; i < 40; ++i)
        menu.type(erase_only);
    menu.type('\b');
    CHECK(menu.page().kind == PageKind::spawn && menu.row() == 0);
    menu.type('x');
    CHECK(menu.page().kind == PageKind::spawn);
}

void test_options_and_settings()
{
    Menu menu;
    go(menu, 1);
    go(menu, 0);
    go(menu, 4);
    CHECK(menu.page().kind == PageKind::spawn_options && menu.rows() == 4);
    for (int i = 0; i < 4; ++i) {
        CHECK(menu.selected().on);
        menu.handle(Action::select);
        CHECK(!menu.selected().on);
        menu.handle(Action::down);
    }
    CHECK(menu.preferences.spawn_options == 0);
    menu.preferences.favorites.add(4);
    menu.preferences.recent.push_front(5);
    menu.preferences.toggles = bit(Toggle::god_mode);
    menu.preferences.scale = 120;
    menu.home();
    go(menu, 9);
    CHECK(menu.rows() == 7 && !menu.preferences.photos && !menu.preferences.updates &&
          !menu.preferences.online_scan);
    go(menu, 3);
    CHECK(menu.preferences.photos && menu.selected().on && menu.selected().setting == Setting::photos);
    go(menu, 4);
    CHECK(menu.preferences.updates && menu.selected().setting == Setting::updates);
    go(menu, 5);
    CHECK(menu.preferences.online_scan && menu.selected().setting == Setting::online);
    menu.preferences.skip_update = {0, 5, 0};
    go(menu, 6);
    CHECK(!menu.preferences.photos && !menu.preferences.updates && !menu.preferences.online_scan &&
          menu.preferences.skip_update.empty());
    CHECK(menu.preferences.spawn_options == default_spawn_options && menu.preferences.scale == 100);
    CHECK(menu.preferences.favorites.count == 1 && menu.preferences.recent.count == 1);
    CHECK(menu.preferences.toggles == bit(Toggle::god_mode));
    menu.home();
    go(menu, 9);
    menu.handle(Action::select);
    CHECK(menu.preferences.scale == 105);
    menu.preferences.scale = 125;
    menu.handle(Action::right);
    CHECK(menu.preferences.scale == 125);
    menu.handle(Action::select);
    CHECK(menu.preferences.scale == 80);
}

update::Status sample_update(update::Stage stage)
{
    update::Status status;
    status.stage = stage;
    status.latest = {0, 5, 0};
    std::snprintf(status.title.data(), status.title.size(), "2Fast 0.5.0");
    std::snprintf(status.version.data(), status.version.size(), "0.5.0");
    std::snprintf(status.current.data(), status.current.size(), "you have 0.4.3");
    std::snprintf(status.notes.data(), status.notes.size(), "Vehicle photos next to car lists");
    return status;
}

void test_update()
{
    Menu menu;
    menu.opened();
    CHECK(menu.page().kind == PageKind::home);
    go(menu, 9);
    CHECK(menu.rows() == 7);

    auto status = sample_update(update::Stage::available);
    status.serial = 1;
    menu.set_update(status);
    CHECK(menu.rows() == 8 && menu.page().kind == PageKind::settings);
    menu.preferences.updates = true;
    menu.opened();
    CHECK(menu.page().kind == PageKind::update && menu.row() == 1 && menu.rows() == 4);
    CHECK(menu.selected().update == UpdateChoice::install && menu.selected().note == "Vehicle photos next to car lists");
    CHECK(pages::row(menu, menu.page(), 0).kind == RowKind::info);
    CHECK(menu.handle(Action::back).kind == Command::Kind::none && menu.page().kind == PageKind::home);
    menu.opened();
    CHECK(menu.page().kind == PageKind::home);

    go(menu, 9);
    const auto link = menu.selected();
    CHECK(link.kind == RowKind::link && link.target.kind == PageKind::update && link.shown_value() == "0.5.0");
    go(menu, 0);
    CHECK(menu.page().kind == PageKind::update && menu.row() == 1 && menu.navigator.levels_open() == 3);
    CHECK(menu.handle(Action::select).kind == Command::Kind::update && menu.result == ToolResult::downloading);

    status.stage = update::Stage::downloading;
    status.progress = 40;
    status.serial = 2;
    menu.set_update(status);
    CHECK(menu.downloading() && menu.result == ToolResult::downloading && menu.progress == 40);
    CHECK(menu.handle(Action::select).kind == Command::Kind::none);
    CHECK(menu.handle(Action::back).kind == Command::Kind::cancel_update && menu.page().kind == PageKind::update);

    status.stage = update::Stage::available;
    status.problem = update::Problem::cancelled;
    status.progress = 0;
    status.serial = 3;
    menu.set_update(status);
    CHECK(!menu.downloading() && menu.result == ToolResult::update_cancelled);
    menu.handle(Action::down);
    menu.handle(Action::down);
    CHECK(menu.selected().update == UpdateChoice::skip);
    CHECK(menu.handle(Action::select).kind == Command::Kind::none);
    CHECK(menu.page().kind == PageKind::settings && menu.preferences.skip_update == (update::Version{0, 5, 0}));

    Menu skipped;
    skipped.preferences.skip_update = {0, 5, 0};
    skipped.set_update(status);
    skipped.opened();
    CHECK(skipped.page().kind == PageKind::home);
    Menu off;
    off.preferences.updates = false;
    off.set_update(status);
    off.opened();
    CHECK(off.page().kind == PageKind::home);

    Menu installing;
    installing.preferences.updates = true;
    installing.set_update(sample_update(update::Stage::available));
    installing.opened();
    installing.handle(Action::select);
    auto done = sample_update(update::Stage::downloading);
    installing.set_update(done);
    done.stage = update::Stage::installed;
    done.progress = 100;
    installing.set_update(done);
    CHECK(installing.rows() == 1 && installing.row() == 0 && installing.result == ToolResult::update_installed);
    CHECK(installing.selected().update == UpdateChoice::later);
    CHECK(installing.handle(Action::select).kind == Command::Kind::none && installing.page().kind == PageKind::home);
    go(installing, 9);
    CHECK(installing.selected().shown_value() == "Restart");
}

void test_tools()
{
    Menu menu;
    go(menu, 1);
    menu.handle(Action::down);
    auto command = menu.handle(Action::select);
    CHECK(command.kind == Command::Kind::tool && command.tool == Tool::repair);
    menu.handle(Action::down);
    command = menu.handle(Action::select);
    CHECK(command.kind == Command::Kind::tool && command.tool == Tool::wash);
    menu.handle(Action::back);
    go(menu, 4);
    menu.handle(Action::left);
    command = menu.handle(Action::select);
    CHECK(command.tool == Tool::set_time && command.choice == 11);
    menu.handle(Action::back);
    go(menu, 3);
    menu.handle(Action::down);
    menu.handle(Action::down);
    menu.handle(Action::left);
    command = menu.handle(Action::select);
    const auto& category = place_categories[menu.place_category];
    CHECK(command.tool == Tool::location && command.choice == static_cast<int>(category.first + category.count - 1));
    menu.home();
    go(menu, 10);
    CHECK(menu.rows() == 8 && menu.selected().kind == RowKind::binding);
}

void test_online()
{
    Menu menu;
    menu.online.checked = true;
    menu.online.signed_in = true;
    menu.online.count = 2;
    menu.online.indices[0] = 3;
    menu.online.indices[1] = 7;
    menu.online.positions[0] = std::array<float, 3>{120.f, -510.f, 30.f};
    menu.online.positions[1] = std::array<float, 3>{-240.f, 980.f, 40.f};

    for (int i = 0; i < 5; ++i)
        menu.handle(Action::down);
    CHECK(menu.selected().label == "Online" && menu.selected().shown_value() == "2 online");
    CHECK(menu.handle(Action::select).kind == Command::Kind::none);
    CHECK(menu.page().kind == PageKind::online && menu.rows() == 3);
    CHECK(menu.selected().kind == RowKind::info && menu.selected().label == "Session active");

    menu.handle(Action::down);
    CHECK(menu.selected().kind == RowKind::action && menu.selected().tool == Tool::teleport_player);
    CHECK(menu.selected().label == "Player #3");
    CHECK(menu.selected().note == "X 120  Y -510  Z 30");
    // Choice is the list index now, not the slot number: FasterMP stand-ins
    // carry no slot and the tool resolves against the live snapshot.
    const auto first = menu.handle(Action::select);
    CHECK(first.kind == Command::Kind::tool && first.tool == Tool::teleport_player && first.choice == 0);

    menu.handle(Action::down);
    CHECK(menu.selected().label == "Player #7");
    const auto second = menu.handle(Action::select);
    CHECK(second.kind == Command::Kind::tool && second.tool == Tool::teleport_player && second.choice == 1);

    // FasterMP stand-in rows carry no slot number and are labelled plainly.
    Menu puppets;
    puppets.online.checked = true;
    puppets.online.signed_in = true;
    puppets.online.fastermp = true;
    puppets.online.count = 1;
    puppets.online.puppets[0] = true;
    puppets.online.positions[0] = std::array<float, 3>{5.f, 6.f, 7.f};
    for (int i = 0; i < 5; ++i)
        puppets.handle(Action::down);
    CHECK(puppets.handle(Action::select).kind == Command::Kind::none);
    CHECK(puppets.page().kind == PageKind::online && puppets.rows() == 2);
    CHECK(puppets.selected().kind == RowKind::info && puppets.selected().label == "Session active");
    puppets.handle(Action::down);
    CHECK(puppets.selected().kind == RowKind::action && puppets.selected().tool == Tool::teleport_player);
    CHECK(puppets.selected().label == "Player");
    CHECK(puppets.selected().note == "X 5  Y 6  Z 7");
    const auto third = puppets.handle(Action::select);
    CHECK(third.kind == Command::Kind::tool && third.tool == Tool::teleport_player && third.choice == 0);

    // FasterMP loaded with nobody in it yet: honest status instead of "Offline".
    Menu waiting;
    waiting.online.checked = true;
    waiting.online.fastermp = true;
    waiting.online.count = 0;
    for (int i = 0; i < 5; ++i)
        waiting.handle(Action::down);
    CHECK(waiting.handle(Action::select).kind == Command::Kind::none);
    CHECK(waiting.selected().label == "FasterMP loaded");
}

}

int main()
{
    test_tree();
    test_favorites();
    test_search();
    test_options_and_settings();
    test_tools();
    test_online();
    test_update();
    std::puts("navigation tests passed");
}
