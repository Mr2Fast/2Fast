#include "gameplay/vehicle/catalog/search.hpp"
#include "gameplay/vehicle/catalog/vehicles.hpp"
#include "platform/platform.hpp"
#include "settings/preferences.hpp"

#include <vise_game.hpp>
#include <windows.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

namespace {

std::filesystem::path settings;

std::string read_settings()
{
    std::ifstream file(settings);
    return {std::istreambuf_iterator<char>(file), {}};
}

void test_catalog()
{
    using namespace fast::catalog;
    const auto all = vehicles();
    const auto types = classes();
    CHECK(all.size() == 329 && types.size() == 25);
    std::size_t next = 0;
    for (std::size_t type = 0; type < types.size(); ++type) {
        CHECK(types[type].first == next && types[type].count > 0);
        for (std::size_t i = 0; i < types[type].count; ++i)
            CHECK(all[next + i].type == type);
        next += types[type].count;
    }
    CHECK(next == all.size());
    std::set<std::uint64_t> hashes;
    std::set<std::string_view> models;
    for (const auto& vehicle : all) {
        CHECK(vise::game::model_hash64(vehicle.model) == vehicle.hash);
        CHECK(hashes.insert(vehicle.hash).second && models.insert(vehicle.model).second);
        CHECK(!vehicle.name.empty() && vehicle.name.size() <= 30);
    }
    CHECK(find_model("banshee") != no_vehicle && find_model("nope") == no_vehicle);
    CHECK(!vehicle(no_vehicle) && vehicle(0)->model == "emerus");
}

void test_search()
{
    using namespace fast::catalog;
    std::array<std::uint16_t, max_results> results{};
    const auto models = [&](std::size_t count) {
        std::set<std::string_view> found;
        for (std::size_t i = 0; i < count; ++i)
            found.insert(vehicle(results[i])->model);
        return found;
    };
    auto count = search("gro", results);
    CHECK(count == 5);
    CHECK(models(4) == std::set<std::string_view>({"grouse", "carbonizzare", "italirsx", "growler"}));
    CHECK(vehicle(results[4])->model == "cheetah2");
    CHECK(vehicle(results[0])->model == "grouse" && vehicle(results[1])->model == "carbonizzare");
    CHECK(search("GRO", results) == 5);
    count = search("'92", results);
    CHECK(count >= 1 && models(count).contains("grouse"));
    CHECK(search("", results) == 0 && search("zzzzz", results) == 0);
    CHECK(search("a", results) == max_results);
    CHECK(search("a", std::span<std::uint16_t>(results.data(), 3)) == 3);
    CHECK(search("banshee", results) >= 1 && vehicle(results[0])->model == "banshee");
}

void test_lists()
{
    using namespace fast;
    Recent recent;
    for (std::uint16_t i = 0; i < 12; ++i)
        recent.push_front(i);
    CHECK(recent.count == 10 && recent[0] == 11 && recent[9] == 2);
    recent.push_front(5);
    CHECK(recent.count == 10 && recent[0] == 5 && recent[1] == 11 && !recent.contains(1));
    recent.push_front(catalog::no_vehicle);
    CHECK(recent[0] == 5);
    Favorites favorites;
    CHECK(favorites.add(3) && !favorites.add(3) && favorites.add(7) && !favorites.add(catalog::no_vehicle));
    CHECK(favorites.remove(3) && !favorites.remove(3) && favorites.count == 1 && favorites[0] == 7);
    CHECK(favorites.items[1] == 0 && favorites[1] == catalog::no_vehicle);
    for (std::uint16_t i = 100; favorites.count < Favorites::capacity; ++i)
        CHECK(favorites.add(i));
    CHECK(!favorites.add(300));
}

void test_preferences()
{
    using namespace fast;
    std::ofstream(settings) << "[2Fast]\nscale=100\nopacity=95\nremember_toggles=1\ntoggles=\n";
    auto loaded = load_preferences();
    CHECK(loaded.spawn_options == default_spawn_options && !loaded.favorites.count && !loaded.recent.count);
    CHECK(!loaded.photos);

    std::ofstream(settings) << "[2Fast]\nscale=110\nopacity=80\nremember_toggles=1\ntoggles=\n"
                               "spawn_options=warp_in,bogus,ready\nfavorites=banshee,nope,akane,banshee\n"
                               "recent=italirsx,,emerus\nphotos=0\n";
    loaded = load_preferences();
    CHECK(loaded.scale == 110 && loaded.opacity == 80);
    CHECK(loaded.spawn_options == (bit(SpawnOption::warp_in) | bit(SpawnOption::ready)));
    CHECK(loaded.favorites.count == 2 && loaded.favorites[0] == catalog::find_model("banshee") &&
          loaded.favorites[1] == catalog::find_model("akane"));
    CHECK(loaded.recent.count == 2 && loaded.recent[0] == catalog::find_model("italirsx"));
    CHECK(!loaded.photos);

    loaded.spawn_options = 0;
    CHECK(save_preferences(loaded));
    CHECK(read_settings().find("spawn_options=\nfavorites=banshee,akane\nrecent=italirsx,emerus\nphotos=0\n") !=
          std::string::npos);
    CHECK(load_preferences() == loaded);
    CHECK(!loaded.updates && loaded.skip_update.empty());
    loaded.updates = false;
    loaded.skip_update = {0, 5, 0};
    CHECK(save_preferences(loaded));
    CHECK(read_settings().find("updates=0\nonline_scan=0\nskip_update=0.5.0\n") != std::string::npos);
    CHECK(load_preferences() == loaded);
    std::ofstream(settings) << "[2Fast]\nscale=100\nopacity=95\nupdates=maybe\nskip_update=soon\n";
    loaded = load_preferences();
    CHECK(loaded.scale == 100 && !loaded.updates && loaded.skip_update.empty());

    std::string long_line = "[2Fast]\nscale=100\nopacity=95\nfavorites=";
    for (const auto& vehicle : catalog::vehicles())
        long_line += std::string(vehicle.model) + ",";
    long_line += "\nphotos=yes\n";
    std::ofstream(settings) << long_line;
    loaded = load_preferences();
    CHECK(loaded.favorites.count == Favorites::capacity && !loaded.photos);
    CHECK(save_preferences(loaded) && load_preferences() == loaded);
}

}

namespace fast {
std::filesystem::path settings_path() { return settings; }
}

int main()
{
    const auto directory = std::filesystem::temp_directory_path() /
        ("2Fast-catalog-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
    CHECK(std::filesystem::create_directory(directory));
    settings = directory / "2Fast.ini";
    test_catalog();
    test_search();
    test_lists();
    test_preferences();
    std::filesystem::remove_all(directory);
    std::puts("catalog tests passed");
}
