#pragma once

#include "http.hpp"
#include "release.hpp"
#include "status.hpp"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace veyron::update {

inline constexpr std::string_view latest_release_url = "https://api.github.com/repos/itzdaimy/Veyron/releases/latest";

struct Environment {
    Host host;
    std::filesystem::path plugin;
    std::filesystem::path folder;
    std::string api{latest_release_url};
    std::chrono::milliseconds delay{5000};
};

struct Log {
    bool warning = false;
    std::string text;
};

class Updater {
public:
    static constexpr std::size_t release_limit = 1024 * 1024;
    static constexpr std::size_t manifest_limit = 64 * 1024;
    static constexpr std::size_t plugin_limit = 8 * 1024 * 1024;

    Updater(Environment environment, std::unique_ptr<Network> network) noexcept;
    Updater(const Updater&) = delete;
    Updater& operator=(const Updater&) = delete;
    ~Updater();

    void start() noexcept;
    Status status() const noexcept;
    void install() noexcept;
    void cancel() noexcept;
    bool take_log(Log& entry) noexcept;

private:
    void run() noexcept;
    void check();
    void download();
    void publish(Stage stage, Problem problem, std::uint8_t progress) noexcept;
    void log(bool warning, std::string text) noexcept;
    bool waiting_over(std::unique_lock<std::mutex>& guard, std::chrono::milliseconds delay);

    Environment environment;
    std::unique_ptr<Network> network;
    mutable std::mutex lock;
    std::condition_variable wake;
    Status state;
    std::deque<Log> logs;
    Manifest manifest;
    std::string asset_url;
    bool started = false;
    bool stopping = false;
    bool requested = false;
    bool cancelled = false;
    std::thread worker;
};

}
