#pragma once

#include <MinHook.h>
#include <atomic>
#include <chrono>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace SoundMenu {

struct SoundOption {
    std::string label;
    RE::BGSSoundDescriptorForm* desc{ nullptr };
    RE::FormID formID{ 0 };
};

struct SoundSlot {
    int idx{ 0 };
    float freq{ 1.0f };
    float volume{ 1.0f };
};

inline std::vector<SoundOption> g_options;

inline SoundSlot g_arrowNormal{ 0, 1.0f, 1.0f };
inline SoundSlot g_arrowPerfect{ 0, 5.0f, 1.0f };
inline SoundSlot g_meleeNormal{ 0, 1.0f, 1.0f };
inline SoundSlot g_shieldNormal{ 0, 1.0f, 1.0f };
inline SoundSlot g_meleePerfect{ 0, 1.0f, 1.0f };
inline SoundSlot g_meleeParry{ 0, 1.0f, 1.0f };
inline bool g_muteDefaultPerfectThud = true;
inline std::atomic<bool> g_overrideExternalMeleeSounds{ true };
inline bool g_overrideExternalMeleeSoundsUI = true;

inline bool g_hasPrecision = false;
inline bool g_hasMaxsuBlockSpark = false;
inline bool g_hasSoundRecordDist = false;
inline bool g_hookInstalled = false;
inline char g_filterBuf[128] = "";

inline std::atomic<std::int64_t> g_suppressMeleeAudioUntilMs{ 0 };
inline thread_local bool t_bypassSuppression = false;

inline std::int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

inline void BeginMeleeAudioSuppression(std::int64_t a_durationMs = 80) {
    if (!Settings::enableSoundModule || !Settings::soundOverrideExternalMelee) return;
    g_suppressMeleeAudioUntilMs.store(NowMs() + a_durationMs, std::memory_order_release);
}

using FnGetSoundHandle = bool (*)(RE::BSAudioManager*, RE::BSSoundHandle&, RE::BSISoundDescriptor*, std::uint32_t);
inline FnGetSoundHandle g_origGetSoundHandle = nullptr;

inline bool HookedGetSoundHandle(RE::BSAudioManager* a_this, RE::BSSoundHandle& a_soundHandle, RE::BSISoundDescriptor* a_descriptor, std::uint32_t a_flags) {
    if (!t_bypassSuppression && Settings::enableSoundModule && g_overrideExternalMeleeSounds.load(std::memory_order_relaxed)) {
        if (NowMs() <= g_suppressMeleeAudioUntilMs.load(std::memory_order_acquire)) {
            a_soundHandle.soundID = RE::BSSoundHandle::kInvalidID;
            a_soundHandle.assumeSuccess = false;
            return false;
        }
    }
    return g_origGetSoundHandle(a_this, a_soundHandle, a_descriptor, a_flags);
}

inline void InstallAudioOverrideHook() {
    if (g_hookInstalled) return;
    g_hasPrecision = (GetModuleHandleA("Precision.dll") != nullptr);
    g_hasMaxsuBlockSpark = (GetModuleHandleA("MaxsuBlockSpark.dll") != nullptr);
    g_hasSoundRecordDist = (GetModuleHandleA("SoundRecordDistributor.dll") != nullptr);

    MH_STATUS initStatus = MH_Initialize();
    if (initStatus != MH_OK && initStatus != MH_ERROR_ALREADY_INITIALIZED) {
        SKSE::log::error("Mebeblockin [SoundMenu]: MH_Initialize failed ({})", static_cast<int>(initStatus));
        return;
    }

    REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(66404, 67666) };
    void* targetPtr = reinterpret_cast<void*>(target.address());
    if (MH_CreateHook(targetPtr, reinterpret_cast<void*>(&HookedGetSoundHandle), reinterpret_cast<void**>(&g_origGetSoundHandle)) == MH_OK &&
        MH_EnableHook(targetPtr) == MH_OK) {
        g_hookInstalled = true;
        SKSE::log::info("Mebeblockin [SoundMenu]: Installed BSAudioManager::GetSoundHandle override hook (Precision={}, MaxsuBlockSpark={}, SRD={}).",
            g_hasPrecision, g_hasMaxsuBlockSpark, g_hasSoundRecordDist);
    } else {
        SKSE::log::error("Mebeblockin [SoundMenu]: Failed to hook BSAudioManager::GetSoundHandle.");
    }
}

