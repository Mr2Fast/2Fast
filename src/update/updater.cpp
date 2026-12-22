#include "updater.hpp"
#include "install.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace veyron::update {

namespace {

template <std::size_t Size>
void copy_text(std::array<char, Size>& target, std::string_view text) noexcept
{
    const auto length = std::min(text.size(), Size - 1);
    std::memcpy(target.data(), text.data(), length);
    target[length] = 0;
}

std::string version_text(Version version)
{
    char buffer[24];
    const int length = format_version(version, buffer, sizeof(buffer));
    return length > 0 ? std::string(buffer, static_cast<std::size_t>(length)) : std::string{};
}

}

Updater::Updater(Environment environment, std::unique_ptr<Network> network) noexcept
    : environment(std::move(environment)), network(std::move(network))
{
}

Updater::~Updater()
{
    {
        std::lock_guard guard(lock);
        stopping = true;
    }
    wake.notify_all();
    if (network)
        network->stop();
    if (worker.joinable())
        worker.join();
}

void Updater::start() noexcept
{
    std::lock_guard guard(lock);
    if (started || stopping || !network)
        return;
    started = true;
    try {
        worker = std::thread([this] { run(); });
    } catch (...) {
        logs.push_back({true, "Veyron: could not start the update check"});
    }
}

Status Updater::status() const noexcept
{
    std::lock_guard guard(lock);
    return state;
}

void Updater::install() noexcept
{
    {
        std::lock_guard guard(lock);
        if (state.stage != Stage::available || requested)
            return;
        requested = true;
        cancelled = false;
    }
    wake.notify_all();
}

void Updater::cancel() noexcept
{
    std::lock_guard guard(lock);
    if (state.stage == Stage::downloading || requested)
        cancelled = true;
}

bool Updater::take_log(Log& entry) noexcept
{
    std::lock_guard guard(lock);
    if (logs.empty())
        return false;
    entry = std::move(logs.front());
    logs.pop_front();
    return true;
}

void Updater::publish(Stage stage, Problem problem, std::uint8_t progress) noexcept
{
    std::lock_guard guard(lock);
    state.stage = stage;
    state.problem = problem;
    state.progress = progress;
    ++state.serial;
}

void Updater::log(bool warning, std::string text) noexcept
{
    try {
        std::lock_guard guard(lock);
        if (logs.size() < 32)
            logs.push_back({warning, std::move(text)});
    } catch (...) {
    }
}

bool Updater::waiting_over(std::unique_lock<std::mutex>& guard, std::chrono::milliseconds delay)
{
    return !wake.wait_for(guard, delay, [this] { return stopping; });
}

void Updater::run() noexcept
{
    try {
        {
            std::unique_lock guard(lock);
            if (!waiting_over(guard, environment.delay))
                return;
        }
        check();
        while (true) {
            {
                std::unique_lock guard(lock);
                wake.wait(guard, [this] { return stopping || requested; });
                if (stopping)
                    return;
            }
            download();
        }
    } catch (...) {
        log(true, "Veyron: the updater stopped after an error");
    }
}

