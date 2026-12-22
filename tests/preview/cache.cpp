#include "preview/cache.hpp"
#include "preview/canvas.hpp"
#include "preview/store/locate.hpp"
#include "preview/store/pictures.hpp"
#include "preview/store/store.hpp"
#include "gameplay/vehicle/catalog/vehicles.hpp"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

namespace {

using namespace veyron;
using namespace std::chrono_literals;

struct Fake {
    std::mutex lock;
    std::condition_variable changed;
    std::vector<std::uint64_t> loaded;
    std::uint64_t blocked = 0;
    bool opened = false;
    bool closed = false;
    bool missing = false;

    preview::Source source()
    {
        preview::Source source;
        source.open = [this](std::string& found) {
            if (missing) {
                found = "ttdb_ui.ttpf was not found next to the game";
                return false;
            }
            opened = true;
            found = "fake store";
            return true;
        };
        source.load = [this](std::uint64_t key, preview::Frame& frame) {
            std::unique_lock guard(lock);
            changed.wait(guard, [&] { return blocked != key; });
            loaded.push_back(key);
            changed.notify_all();
            if (key == 13)
                return false;
            frame.rgba.assign(std::size_t{preview::Frame::width} * preview::Frame::height * 4,
                              static_cast<std::uint8_t>(key));
            return true;
        };
        source.close = [this] { closed = true; };
        return source;
    }

    void release()
    {
        std::lock_guard guard(lock);
        blocked = 0;
        changed.notify_all();
    }

    std::size_t loaded_count()
    {
        std::lock_guard guard(lock);
        return loaded.size();
    }

