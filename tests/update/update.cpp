#include "update/http.hpp"
#include "update/install.hpp"
#include "update/json.hpp"
#include "update/release.hpp"
#include "update/updater.hpp"

#include <windows.h>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

namespace {

using namespace veyron::update;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

const std::string release_url = "https://api.github.com/repos/itzdaimy/Veyron/releases/latest";
const std::string asset_url = "https://github.com/itzdaimy/Veyron/releases/download/v0.5.0/Veyron.asi";
const std::string manifest_url = "https://github.com/itzdaimy/Veyron/releases/download/v0.5.0/update.json";

void write_file(const fs::path& path, const std::string& bytes)
{
    std::ofstream(path, std::ios::binary | std::ios::trunc) << bytes;
}

std::string read_file(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::string hex(const Digest& digest)
{
    std::string text;
    char pair[3];
    for (const auto byte : digest) {
        std::snprintf(pair, sizeof(pair), "%02x", byte);
        text += pair;
    }
    return text;
}

std::string digest_of(const fs::path& scratch, const std::string& bytes)
{
    const auto file = scratch / "digest.bin";
    write_file(file, bytes);
    Digest digest{};
    CHECK(sha256_file(file, digest));
    fs::remove(file);
    return hex(digest);
}

std::string release_json(const std::string& tag, bool with_manifest)
{
    std::string json = R"({"tag_name":")" + tag + R"(","draft":false,"prerelease":false,)"
        R"("body":"### Added\r\n\r\n- Car lists show the game's own photo of the selected car in a card next to the menu.\r\n- Second",)"
        R"("assets":[{"name":"Veyron.asi","browser_download_url":")" + asset_url + R"("})";
    if (with_manifest)
        json += R"(,{"name":"update.json","browser_download_url":")" + manifest_url + R"("})";
    return json + "]}";
}

std::string manifest_json(const std::string& version, const std::string& sha, const std::string& abi = "1.10",
                          const std::string& build = "1.0.2.1")
{
    return R"({"version":")" + version + R"(","asset":"Veyron.asi","sha256":")" + sha + R"(","vise_abi":")" + abi +
           R"(","game_build":")" + build + R"("})";
}

void test_versions()
{
    CHECK(parse_version("v0.4.10") > parse_version("0.4.9"));
    CHECK(parse_version("0.5.0") == (Version{0, 5, 0}));
    CHECK(!parse_version("0.5.0-beta") && !parse_version("1.2") && !parse_version("65536.0.0"));
    CHECK(!parse_version("") && !parse_version("v") && !parse_version("1..2") && !parse_version("+1.2.3"));
    char buffer[24];
    CHECK(format_version({10, 0, 7}, buffer, sizeof(buffer)) == 6 && std::string(buffer) == "10.0.7");
}

void test_json()
{
    const auto value = parse_json(R"( {"a":[1,true,null,"x\"y\u00e9\ud83d\ude00"],"b":{"c":"d"}} )");
    CHECK(value && value->get("b") && value->get("b")->string("c") == "d");
    const auto* list = value->get("a");
    CHECK(list && list->items.size() == 4 && list->items[1].flag && list->items[2].is(Json::Kind::null));
    CHECK(list->items[3].text == "x\"y\xC3\xA9\xF0\x9F\x98\x80");
    CHECK(!parse_json(R"({"a":1} x)") && !parse_json(R"({"a":})") && !parse_json("\"\\ud83d\"") &&
          !parse_json("{\"a\":\"line\nbreak\"}"));
    CHECK(!parse_json(std::string(40, '[') + std::string(40, ']')));
    CHECK(parse_json(std::string(20, '[') + std::string(20, ']')));
}