void Updater::check()
{
    publish(Stage::checking, Problem::none, 0);
    std::string body;
    std::string problem;
    if (network->get(environment.api, release_limit, body, problem) != Fetch::ok) {
        publish(Stage::current, Problem::none, 0);
        if (!problem.empty())
            log(true, "Veyron: update check failed, " + problem);
        return;
    }
    const auto release = parse_release(body);
    if (!release) {
        publish(Stage::current, Problem::none, 0);
        log(true, "Veyron: update check failed, the release information could not be read");
        return;
    }
    const auto* listing = release->find(manifest_name);
    if (!listing) {
        publish(Stage::current, Problem::none, 0);
        log(false, "Veyron: no update available (latest release " + version_text(release->version) +
                       " has no update.json)");
        return;
    }
    if (network->get(listing->url, manifest_limit, body, problem) != Fetch::ok) {
        publish(Stage::current, Problem::none, 0);
        if (!problem.empty())
            log(true, "Veyron: update check failed, " + problem);
        return;
    }
    const auto parsed = parse_manifest(body);
    if (!parsed) {
        publish(Stage::current, Problem::none, 0);
        log(true, "Veyron: update check failed, update.json could not be read");
        return;
    }

    const auto latest = version_text(parsed->version);
    switch (judge(*release, *parsed, environment.host)) {
    case Verdict::newer:
        break;
    case Verdict::current:
        publish(Stage::current, Problem::none, 0);
        log(false, "Veyron: up to date (" + version_text(environment.host.running) + ")");
        return;
    case Verdict::incompatible:
        publish(Stage::current, Problem::none, 0);
        log(false, "Veyron: " + latest + " needs another VISE or game build, not offered");
        return;
    case Verdict::mismatched:
    case Verdict::unsafe:
        publish(Stage::current, Problem::none, 0);
        log(true, "Veyron: update " + latest + " was ignored, its update.json does not match the release");
        return;
    }

    const auto notes = first_bullet(release->notes, 44);
    {
        std::lock_guard guard(lock);
        manifest = *parsed;
        asset_url = release->find(parsed->asset)->url;
        state.latest = parsed->version;
        copy_text(state.title, "Veyron " + latest);
        copy_text(state.version, latest);
        copy_text(state.current, "you have " + version_text(environment.host.running));
        copy_text(state.notes, notes);
    }
    publish(Stage::available, Problem::none, 0);
    log(false, "Veyron: update " + latest + " is available");
}

void Updater::download()
{
    Manifest wanted;
    std::string url;
    {
        std::lock_guard guard(lock);
        wanted = manifest;
        url = asset_url;
        if (cancelled) {
            requested = false;
            cancelled = false;
            state.problem = Problem::cancelled;
            ++state.serial;
            return;
        }
    }
    publish(Stage::downloading, Problem::none, 0);

    const auto version = version_text(wanted.version);
    const auto staging = environment.folder / L"update";
    std::error_code error;
    std::filesystem::create_directories(staging, error);
    auto part = staging;
    part /= L"Veyron-" + std::wstring(version.begin(), version.end()) + L".asi.part";

    std::uint8_t shown = 0;
    const Progress progress = [&](std::uint64_t received, std::uint64_t total) {
        bool keep_going = true;
        {
            std::lock_guard guard(lock);
            keep_going = !stopping && !cancelled;
        }
        const auto percent =
            static_cast<std::uint8_t>(total ? std::min<std::uint64_t>(99, received * 100 / total) : 0);
        if (keep_going && percent != shown) {
            shown = percent;
            publish(Stage::downloading, Problem::none, percent);
        }
        return keep_going;
    };

    std::string problem;
    const auto fetched = network->download(url, plugin_limit, part, progress, problem);
    bool stop_now = false;
    bool user_cancelled = false;
    {
        std::lock_guard guard(lock);
        stop_now = stopping;
        user_cancelled = cancelled;
        requested = false;
        cancelled = false;
    }
    if (fetched != Fetch::ok || stop_now || user_cancelled) {
        std::filesystem::remove(part, error);
        std::filesystem::remove(staging, error);
        if (stop_now)
            return;
        if (fetched == Fetch::cancelled || user_cancelled) {
            publish(Stage::available, Problem::cancelled, 0);
            log(false, "Veyron: update download cancelled");
        } else {
            publish(Stage::available, Problem::network, 0);
            log(true, "Veyron: update download failed, " + problem);
        }
        return;
    }

    switch (apply(part, wanted.sha256, environment.plugin, environment.folder / L"backup",
                  version_text(environment.host.running), problem)) {
    case Applied::ok:
        publish(Stage::installed, Problem::none, 100);
        log(false, "Veyron: installed " + version + ", restart the game to use it");
        return;
    case Applied::damaged:
        publish(Stage::available, Problem::damaged, 0);
        log(true, "Veyron: update " + version + " was not installed, " + problem);
        break;
    case Applied::failed:
        publish(Stage::available, Problem::blocked, 0);
        log(true, "Veyron: update " + version + " was not installed, " + problem);
        break;
    }
    std::filesystem::remove(staging, error);
}

}
