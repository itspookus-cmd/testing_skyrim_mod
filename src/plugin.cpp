#include "PCH.h"

namespace {
class InventoryObserver final : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event,
        RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
    {
        if (event && event->menuName == RE::InventoryMenu::MENU_NAME && event->opening) {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* console = RE::ConsoleLog::GetSingleton();
            if (player && console) {
                auto* right = player->GetEquippedObject(false);
                auto* left = player->GetEquippedObject(true);
                console->Print("Aether: inventory opened | right=%08X left=%08X",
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
    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            if (auto* ui = RE::UI::GetSingleton()) {
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&observer);
            }
            if (auto* console = RE::ConsoleLog::GetSingleton()) {
                console->Print("Aether Inventory: diagnostic loaded");
            }
        }
    });
    return true;
}