inline bool ContainsCI(std::string_view a_hay, std::string_view a_needle) {
    if (a_needle.empty()) return true;
    if (a_hay.size() < a_needle.size()) return false;
    for (size_t i = 0; i <= a_hay.size() - a_needle.size(); ++i) {
        bool ok = true;
        for (size_t j = 0; j < a_needle.size(); ++j) {
            if (std::tolower(static_cast<unsigned char>(a_hay[i + j])) !=
                std::tolower(static_cast<unsigned char>(a_needle[j]))) {
                ok = false;
                break;
            }
        }
        if (ok) return true;
    }
    return false;
}

inline bool IsSpellLikeName(const char* a_str) {
    if (!a_str || a_str[0] == '\0') return false;
    std::string_view sv(a_str);
    return ContainsCI(sv, "mag") || ContainsCI(sv, "fire") || ContainsCI(sv, "frost") ||
           ContainsCI(sv, "shock") || ContainsCI(sv, "spell") || ContainsCI(sv, "dragon") ||
           ContainsCI(sv, "shout") || ContainsCI(sv, "poison") || ContainsCI(sv, "ward") ||
           ContainsCI(sv, "fxice") || ContainsCI(sv, "flame") || ContainsCI(sv, "turn");
}

inline bool IsVanillaMaster(std::string_view a_file) {
    return _stricmp(std::string(a_file).c_str(), "Skyrim.esm") == 0 ||
           _stricmp(std::string(a_file).c_str(), "Update.esm") == 0 ||
           _stricmp(std::string(a_file).c_str(), "Dawnguard.esm") == 0 ||
           _stricmp(std::string(a_file).c_str(), "HearthFires.esm") == 0 ||
           _stricmp(std::string(a_file).c_str(), "Dragonborn.esm") == 0;
}

inline std::string ExtractModelStem(const char* a_path) {
    if (!a_path || a_path[0] == '\0') return "Impact";
    std::string_view sv(a_path);
    size_t slash = sv.find_last_of("\\/");
    if (slash != std::string_view::npos) {
        sv.remove_prefix(slash + 1);
    }
    size_t dot = sv.rfind('.');
    if (dot != std::string_view::npos) {
        sv = sv.substr(0, dot);
    }
    return sv.empty() ? std::string("Impact") : std::string(sv);
}

inline int FindIndexByFormID(RE::FormID a_id) {
    for (int i = 0; i < static_cast<int>(g_options.size()); ++i) {
        if (g_options[i].formID == a_id) return i;
    }
    return 0;
}

inline void SyncFromSettings() {
    g_overrideExternalMeleeSounds.store(Settings::soundOverrideExternalMelee, std::memory_order_release);
    g_overrideExternalMeleeSoundsUI = Settings::soundOverrideExternalMelee;
    g_muteDefaultPerfectThud = Settings::soundMuteDefaultPerfectThud;

    g_arrowNormal.idx = FindIndexByFormID(Settings::soundArrowNormalId);
    g_arrowNormal.freq = Settings::soundArrowNormalFreq;
    g_arrowNormal.volume = Settings::soundArrowNormalVol;

    g_arrowPerfect.idx = FindIndexByFormID(Settings::soundArrowPerfectId);
    g_arrowPerfect.freq = Settings::soundArrowPerfectFreq;
    g_arrowPerfect.volume = Settings::soundArrowPerfectVol;

    g_meleeNormal.idx = FindIndexByFormID(Settings::soundMeleeNormalId);
    g_meleeNormal.freq = Settings::soundMeleeNormalFreq;
    g_meleeNormal.volume = Settings::soundMeleeNormalVol;

    g_shieldNormal.idx = FindIndexByFormID(Settings::soundShieldNormalId);
    g_shieldNormal.freq = Settings::soundShieldNormalFreq;
    g_shieldNormal.volume = Settings::soundShieldNormalVol;

    g_meleePerfect.idx = FindIndexByFormID(Settings::soundMeleePerfectId);
    g_meleePerfect.freq = Settings::soundMeleePerfectFreq;
    g_meleePerfect.volume = Settings::soundMeleePerfectVol;

    g_meleeParry.idx = FindIndexByFormID(Settings::soundMeleeParryId);
    g_meleeParry.freq = Settings::soundMeleeParryFreq;
    g_meleeParry.volume = Settings::soundMeleeParryVol;
}

