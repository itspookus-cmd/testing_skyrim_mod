#pragma once
#include "PCH.h"

// CommonLibSSE-NG 3.6.0 has no RE/B/BSModelDB.h, so the game's model loader is declared here.
// Layout and Address Library IDs match powerof3/CommonLibSSE include/RE/B/BSModelDB.h.
namespace Aether::ModelDB {
struct Args {
    std::uint32_t lodMult = 0;       // 0
    std::uint32_t texLoadLevel = 3;  // 4
    bool unk8 = true;                // 8
    bool unk9 = false;               // 9
    bool unkA = true;                // A
    bool postProcess = true;         // B
};
static_assert(sizeof(Args) == 0xC);

// Loads (or finds already loaded) a .nif, path relative to Data\Meshes.
inline RE::BSResource::ErrorCode Demand(const char* model, RE::NiPointer<RE::NiNode>& out, const Args& args = {})
{
    using func_t = RE::BSResource::ErrorCode (*)(const char*, RE::NiPointer<RE::NiNode>&, const Args&);
    static REL::Relocation<func_t> func{ RELOCATION_ID(74040, 75782) };
    return func(model, out, args);
}
}
