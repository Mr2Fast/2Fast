#include "http.hpp"

#include <windows.h>
#include <winhttp.h>

#include <atomic>
#include <fstream>
#include <mutex>
#include <vector>

namespace veyron::update {

namespace {

constexpr std::string_view trusted_hosts[] = {
    "github.com", "api.github.com", "objects.githubusercontent.com", "release-assets.githubusercontent.com"
};
constexpr int redirect_limit = 5;
constexpr int timeout_ms = 10000;

std::wstring widen(std::string_view text)
{
    std::wstring wide;
    wide.reserve(text.size());
    for (const char c : text)
        wide += static_cast<wchar_t>(static_cast<unsigned char>(c));
    return wide;
}

std::string narrow(std::wstring_view text)
{
    std::string ascii;
    ascii.reserve(text.size());
    for (const wchar_t c : text) {
        if (c > 0x7E || c < 0x20)
            return {};
        ascii += static_cast<char>(c);
    }
    return ascii;
}

bool same_host(std::string_view host, std::string_view trusted) noexcept
{
    if (host.size() != trusted.size())
        return false;
    for (std::size_t i = 0; i < host.size(); ++i) {
        char c = host[i];
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
        if (c != trusted[i])
            return false;
    }
    return true;
}

class WebNetwork final : public Network {
public:
    explicit WebNetwork(const std::string& agent)
    {
        const auto name = widen(agent);
        session = WinHttpOpen(name.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                              WINHTTP_NO_PROXY_BYPASS, 0);
        if (!session)
            session = WinHttpOpen(name.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                                  WINHTTP_NO_PROXY_BYPASS, 0);
        if (session)
            WinHttpSetTimeouts(session, timeout_ms, timeout_ms, timeout_ms, timeout_ms);
    }

    ~WebNetwork() override
    {
        stop();
        if (session)
            WinHttpCloseHandle(session);
    }

    Fetch get(const std::string& url, std::size_t limit, std::string& body, std::string& problem) override
    {
        body.clear();
        return fetch(url, limit, [&](const char* data, std::size_t size) {
            body.append(data, size);
            return true;
        }, nullptr, problem);
    }

    Fetch download(const std::string& url, std::size_t limit, const std::filesystem::path& file,
                   const Progress& progress, std::string& problem) override
    {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        if (!out) {
            problem = "could not create the download file";
            return Fetch::failed;
        }
        const auto result = fetch(url, limit, [&](const char* data, std::size_t size) {
            out.write(data, static_cast<std::streamsize>(size));
            return static_cast<bool>(out);
        }, &progress, problem);
        out.close();
        if (result == Fetch::ok && !out) {
            problem = "could not write the download file";
            return Fetch::failed;
        }
        return result;
    }

    void stop() noexcept override
    {
        stopped = true;
        std::lock_guard guard(lock);
        if (request) {
            WinHttpCloseHandle(request);
            request = nullptr;
        }
    }

private:
    using Sink = std::function<bool(const char*, std::size_t)>;

    struct Target {
        std::wstring host;
        std::wstring path;
        INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
        bool api = false;
    };

    static bool crack(const std::string& url, Target& target)
    {
        if (!allowed_url(url))
            return false;
        const auto wide = widen(url);
        URL_COMPONENTS parts{};
        parts.dwStructSize = sizeof(parts);
        parts.dwHostNameLength = static_cast<DWORD>(-1);
        parts.dwUrlPathLength = static_cast<DWORD>(-1);
        parts.dwExtraInfoLength = static_cast<DWORD>(-1);
        if (!WinHttpCrackUrl(wide.c_str(), static_cast<DWORD>(wide.size()), 0, &parts) ||
            parts.nScheme != INTERNET_SCHEME_HTTPS)
            return false;
        target.host.assign(parts.lpszHostName, parts.dwHostNameLength);
        target.path.assign(parts.lpszUrlPath, parts.dwUrlPathLength);
        if (parts.lpszExtraInfo)
            target.path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
        if (target.path.empty())
            target.path = L"/";
        target.port = parts.nPort;
        target.api = target.host == L"api.github.com";
        return true;
    }

    bool track(HINTERNET handle) noexcept
    {
        std::lock_guard guard(lock);
        if (stopped) {
            WinHttpCloseHandle(handle);
            return false;
        }
        request = handle;
        return true;
    }

    void release(HINTERNET handle) noexcept
    {
        std::lock_guard guard(lock);
        if (request == handle) {
            WinHttpCloseHandle(handle);
            request = nullptr;
        }
    }

    static DWORD number_header(HINTERNET handle, DWORD query) noexcept
    {
        DWORD value = 0;
        DWORD size = sizeof(value);
        if (!WinHttpQueryHeaders(handle, query | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &value,
                                 &size, WINHTTP_NO_HEADER_INDEX))
            return 0;
        return value;
    }