inline void SyncToSettings() {
    auto getFormId = [](const SoundSlot& s, RE::FormID fallback) -> RE::FormID {
        if (s.idx >= 0 && s.idx < static_cast<int>(g_options.size())) {
            return g_options[s.idx].formID;
        }
        return fallback;
    };
    Settings::soundOverrideExternalMelee = g_overrideExternalMeleeSoundsUI;
    Settings::soundMuteDefaultPerfectThud = g_muteDefaultPerfectThud;
    Settings::soundArrowNormalId = getFormId(g_arrowNormal, 0x00097783);
    Settings::soundArrowNormalFreq = g_arrowNormal.freq;
    Settings::soundArrowNormalVol = g_arrowNormal.volume;
    Settings::soundArrowPerfectId = getFormId(g_arrowPerfect, 0x0003C73C);
    Settings::soundArrowPerfectFreq = g_arrowPerfect.freq;
    Settings::soundArrowPerfectVol = g_arrowPerfect.volume;
    Settings::soundMeleeNormalId = getFormId(g_meleeNormal, 0x00097783);
    Settings::soundMeleeNormalFreq = g_meleeNormal.freq;
    Settings::soundMeleeNormalVol = g_meleeNormal.volume;
    Settings::soundShieldNormalId = getFormId(g_shieldNormal, 0x0003E5E3);
    Settings::soundShieldNormalFreq = g_shieldNormal.freq;
    Settings::soundShieldNormalVol = g_shieldNormal.volume;
    Settings::soundMeleePerfectId = getFormId(g_meleePerfect, 0x0003C73C);
    Settings::soundMeleePerfectFreq = g_meleePerfect.freq;
    Settings::soundMeleePerfectVol = g_meleePerfect.volume;
    Settings::soundMeleeParryId = getFormId(g_meleeParry, 0x0003C73C);
    Settings::soundMeleeParryFreq = g_meleeParry.freq;
    Settings::soundMeleeParryVol = g_meleeParry.volume;
}

