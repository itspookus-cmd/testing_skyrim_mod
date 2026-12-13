#include "PCH.h"

// Initial diagnostic plugin; no menu hooks or inventory writes yet.
SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);
    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            RE::ConsoleLog::GetSingleton()->Print("Aether Inventory: SKSE foundation loaded (UI not implemented)");
        }
    });
    return true;
}
