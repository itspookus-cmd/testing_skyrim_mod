#include "PCH.h"
#include "Modules.h"
#include <Windows.h>
#include "FlickCompat.h"
#include "FUCK_ModelRender.h"
#include "ModelDB.h"
#include <mutex>
#include <filesystem>
#include <map>
#include <atomic>
#include <cstdio>

namespace Aether {
namespace {
struct Tile { std::string path; float x, y, side; };
std::mutex mutex;
std::vector<Tile> tiles;
std::map<std::string, int> jobs;
std::atomic_bool visible{false};
bool available = false;
void Finished(const char* path, bool success, void*) {
    std::lock_guard lock(mutex);
    jobs[path] = success ? 2 : -1;
    spdlog::info("Aether artwork {}: {}", success, path);
}
class ArtworkWindow final : public FUCK::IWindow {
    std::map<std::string, FUCK::Image> images;
public:
    const char* Id() const override { return "AetherArtwork"; }
    const char* Title() const override { return "Aether Artwork"; }
    bool IsOpen() const override { return visible.load(); }
    void SetOpen(bool open) override { if (!open) visible.store(false); }
    FUCK::WindowFlags GetFlags() const override {
        using F = FUCK::WindowFlags;
        return F::kNoDecoration | F::kNoBackground | F::kNoResize | F::kNoMove | F::kPassInputToGame | F::kCustomPosition;
    }
    ImVec2 GetDefaultPos() const override { return {0,0}; }
    ImVec2 GetDefaultSize() const override { return FUCK::GetDisplaySize(); }
    void Draw() override {
        if (!visible.load()) return;
        std::lock_guard lock(mutex);
        for (const auto& tile : tiles) {
            auto job = jobs.find(tile.path);
            if (job == jobs.end() || job->second != 2) continue;
            auto it = images.find(tile.path);
            if (it == images.end()) {
                FUCK::ImageRequest req;
                req.path = tile.path.c_str();
                it = images.emplace(tile.path, FUCK::Image::Request(req)).first;
            }
            if (!it->second.IsReady()) continue;
            auto a = FUCK::TranslateScaleformToScreen(tile.x + tile.side * .05f, tile.y + tile.side * .05f);
            auto b = FUCK::TranslateScaleformToScreen(tile.x + tile.side * .95f, tile.y + tile.side * .95f);
            FUCK::AddImage(it->second.GetID(), a, b);
        }
    }
};
ArtworkWindow window;
}
void InstallArtwork() {
    available = FUCK::GetInterface() != nullptr;
    if (available) FUCK::RegisterWindow(&window);
}
void SetArtworkVisible(bool show) { visible.store(show && available); }
void ClearArtwork() { std::lock_guard lock(mutex); tiles.clear(); }
void QueueArtwork(RE::TESForm* item, double x, double y, double side) {
    if (!available || !item) return;
    const char* model = nullptr;
    if (auto* weapon = item->As<RE::TESObjectWEAP>()) model = weapon->GetModel();
    else if (auto* armor = item->As<RE::TESObjectARMO>()) {
        // Armour keeps one ground model per sex; prefer the player's, fall back to the other.
        using Sexes = RE::TESBipedModelForm::Sexes;
        const auto* base = RE::PlayerCharacter::GetSingleton()->GetActorBase();
        const int sex = base && base->GetSex() == RE::SEXES::kFemale ? Sexes::kFemale : Sexes::kMale;
        model = armor->worldModels[sex].GetModel();
        if (!model || !*model) model = armor->worldModels[1 - sex].GetModel();
    }
    if (!model || !*model) return;
    // Key the cache by plugin + local ID: full form IDs change when the load order does.
    const auto* file = item->GetFile(0);
    std::string plugin = file ? std::string(file->GetFilename()) : std::string("Dynamic");
    for (auto& ch : plugin) if (ch == '.' || ch == ' ') ch = '_';
    char local[16];
    std::snprintf(local, sizeof(local), "%06X", file ? item->GetLocalFormID() : item->GetFormID());
    const auto path = std::string("Data/SKSE/Plugins/AetherInventory/Icons/v1_") + plugin + "_" + local + ".png";
    {
        std::lock_guard lock(mutex);
        tiles.push_back({path, static_cast<float>(x), static_cast<float>(y), static_cast<float>(side)});
        if (jobs.contains(path)) return;
        std::error_code ec;
        if (std::filesystem::exists(path, ec)) { jobs[path] = 2; return; }
        jobs[path] = 1;
    }
    RE::NiPointer<RE::NiNode> node;
    ModelDB::Demand(model, node);
    if (!node) { Finished(path.c_str(), false, nullptr); return; }
    FUCK::ModelRenderRequest req;
    req.model = node.get();
    req.path = path.c_str();
    req.pixels = 300;
    req.yaw = 35;
    req.pitch = 15;
    req.margin = 1.12f;
    req.transparent = true;
    req.supersample = 2;
    req.callback = Finished;
    if (!FUCK::RenderModel(req)) Finished(path.c_str(), false, nullptr);
}
}
