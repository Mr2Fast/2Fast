#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace veyron::update {

enum class Fetch : std::uint8_t { ok, failed, cancelled, too_large };

using Progress = std::function<bool(std::uint64_t received, std::uint64_t total)>;

class Network {
public:
    virtual ~Network() = default;
    virtual Fetch get(const std::string& url, std::size_t limit, std::string& body, std::string& problem) = 0;
    virtual Fetch download(const std::string& url, std::size_t limit, const std::filesystem::path& file,
                           const Progress& progress, std::string& problem) = 0;
    virtual void stop() noexcept = 0;
};

bool allowed_url(std::string_view url) noexcept;
std::unique_ptr<Network> web_network(std::string user_agent);

}
