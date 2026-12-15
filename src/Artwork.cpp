#include "PCH.h"
#include "Modules.h"
#include <Windows.h>
#include "FlickCompat.h"
#include "FUCK_ModelRender.h"
#include "ModelDB.h"
#include <cstdio>
#include <filesystem>
#include <map>
#include <mutex>

// Item artwork: each equipped model is rendered once by FLICK to a transparent PNG and
// cached on disk. The character screen (Screen.cpp) loads and draws the PNGs.
namespace Aether {
namespace {
enum Job : int { kFailed = -1, kRendering = 1, kReady = 2 };
std::mutex mutex;
std::map<std::string, int> jobs;

void Finished(const char* path, bool success, void*)
{
    std::lock_guard lock(mutex);
    jobs[path] = success ? kReady : kFailed;
    spdlog::info("Aether artwork {}: {}", success, path);
}

const char* ModelPath(RE::TESForm* item)
{
    if (auto* armor = item->As<RE::TESObjectARMO>()) {
        // Armour keeps one ground model per sex; prefer the player's, fall back to the other.
        using Sexes = RE::TESBipedModelForm::Sexes;
        const auto* base = RE::PlayerCharacter::GetSingleton()->GetActorBase();
        const int sex = base && base->GetSex() == RE::SEXES::kFemale ? Sexes::kFemale : Sexes::kMale;
        const char* model = armor->worldModels[sex].GetModel();
        if (!model || !*model) model = armor->worldModels[1 - sex].GetModel();
        return model;
    }
    if (item->IsWeapon() || item->IsAmmo() || item->Is(RE::FormType::Light)) {
        if (auto* model = item->As<RE::TESModel>()) return model->GetModel();
    }
    return nullptr;
}
}

bool ArtworkAvailable() { return FUCK::GetInterface() != nullptr; }

std::string RequestArtwork(RE::TESForm* item)
{
    if (!item || !ArtworkAvailable()) return {};
    const char* model = ModelPath(item);
    if (!model || !*model) return {};
    // Key the cache by plugin + local ID: full form IDs change when the load order does.
    const auto* file = item->GetFile(0);
    std::string plugin = file ? std::string(file->GetFilename()) : std::string("Dynamic");
    for (auto& ch : plugin) if (ch == '.' || ch == ' ') ch = '_';
    char local[16];
    std::snprintf(local, sizeof(local), "%06X", file ? item->GetLocalFormID() : item->GetFormID());
    const auto path = std::string("Data/SKSE/Plugins/AetherInventory/Icons/v1_") + plugin + "_" + local + ".png";
    {
        std::lock_guard lock(mutex);
        if (jobs.contains(path)) return path;
        std::error_code ec;
        if (std::filesystem::exists(path, ec)) { jobs[path] = kReady; return path; }
        jobs[path] = kRendering;
    }
    spdlog::info("Aether step: loading model {}", model);
    RE::NiPointer<RE::NiNode> node;
    ModelDB::Demand(model, node);
    spdlog::info("Aether step: model loaded={}, queueing render", node != nullptr);
    if (!node) { Finished(path.c_str(), false, nullptr); return path; }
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
    return path;
}

bool ArtworkReady(const std::string& path)
{
    if (path.empty()) return false;
    std::lock_guard lock(mutex);
    auto it = jobs.find(path);
    return it != jobs.end() && it->second == kReady;
}
}