void test_release()
{
    const auto release = parse_release(release_json("v0.5.0", true));
    CHECK(release && release->version == (Version{0, 5, 0}) && release->assets.size() == 2);
    CHECK(release->find("update.json") && release->find("update.json")->url == manifest_url);
    CHECK(!parse_release(R"({"tag_name":"v0.5.0","prerelease":true})"));
    CHECK(!parse_release(R"({"tag_name":"nightly"})") && !parse_release("[]"));

    const auto bullet = first_bullet(release->notes, 44);
    CHECK(bullet.size() <= 47 && bullet.starts_with("Car lists show the game's own photo of") && bullet.ends_with("\xE2\x80\xA6"));
    CHECK(first_bullet("- Short `Veyron.ini` [docs](https://x) **bold**\n- Next", 44) == "Short Veyron.ini docs bold");
    CHECK(first_bullet("no bullets here", 44).empty());

    const std::string sha(64, 'a');
    auto manifest = parse_manifest(manifest_json("0.5.0", sha));
    CHECK(manifest && manifest->abi_major == 1 && manifest->abi_minor == 10 && manifest->sha256[0] == 0xaa);
    CHECK(!parse_manifest(manifest_json("0.5.0", "abc")) && !parse_manifest(manifest_json("0.5.0", sha, "1")));
    CHECK(!parse_manifest(R"({"version":"0.5.0"})"));
    const auto packaged = parse_manifest("{\r\n    \"version\":  \"0.4.3\",\r\n    \"asset\":  \"Veyron.asi\",\r\n"
                                         "    \"sha256\":  \"" + sha + "\",\r\n    \"vise_abi\":  \"1.10\",\r\n"
                                         "    \"game_build\":  \"1.0.2.1\"\r\n}\n");
    CHECK(packaged && packaged->version == (Version{0, 4, 3}) && packaged->game_build == "1.0.2.1");

    const Host host{{0, 4, 3}, 1, 10, "1.0.2.1"};
    CHECK(judge(*release, *manifest, host) == Verdict::newer);
    CHECK(judge(*release, *manifest, {{0, 5, 0}, 1, 10, "1.0.2.1"}) == Verdict::current);
    CHECK(judge(*release, *manifest, {{0, 6, 0}, 1, 10, "1.0.2.1"}) == Verdict::current);
    CHECK(judge(*release, *manifest, {{0, 4, 3}, 1, 9, "1.0.2.1"}) == Verdict::incompatible);
    CHECK(judge(*release, *manifest, {{0, 4, 3}, 1, 11, "1.0.2.1"}) == Verdict::newer);
    CHECK(judge(*release, *manifest, {{0, 4, 3}, 2, 10, "1.0.2.1"}) == Verdict::incompatible);
    CHECK(judge(*release, *manifest, {{0, 4, 3}, 1, 10, "1.0.3.0"}) == Verdict::incompatible);
    auto other = *manifest;
    other.version = {0, 5, 1};
    CHECK(judge(*release, other, host) == Verdict::mismatched);
    other = *manifest;
    other.asset = "../vise_core.dll";
    CHECK(judge(*release, other, host) == Verdict::unsafe);
    other.asset = "Other.asi";
    CHECK(judge(*release, other, host) == Verdict::unsafe);
}

void test_urls()
{
    CHECK(allowed_url(release_url) && allowed_url(asset_url));
    CHECK(allowed_url("https://objects.githubusercontent.com/x?y=1") && allowed_url("https://GitHub.com/x"));
    CHECK(!allowed_url("http://github.com/x") && !allowed_url("https://evil.com/x"));
    CHECK(!allowed_url("https://github.com.evil.com/x") && !allowed_url("https://user@github.com/x"));
    CHECK(!allowed_url("https://github.com:444/x") && !allowed_url("ftp://github.com/x") && !allowed_url(""));
}