    static std::string location(HINTERNET handle)
    {
        DWORD size = 0;
        WinHttpQueryHeaders(handle, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER,
                            &size, WINHTTP_NO_HEADER_INDEX);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || !size || size > 8192)
            return {};
        std::wstring value(size / sizeof(wchar_t), L'\0');
        if (!WinHttpQueryHeaders(handle, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, value.data(), &size,
                                 WINHTTP_NO_HEADER_INDEX))
            return {};
        value.resize(size / sizeof(wchar_t));
        return narrow(value);
    }

    Fetch fail(std::string& problem, std::string text) const
    {
        if (stopped)
            return Fetch::cancelled;
        problem = std::move(text);
        return Fetch::failed;
    }

    Fetch fetch(std::string url, std::size_t limit, const Sink& sink, const Progress* progress, std::string& problem)
    {
        if (!session)
            return fail(problem, "could not start WinHTTP");
        for (int hop = 0; hop <= redirect_limit; ++hop) {
            if (stopped)
                return Fetch::cancelled;
            Target target;
            if (!crack(url, target))
                return fail(problem, "refused to connect to " + url);

            const HINTERNET connection = WinHttpConnect(session, target.host.c_str(), target.port, 0);
            if (!connection)
                return fail(problem, "could not reach " + narrow(target.host));
            const HINTERNET handle = WinHttpOpenRequest(connection, L"GET", target.path.c_str(), nullptr,
                                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                        WINHTTP_FLAG_SECURE);
            if (!handle) {
                WinHttpCloseHandle(connection);
                return fail(problem, "could not open a request");
            }
            DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
            WinHttpSetOption(handle, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
            if (!track(handle)) {
                WinHttpCloseHandle(connection);
                return Fetch::cancelled;
            }

            const wchar_t* headers = target.api
                ? L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n"
                : L"Accept: application/octet-stream\r\n";
            Fetch result = Fetch::ok;
            std::string next;
            if (!WinHttpSendRequest(handle, headers, static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
                !WinHttpReceiveResponse(handle, nullptr)) {
                result = fail(problem, "no response from " + narrow(target.host));
            } else {
                const DWORD status = number_header(handle, WINHTTP_QUERY_STATUS_CODE);
                if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
                    next = location(handle);
                    if (next.empty())
                        result = fail(problem, "bad redirect from " + narrow(target.host));
                } else if (status != 200) {
                    result = fail(problem, "HTTP " + std::to_string(status) + " from " + narrow(target.host));
                } else {
                    result = read(handle, limit, sink, progress, problem);
                }
            }
            release(handle);
            WinHttpCloseHandle(connection);
            if (result != Fetch::ok || next.empty())
                return result;
            url = std::move(next);
        }
        return fail(problem, "too many redirects");
    }

    Fetch read(HINTERNET handle, std::size_t limit, const Sink& sink, const Progress* progress, std::string& problem)
    {
        const std::uint64_t total = number_header(handle, WINHTTP_QUERY_CONTENT_LENGTH);
        if (total > limit) {
            problem = "the file is too large";
            return Fetch::too_large;
        }
        std::vector<char> buffer(64 * 1024);
        std::uint64_t received = 0;
        while (true) {
            if (stopped)
                return Fetch::cancelled;
            DWORD got = 0;
            if (!WinHttpReadData(handle, buffer.data(), static_cast<DWORD>(buffer.size()), &got))
                return fail(problem, "the download was interrupted");
            if (!got)
                break;
            received += got;
            if (received > limit) {
                problem = "the file is too large";
                return Fetch::too_large;
            }
            if (!sink(buffer.data(), got))
                return fail(problem, "could not store the download");
            if (progress && *progress && !(*progress)(received, total))
                return Fetch::cancelled;
        }
        if (total && received != total)
            return fail(problem, "the download ended early");
        return Fetch::ok;
    }

    HINTERNET session = nullptr;
    std::mutex lock;
    HINTERNET request = nullptr;
    std::atomic<bool> stopped{false};
};

}

bool allowed_url(std::string_view url) noexcept
{
    constexpr std::string_view scheme = "https://";
    if (url.size() > 2048 || url.substr(0, scheme.size()) != scheme)
        return false;
    auto rest = url.substr(scheme.size());
    const auto end = rest.find_first_of("/?#");
    const auto authority = rest.substr(0, end);
    if (authority.empty() || authority.find_first_of("@:\\ ") != std::string_view::npos)
        return false;
    for (const auto trusted : trusted_hosts) {
        if (same_host(authority, trusted))
            return true;
    }
    return false;
}

std::unique_ptr<Network> web_network(std::string user_agent)
{
    return std::make_unique<WebNetwork>(user_agent);
}

}
