#include "PCH.h"
#include "Modules.h"
#include <spdlog/sinks/basic_file_sink.h>

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);
    if (auto path = SKSE::log::log_directory()) {
        *path /= "AetherInventory.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        spdlog::set_default_logger(std::make_shared<spdlog::logger>("Aether", sink));
        spdlog::flush_on(spdlog::level::info);
    }
    spdlog::info("Aether diagnostic loaded; Skyrim runtime {}", REL::Module::get().version().string("."));
    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
        spdlog::info("SKSE message {}", message->type);
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            Aether::InstallObserver();
            if (auto* console = RE::ConsoleLog::GetSingleton()) {
                console->Print("Aether Inventory: diagnostic loaded");
            }
        }
    });
    return true;
}