inline void InitOptions(RE::TESDataHandler* a_dh, RE::BGSSoundDescriptorForm* a_defaultMetal) {
    g_hasPrecision = (GetModuleHandleA("Precision.dll") != nullptr);
    g_hasMaxsuBlockSpark = (GetModuleHandleA("MaxsuBlockSpark.dll") != nullptr);
    g_hasSoundRecordDist = (GetModuleHandleA("SoundRecordDistributor.dll") != nullptr);
    g_options.clear();
    if (!a_dh) return;

    std::unordered_set<RE::FormID> seen;
    auto addOpt = [&](const std::string& a_name, RE::BGSSoundDescriptorForm* a_desc) {
        if (!a_desc || !a_desc->soundDescriptor) return;
        RE::FormID id = a_desc->GetFormID();
        if (!seen.insert(id).second) return;
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s (0x%08X)", a_name.c_str(), id);
        g_options.push_back({ buf, a_desc, id });
    };

    addOpt("Arrow Block Default", a_dh->LookupForm<RE::BGSSoundDescriptorForm>(0x00097783, "Skyrim.esm"));
    addOpt("Arrow Perfect Default", a_dh->LookupForm<RE::BGSSoundDescriptorForm>(0x0003C73C, "Skyrim.esm"));
    if (a_defaultMetal) {
        addOpt("Metal Clash", a_defaultMetal);
    }
    addOpt("Heavy Shield Block", a_dh->LookupForm<RE::BGSSoundDescriptorForm>(0x0003E5E3, "Skyrim.esm"));

    for (auto* weap : a_dh->GetFormArray<RE::TESObjectWEAP>()) {
        if (!weap || weap->IsStaff() || weap->IsBound()) continue;
        const char* weapName = (weap->GetName() && weap->GetName()[0] != '\0') ? weap->GetName() : "Weapon";
        if (IsSpellLikeName(weapName)) continue;

        if (weap->impactDataSet) {
            for (const auto& [mat, impact] : weap->impactDataSet->impactMap) {
                if (!impact) continue;
                RE::BGSSoundDescriptorForm* snd = impact->sound1 ? impact->sound1 : impact->sound2;
                if (!snd) continue;
                const char* mdl = impact->GetModel();
                if (IsSpellLikeName(mdl)) continue;
                addOpt(std::string(weapName) + " - " + ExtractModelStem(mdl), snd);
                if (g_options.size() >= 20) break;
            }
        }
        if (weap->attackFailSound) {
            addOpt(std::string(weapName) + " - Deflect/Fail", weap->attackFailSound);
        }
        if (weap->IsOneHandedSword() && weap->equipSound) {
            addOpt(std::string(weapName) + " - Draw", weap->equipSound);
        }
        if (g_options.size() >= 20) break;
    }

    // Scan all BGSSoundDescriptorForm records for combat/block/weapon sounds AND mod-added sounds
    for (auto* snd : a_dh->GetFormArray<RE::BGSSoundDescriptorForm>()) {
        if (!snd || !snd->soundDescriptor) continue;
        const char* edid = snd->GetFormEditorID();
        std::string_view edidSV = edid ? std::string_view(edid) : std::string_view("");
        auto* file = snd->GetFile(0);
        std::string_view fileSV = file ? file->GetFilename() : std::string_view("");
        const bool fromMod = !fileSV.empty() && !IsVanillaMaster(fileSV);

        const bool isCombatEdid = !edidSV.empty() && (
            ContainsCI(edidSV, "wpn") || ContainsCI(edidSV, "block") || ContainsCI(edidSV, "parry") ||
            ContainsCI(edidSV, "shield") || ContainsCI(edidSV, "blade") || ContainsCI(edidSV, "metal") ||
            ContainsCI(edidSV, "clang") || ContainsCI(edidSV, "clash") || ContainsCI(edidSV, "bash") ||
            ContainsCI(edidSV, "deflect") || ContainsCI(edidSV, "arrow") || ContainsCI(edidSV, "impact")
        );

        if (!isCombatEdid && !fromMod) continue;
        if (IsSpellLikeName(edid)) continue;

        std::string name;
        if (fromMod) {
            name = "[" + std::string(fileSV) + "] ";
        }
        name += (!edidSV.empty()) ? std::string(edidSV) : "ModSound";
        addOpt(name, snd);
        if (g_options.size() >= 150) break;
    }

    SyncFromSettings();

    SKSE::log::info("Mebeblockin [SoundMenu]: Loaded {} physical/mod sound options.", g_options.size());
}

inline RE::BGSSoundDescriptorForm* GetSlotDescriptor(const SoundSlot& a_slot) {
    if (g_options.empty()) return nullptr;
    int idx = (a_slot.idx >= 0 && a_slot.idx < static_cast<int>(g_options.size())) ? a_slot.idx : 0;
    return g_options[idx].desc;
}

inline void PlaySlot(const SoundSlot& a_slot, const RE::NiPoint3* a_pos = nullptr) {
    if (a_slot.volume <= 0.001f) return;
    auto* desc = GetSlotDescriptor(a_slot);
    if (!desc || !desc->soundDescriptor) return;
    auto* audioMgr = RE::BSAudioManager::GetSingleton();
    if (!audioMgr) return;

    struct BypassGuard {
        bool prev;
        BypassGuard() : prev(t_bypassSuppression) { t_bypassSuppression = true; }
        ~BypassGuard() { t_bypassSuppression = prev; }
    } guard;

    RE::BSSoundHandle handle;
    bool playOk = false;
    bool gotHandle = audioMgr->GetSoundHandle(handle, desc->soundDescriptor);
    if (gotHandle) {
        if (a_pos) {
            handle.SetPosition(*a_pos);
        } else if (auto* cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot) {
            handle.SetPosition(cam->cameraRoot->world.translate);
        } else if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            handle.SetPosition(player->GetPosition());
        }
        handle.SetVolume(a_slot.volume);
        if (std::abs(a_slot.freq - 1.0f) > 0.01f) {
            handle.SetFrequency(a_slot.freq);
        }
        playOk = handle.Play();
    }
    if (!playOk) {
        playOk = audioMgr->Play(desc->soundDescriptor);
    }
    SKSE::log::info("Mebeblockin [SoundMenu]: Play 0x{:08X} freq={:.2f} vol={:.2f} gotHandle={} playOk={} inGame={}",
        desc->GetFormID(), a_slot.freq, a_slot.volume, gotHandle, playOk, a_pos != nullptr);
}

