#include "PCH.h"
#include "Modules.h"
#include <Windows.h>
#if __has_include("SKSE/InputMap.h")
#include "SKSE/InputMap.h"
#else
// SKSE key numbering, used by FLICK header constants only.
namespace SKSE::InputMap {
    enum { kMacro_MouseButtonOffset = 256, kMacro_GamepadOffset = 266,
        kGamepadButtonOffset_DPAD_UP = 266, kGamepadButtonOffset_DPAD_DOWN,
        kGamepadButtonOffset_DPAD_LEFT, kGamepadButtonOffset_DPAD_RIGHT,
        kGamepadButtonOffset_START, kGamepadButtonOffset_BACK,
        kGamepadButtonOffset_LEFT_THUMB, kGamepadButtonOffset_RIGHT_THUMB,
        kGamepadButtonOffset_LEFT_SHOULDER, kGamepadButtonOffset_RIGHT_SHOULDER,
        kGamepadButtonOffset_A, kGamepadButtonOffset_B, kGamepadButtonOffset_X,
        kGamepadButtonOffset_Y, kGamepadButtonOffset_LT, kGamepadButtonOffset_RT };
}
#endif
#include "FUCK_Camera.h"

namespace Aether {
namespace {
struct Client final : FUCK::ICameraClient {
    bool owned = false;
    bool skipped = false;
    unsigned waits = 0;
    void OnCameraTakenOver() override { owned = false; skipped = true; }
};
Client client;
bool connected = false;
}
void InstallCamera() {
    connected = FUCK::Connect("AetherInventory");
    spdlog::info("Aether FLICK camera available={}", connected);
}
void EndCamera() {
    if (client.owned) FUCK::EndCameraSession(&client);
    client.owned = false;
    client.skipped = false;
    client.waits = 0;
}
void TickCamera(bool wanted, float interval) {
    if (!connected) return;
    if (!wanted || !Layout().centerCamera) { EndCamera(); return; }
    if (client.skipped) return;
    if (!client.owned) {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->Get3D() || !FUCK::IsCameraSubject(player)) {
            if (++client.waits > 240) { client.skipped = true; spdlog::warn("Aether: SPII camera unavailable"); }
            return;
        }
        if (player->IsOnMount() || player->AsActorState()->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) {
            client.skipped = true;
            return;
        }
        using F = FUCK::CameraSessionFlags;
        FUCK::CameraSessionOptions options;
        options.client = &client;
        options.context = "AetherInventory";
        options.base = FUCK::CameraBase::kThirdPerson;
        options.flags = F::kContinueView | F::kNoKeyboard | F::kFollowPose | F::kRunPhysics | F::kRunEffects;
        options.startFramed = true;
        options.framingRect = {Layout().cameraX, Layout().cameraY, Layout().zoom};
        if (!FUCK::BeginCameraSession(options)) { client.skipped = true; return; }
        client.owned = true;
        FUCK::SetCameraUpperBody(&client, false);
        FUCK::SetCameraBodyFraming(&client, true, options.framingRect);
        spdlog::info("Aether: centered camera acquired");
    }
    if (FUCK::IsCameraSessionActive(&client)) FUCK::UpdateCamera(&client, interval);
}
}
