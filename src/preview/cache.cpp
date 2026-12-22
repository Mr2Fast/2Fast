#include "cache.hpp"

#include <utility>

namespace veyron::preview {

Cache::Cache(Source source) noexcept : source(std::move(source)) {}

Cache::~Cache()
{
    {
        std::lock_guard guard(lock);
        stopping = true;
    }
    wake.notify_one();
    if (worker.joinable())
        worker.join();
    if (opened && source.close)
        source.close();
}

std::shared_ptr<const Frame> Cache::get(std::uint64_t key) noexcept
{
    if (!key)
        return {};
    std::lock_guard guard(lock);
    if (stopping || failed)
        return {};
    for (auto entry = entries.begin(); entry != entries.end(); ++entry) {
        if ((*entry)->key != key)
            continue;
        pending = 0;
        entries.splice(entries.begin(), entries, entry);
        return entries.front()->rgba.empty() ? nullptr : entries.front();
    }
    if (!worker.joinable()) {
        if (!source.open || !source.load) {
            failed = true;
            report = {true, "Veyron: vehicle photos are off, no picture source"};
            return {};
        }
        try {
            worker = std::thread([this] { run(); });
        } catch (...) {
            failed = true;
            report = {true, "Veyron: vehicle photos are off, could not start the picture worker"};
            return {};
        }
    }
    if (pending != key) {
        pending = key;
        wake.notify_one();
    }
    return {};
}

bool Cache::unavailable() const noexcept
{
    std::lock_guard guard(lock);
    return failed;
}

bool Cache::take_report(Report& taken) noexcept
{
    std::lock_guard guard(lock);
    if (reported || report.text.empty())
        return false;
    reported = true;
    try {
        taken = report;
    } catch (...) {
        return false;
    }
    return true;
}

void Cache::fail(std::string reason) noexcept
{
    std::lock_guard guard(lock);
    failed = true;
    report = {true, std::move(reason)};
}

void Cache::run() noexcept
{
    try {
        std::string found;
        if (!source.open(found)) {
            fail("Veyron: vehicle photos are off, " + found);
            return;
        }
        {
            std::lock_guard guard(lock);
            opened = true;
            report = {false, "Veyron: vehicle photos from " + found};
        }
        std::unique_lock guard(lock);
        while (!stopping) {
            wake.wait(guard, [this] { return stopping || pending != 0; });
            if (stopping)
                break;
            const auto job = pending;
            guard.unlock();
            auto frame = std::make_shared<Frame>();
            frame->key = job;
            try {
                if (!source.load(job, *frame))
                    frame->rgba.clear();
            } catch (...) {
                frame->rgba.clear();
            }
            guard.lock();
            if (pending == job)
                pending = 0;
            entries.push_front(std::move(frame));
            if (entries.size() > capacity)
                entries.pop_back();
        }
    } catch (...) {
        fail("Veyron: vehicle photos are off, the picture worker stopped");
    }
}

}