void test_install(const fs::path& scratch)
{
    const auto file = scratch / "abc.bin";
    write_file(file, "abc");
    Digest digest{};
    CHECK(sha256_file(file, digest) && hex(digest) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(!sha256_file(scratch / "missing.bin", digest));

    CHECK(plugin_source(L"C:\\vodka\\plugins\\.vise-hot\\Veyron.3.1234.asi") == L"C:\\vodka\\plugins\\Veyron.asi");
    CHECK(plugin_source(L"C:\\vodka\\plugins\\Veyron.asi") == L"C:\\vodka\\plugins\\Veyron.asi");
    CHECK(plugin_source(L"C:\\vodka\\plugins\\.vise-hot\\Veyron-test.7.99.asi") == L"C:\\vodka\\plugins\\Veyron-test.asi");

    const auto plugins = scratch / "plugins";
    fs::create_directories(plugins / "Veyron" / "update");
    const auto plugin = plugins / "Veyron.asi";
    const auto backups = plugins / "Veyron" / "backup";
    const auto download = plugins / "Veyron" / "update" / "Veyron-0.5.0.asi.part";

    write_file(plugin, "old plugin");
    write_file(download, "new plugin");
    std::string problem;
    Digest wrong{};
    CHECK(apply(download, wrong, plugin, backups, "0.4.3", problem) == Applied::damaged);
    CHECK(read_file(plugin) == "old plugin" && !fs::exists(download) && !problem.empty());

    fs::create_directories(backups);
    write_file(backups / "Veyron-0.4.1.asi", "older backup");
    write_file(download, "new plugin");
    const auto expected = parse_manifest(manifest_json("0.5.0", digest_of(scratch, "new plugin")))->sha256;
    CHECK(apply(download, expected, plugin, backups, "0.4.3", problem) == Applied::ok);
    CHECK(read_file(plugin) == "new plugin" && read_file(backups / "Veyron-0.4.3.asi") == "old plugin");
    CHECK(!fs::exists(backups / "Veyron-0.4.1.asi") && !fs::exists(plugins / "Veyron" / "update"));

    fs::create_directories(plugins / "Veyron" / "update");
    write_file(download, "new plugin");
    CHECK(apply(download, expected, plugins / "Missing.asi", backups, "0.4.3", problem) == Applied::failed);
    CHECK(read_file(plugin) == "new plugin" && !fs::exists(download));

    wchar_t system[MAX_PATH];
    CHECK(GetSystemDirectoryW(system, MAX_PATH));
    const auto loaded_folder = scratch / "loaded";
    fs::create_directories(loaded_folder / "Veyron" / "update");
    const auto loaded = loaded_folder / "Veyron.asi";
    CHECK(CopyFileW((fs::path(system) / L"version.dll").c_str(), loaded.c_str(), FALSE));
    const auto original_size = fs::file_size(loaded);
    const HMODULE module = LoadLibraryExW(loaded.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    CHECK(module);
    CHECK(!CopyFileW(file.c_str(), loaded.c_str(), FALSE));
    const auto staged = loaded_folder / "Veyron" / "update" / "Veyron-0.5.0.asi.part";
    write_file(staged, "new plugin");
    CHECK(apply(staged, expected, loaded, loaded_folder / "Veyron" / "backup", "0.4.3", problem) == Applied::ok);
    CHECK(read_file(loaded) == "new plugin");
    FreeLibrary(module);
    CHECK(fs::file_size(loaded_folder / "Veyron" / "backup" / "Veyron-0.4.3.asi") == original_size);
}

class FakeNetwork final : public Network {
public:
    std::map<std::string, std::string> pages;
    std::string asset;
    bool hold = false;

    Fetch get(const std::string& url, std::size_t limit, std::string& body, std::string& problem) override
    {
        const auto found = pages.find(url);
        if (found == pages.end()) {
            problem = "HTTP 404";
            return Fetch::failed;
        }
        if (found->second.size() > limit)
            return Fetch::too_large;
        body = found->second;
        return Fetch::ok;
    }

    Fetch download(const std::string& url, std::size_t, const fs::path& file, const Progress& progress,
                   std::string& problem) override
    {
        if (url != asset_url) {
            problem = "HTTP 404";
            return Fetch::failed;
        }
        std::ofstream out(file, std::ios::binary);
        const auto half = asset.size() / 2;
        out << asset.substr(0, half);
        out.flush();
        if (!progress(half, asset.size()))
            return Fetch::cancelled;
        {
            std::unique_lock guard(lock);
            started = true;
            changed.notify_all();
            changed.wait_for(guard, 3s, [this] { return !hold || stopped; });
            if (stopped)
                return Fetch::cancelled;
        }
        if (!progress(half + 1, asset.size()))
            return Fetch::cancelled;
        out << asset.substr(half);
        return progress(asset.size(), asset.size()) ? Fetch::ok : Fetch::cancelled;
    }

    void stop() noexcept override
    {
        std::lock_guard guard(lock);
        stopped = true;
        changed.notify_all();
    }

    void release()
    {
        std::lock_guard guard(lock);
        hold = false;
        changed.notify_all();
    }

    bool wait_started()
    {
        std::unique_lock guard(lock);
        return changed.wait_for(guard, 3s, [this] { return started; });
    }

private:
    std::mutex lock;
    std::condition_variable changed;
    bool started = false;
    bool stopped = false;
};

template <typename Ready>
Status wait_for(const Updater& updater, Ready ready)
{
    for (int i = 0; i < 600; ++i) {
        const auto status = updater.status();
        if (ready(status))
            return status;
        std::this_thread::sleep_for(5ms);
    }
    return updater.status();
}

struct Setup {
    fs::path plugins;
    FakeNetwork* network = nullptr;
    std::unique_ptr<Updater> updater;
};

Setup make_updater(const fs::path& folder, const std::string& tag, const std::string& manifest, bool hold = false)
{
    Setup setup;
    setup.plugins = folder / "plugins";
    fs::create_directories(setup.plugins);
    write_file(setup.plugins / "Veyron.asi", "old plugin");
    auto network = std::make_unique<FakeNetwork>();
    network->pages[release_url] = release_json(tag, !manifest.empty());
    if (!manifest.empty())
        network->pages[manifest_url] = manifest;
    network->asset = "new plugin";
    network->hold = hold;
    setup.network = network.get();
    Environment environment;
    environment.host = {{0, 4, 3}, 1, 10, "1.0.2.1"};
    environment.plugin = setup.plugins / "Veyron.asi";
    environment.folder = setup.plugins / "Veyron";
    environment.delay = 0ms;
    setup.updater = std::make_unique<Updater>(std::move(environment), std::move(network));
    return setup;
}

bool settled(const Status& status)
{
    return status.stage != Stage::off && status.stage != Stage::checking;
}

void test_updater(const fs::path& scratch)
{
    const auto good = digest_of(scratch, "new plugin");

    auto setup = make_updater(scratch / "flow", "v0.5.0", manifest_json("0.5.0", good));
    CHECK(setup.updater->status().stage == Stage::off);
    setup.updater->start();
    setup.updater->start();
    auto status = wait_for(*setup.updater, settled);
    CHECK(status.stage == Stage::available && status.latest == (Version{0, 5, 0}));
    CHECK(std::string(status.title.data()) == "Veyron 0.5.0" && std::string(status.version.data()) == "0.5.0");
    CHECK(std::string(status.current.data()) == "you have 0.4.3");
    CHECK(std::string(status.notes.data()).starts_with("Car lists show"));
    Log entry;
    CHECK(setup.updater->take_log(entry) && !entry.warning && entry.text == "Veyron: update 0.5.0 is available");
    CHECK(!setup.updater->take_log(entry));

    setup.updater->install();
    status = wait_for(*setup.updater, [](const Status& s) { return s.stage == Stage::installed; });
    CHECK(status.stage == Stage::installed && status.progress == 100);
    CHECK(read_file(setup.plugins / "Veyron.asi") == "new plugin");
    CHECK(read_file(setup.plugins / "Veyron" / "backup" / "Veyron-0.4.3.asi") == "old plugin");
    CHECK(!fs::exists(setup.plugins / "Veyron" / "update"));
    CHECK(setup.updater->take_log(entry) && entry.text.find("installed 0.5.0") != std::string::npos);
    setup.updater->install();
    CHECK(setup.updater->status().stage == Stage::installed);

    auto damaged = make_updater(scratch / "damaged", "v0.5.0", manifest_json("0.5.0", std::string(64, 'b')));
    damaged.updater->start();
    CHECK(wait_for(*damaged.updater, settled).stage == Stage::available);
    damaged.updater->install();
    status = wait_for(*damaged.updater, [](const Status& s) { return s.problem != Problem::none; });
    CHECK(status.stage == Stage::available && status.problem == Problem::damaged);
    CHECK(read_file(damaged.plugins / "Veyron.asi") == "old plugin");

    auto held = make_updater(scratch / "cancel", "v0.5.0", manifest_json("0.5.0", good), true);
    held.updater->start();
    CHECK(wait_for(*held.updater, settled).stage == Stage::available);
    held.updater->install();
    CHECK(held.network->wait_started());
    CHECK(held.updater->status().stage == Stage::downloading && held.updater->status().progress == 50);
    held.updater->cancel();
    held.network->release();
    status = wait_for(*held.updater, [](const Status& s) { return s.stage != Stage::downloading; });
    CHECK(status.stage == Stage::available && status.problem == Problem::cancelled);
    CHECK(read_file(held.plugins / "Veyron.asi") == "old plugin" && !fs::exists(held.plugins / "Veyron" / "update"));

    auto quitting = make_updater(scratch / "quit", "v0.5.0", manifest_json("0.5.0", good), true);
    quitting.updater->start();
    CHECK(wait_for(*quitting.updater, settled).stage == Stage::available);
    quitting.updater->install();
    CHECK(quitting.network->wait_started());
    quitting.updater.reset();
    CHECK(read_file(quitting.plugins / "Veyron.asi") == "old plugin");
    CHECK(!fs::exists(quitting.plugins / "Veyron" / "update" / "Veyron-0.5.0.asi.part"));

    const auto quiet = [&](const char* name, const std::string& tag, const std::string& manifest, bool warning) {
        auto other = make_updater(scratch / name, tag, manifest);
        other.updater->start();
        CHECK(wait_for(*other.updater, settled).stage == Stage::current);
        Log line;
        CHECK(other.updater->take_log(line) && line.warning == warning);
    };
    quiet("none", "v0.4.3", "", false);
    quiet("same", "v0.4.3", manifest_json("0.4.3", good), false);
    quiet("abi", "v0.5.0", manifest_json("0.5.0", good, "1.11"), false);
    quiet("game", "v0.5.0", manifest_json("0.5.0", good, "1.10", "1.0.3.0"), false);
    quiet("mismatch", "v0.5.0", manifest_json("0.5.1", good), true);
    quiet("broken", "v0.5.0", "{", true);

    auto offline = make_updater(scratch / "offline", "v0.5.0", manifest_json("0.5.0", good));
    offline.network->pages.clear();
    offline.updater->start();
    CHECK(wait_for(*offline.updater, settled).stage == Stage::current);
    CHECK(offline.updater->take_log(entry) && entry.warning && entry.text.find("HTTP 404") != std::string::npos);

    auto idle = make_updater(scratch / "idle", "v0.5.0", manifest_json("0.5.0", good));
    idle.updater.reset();
}

}

int main()
{
    const auto scratch = fs::temp_directory_path() / ("Veyron-update-" + std::to_string(GetCurrentProcessId()));
    fs::remove_all(scratch);
    fs::create_directories(scratch);
    test_versions();
    test_json();
    test_release();
    test_urls();
    test_install(scratch);
    test_updater(scratch);
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
    std::puts("update tests passed");
}
