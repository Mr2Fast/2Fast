#pragma once

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace veyron::preview {

struct Frame {
    static constexpr unsigned width = 512;
    static constexpr unsigned height = 256;

    std::uint64_t key = 0;
    std::vector<std::uint8_t> rgba;
};

struct Source {
    std::function<bool(std::string& found)> open;
    std::function<bool(std::uint64_t key, Frame& frame)> load;
    std::function<void()> close;
};

struct Report {
    bool problem = false;
    std::string text;
};

class Cache {
public:
    static constexpr std::size_t capacity = 20;

    explicit Cache(Source source) noexcept;
    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;
    ~Cache();

    std::shared_ptr<const Frame> get(std::uint64_t key) noexcept;
    bool unavailable() const noexcept;
    bool take_report(Report& report) noexcept;

private:
    void run() noexcept;
    void fail(std::string reason) noexcept;

    Source source;
    mutable std::mutex lock;
    std::condition_variable wake;
    std::list<std::shared_ptr<const Frame>> entries;
    std::uint64_t pending = 0;
    bool stopping = false;
    bool failed = false;
    bool opened = false;
    bool reported = false;
    Report report;
    std::thread worker;
};

}