inline bool RenderSlotControls(const char* a_title, const char* a_idSuffix, SoundSlot& a_slot) {
    bool changed = false;
    if (a_slot.idx < 0 || a_slot.idx >= static_cast<int>(g_options.size())) a_slot.idx = 0;

    std::string comboLabel = std::string(a_title) + " Sound##" + a_idSuffix;
    if (ImGui::BeginCombo(comboLabel.c_str(), g_options[a_slot.idx].label.c_str())) {
        std::string_view filterSV(g_filterBuf);
        for (int i = 0; i < static_cast<int>(g_options.size()); ++i) {
            if (!filterSV.empty() && !ContainsCI(g_options[i].label, filterSV)) continue;
            const bool selected = (i == a_slot.idx);
            if (ImGui::Selectable(g_options[i].label.c_str(), selected)) {
                a_slot.idx = i;
                changed = true;
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    std::string freqLabel = std::string(a_title) + " Frequency##" + a_idSuffix;
    if (ImGui::SliderFloat(freqLabel.c_str(), &a_slot.freq, 0.25f, 10.0f, "%.2fx")) changed = true;

    std::string volLabel = std::string(a_title) + " Volume##" + a_idSuffix;
    if (ImGui::SliderFloat(volLabel.c_str(), &a_slot.volume, 0.0f, 3.0f, "%.2fx")) changed = true;

    std::string btnLabel = std::string("Test ") + a_title + "##" + a_idSuffix;
    if (ImGui::Button(btnLabel.c_str())) {
        PlaySlot(a_slot);
    }
    return changed;
}

inline void RenderMenu() {
    bool modified = false;
    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Block & Parry Sound Settings");
    if (ImGui::Checkbox("Enable Sounds Module", &Settings::enableSoundModule)) {
        modified = true;
    }
    ImGui::Text("External Audio Mods Detected: Precision=%s | MaxsuBlockSpark=%s | SRD=%s",
        g_hasPrecision ? "YES" : "No",
        g_hasMaxsuBlockSpark ? "YES" : "No",
        g_hasSoundRecordDist ? "YES" : "No");
    if (ImGui::Checkbox("Override Vanilla / Precision / BlockSpark Melee Sounds", &g_overrideExternalMeleeSoundsUI)) {
        g_overrideExternalMeleeSounds.store(g_overrideExternalMeleeSoundsUI, std::memory_order_release);
        modified = true;
    }
    if (ImGui::Checkbox("Mute Default Perfect-Block Thud (0x0003E5E3)", &g_muteDefaultPerfectThud)) {
        modified = true;
    }
    ImGui::InputText("Filter Sounds", g_filterBuf, sizeof(g_filterBuf));
    ImGui::Separator();

    if (g_options.empty()) {
        ImGui::Text("No sound options loaded yet.");
        if (modified) {
            SyncToSettings();
            MebeBlockinConfig::Get().Save();
        }
        return;
    }

    if (RenderSlotControls("Arrow Normal Block", "ArrNorm", g_arrowNormal)) modified = true;
    ImGui::Spacing();
    if (RenderSlotControls("Arrow Perfect Block", "ArrPerf", g_arrowPerfect)) modified = true;

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (RenderSlotControls("Melee Normal Block", "MelNorm", g_meleeNormal)) modified = true;
    ImGui::Spacing();
    if (RenderSlotControls("Shield Normal Block", "ShdNorm", g_shieldNormal)) modified = true;
    ImGui::Spacing();
    if (RenderSlotControls("Melee Perfect Block", "MelPerf", g_meleePerfect)) modified = true;
    ImGui::Spacing();
    if (RenderSlotControls("Melee Parry", "MelParry", g_meleeParry)) modified = true;

    if (modified) {
        SyncToSettings();
        MebeBlockinConfig::Get().Save();
    }
}

}  // namespace SoundMenu
