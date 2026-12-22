#include "update/updater.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <thread>

int main(int argc, char** argv)
{
    using namespace veyron::update;
    const auto running = parse_version(argc > 1 ? argv[1] : "0.4.3");
    if (!running) {
        std::puts("usage: update_live [running version]");
        return 2;
    }
    const auto folder = std::filesystem::temp_directory_path() / "Veyron-update-live";
    Environment environment;
    environment.host = {*running, 1, 10, "1.0.2.1"};
    environment.plugin = folder / "Veyron.asi";
    environment.folder = folder / "Veyron";
    environment.delay = std::chrono::milliseconds(0);
    Updater updater(std::move(environment), web_network("Veyron/live-check"));
    updater.start();
    Status status;
    for (int i = 0; i < 300; ++i) {
        status = updater.status();
        if (status.stage != Stage::off && status.stage != Stage::checking)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    Log entry;
    while (updater.take_log(entry))
        std::printf("%s %s\n", entry.warning ? "WARN" : "INFO", entry.text.c_str());
    std::printf("stage %d, latest %s, notes \"%s\"\n", static_cast<int>(status.stage), status.version.data(),
                status.notes.data());
    return status.stage == Stage::current || status.stage == Stage::available ? 0 : 1;
}
