#include "PCH.h"
#include <spdlog/sinks/basic_file_sink.h>

namespace {
class InventoryObserver final : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event,
        RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
    {
        if (event) { spdlog::info("Menu {} opening={}", event->menuName.c_str(), event->opening); }
        if (event && event->menuName == RE::InventoryMenu::MENU_NAME && event->opening) {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* console = RE::ConsoleLog::GetSingleton();
            if (player) {
                auto* right = player->GetEquippedObject(false);
                auto* left = player->GetEquippedObject(true);
                spdlog::info("Inventory opened: right={:08X} left={:08X}", right ? right->GetFormID() : 0u, left ? left->GetFormID() : 0u);
                if (console) console->Print("Aether: inventory opened | right=%08X left=%08X",
                    right ? right->GetFormID() : 0u, left ? left->GetFormID() : 0u);
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
InventoryObserver observer;
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);
    if (auto path = SKSE::log::log_directory()) {
        *path /= "AetherInventory.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        spdlog::set_default_logger(std::make_shared<spdlog::logger>("Aether", sink));
        spdlog::flush_on(spdlog::level::info);
    }
    spdlog::info("Aether diagnostic loaded");
    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
        spdlog::info("SKSE message {}", message->type);
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            if (auto* ui = RE::UI::GetSingleton()) {
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&observer);
                spdlog::info("Menu event sink registered");
            }
            if (auto* console = RE::ConsoleLog::GetSingleton()) {
                console->Print("Aether Inventory: diagnostic loaded");
            }
        }
    });
    return true;
}