    bool wait_loaded(std::size_t count)
    {
        std::unique_lock guard(lock);
        return changed.wait_for(guard, 2s, [&] { return loaded.size() >= count; });
    }
};

std::shared_ptr<const preview::Frame> settle(preview::Cache& cache, std::uint64_t key)
{
    for (int i = 0; i < 400; ++i) {
        if (auto frame = cache.get(key))
            return frame;
        std::this_thread::sleep_for(5ms);
    }
    return {};
}

void test_lookup()
{
    for (std::size_t i = 1; i < std::size(preview::car_pictures); ++i)
        CHECK(preview::car_pictures[i - 1].model < preview::car_pictures[i].model);
    CHECK(preview::car_picture(preview::car_pictures[0].model) == preview::car_pictures[0].texture);
    CHECK(!preview::car_picture(0) && !preview::car_picture(preview::car_pictures[0].model + 1));

    int pictured = 0;
    for (const auto& car : catalog::vehicles())
        pictured += preview::car_picture(car.hash) != 0;
    std::printf("catalog cars with a photo: %d of %zu\n", pictured, catalog::vehicles().size());
    CHECK(pictured >= 250);
    CHECK(preview::car_picture(catalog::vehicle(catalog::find_model("banshee"))->hash));
}

void test_cache()
{
    Fake fake;
    {
        preview::Cache cache(fake.source());
        CHECK(!cache.get(0));
        CHECK(!cache.get(1));
        const auto first = settle(cache, 1);
        CHECK(first && first->key == 1 && first->rgba.front() == 1);
        preview::Report report;
        CHECK(cache.take_report(report) && !report.problem && report.text.find("fake store") != std::string::npos);
        CHECK(!cache.take_report(report));

        CHECK(!cache.get(2));
        const auto second = settle(cache, 2);
        CHECK(second && second->key == 2);
        CHECK(cache.get(1) == first);

        {
            std::lock_guard guard(fake.lock);
            fake.blocked = 3;
        }
        CHECK(!cache.get(3));
        std::this_thread::sleep_for(30ms);
        CHECK(!cache.get(4));
        CHECK(!cache.get(5));
        CHECK(!cache.get(6));
        fake.release();
        CHECK(settle(cache, 6));
        CHECK(settle(cache, 3));
        {
            std::lock_guard guard(fake.lock);
            CHECK(std::set<std::uint64_t>(fake.loaded.begin(), fake.loaded.end()) ==
                  (std::set<std::uint64_t>{1, 2, 3, 6}));
        }

        CHECK(!cache.get(13));
        CHECK(fake.wait_loaded(5));
        std::this_thread::sleep_for(20ms);
        CHECK(!cache.get(13) && !cache.get(13));
        std::this_thread::sleep_for(20ms);
        CHECK(fake.loaded_count() == 5);

        for (std::uint64_t key = 100; key < 100 + preview::Cache::capacity; ++key)
            CHECK(settle(cache, key));
        const auto before = fake.loaded_count();
        CHECK(!cache.get(1));
        CHECK(fake.wait_loaded(before + 1));
        CHECK(settle(cache, 1));
        CHECK(fake.opened && !fake.closed && !cache.unavailable());
    }
    CHECK(fake.closed);
}

void test_missing_store()
{
    Fake fake;
    fake.missing = true;
    preview::Cache cache(fake.source());
    CHECK(!cache.get(1));
    for (int i = 0; i < 400 && !cache.unavailable(); ++i)
        std::this_thread::sleep_for(5ms);
    CHECK(cache.unavailable() && !cache.get(1));
    preview::Report report;
    CHECK(cache.take_report(report) && report.problem && report.text.find("not found") != std::string::npos);
    CHECK(fake.loaded.empty());
}

struct Screen {
    std::uint32_t created = 0;
    int uploads = 0;
    int draws = 0;
    bool reject = false;
    bool full = false;
};

vise_draw_api_v1 screen_api(Screen& screen)
{
    vise_draw_api_v1 api{};
    api.ctx = &screen;
    api.size = sizeof(api);
    api.create_canvas = [](void* ctx, std::uint32_t w, std::uint32_t h) -> std::uint32_t {
        CHECK(w == preview::Frame::width && h == preview::Frame::height);
        auto& screen = *static_cast<Screen*>(ctx);
        return screen.full ? 0u : static_cast<std::uint32_t>(++screen.created);
    };
    api.update_canvas = [](void* ctx, std::uint32_t, const std::uint8_t*, std::size_t length,
                           std::uint32_t stride) -> std::int32_t {
        auto& screen = *static_cast<Screen*>(ctx);
        CHECK(stride == preview::Frame::width * 4 && length == stride * preview::Frame::height);
        ++screen.uploads;
        return screen.reject ? 0 : 1;
    };
    api.draw_canvas = [](void* ctx, std::uint32_t, float, float, float, float, float, float, float,
                         float) -> std::int32_t {
        ++static_cast<Screen*>(ctx)->draws;
        return 1;
    };
    api.destroy_canvas = [](void*, std::uint32_t) {};
    return api;
}

void test_photo()
{
    Fake fake;
    preview::Cache cache(fake.source());
    CHECK(settle(cache, 7) && settle(cache, 8));
    Screen screen;
    const auto api = screen_api(screen);
    preview::Photo photo;

    photo.update(api, cache, 7, 1000);
    CHECK(!photo.ready() && !photo.draw(api, 0, 0, 384, 192));
    photo.update(api, cache, 7, 1119);
    CHECK(!photo.ready() && !screen.uploads);
    photo.update(api, cache, 7, 1120);
    CHECK(photo.ready() && screen.uploads == 1 && photo.draw(api, 0, 0, 384, 192));
    photo.update(api, cache, 7, 1500);
    CHECK(screen.uploads == 1);

    photo.update(api, cache, 8, 1510);
    CHECK(!photo.ready() && !photo.draw(api, 0, 0, 384, 192));
    photo.update(api, cache, 7, 1520);
    photo.update(api, cache, 8, 1530);
    photo.update(api, cache, 8, 1649);
    CHECK(!photo.ready());
    photo.update(api, cache, 8, 1650);
    CHECK(photo.ready() && screen.uploads == 2 && screen.created == 1);

    photo.update(api, cache, 0, 1700);
    CHECK(!photo.ready());
    photo.update(api, cache, 13, 1710);
    std::this_thread::sleep_for(30ms);
    photo.update(api, cache, 13, 2000);
    CHECK(!photo.ready() && screen.uploads == 2);

    photo.release(api);
    screen.reject = true;
    photo.update(api, cache, 7, 3000);
    photo.update(api, cache, 7, 3200);
    photo.update(api, cache, 7, 3400);
    CHECK(!photo.ready() && screen.uploads == 3);
    photo.release(api);
    screen.reject = false;
    photo.update(api, cache, 7, 4000);
    photo.update(api, cache, 7, 4200);
    CHECK(photo.ready());

    photo.release(api);
    screen.full = true;
    photo.update(api, cache, 8, 5000);
    photo.update(api, cache, 8, 5200);
    CHECK(!photo.ready() && screen.uploads == 4);
    screen.full = false;
    photo.update(api, cache, 8, 5900);
    CHECK(!photo.ready());
    photo.update(api, cache, 8, 6200);
    CHECK(photo.ready() && screen.uploads == 5);
}

void test_game_store()
{
    const auto store = preview::find_store({});
    if (store.empty()) {
        std::puts("game store not found, skipping the real photo check");
        return;
    }
    std::printf("game store: %ls\n", store.c_str());
    auto source = preview::game_store({});
    std::string found;
    CHECK(source.open(found));
    const auto start = std::chrono::steady_clock::now();
    int decoded = 0;
    int pictured = 0;
    for (const auto& car : catalog::vehicles()) {
        const auto texture = preview::car_picture(car.hash);
        if (!texture)
            continue;
        ++pictured;
        preview::Frame frame;
        if (source.load(texture, frame) && frame.rgba.size() == preview::Frame::width * preview::Frame::height * 4)
            ++decoded;
        else
            std::printf("no photo for %.*s\n", static_cast<int>(car.model.size()), car.model.data());
    }
    const auto taken = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    std::printf("decoded %d of %d catalog photos in %lld ms\n", decoded, pictured,
                static_cast<long long>(taken.count()));
    source.close();
    CHECK(decoded == pictured);
}

}

int main()
{
    test_lookup();
    test_cache();
    test_missing_store();
    test_photo();
    test_game_store();
    std::puts("preview tests passed");
}
