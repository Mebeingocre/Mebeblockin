#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
#define _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS

#pragma once
 #define NOMINMAX
 
#pragma warning(push)
#pragma warning(disable: 4996 4099 5054)

#include "Mebeblockin.h"
#include "PrecisionAPI.h"
#include "SKSEMenuFramework.h"
#include "TrueDirectionalMovementAPI.h"
#include "TrueHUDAPI.h"

inline TDM_API::IVTDM3* GetTDMAPI() {
    static TDM_API::IVTDM3* s_tdm = nullptr;
    static bool s_checked = false;
    if (!s_checked) {
        s_checked = true;
        s_tdm = static_cast<TDM_API::IVTDM3*>(TDM_API::RequestPluginAPI(TDM_API::InterfaceVersion::V3));
        if (s_tdm) {
            SKSE::log::info("Mebeblockin: Successfully acquired True Directional Movement API (V3).");
        } else {
            SKSE::log::info("Mebeblockin: True Directional Movement not detected or API request failed.");
        }
    }
    return s_tdm;
}

inline TRUEHUD_API::IVTrueHUD2* GetTrueHUDAPI() {
    static TRUEHUD_API::IVTrueHUD2* s_trueHUD = nullptr;
    static bool s_checked = false;
    if (!s_checked) {
        s_checked = true;
        if (GetModuleHandleW(L"TrueHUD.dll")) {
            s_trueHUD = static_cast<TRUEHUD_API::IVTrueHUD2*>(TRUEHUD_API::RequestPluginAPI(TRUEHUD_API::InterfaceVersion::V4));
            if (s_trueHUD) {
                SKSE::log::info("Mebeblockin: Successfully acquired TrueHUD API (V4).");
            } else {
                SKSE::log::info("Mebeblockin: TrueHUD detected but API request failed.");
            }
        } else {
            SKSE::log::info("Mebeblockin: TrueHUD not detected.");
        }
    }
    return s_trueHUD;
}

#include "RE/T/TESHitEvent.h"
#include "RE/S/ScriptEventSourceHolder.h"
#include "RE/M/MagicItem.h"
#include "RE/M/MagicCaster.h"
#include "RE/M/MagicTarget.h"
#include "RE/A/ActiveEffect.h"
#include "RE/E/Effect.h"
#include "RE/S/SpellItem.h"
#include "RE/A/Actor.h"
#include "RE/A/ActorState.h"
#include "RE/A/ActorValues.h"
#include "RE/A/ActorValueInfo.h"
#include "RE/A/ActorValueList.h"
#include "RE/A/ActorValueOwner.h"
#include "RE/G/GameSettingCollection.h"
#include "RE/I/INISettingCollection.h"
#include "RE/I/INIPrefSettingCollection.h"
#include "RE/S/Setting.h"
#include "RE/B/BGSPerk.h"
#include "RE/B/BGSEntryPoint.h"
#include "RE/T/TESIdleForm.h"
#include "RE/T/TESObjectWEAP.h"
#include "RE/T/TESAmmo.h"
#include "RE/P/PlayerCharacter.h"
#include "RE/P/PlayerCamera.h"
#include "RE/T/TESCamera.h"
#include "RE/T/TESCameraState.h"
#include "RE/T/ThirdPersonState.h"
#include "RE/F/FirstPersonState.h"
#include "RE/P/PlayerControls.h"
#include "RE/C/ControlMap.h"
#include "RE/U/UserEvents.h"
#include "RE/A/AIProcess.h"
#include "RE/H/HighProcessData.h"
#include "RE/B/BGSAttackData.h"
#include "RE/T/TESDataHandler.h"
#include "RE/T/TESHavokUtilities.h"
#include "RE/H/hkpAllCdPointCollector.h"
#include "RE/B/bhkPickData.h"
#include "RE/B/bhkWorld.h"
#include "RE/P/Projectile.h"
#include "RE/H/HitData.h"
#include "RE/B/BGSExplosion.h"
#include "RE/B/BSTempEffectParticle.h"
#include "RE/R/ReferenceEffect.h"
#if __has_include("RE/P/ProcessLists.h")
#include "RE/P/ProcessLists.h"
#endif
#include "RE/B/bhkCollisionObject.h"
#include "RE/B/bhkRigidBody.h"
#include "RE/B/bhkCharacterController.h"
#include "RE/B/BSAnimationGraphEvent.h"
#include "RE/B/BSInputDeviceManager.h"
#include "RE/B/BGSImpactManager.h"
#include "RE/B/BGSImpactDataSet.h"
#include "RE/B/BGSImpactData.h"
#include "RE/B/BSAudioManager.h"
#include "RE/N/NiAVObject.h"
#include "RE/N/NiNode.h"
#include "RE/N/NiMatrix3.h"
#include "RE/U/UI.h"
#include "RE/M/MenuOpenCloseEvent.h"
#include "RE/U/UIMessageQueue.h"
#include "RE/I/InterfaceStrings.h"
#include "RE/H/HUDData.h"
#include "RE/H/HUDMenu.h"
#include "RE/H/HUDMessageTypes.h"
#include <unordered_set>
#include <vector>
#include <mutex>

#include <windows.h>
#include <xinput.h>
#pragma comment(lib, "xinput9_1_0.lib")

#ifdef PlaySound
#undef PlaySound
#endif
#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif

#include <cmath>
#include <cstring>
#include <cctype>
#include <type_traits>
#include <algorithm>
#include <string>
#include <shared_mutex>
#include <mutex>
#include <format>
#include <unordered_map>
#include <chrono>
#include <atomic>

#pragma warning(pop)

namespace ImGui = ImGuiMCP;
using ImVec2 = ImGuiMCP::ImVec2;
using ImVec4 = ImGuiMCP::ImVec4;

#define ModLogInfo(...) do { if (Settings::enableLogging) { SKSE::log::info(__VA_ARGS__); } } while (0)
#define CrouchLogInfo(...) do { if (Settings::enableLogging) { SKSE::log::info(__VA_ARGS__); } } while (0)
#define ColLogInfo(...) do { if (Settings::enableLogging) { SKSE::log::info(__VA_ARGS__); } } while (0)
#define StaminaLogInfo(...) do { SKSE::log::info(__VA_ARGS__); } while (0)

inline bool g_wantsPowerAttack = false;
inline bool g_wantsDualWieldPowerAttack = false;
inline float g_powerAttackBufferTimer = 0.0f;
inline bool g_wantsBlockAfterCancel = false;
inline std::atomic<bool> g_isPlayerBashing{ false };
inline bool g_vanillaBlockButtonHeld = false;
inline std::atomic<bool> g_rightAttackButtonHeld{ false };
inline std::atomic<bool> g_leftAttackButtonHeld{ false };
inline std::atomic<bool> g_pendingPlayerLightAttack{ false };
inline std::atomic<std::int64_t> g_pendingPlayerLightAttackTimeMs{ 0 };
inline std::atomic<RE::FormID> g_pendingPlayerAttackWeaponId{ 0 };
inline std::atomic<std::int64_t> g_lastPlayerPowerAttackTimeMs{ 0 };
inline bool g_sprintButtonHeld = false;
inline std::atomic<std::int64_t> g_lastPlayerBashTimeMs{ 0 };
inline std::int64_t g_lastDisruptionMs = 0; // last attack / bash / stagger / block-hit anim on the player
inline std::int64_t g_lastBlockHitMs = 0;   // last block-hit anim on the player (Maxsu's Block Overhaul etc.)
inline std::int64_t g_rollStartMs = 0;
inline std::int64_t g_lastRollEndMs = 0;
inline std::int64_t g_lastTailSprintMs = 0;
inline std::atomic<bool> g_rollSawSprintStop{false};
inline std::atomic<bool> g_rollAnimEnded{true}; // false while the roll animation (StartAnimatedCameraDelta..End) is playing
inline std::atomic<bool> g_sneakRollConfirmed{false}; // set once the graph actually starts the roll animation
inline std::atomic<std::int64_t> g_lastRollTriggerMs{0};
inline std::atomic<std::int64_t> g_lastStartCamDeltaMs{0};
inline std::atomic<std::int64_t> g_lastEndCamDeltaMs{0};
inline std::atomic<std::int64_t> g_lastCollisionWeightResetMs{0};
inline std::atomic<std::int64_t> g_lastCollisionPitchEndMs{0};
inline std::atomic<bool> g_rollCamDeltaOpen{false};
inline std::atomic<bool> g_rollFinishedInGraph{false};
inline std::atomic<bool> g_pendingMainThreadRollEnd{false};
inline std::atomic<bool> g_pendingMainThreadGraphFinish{false};
inline std::atomic<bool> g_forceReattachPlayerAnimSink{true};
inline std::atomic<bool> g_modForcedSneakRecovery{false};
inline std::atomic<bool> g_userPressedSneakSinceRoll{false};
inline std::atomic<std::int64_t> g_postRollRecoveryUntilMs{0};
inline std::atomic<bool> g_sawStandingLocomotionPostRoll{false};
inline std::atomic<std::int64_t> g_lastStandUpNotifyMs{0};
inline std::atomic<bool> g_sawSneakStateThisRoll{false};
inline std::atomic<std::int64_t> g_lastReactiveRetryMs{0};
inline std::atomic<std::int64_t> g_lastPhantomCancelMs{0};
inline std::recursive_mutex g_sneakRollIdleMutex;
inline std::int64_t g_lastStaggerMs = 0;     // last stagger / hit-recoil anim event on the player
inline std::int64_t g_lastAttackAnimMs = 0; // last attack / bash anim event on the player
inline std::int64_t g_lastAttackStopMs = 0; // last attack / bash stop event on the player
inline std::atomic<std::int64_t> g_lastCastTimeMs{ 0 }; // last spell cast / magic anim event on the player
inline std::int64_t g_lastEquipUnequipAnimMs = 0; // last weapon draw / sheath anim event on the player
inline std::atomic<bool> g_equipUnequipClipActive{ false }; // true while weapon equip / unequip clip has started and not exited
inline std::int64_t g_suppressBlockRestartUntilMs = 0; // set while the sneak-roll cleanup is sending its own stop events
inline std::int64_t g_dodgeDebugUntilMs = 0; // while > now, log every player anim-graph event (see [DodgeDbg])
constexpr bool kForceDefaultStateBeforeSneakRoll = false; // OFF: it left the unsheathed player unable to attack/block
inline std::atomic<bool> g_pendingPlayerBlockHitAnim{ false };
inline std::atomic<bool> g_blockCommitNeedsRestart{ false };
inline std::int64_t g_lastBlockCommitRestartMs = 0;
inline std::atomic<bool> g_dodgeInBlockHitCancelFallback{ false };
inline std::atomic<bool> g_dodgeAttackBlendOutPending{ false };
inline std::atomic<bool> g_dodgeBlockBlendOutPending{ false };
inline std::atomic<bool> g_dodgeCrouchBlendOutPending{ false };
inline std::atomic<float> g_pendingBlockExp{ 0.0f };
inline std::atomic<float> g_pendingWardExp{ 0.0f };

inline void AwardBlockExperienceSafe(RE::Actor* a_actor, float a_exp) {
    if (!a_actor || !a_actor->IsPlayerRef() || a_exp <= 0.0f) return;
    g_pendingBlockExp.fetch_add(a_exp, std::memory_order_relaxed);
}

inline void AwardWardExperienceSafe(RE::Actor* a_actor, float a_exp) {
    if (!a_actor || !a_actor->IsPlayerRef() || a_exp <= 0.0f) return;
    g_pendingWardExp.fetch_add(a_exp, std::memory_order_relaxed);
}

inline void DispatchCrosshairSneakMessage(bool a_show)
{
    if (const auto uiMessageQueue = RE::UIMessageQueue::GetSingleton()) {
        if (const auto interfaceStrings = RE::InterfaceStrings::GetSingleton()) {
            if (const auto data = static_cast<RE::HUDData*>(uiMessageQueue->CreateUIMessageData(interfaceStrings->hudData))) {
                data->show = a_show;
                data->type = RE::HUD_MESSAGE_TYPE::kCrosshairSneak;
                uiMessageQueue->AddMessage(RE::HUDMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kUpdate, data);
            }
        }
    }
}
inline float g_slowTimeRestoreTimer = 0.0f;
inline bool g_slowTimeActive = false;
inline bool g_dodgeSlowTimeActive = false;
inline std::int64_t g_dodgeSlowTimeStartMs = 0;
inline std::int64_t g_dodgeSlowTimeEndMs = 0;
inline RE::TESIdleForm* g_powerAttackStanding = nullptr;
inline RE::TESIdleForm* g_powerAttackForward = nullptr;
inline RE::TESIdleForm* g_powerAttackBackward = nullptr;
inline RE::TESIdleForm* g_powerAttackLeft = nullptr;
inline RE::TESIdleForm* g_powerAttackRight = nullptr;
inline RE::TESIdleForm* g_powerAttackSprint = nullptr;
inline RE::TESIdleForm* g_powerAttackDualWield = nullptr;
inline RE::TESIdleForm* g_wwPowerAttackRight = nullptr;
inline RE::TESIdleForm* g_wwPowerAttackLeft = nullptr;
inline RE::TESIdleForm* g_wwPowerAttackDual = nullptr;
inline RE::TESIdleForm* g_wwPowerAttackRightRunning = nullptr;
inline RE::TESIdleForm* g_wwPowerAttackLeftRunning = nullptr;
inline RE::TESIdleForm* g_wwPowerAttackRightSprint = nullptr;
inline RE::TESIdleForm* g_wwPowerAttackLeftSprint = nullptr;
inline RE::TESIdleForm* g_vlPowerAttackRight = nullptr;
inline RE::TESIdleForm* g_vlPowerAttackLeft = nullptr;
inline RE::TESIdleForm* g_vlAttackRight = nullptr;
inline RE::TESIdleForm* g_vlAttackLeft = nullptr;
inline RE::BGSPerk* g_perkFightingStance = nullptr;
inline RE::BGSPerk* g_perkChampionsStance = nullptr;
inline RE::TESIdleForm* g_blockStopIdle = nullptr;
inline RE::TESIdleForm* g_blockHitIdle = nullptr;
inline RE::TESIdleForm* g_dodgeIdleForm = nullptr;
inline RE::TESIdleForm* g_sneakRollIdle = nullptr;
inline RE::BGSImpactDataSet* g_bladeClashImpact = nullptr;
inline RE::BGSImpactData* g_bladeClashImpactData = nullptr;
inline RE::BGSSoundDescriptorForm* g_bladeClashSound = nullptr;
inline RE::BGSSoundDescriptorForm* g_perfectBlockSound = nullptr;
inline RE::BGSSoundDescriptorForm* g_arrowBlockSound = nullptr;
inline RE::BGSSoundDescriptorForm* g_arrowPerfectBlockSound = nullptr;
inline std::string g_wardDeflectModel;
inline float g_wardDeflectDur = 0.6f;

inline thread_local bool g_isParryStaggerActive = false;

extern "C" inline __declspec(dllexport) bool Mebeblockin_IsParryStaggerActive() {
    return g_isParryStaggerActive;
}

inline std::atomic<RE::FormID> g_parriedVictimFormID{ 0 };
inline std::atomic<std::int64_t> g_parriedVictimStaggerEndMs{ 0 };

extern "C" inline __declspec(dllexport) bool Mebeblockin_IsActorInParryStagger(RE::FormID a_formID) {
    if (a_formID != 0 && g_parriedVictimFormID.load() == a_formID) {
        if (GetCurrentTimeMs() < g_parriedVictimStaggerEndMs.load()) {
            return true;
        }
    }
    return false;
}

struct ComboStaggerBypassScope {
    using SetBypass_t = void(*)(bool);
    inline static SetBypass_t s_fnSetBypass = nullptr;
    inline static bool s_initialized = false;

    ComboStaggerBypassScope() {
        g_isParryStaggerActive = true;
        if (!s_initialized) {
            if (auto hMod = GetModuleHandleA("ComboStagger.dll")) {
                s_fnSetBypass = reinterpret_cast<SetBypass_t>(GetProcAddress(hMod, "ComboStagger_SetBypassStagger"));
            }
            s_initialized = true;
        }
        if (s_fnSetBypass) {
            s_fnSetBypass(true);
        }
    }

    ~ComboStaggerBypassScope() {
        g_isParryStaggerActive = false;
        if (s_fnSetBypass) {
            s_fnSetBypass(false);
        }
    }
};

inline bool StartsWithCaseInsensitive(std::string_view a_str, std::string_view a_prefix) {
    if (a_str.size() < a_prefix.size()) return false;
    for (std::size_t i = 0; i < a_prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a_str[i])) !=
            std::tolower(static_cast<unsigned char>(a_prefix[i]))) {
            return false;
        }
    }
    return true;
}

inline bool ContainsCaseInsensitive(std::string_view a_str, std::string_view a_sub) {
    if (a_sub.empty()) return true;
    if (a_str.size() < a_sub.size()) return false;
    for (std::size_t i = 0; i + a_sub.size() <= a_str.size(); ++i) {
        if (StartsWithCaseInsensitive(a_str.substr(i), a_sub)) {
            return true;
        }
    }
    return false;
}

inline bool EqualsCaseInsensitive(std::string_view a_str1, std::string_view a_str2) {
    if (a_str1.size() != a_str2.size()) return false;
    return StartsWithCaseInsensitive(a_str1, a_str2);
}

inline bool IsAttackPayloadOrWindowAnimEvent(std::string_view a_event) {
    return ContainsCaseInsensitive(a_event, "winopen") ||
           ContainsCaseInsensitive(a_event, "winclose") ||
           ContainsCaseInsensitive(a_event, "winstart") ||
           ContainsCaseInsensitive(a_event, "winend") ||
           ContainsCaseInsensitive(a_event, "recovery") ||
           ContainsCaseInsensitive(a_event, "filter") ||
           ContainsCaseInsensitive(a_event, "sound") ||
           ContainsCaseInsensitive(a_event, "speed") ||
           ContainsCaseInsensitive(a_event, "swing") ||
           ContainsCaseInsensitive(a_event, "loop") ||
           ContainsCaseInsensitive(a_event, "gravity") ||
           ContainsCaseInsensitive(a_event, "variant") ||
           ContainsCaseInsensitive(a_event, "camera") ||
           ContainsCaseInsensitive(a_event, "pitch") ||
           ContainsCaseInsensitive(a_event, "weight") ||
           ContainsCaseInsensitive(a_event, "fx") ||
           ContainsCaseInsensitive(a_event, "end") ||
           ContainsCaseInsensitive(a_event, "reapply") ||
           StartsWithCaseInsensitive(a_event, "adtf") ||
           StartsWithCaseInsensitive(a_event, "collision_");
}

inline bool IsPowerAttackAnimEvent(std::string_view a_event) {
    if (IsAttackPayloadOrWindowAnimEvent(a_event)) return false;

    if (ContainsCaseInsensitive(a_event, "powerattack") ||
        StartsWithCaseInsensitive(a_event, "attackpower") ||
        StartsWithCaseInsensitive(a_event, "powersprint") ||
        StartsWithCaseInsensitive(a_event, "attackstartsprint") ||
        StartsWithCaseInsensitive(a_event, "attackstartrightpower") ||
        StartsWithCaseInsensitive(a_event, "attackstartleftpower") ||
        StartsWithCaseInsensitive(a_event, "attackstartdualsprinting") ||
        StartsWithCaseInsensitive(a_event, "attackstartdualpower") ||
        (StartsWithCaseInsensitive(a_event, "wolf") && ContainsCaseInsensitive(a_event, "power")) ||
        a_event == "AttackStartDualPower" ||
        a_event == "DualWieldPowerAttackStart") {
        return true;
    }
    return false;
}

inline bool IsGeneralAttackStartAnimEvent(std::string_view a_event) {
    if (IsPowerAttackAnimEvent(a_event)) return false;
    if (IsAttackPayloadOrWindowAnimEvent(a_event)) return false;

    if (StartsWithCaseInsensitive(a_event, "attackstart") ||
        StartsWithCaseInsensitive(a_event, "bfco_playerattack") ||
        StartsWithCaseInsensitive(a_event, "bfco_attack") ||
        StartsWithCaseInsensitive(a_event, "mco_attack") ||
        StartsWithCaseInsensitive(a_event, "sbf_normalattack") ||
        StartsWithCaseInsensitive(a_event, "wolf") ||
        a_event == "BFCO_SprintAttack" ||
        a_event == "SBF_SprintAttack") {
        return true;
    }
    return false;
}

inline bool IsAttackStopAnimEvent(std::string_view a_event) {
    if (a_event == "attackStop" ||
        a_event == "bashStop" ||
        a_event == "bashExit" ||
        a_event == "staggerStop" ||
        a_event == "SBF_NormalAttackStop" ||
        a_event == "SBF_PowerAttackStop" ||
        a_event == "BFCO_AttackEnd" ||
        a_event == "MCO_AttackEnd" ||
        a_event == "AttackWinEnd" ||
        a_event == "AttackWinStart" ||
        a_event == "MCO_Recovery" ||
        a_event == "MCO_WinOpen" ||
        a_event == "MCO_PowerWinOpen" ||
        a_event == "BFCO_AttackWinStart" ||
        a_event == "BFCO_PowerAttackWinStart" ||
        a_event == "BFCO_NextWinStart" ||
        a_event == "WinOpen" ||
        a_event == "NextAttack" ||
        a_event == "tailCombatState" ||
        a_event == "tailCombatIdle" ||
        a_event == "tailMTIdle") {
        return true;
    }
    if (ContainsCaseInsensitive(a_event, "attack") && (ContainsCaseInsensitive(a_event, "stop") || ContainsCaseInsensitive(a_event, "end"))) {
        return true;
    }
    return false;
}

inline bool IsActorGraphPowerAttacking(RE::Actor* a_actor) {
    if (!a_actor) return false;
    bool isPA = false;
    if (a_actor->GetGraphVariableBool("bIsPowerAttacking", isPA) && isPA) return true;
    if (a_actor->GetGraphVariableBool("IsPowerAttacking", isPA) && isPA) return true;
    if (a_actor->GetGraphVariableBool("bPowerAttack", isPA) && isPA) return true;
    int attackType = 0;
    if (a_actor->GetGraphVariableInt("iAttackType", attackType) && attackType > 1) return true;
    if (auto* proc = a_actor->GetActorRuntimeData().currentProcess) {
        if (auto* high = proc->high) {
            if (auto* attackData = high->attackData.get()) {
                if (attackData->data.flags.any(RE::AttackData::AttackFlag::kPowerAttack)) {
                    return true;
                }
            }
        }
    }
    return false;
}

inline std::mutex g_npcPowerAttackMtx;
inline std::unordered_map<RE::FormID, std::int64_t> g_npcLastPowerAttackTimeMs;

// Multi-frame anti-stagger tracker for victims of non-parry Dual-Wield Block Bashes
struct AntiStaggerEntry {
    RE::FormID actorId{ 0 };
    int framesRemaining{ 0 };
};
inline std::mutex g_antiStaggerMtx;
inline std::vector<AntiStaggerEntry> g_antiStaggerList;
inline thread_local RE::FormID g_suppressBashStaggerVictim = 0;

inline void QueueAntiStaggerSuppression(RE::FormID a_actorId, int a_frames = 6) {
    if (a_actorId == 0) return;
    std::lock_guard<std::mutex> lock(g_antiStaggerMtx);
    for (auto& entry : g_antiStaggerList) {
        if (entry.actorId == a_actorId) {
            entry.framesRemaining = (std::max)(entry.framesRemaining, a_frames);
            return;
        }
    }
    g_antiStaggerList.push_back({ a_actorId, a_frames });
}

// Skyrim.esm Sound Descriptor FormIDs for Feedback Cues
constexpr RE::FormID SOUND_WARD_ABSORB   = 0x0003C8F8; // MAGWardAbsorbSD
constexpr RE::FormID SOUND_WARD_BREAK    = 0x0003F365; // MAGWardBreakSD
constexpr RE::FormID SOUND_WARD_READY    = 0x0003F37C; // MAGRestorationReady
constexpr RE::FormID SOUND_PERFECT_BLOCK = 0x0003E5E3; // WPNBlade1HandVsShieldHeavy

template <class Owner>
inline void DamageAVImpl(Owner* o, RE::ActorValue av, float amt) {
    if constexpr (requires { o->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, av, -amt); }) {
        o->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, av, -amt);
    } else if constexpr (requires { o->DamageActorValue(av, amt); }) {
        o->DamageActorValue(av, amt);
    } else if constexpr (requires { o->ModActorValue(av, -amt); }) {
        o->ModActorValue(av, -amt);
    } else {
        static_assert(sizeof(Owner) == 0, "No usable damage-actor-value API found in this CommonLib");
    }
}

template <class Owner>
inline void RestoreAVImpl(Owner* o, RE::ActorValue av, float amt) {
    if constexpr (requires { o->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, av, amt); }) {
        o->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, av, amt);
    } else if constexpr (requires { o->RestoreActorValue(av, amt); }) {
        o->RestoreActorValue(av, amt);
    } else if constexpr (requires { o->ModActorValue(av, amt); }) {
        o->ModActorValue(av, amt);
    } else {
        static_assert(sizeof(Owner) == 0, "No usable restore-actor-value API found in this CommonLib");
    }
}

inline void DamageAV(RE::ActorValueOwner* a_owner, RE::ActorValue a_av, float a_amount) {
    if (a_owner && a_amount > 0.0f) DamageAVImpl(a_owner, a_av, a_amount);
}

inline void RestoreAV(RE::ActorValueOwner* a_owner, RE::ActorValue a_av, float a_amount) {
    if (a_owner && a_amount > 0.0f) RestoreAVImpl(a_owner, a_av, a_amount);
}

inline std::uint32_t CFilterToU32(const RE::CFilter& a_filter) {
    std::uint32_t v = 0;
    std::memcpy(&v, &a_filter, (std::min)(sizeof(v), sizeof(a_filter)));
    return v;
}

inline bool IsValidCombatant(RE::Actor* a_actor) {
    return a_actor && a_actor->GetActorBase() && !a_actor->IsDead() && a_actor->Is3DLoaded();
}

template <class Dst>
inline void AssignRayFilter(Dst& a_dst, const RE::CFilter& a_filter) {
    if constexpr (std::is_same_v<std::remove_cvref_t<Dst>, RE::CFilter>) {
        a_dst = a_filter;
    } else {
        a_dst = static_cast<Dst>(CFilterToU32(a_filter));
    }
}

inline bool IsActorInRestrictedActionState(RE::Actor* a_actor) {
    if (!a_actor) return true;
    if (a_actor->IsOnMount() || a_actor->IsInKillMove()) return true;
    if (auto* state = a_actor->AsActorState()) {
        if (state->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) {
            return true;
        }
    }
    return false;
}

// =========================================================================
// MAGE / STAFF LOADOUT DETECTOR FOR WARD PHYSICAL & ARROW BLOCKING
// =========================================================================
inline bool IsPureMageOrStaffLoadout(RE::Actor* a_actor) {
    if (!a_actor) return false;

    auto* rightForm = a_actor->GetEquippedObject(false);
    auto* leftForm  = a_actor->GetEquippedObject(true);

    enum class HandItemType {
        kEmptyOrUnarmed,
        kSpell,
        kStaff,
        kDisallowedWeaponOrShield
    };

    auto classifyHand = [](RE::TESForm* a_form) -> HandItemType {
        if (!a_form) return HandItemType::kEmptyOrUnarmed;

        if (a_form->IsMagicItem()) {
            return HandItemType::kSpell;
        }

        if (a_form->IsWeapon()) {
            if (auto* weap = a_form->As<RE::TESObjectWEAP>()) {
                if (weap->IsStaff()) {
                    return HandItemType::kStaff;
                }
                if (weap->GetWeaponType() == RE::WEAPON_TYPE::kHandToHandMelee) {
                    return HandItemType::kEmptyOrUnarmed;
                }
            }
            return HandItemType::kDisallowedWeaponOrShield;
        }

        if (a_form->IsArmor()) {
            return HandItemType::kDisallowedWeaponOrShield;
        }

        return HandItemType::kEmptyOrUnarmed;
    };

    HandItemType rType = classifyHand(rightForm);
    HandItemType lType = classifyHand(leftForm);

    if (rType == HandItemType::kDisallowedWeaponOrShield || lType == HandItemType::kDisallowedWeaponOrShield) {
        return false;
    }

    bool hasAtLeastOneStaffOrSpell = (rType == HandItemType::kStaff || rType == HandItemType::kSpell ||
                                      lType == HandItemType::kStaff || lType == HandItemType::kSpell);

    return hasAtLeastOneStaffOrSpell;
}

inline bool HasWeaponOrShieldForBlock(RE::Actor* a_actor) {
    if (!a_actor) return false;
    auto* rightForm = a_actor->GetEquippedObject(false);
    auto* leftForm  = a_actor->GetEquippedObject(true);

    if (leftForm && leftForm->IsArmor()) {
        return true;
    }
    if (leftForm && leftForm->IsWeapon()) {
        if (auto* weap = leftForm->As<RE::TESObjectWEAP>()) {
            if (!weap->IsStaff() && weap->GetWeaponType() != RE::WEAPON_TYPE::kHandToHandMelee) {
                return true;
            }
        }
    }
    if (rightForm && rightForm->IsWeapon()) {
        if (auto* weap = rightForm->As<RE::TESObjectWEAP>()) {
            if (!weap->IsStaff() && weap->GetWeaponType() != RE::WEAPON_TYPE::kHandToHandMelee) {
                return true;
            }
        }
    }
    return false;
}

inline bool IsActorStaggered(RE::Actor* a_actor) {
    if (!a_actor) return false;
    auto* actorState = a_actor->AsActorState();
    if (actorState && (actorState->actorState2.staggered || actorState->actorState2.recoil)) {
        return true;
    }
    bool bStag = false;
    if (a_actor->GetGraphVariableBool("IsStaggering", bStag) && bStag) return true;
    bool bBStag = false;
    if (a_actor->GetGraphVariableBool("bIsStaggering", bBStag) && bBStag) return true;
    bool bRecoil = false;
    if (a_actor->GetGraphVariableBool("bInRecoil", bRecoil) && bRecoil) return true;
    bool bBRecoil = false;
    if (a_actor->GetGraphVariableBool("bIsRecoiling", bBRecoil) && bBRecoil) return true;
    bool bIsRecoil = false;
    if (a_actor->GetGraphVariableBool("IsRecoiling", bIsRecoil) && bIsRecoil) return true;
    if (a_actor->IsPlayerRef()) {
        const auto nowMs = GetCurrentTimeMs();
        if (g_lastStaggerMs > 0 && (nowMs - g_lastStaggerMs) < 450) {
            return true;
        }
    }
    return false;
}

enum class BeastFormType {
    kNone,
    kWerewolf,
    kVampireLord
};

inline BeastFormType GetPlayerBeastForm(RE::Actor* a_actor) {
    if (!a_actor) return BeastFormType::kNone;
    auto* race = a_actor->GetRace();
    if (!race) return BeastFormType::kNone;

    const auto formID = race->GetFormID();
    // WerewolfBeastRace (0xCDD84)
    if (formID == 0x000CDD84) return BeastFormType::kWerewolf;
    // Dragonborn Werebear local ID 0x1E17B
    if ((formID & 0x00FFFFFF) == 0x0001E17B) return BeastFormType::kWerewolf;

    // Dawnguard Vampire Lord local ID 0x283A
    if ((formID & 0x00FFFFFF) == 0x0000283A) return BeastFormType::kVampireLord;

    if (const char* edid = race->GetFormEditorID()) {
        std::string_view edidView(edid);
        if (edidView == "WerewolfBeastRace" || edidView == "DLC2WerebearBeastRace") {
            return BeastFormType::kWerewolf;
        }
        if (edidView == "DLC1VampireBeastRace") {
            return BeastFormType::kVampireLord;
        }
    }

    bool isWerewolf = false;
    if (a_actor->GetGraphVariableBool("bIsWerewolf", isWerewolf) && isWerewolf) {
        return BeastFormType::kWerewolf;
    }

    return BeastFormType::kNone;
}

inline bool IsActorDualWieldingWeapons(RE::Actor* a_actor) {
    if (!a_actor) return false;
    auto* rightObj = a_actor->GetEquippedObject(false);
    auto* leftObj  = a_actor->GetEquippedObject(true);
    bool rightWeap = rightObj && rightObj->IsWeapon() && !rightObj->As<RE::TESObjectWEAP>()->IsStaff() &&
                     rightObj->As<RE::TESObjectWEAP>()->IsMelee();
    bool leftWeap  = leftObj && leftObj->IsWeapon() && !leftObj->As<RE::TESObjectWEAP>()->IsStaff() &&
                     leftObj->As<RE::TESObjectWEAP>()->IsMelee();
    return rightWeap && leftWeap;
}

inline bool IsPlayerActivelyHoldingBlockKey(RE::Actor* a_actor);

// =========================================================================
// INPUT DEVICE & CONTROLLER MODE HELPERS
// =========================================================================
namespace UI {
    inline bool IsSkyrimGamepadEnabled() {
        if (auto* iniPrefs = RE::INIPrefSettingCollection::GetSingleton()) {
            if (auto* setting = iniPrefs->GetSetting("bGamepadEnable:Controls")) {
                if (!setting->GetBool()) {
                    return false;
                }
            }
        }
        if (auto* inputMgr = RE::BSInputDeviceManager::GetSingleton()) {
            return inputMgr->IsGamepadEnabled();
        }
        return false;
    }

    inline bool IsControllerInputAllowed() {
        if (Settings::bIgnoreGamepadKeybinds) {
            return false;
        }
        return IsSkyrimGamepadEnabled();
    }
}

// =========================================================================
// UNIFIED CONTROLLER (XINPUT) + KEYBOARD DIRECTIONAL INPUT HELPER
// =========================================================================
inline void GetUnifiedMovementInput(float& out_right, float& out_forward) {
    out_right = 0.0f;
    out_forward = 0.0f;

    if (UI::IsControllerInputAllowed()) {
        XINPUT_STATE state;
        ZeroMemory(&state, sizeof(XINPUT_STATE));
        if (XInputGetState(0, &state) == ERROR_SUCCESS) {
            constexpr float DEADZONE = static_cast<float>(XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
            float lx = static_cast<float>(state.Gamepad.sThumbLX);
            float ly = static_cast<float>(state.Gamepad.sThumbLY);
            float mag = std::sqrt(lx * lx + ly * ly);
            if (mag > DEADZONE) {
                // Radial deadzone with normalize-to-magnitude so partial tilt is preserved
                float normX = lx / mag;
                float normY = ly / mag;
                float scaled = (std::min)(1.0f, (mag - DEADZONE) / (32767.0f - DEADZONE));
                out_right = normX * scaled;
                out_forward = normY * scaled;
                // Cardinal snap: if one axis dominates, zero the minor axis so pure
                // forward/back/left/right input never bleeds into a diagonal (Direction 135 vs 180 etc.)
                if (std::abs(out_forward) > 0.55f && std::abs(out_right) < std::abs(out_forward) * 0.30f) {
                    out_right = 0.0f;
                }
                if (std::abs(out_right) > 0.55f && std::abs(out_forward) < std::abs(out_right) * 0.30f) {
                    out_forward = 0.0f;
                }
                return;
            }
            // Stick inside radial deadzone: fall through to keyboard so a resting/drifting
            // controller cannot inject a phantom right/forward component.
        }
    }

    if (GetAsyncKeyState('W') & 0x8000) out_forward += 1.0f;
    if (GetAsyncKeyState('S') & 0x8000) out_forward -= 1.0f;
    if (GetAsyncKeyState('D') & 0x8000) out_right += 1.0f;
    if (GetAsyncKeyState('A') & 0x8000) out_right -= 1.0f;

    // Final guard: anything under ~0.1 (numerical noise, diag-normalization residue)
    // is treated as zero. This is what kept `rightIn=1.00` from appearing on a pure
    // backward dodge in the post-roll tail-loco reseed.
    if (std::abs(out_right) < 0.1f) out_right = 0.0f;
    if (std::abs(out_forward) < 0.1f) out_forward = 0.0f;
}

inline float GetTrueCameraYaw(RE::PlayerCharacter* a_player) {
    if (auto* cam = RE::PlayerCamera::GetSingleton()) {
        if (cam->cameraRoot) {
            const auto& mat = cam->cameraRoot->world.rotate;
            float forwardX = mat.entry[0][1];
            float forwardY = mat.entry[1][1];
            if ((forwardX * forwardX + forwardY * forwardY) > 0.0001f) {
                float yaw = std::atan2(forwardX, forwardY);
                if (yaw < 0.0f) yaw += 6.2831853f;
                return yaw;
            }
        }
        return cam->yaw;
    }
    return a_player ? a_player->data.angle.z : 0.0f;
}

// =========================================================================
// AUDIO, SLOW-TIME HIT-STOP & VISUAL FEEDBACK HELPERS
// =========================================================================
inline void SetGlobalTimeMultiplier(float a_mult) {
    REL::Relocation<float*> g_timeMultiplier{ RELOCATION_ID(511883, 388443) };
    if (g_timeMultiplier.address() != 0) {
        *g_timeMultiplier = a_mult;
    }
}

inline void ForceRestoreNormalTime() {
    g_slowTimeActive = false;
    g_slowTimeRestoreTimer = 0.0f;
    g_dodgeSlowTimeActive = false;
    g_dodgeSlowTimeStartMs = 0;
    g_dodgeSlowTimeEndMs = 0;
    SetGlobalTimeMultiplier(1.0f);
}

namespace DodgePoseEngine { bool HasExternalBlendingMod(); }

inline void TriggerDodgeSlowTime() {
    if (DodgePoseEngine::HasExternalBlendingMod() && Settings::slowMoPriority == 1) return;
    if (!Settings::enablePerfectDodge || Settings::dodgeSlowTimeDuration <= 0.005f) return;
    const float speed = std::clamp(Settings::dodgeSlowTimeSpeed, 0.05f, 0.95f);
    const auto now = GetCurrentTimeMs();
    const auto durationMs = static_cast<std::int64_t>(Settings::dodgeSlowTimeDuration * 1000.0f);
    g_dodgeSlowTimeStartMs = now;
    g_dodgeSlowTimeEndMs = now + durationMs;
    g_dodgeSlowTimeActive = true;
    SetGlobalTimeMultiplier(speed);
}

class MenuWatcher : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
public:
    static MenuWatcher* GetSingleton() {
        static MenuWatcher singleton;
        return &singleton;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
        if (a_event && a_event->opening) {
            ForceRestoreNormalTime();
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

inline void PlayFeedbackSound(RE::FormID a_soundFormID) {
    if (!Settings::enableFeedbackCues || a_soundFormID == 0) return;
    if (auto* audioMgr = RE::BSAudioManager::GetSingleton()) {
        audioMgr->Play(a_soundFormID);
    }
}

inline void TriggerPerfectBlockFeedback(RE::Actor* a_defender, bool a_playSound = true) {
    if (!Settings::enableFeedbackCues) return;
    if (a_playSound) {
        PlayFeedbackSound(SOUND_PERFECT_BLOCK);
    }
    if (a_defender && a_defender->IsPlayerRef() && Settings::enablePerfectBlockSlowTime && Settings::fPerfectBlockSlowTimeSec > 0.005f) {
        g_slowTimeRestoreTimer = Settings::fPerfectBlockSlowTimeSec;
        g_slowTimeActive = true;
        SetGlobalTimeMultiplier(0.25f);
    }
}

inline bool IsActorSwimming(RE::Actor* a_actor) {
    if (!a_actor) return false;
    if (auto* state = a_actor->AsActorState()) {
        if (state->IsSwimming()) return true;
    }
    if (auto* charCtrl = a_actor->GetCharController()) {
        if (charCtrl->context.currentState == RE::hkpCharacterStateType::kSwimming ||
            charCtrl->wantState == RE::hkpCharacterStateType::kSwimming) {
            return true;
        }
    }
    return false;
}

inline bool IsActorInWaterOrSwimming(RE::Actor* a_actor) {
    return IsActorSwimming(a_actor);
}

inline bool IsActorInMidAir(RE::Actor* a_actor) {
    if (!a_actor) return false;
    if (a_actor->IsInMidair()) return true;
    if (auto* charCtrl = a_actor->GetCharController()) {
        if (charCtrl->fallTime > 0.12f) return true;
    }
    return false;
}

inline float GetBlockSkillReductionMultiplier(RE::Actor* a_defender) {
    if (!Settings::bEnableBlockSkillScaling || !a_defender) return 1.0f;
    auto* avOwner = a_defender->AsActorValueOwner();
    if (!avOwner) return 1.0f;

    float blockSkill = std::clamp(avOwner->GetActorValue(RE::ActorValue::kBlock), 0.0f, 200.0f);
    float reductionPct = std::clamp(blockSkill * Settings::blockSkillReductionPerLevelPct, 0.0f, 90.0f);
    return 1.0f - (reductionPct / 100.0f);
}

inline void ExecuteBlockHitAnimationNow(RE::Actor* a_defender) {
    if (!IsValidCombatant(a_defender) || !a_defender->IsPlayerRef()) return;
    if (GetCurrentTimeMs() < g_suppressBlockRestartUntilMs) {
        return;
    }
    g_lastDisruptionMs = GetCurrentTimeMs();
    g_lastBlockHitMs = g_lastDisruptionMs;

    if (IsPureMageOrStaffLoadout(a_defender)) {
        return;
    }

    auto* leftHand = a_defender->GetEquippedObject(true);
    bool hasShield = (leftHand && leftHand->IsArmor());

    a_defender->SetGraphVariableBool("bIsShield", hasShield);
    a_defender->NotifyAnimationGraph("blockHitStart");
}

inline void PlayBlockHitAnimation(RE::Actor* a_defender) {
    if (!IsValidCombatant(a_defender)) return;
    if (IsPureMageOrStaffLoadout(a_defender)) return;

    // For NPCs, Skyrim's native _ProcessHitData automatically triggers clean recoil via kBlocked flag.
    // Only queue the delayed block-hit recoil for the player character to avoid animation state corruption on NPCs.
    if (a_defender->IsPlayerRef()) {
        if (GetCurrentTimeMs() < g_suppressBlockRestartUntilMs) {
            return;
        }
        g_pendingPlayerBlockHitAnim.store(true, std::memory_order_relaxed);
    }
}

// =========================================================================
// MAIN-THREAD ARROW REFLECTION & NATURAL NORMAL-BLOCK DEFLECTION PHYSICS
// =========================================================================
class ReflectedArrowManager {
public:
    struct TrackedReflection {
        RE::FormID projFormID{ 0 };
        RE::FormID blockerFormID{ 0 };
        RE::FormID targetFormID{ 0 };
        RE::NiPoint3 currentPos{ 0.0f, 0.0f, 0.0f };
        RE::NiPoint3 dir{ 0.0f, 1.0f, 0.0f };
        RE::NiPoint3 vel{ 0.0f, 0.0f, 0.0f };
        float spinPitch{ 0.0f };
        float spinYaw{ 0.0f };
        float speed{ 3200.0f };
        float damage{ 30.0f };
        float remainingLifetime{ 2.5f };
        bool initializedOnMainThread{ false };
        bool returnToSender{ false };
    };

    static ReflectedArrowManager& GetSingleton() {
        static ReflectedArrowManager singleton;
        return singleton;
    }

    static void StripProjectileTrails(RE::Projectile* a_proj) {
        if (!a_proj) return;
        auto& rt = a_proj->GetProjectileRuntimeData();
        rt.flags.reset(RE::Projectile::Flags::kCanStartTrails);
        rt.flags.reset(RE::Projectile::Flags::kIsTracer);

        auto* root = a_proj->Get3D();
        if (!root) return;

        auto containsInsensitive = [](std::string_view a_haystack, std::string_view a_needle) {
            if (a_haystack.size() < a_needle.size()) return false;
            for (size_t i = 0; i <= a_haystack.size() - a_needle.size(); ++i) {
                bool match = true;
                for (size_t j = 0; j < a_needle.size(); ++j) {
                    if (std::tolower(static_cast<unsigned char>(a_haystack[i + j])) !=
                        std::tolower(static_cast<unsigned char>(a_needle[j]))) {
                        match = false;
                        break;
                    }
                }
                if (match) return true;
            }
            return false;
        };

        std::vector<RE::NiAVObject*> stack;
        stack.push_back(root);
        while (!stack.empty()) {
            RE::NiAVObject* obj = stack.back();
            stack.pop_back();
            if (!obj) continue;

            const char* rttiName = (obj->GetRTTI() && obj->GetRTTI()->GetName()) ? obj->GetRTTI()->GetName() : "";
            const char* objName = obj->name.c_str() ? obj->name.c_str() : "";
            if (containsInsensitive(rttiName, "ParticleSystem") ||
                containsInsensitive(objName, "trail") ||
                containsInsensitive(objName, "ribbon") ||
                containsInsensitive(objName, "streak")) {
                obj->SetAppCulled(true);
            }

            if (auto* node = obj->AsNode()) {
                for (auto& child : node->GetChildren()) {
                    if (child) stack.push_back(child.get());
                }
            }
        }
    }

    static float ComputeProjectileDamage(RE::Projectile* a_proj, RE::Actor* a_shooter) {
        if (!a_proj) return 0.0f;
        auto& rt = a_proj->GetProjectileRuntimeData();
        float dmg = rt.weaponDamage;
        if (dmg < 5.0f) {
            dmg = 0.0f;
            if (rt.weaponSource) {
                dmg += static_cast<float>(rt.weaponSource->GetAttackDamage());
            }
            if (rt.ammoSource) {
                dmg += rt.ammoSource->GetRuntimeData().data.damage;
            }
            if (dmg < 15.0f && a_shooter) {
                if (auto* weap = a_shooter->GetEquippedObject(false)) {
                    if (auto* weapForm = weap->As<RE::TESObjectWEAP>()) {
                        dmg += static_cast<float>(weapForm->GetAttackDamage());
                    }
                }
            }
        }
        return (std::max)(0.0f, dmg);
    }

    void QueueDeflection(RE::Actor* a_blocker, RE::Projectile* a_projectile, bool a_returnToSender) {
        if (!a_projectile || !IsValidCombatant(a_blocker)) return;

        auto& rt = a_projectile->GetProjectileRuntimeData();
        rt.flags.reset(RE::Projectile::Flags::kProcessedImpacts);

        RE::Actor* shooterActor = nullptr;
        if (auto shooterRef = rt.shooter.get()) {
            shooterActor = shooterRef->As<RE::Actor>();
        }

        float dmg = ComputeProjectileDamage(a_projectile, shooterActor);
        rt.weaponDamage = dmg;

        float currentSpeed = std::sqrt(
            rt.linearVelocity.x * rt.linearVelocity.x +
            rt.linearVelocity.y * rt.linearVelocity.y +
            rt.linearVelocity.z * rt.linearVelocity.z);
        if (currentSpeed < 2400.0f) {
            currentSpeed = 3400.0f;
        }

        float blockerYaw = a_blocker->data.angle.z;
        RE::NiPoint3 guardPos = a_blocker->GetPosition();
        guardPos.x += std::sin(blockerYaw) * 55.0f;
        guardPos.y += std::cos(blockerYaw) * 55.0f;
        guardPos.z += 82.0f;

        RE::NiPoint3 startPos = guardPos;
        if (!a_returnToSender) {
            RE::NiPoint3 hitPos = a_projectile->GetPosition();
            RE::NiPoint3 blockerPos = a_blocker->GetPosition();
            float fwdX = std::sin(blockerYaw);
            float fwdY = std::cos(blockerYaw);
            float dx = hitPos.x - blockerPos.x;
            float dy = hitPos.y - blockerPos.y;
            float fwdDist = dx * fwdX + dy * fwdY;
            if (fwdDist < 55.0f) {
                hitPos.x += fwdX * (55.0f - fwdDist);
                hitPos.y += fwdY * (55.0f - fwdDist);
            }
            float rightX = std::cos(blockerYaw);
            float rightY = -std::sin(blockerYaw);
            float sideDist = dx * rightX + dy * rightY;
            if (std::abs(sideDist) > 25.0f) {
                float clampedSide = std::clamp(sideDist, -25.0f, 25.0f);
                hitPos.x += rightX * (clampedSide - sideDist);
                hitPos.y += rightY * (clampedSide - sideDist);
            }
            float relZ = hitPos.z - blockerPos.z;
            if (relZ < 65.0f || relZ > 105.0f) {
                hitPos.z = blockerPos.z + 82.0f;
            }
            startPos = hitPos;
            rt.weaponDamage = 0.0f;
            StripProjectileTrails(a_projectile);
        }

        rt.linearVelocity = { 0.0f, 0.0f, 0.0f };
        rt.velocity = { 0.0f, 0.0f, 0.0f };
        a_projectile->SetPosition(startPos);

        TrackedReflection entry;
        entry.projFormID = a_projectile->GetFormID();
        entry.blockerFormID = a_blocker->GetFormID();
        entry.targetFormID = (IsValidCombatant(shooterActor) && shooterActor != a_blocker)
                                 ? shooterActor->GetFormID()
                                 : 0;
        entry.currentPos = startPos;
        entry.returnToSender = a_returnToSender && (entry.targetFormID != 0);
        entry.speed = entry.returnToSender ? (std::max)(currentSpeed * 1.25f, 2000.0f) : currentSpeed;
        entry.damage = dmg;
        entry.remainingLifetime = entry.returnToSender ? 2.2f : 0.55f;
        entry.initializedOnMainThread = false;

        std::lock_guard<std::mutex> lock(_mtx);
        _active.erase(
            std::remove_if(_active.begin(), _active.end(),
                           [&](const TrackedReflection& r) { return r.projFormID == entry.projFormID; }),
            _active.end());
        _active.push_back(entry);
    }

    void UpdateMainThread(float a_delta) {
        std::lock_guard<std::mutex> lock(_mtx);
        if (_active.empty()) return;

        for (auto it = _active.begin(); it != _active.end();) {
            it->remainingLifetime -= a_delta;
            if (it->remainingLifetime <= 0.0f) {
                it = _active.erase(it);
                continue;
            }

            auto* projForm = RE::TESForm::LookupByID(it->projFormID);
            auto* proj = projForm ? projForm->As<RE::Projectile>() : nullptr;
            auto* blockerForm = RE::TESForm::LookupByID(it->blockerFormID);
            auto* blocker = blockerForm ? blockerForm->As<RE::Actor>() : nullptr;

            if (!proj || proj->IsDisabled() || proj->IsDeleted() || !IsValidCombatant(blocker)) {
                it = _active.erase(it);
                continue;
            }

            auto& rt = proj->GetProjectileRuntimeData();
            rt.flags.reset(RE::Projectile::Flags::kProcessedImpacts);

            if (!it->returnToSender) {
                StripProjectileTrails(proj);
                if (!it->initializedOnMainThread) {
                    it->initializedOnMainThread = true;
                    float yaw = blocker->data.angle.z;
                    RE::NiPoint3 blockerPos = blocker->GetPosition();
                    float fwdX = std::sin(yaw);
                    float fwdY = std::cos(yaw);
                    if (it->currentPos.x == 0.0f && it->currentPos.y == 0.0f) {
                        it->currentPos = blockerPos;
                        it->currentPos.x += fwdX * 55.0f;
                        it->currentPos.y += fwdY * 55.0f;
                        it->currentPos.z += 82.0f;
                    } else {
                        float dx = it->currentPos.x - blockerPos.x;
                        float dy = it->currentPos.y - blockerPos.y;
                        float fwdDist = dx * fwdX + dy * fwdY;
                        if (fwdDist < 55.0f) {
                            it->currentPos.x += fwdX * (55.0f - fwdDist);
                            it->currentPos.y += fwdY * (55.0f - fwdDist);
                        }
                    }
                    float sideSign = ((proj->GetFormID() & 1) != 0) ? 1.0f : -1.0f;
                    float deflectAngle = yaw + (sideSign * 0.95f);
                    constexpr float kOutSpeed = 210.0f;
                    it->vel = {
                        std::sin(deflectAngle) * kOutSpeed,
                        std::cos(deflectAngle) * kOutSpeed,
                        75.0f
                    };
                    it->spinPitch = 9.5f;
                    it->spinYaw = sideSign * 11.0f;
                    proj->data.angle.z = deflectAngle;
                    proj->data.angle.x = -0.35f;
                }

                it->vel.z -= 680.0f * a_delta;
                it->currentPos.x += it->vel.x * a_delta;
                it->currentPos.y += it->vel.y * a_delta;
                it->currentPos.z += it->vel.z * a_delta;
                proj->data.angle.x += it->spinPitch * a_delta;
                proj->data.angle.z += it->spinYaw * a_delta;

                rt.weaponDamage = 0.0f;
                rt.linearVelocity = it->vel;
                rt.velocity = it->vel;

                float groundZ = blocker->GetPosition().z + 4.0f;
                if (it->currentPos.z <= groundZ || it->remainingLifetime <= 0.0f) {
                    it->currentPos.z = (std::max)(it->currentPos.z, groundZ);
                    proj->SetPosition(it->currentPos);
                    rt.linearVelocity = { 0.0f, 0.0f, 0.0f };
                    rt.velocity = { 0.0f, 0.0f, 0.0f };
                    it = _active.erase(it);
                    continue;
                }

                proj->SetPosition(it->currentPos);
                ++it;
                continue;
            }

            auto* targetForm = RE::TESForm::LookupByID(it->targetFormID);
            auto* target = targetForm ? targetForm->As<RE::Actor>() : nullptr;
            if (!IsValidCombatant(target)) {
                it = _active.erase(it);
                continue;
            }

            RE::NiPoint3 targetTorso = target->GetPosition();
            float heightOffset = (target->GetHeight() > 10.0f) ? (target->GetHeight() * 0.62f) : 66.0f;
            targetTorso.z += heightOffset;

            if (!it->initializedOnMainThread) {
                it->initializedOnMainThread = true;

                if (it->currentPos.x == 0.0f && it->currentPos.y == 0.0f) {
                    float yaw = blocker->data.angle.z;
                    it->currentPos = blocker->GetPosition();
                    it->currentPos.x += std::sin(yaw) * 45.0f;
                    it->currentPos.y += std::cos(yaw) * 45.0f;
                    it->currentPos.z += 64.0f;
                }

                float dx = targetTorso.x - it->currentPos.x;
                float dy = targetTorso.y - it->currentPos.y;
                float dz = targetTorso.z - it->currentPos.z;
                float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (dist > 1.0f) {
                    it->dir = { dx / dist, dy / dist, dz / dist };
                } else {
                    float yaw = blocker->data.angle.z;
                    it->dir = { std::sin(yaw), std::cos(yaw), 0.0f };
                }

                rt.shooter = blocker->GetHandle();
                rt.desiredTarget = target->GetHandle();
                rt.weaponDamage = it->damage;
            } else {
                float dx = targetTorso.x - it->currentPos.x;
                float dy = targetTorso.y - it->currentPos.y;
                float dz = targetTorso.z - it->currentPos.z;
                float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (dist > 1.0f) {
                    it->dir = { dx / dist, dy / dist, dz / dist };
                }

                float step = it->speed * a_delta;

                if (dist <= (std::max)(step + 24.0f, 52.0f)) {
                    if (auto* avOwner = target->AsActorValueOwner()) {
                        DamageAV(avOwner, RE::ActorValue::kHealth, it->damage);
                    }

                    if (auto* cell = target->GetParentCell(); cell && cell->IsAttached()) {
                        const char* sparkModel = (g_bladeClashImpactData && g_bladeClashImpactData->GetModel() && g_bladeClashImpactData->GetModel()[0] != '\0')
                            ? g_bladeClashImpactData->GetModel()
                            : "Effects\\ImpactEffects\\ImpactSpark01.nif";
                        const float dur = (g_bladeClashImpactData && g_bladeClashImpactData->data.effectDuration > 0.05f)
                            ? g_bladeClashImpactData->data.effectDuration
                            : 1.0f;
                        RE::NiPoint3 sparkDir{ -it->dir.x, -it->dir.y, -it->dir.z };
                        RE::BSTempEffectParticle::Spawn(cell, dur, sparkModel, sparkDir, targetTorso, 1.0f, 7, nullptr);
                    }
                    if (g_bladeClashImpact) {
                        if (auto* impactMgr = RE::BGSImpactManager::GetSingleton()) {
                            RE::NiPoint3 impactDir{ -it->dir.x, -it->dir.y, -it->dir.z };
                            impactMgr->PlayImpactEffect(target, g_bladeClashImpact, "NPC Spine1 [Spn1]", impactDir, 64.0f, false, true);
                        }
                    }
                    target->SetGraphVariableFloat("staggerDirection", 0.0f);
                    target->SetGraphVariableFloat("StaggerMagnitude", 0.35f);
                    target->NotifyAnimationGraph("staggerStart");

                    proj->SetPosition(targetTorso);
                    rt.linearVelocity = { 0.0f, 0.0f, 0.0f };
                    rt.velocity = { 0.0f, 0.0f, 0.0f };
                    rt.desiredTarget.reset();
                    if (auto* root3D = proj->Get3D()) {
                        root3D->SetAppCulled(true);
                        if (root3D->parent) {
                            root3D->parent->DetachChild(root3D);
                        }
                    }
                    proj->Disable();
                    proj->SetDelete(true);

                    it = _active.erase(it);
                    continue;
                }

                it->currentPos.x += it->dir.x * step;
                it->currentPos.y += it->dir.y * step;
                it->currentPos.z += it->dir.z * step;
            }

            RE::NiPoint3 vel{ it->dir.x * it->speed, it->dir.y * it->speed, it->dir.z * it->speed };
            rt.linearVelocity = vel;
            rt.velocity = vel;

            float horizDist = std::sqrt(it->dir.x * it->dir.x + it->dir.y * it->dir.y);
            proj->data.angle.z = std::atan2(it->dir.x, it->dir.y);
            proj->data.angle.x = -std::atan2(it->dir.z, horizDist);
            proj->SetPosition(it->currentPos);

            ++it;
        }
    }

private:
    std::vector<TrackedReflection> _active;
    std::mutex _mtx;
};

inline void DeflectProjectileOffWeapon(RE::Actor* a_blocker, RE::Projectile* a_projectile, bool a_returnToSender) {
    ReflectedArrowManager::GetSingleton().QueueDeflection(a_blocker, a_projectile, a_returnToSender);
}

inline float GetDifficultyMultiplierToPlayer() {
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player) return 1.0f;

    std::int32_t diff = player->GetGameStatsData().difficulty;
    const char* gmstName = "fDiffMultHPToPCA";
    switch (diff) {
        case 0: gmstName = "fDiffMultHPToPCVE"; break; // Novice: 0.5x
        case 1: gmstName = "fDiffMultHPToPCE";  break; // Apprentice: 0.75x
        case 2: gmstName = "fDiffMultHPToPCA";  break; // Adept: 1.0x
        case 3: gmstName = "fDiffMultHPToPCH";  break; // Expert: 1.5x
        case 4: gmstName = "fDiffMultHPToPCVH"; break; // Master: 2.0x
        case 5: gmstName = "fDiffMultHPToPCL";  break; // Legendary: 3.0x
        default: break;
    }

    if (auto* gmst = RE::GameSettingCollection::GetSingleton()) {
        if (auto* s = gmst->GetSetting(gmstName)) {
            return s->GetFloat();
        }
    }
    constexpr float fallbacks[] = { 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f };
    return (diff >= 0 && diff <= 5) ? fallbacks[diff] : 1.0f;
}

inline float GetPhysicalArmorReductionMultiplier(RE::Actor* a_defender) {
    if (!a_defender) return 1.0f;
    auto* avo = a_defender->AsActorValueOwner();
    if (!avo) return 1.0f;

    float armorRating = avo->GetActorValue(RE::ActorValue::kDamageResist);
    float maxReduction = 0.80f;
    float armorFactor = 0.0012f;
    if (auto* gmst = RE::GameSettingCollection::GetSingleton()) {
        if (auto* s = gmst->GetSetting("fMaxArmorRating")) maxReduction = s->GetFloat() * 0.01f;
        if (auto* s = gmst->GetSetting("fArmorFactor")) armorFactor = s->GetFloat();
    }
    float reduction = std::clamp(armorRating * armorFactor, 0.0f, maxReduction);
    return 1.0f - reduction;
}

// =========================================================================
// WARD SPELL PROJECTILE, MAGICKA DRAIN & PARTICLE / TEMP-EFFECT CLEANUP
// =========================================================================
namespace WardCleanup {
    struct PendingSpellKill {
        RE::FormID projFormID{ 0 };
        RE::FormID defenderFormID{ 0 };
        std::uint32_t projHandle{ 0 };
        RE::NiPoint3 impactPos{ 0.0f, 0.0f, 0.0f };
        float spellDamage{ 25.0f };
        bool isConcentration{ false };
        std::int64_t expireTimeMs{ 0 };
        bool killedOnMainThread{ false };
    };

    inline std::mutex g_mtx;
    inline std::vector<PendingSpellKill> g_pending;

    // Projectile FormIDs are recycled by the engine. An absorbed projectile's id used to stay in the
    // "already deflected" set, so a LATER spell that reused that id was silently swallowed (collision reset,
    // no ward hit, no magicka charged). Ids are queued here once the projectile is really gone.
    inline std::mutex g_forgetMtx;
    inline std::vector<RE::FormID> g_forgetDeflected;

    // Extract the true spell + explosion damage BEFORE rt.spell and rt.explosion are cleared
    // Fraction of the defender's resistances that the ward factors into its damage estimate.
    // Slider 0-80 %: at 50 %, a -20 % fire resistance counts as -10 % -> the ward charges 10 % MORE;
    // +40 % resistance counts as +20 % -> 20 % LESS. Elemental resistance (from each hostile effect's own
    // resist variable, magnitude-weighted) and Resist Magic are applied separately, like the game does.
    // An effect only counts as damage if it is hostile AND reduces health / magicka / stamina. The log showed
    // 'Intense Flames Fear' (a fear LEVEL of 99, flagged hostile) being added to Firebolt's 25 damage = 124.
    inline bool IsDamagingEffect(const RE::Effect* a_eff) {
        if (!a_eff || !a_eff->baseEffect || !a_eff->baseEffect->IsHostile()) return false;
        const auto arch = a_eff->baseEffect->GetArchetype();
        if (arch != RE::EffectArchetypes::ArchetypeID::kValueModifier &&
            arch != RE::EffectArchetypes::ArchetypeID::kDualValueModifier &&
            arch != RE::EffectArchetypes::ArchetypeID::kAbsorb) {
            return false;
        }
        const auto pav = a_eff->baseEffect->data.primaryAV;
        return pav == RE::ActorValue::kHealth;
    }

    inline float ComputeWardResistMultiplier(RE::Actor* a_defender, RE::MagicItem* a_spell) {
        const float influence = std::clamp(Settings::wardResistInfluencePct, 0.0f, 100.0f) / 100.0f;
        if (influence <= 0.0f || !a_defender || !a_spell) return 1.0f;
        auto* avo = a_defender->AsActorValueOwner();
        if (!avo) return 1.0f;

        float weighted = 0.0f, totalMag = 0.0f;
        for (auto* eff : a_spell->effects) {
            if (!IsDamagingEffect(eff) || eff->effectItem.magnitude <= 0.0f) continue;
            float res = 0.0f;
            const auto av = eff->baseEffect->data.resistVariable;
            if (av != RE::ActorValue::kNone && av != RE::ActorValue::kResistMagic) {
                res = avo->GetActorValue(av);
            }
            weighted += eff->effectItem.magnitude * res;
            totalMag += eff->effectItem.magnitude;
        }
        const float elemPct = totalMag > 0.0f ? (weighted / totalMag) : 0.0f;
        const float magicPct = avo->GetActorValue(RE::ActorValue::kResistMagic);

        const float elemMult = 1.0f - influence * (std::clamp(elemPct, -100.0f, 85.0f) / 100.0f);
        const float magicMult = 1.0f - influence * (std::clamp(magicPct, -100.0f, 85.0f) / 100.0f);
        const float mult = (std::max)(0.0f, elemMult * magicMult);

        ModLogInfo("[WardDbg] resist: influence={:.0f}% elementalResist={:.1f}% magicResist={:.1f}% -> damage multiplier {:.3f}",
                        influence * 100.0f, elemPct, magicPct, mult);
        return mult;
    }

    inline float ComputeSpellProjectileDamage(RE::Projectile* a_proj, bool& out_isConcentration, RE::Actor* a_defender = nullptr) {
        out_isConcentration = false;
        if (!a_proj) return Settings::minMagickaDrain;

        auto& rt = a_proj->GetProjectileRuntimeData();
        auto* spell = rt.spell;

        float explosionDmg = (rt.explosion && rt.explosion->data.damage > 0.0f) ? rt.explosion->data.damage : 0.0f;
        float hostileMag = 0.0f;
        float anyMag = 0.0f;
        float result = 0.0f;
        const char* source = "fallback";

        if (spell) {
            out_isConcentration = (spell->GetCastingType() == RE::MagicSystem::CastingType::kConcentration);

            // Only count HOSTILE effects. Summing every effect (slows, fear levels, utility effects...) and flooring
            // the result at 15-25 made every absorbed spell cost far more magicka than the damage it would have done.
            for (auto* eff : spell->effects) {
                if (!eff || eff->effectItem.magnitude <= 0.0f) continue;
                const bool damaging = IsDamagingEffect(eff);
                anyMag += eff->effectItem.magnitude;
                if (damaging) hostileMag += eff->effectItem.magnitude;
                ModLogInfo("[WardDbg]   effect '{}' magnitude={:.1f} duration={} primaryAV={} arch={} -> {}",
                                eff->baseEffect ? eff->baseEffect->GetName() : "?", eff->effectItem.magnitude,
                                eff->effectItem.duration,
                                eff->baseEffect ? static_cast<int>(eff->baseEffect->data.primaryAV) : -1,
                                eff->baseEffect ? static_cast<int>(eff->baseEffect->GetArchetype()) : -1,
                                damaging ? "COUNTED as damage" : "ignored");
            }
            const float mag = hostileMag;

            if (out_isConcentration) {
                // magnitude per second; ProcessMagickaHit converts it to the charged interval
                result = mag > 0.0f ? mag : 4.0f;
                source = "concentration magnitude/sec";
            } else if (mag > 0.0f || explosionDmg > 0.0f) {
                result = (std::max)(mag, explosionDmg);
                source = (explosionDmg > mag) ? "explosion damage" : "effect magnitude";
            }
        }

        if (result <= 0.0f) {
            if (explosionDmg > 0.0f) { result = explosionDmg; source = "explosion damage (no spell)"; }
            else if (rt.weaponDamage > 0.0f) { result = rt.weaponDamage; source = "projectile weaponDamage"; }
            else { result = Settings::minMagickaDrain; source = "default floor"; }
        }

        if (spell && a_defender) {
            result *= ComputeWardResistMultiplier(a_defender, spell);
            if (a_defender->IsPlayerRef()) {
                result *= GetDifficultyMultiplierToPlayer();
            }
        }

        ModLogInfo("[WardDbg] spell damage estimate: spell='{}' formID={:08X} concentration={} damagingEffectsSum={:.1f} allEffectsSum={:.1f} explosionDamage={:.1f} projWeaponDamage={:.1f} -> using {:.1f} ({})",
                        spell ? spell->GetName() : "none", spell ? spell->GetFormID() : 0, out_isConcentration,
                        hostileMag, anyMag, explosionDmg, rt.weaponDamage, result, source);
        return result;
    }

    // Recursively cull, zero-scale, and halt all controllers/lights/particles in the projectile's 3D tree
    inline void PurgeProjectileSceneGraph(RE::NiAVObject* a_obj) {
        if (!a_obj) return;

        a_obj->SetAppCulled(true);
        a_obj->local.scale = 0.0f;

        for (RE::NiTimeController* ctrl = a_obj->GetControllers(); ctrl; ctrl = ctrl->next.get()) {
            ctrl->Stop();
        }

        if (auto* node = a_obj->AsNode()) {
            for (auto& child : node->GetChildren()) {
                if (child) {
                    PurgeProjectileSceneGraph(child.get());
                }
            }
        }
    }

    // Call Projectile::Kill() to natively clean up sound handles, lights, and Havok bodies
    inline void CallProjectileKill(RE::Projectile* a_proj) {
        if (!a_proj) return;
        a_proj->Kill();
    }

    // Expire any ReferenceEffect attached to the projectile handle without touching unrelated world particles
    inline void SweepTempEffects(std::uint32_t a_projHandle, const RE::NiPoint3& a_impactPos) {
        (void)a_impactPos;
        auto* lists = RE::ProcessLists::GetSingleton();
        if (!lists || a_projHandle == 0) return;

        int expiredCount = 0;
        auto expireEffectList = [&](auto& a_list, RE::BSSpinLock& a_lock) {
            RE::BSSpinLockGuard lock(a_lock);
            for (auto& effPtr : a_list) {
                RE::BSTempEffect* raw = effPtr.get();
                if (!raw) continue;

                if (auto* refEff = raw->As<RE::ReferenceEffect>()) {
                    const auto h = refEff->target.native_handle();
                    if (h == a_projHandle || (h != 0 && !refEff->target.get())) {
                        refEff->finished = true;
                        refEff->age = refEff->lifetime + 1.0f;
                        ++expiredCount;
                        if (auto* root = refEff->Get3D()) {
                            PurgeProjectileSceneGraph(root);
                        }
                    }
                }
            }
        };

        if constexpr (requires { lists->magicEffects; lists->magicEffectsLock; }) {
            expireEffectList(lists->magicEffects, lists->magicEffectsLock);
        }
        if constexpr (requires { lists->interfaceEffects; lists->interfaceEffectsLock; }) {
            expireEffectList(lists->interfaceEffects, lists->interfaceEffectsLock);
        }
        if (expiredCount > 0) {
            ModLogInfo("[WardCleanup] temp-effect sweep expired {} leftover effect(s) for projectile handle {:08X}",
                            expiredCount, a_projHandle);
        }
    }

    inline void QueueAbsorbedProjectile(RE::Actor* a_defender, RE::Projectile* a_proj, const RE::NiPoint3& a_impactPos,
                                        float a_spellDamage, bool a_isConcentration) {
        if (!a_proj) return;
        PendingSpellKill entry;
        entry.projFormID = a_proj->GetFormID();
        entry.defenderFormID = a_defender ? a_defender->GetFormID() : 0;
        entry.projHandle = a_proj->GetHandle().native_handle();
        entry.impactPos = a_impactPos;
        entry.spellDamage = a_spellDamage;
        entry.isConcentration = a_isConcentration;
        entry.expireTimeMs = GetCurrentTimeMs() + 250;
        entry.killedOnMainThread = false;

        std::lock_guard<std::mutex> lock(g_mtx);
        // Prevent duplicate queueing for the exact same projectile FormID
        for (const auto& existing : g_pending) {
            if (existing.projFormID == entry.projFormID) {
                return;
            }
        }
        if (g_pending.size() > 64) g_pending.clear();
        g_pending.push_back(entry);
    }

    inline std::vector<PendingSpellKill> PopUnprocessedMainThreadKills() {
        std::vector<PendingSpellKill> out;
        std::lock_guard<std::mutex> lock(g_mtx);
        for (auto& item : g_pending) {
            if (!item.killedOnMainThread) {
                item.killedOnMainThread = true;
                out.push_back(item);
            }
        }
        return out;
    }

    inline void SweepExpiredEntries() {
        std::lock_guard<std::mutex> lock(g_mtx);
        if (g_pending.empty()) return;
        const auto now = GetCurrentTimeMs();
        for (auto it = g_pending.begin(); it != g_pending.end();) {
            if (now >= it->expireTimeMs) {
                SweepTempEffects(it->projHandle, it->impactPos);
                {
                    std::lock_guard<std::mutex> forgetLock(g_forgetMtx);
                    g_forgetDeflected.push_back(it->projFormID);
                }
                it = g_pending.erase(it);
            } else {
                ++it;
            }
        }
    }
}

inline void AbsorbSpellIntoWard(RE::Actor* a_defender, RE::Projectile* a_projectile) {
    if (!a_projectile) return;

    auto& rt = a_projectile->GetProjectileRuntimeData();

    // 1) Compute true spell + explosion damage BEFORE clearing rt.spell and rt.explosion!
    bool isConcentration = false;
    float spellDamage = WardCleanup::ComputeSpellProjectileDamage(a_projectile, isConcentration, a_defender);

    // 2) Immediately halt all velocity and mark impacts processed so Havok stops stepping it this frame
    rt.linearVelocity = { 0.0f, 0.0f, 0.0f };
    rt.velocity = { 0.0f, 0.0f, 0.0f };
    rt.weaponDamage = 0.0f;
    rt.flags.set(RE::Projectile::Flags::kProcessedImpacts);
    rt.flags.set(RE::Projectile::Flags::kDestroyed);

    // 3) Record the impact position for particle cleanup before moving/hiding
    RE::NiPoint3 impactPos = a_projectile->GetPosition();
    if (a_defender && IsValidCombatant(a_defender)) {
        impactPos = a_defender->GetPosition();
        impactPos.z += 64.0f;
    }

    // 4) Clear explosion and target so Fireball / Ice Storm cannot detonate on removal.
    // DO NOT set rt.spell = nullptr on a live projectile! Active projectiles in ProcessLists are updated
    // by MissileProjectile::Update which dereferences spell without null checks (causing EXCEPTION_ACCESS_VIOLATION).
    rt.explosion = nullptr;
    rt.desiredTarget.reset();

    // 5) Immediately hide and zero-scale all child meshes/particles for the current render frame
    if (auto* root3D = a_projectile->Get3D()) {
        WardCleanup::PurgeProjectileSceneGraph(root3D);
    }

    // 6) Queue main-thread Magicka drain + Projectile::Kill() + Disable() + SetDelete() + temp-effect sweep
    WardCleanup::QueueAbsorbedProjectile(a_defender, a_projectile, impactPos, spellDamage, isConcentration);
}

// =========================================================================
// VANILLA POWER ATTACK STAMINA & INPUT SUPPRESSION
// =========================================================================
inline float g_origStaminaAttackWeaponBase = 20.0f;
inline float g_origStaminaAttackWeaponMult = 1.0f;
inline bool g_capturedOriginalGmsts = false;

inline void SuppressVanillaPowerAttackStamina(bool a_suppress) {
    if (auto* gmst = RE::GameSettingCollection::GetSingleton()) {
        if (auto* baseSetting = gmst->GetSetting("fStaminaAttackWeaponBase")) {
            if (!g_capturedOriginalGmsts && baseSetting->GetFloat() > 0.0f) {
                g_origStaminaAttackWeaponBase = baseSetting->GetFloat();
            }
            baseSetting->data.f = a_suppress ? 0.0f : g_origStaminaAttackWeaponBase;
        }
        if (auto* multSetting = gmst->GetSetting("fStaminaAttackWeaponMult")) {
            if (!g_capturedOriginalGmsts && multSetting->GetFloat() > 0.0f) {
                g_origStaminaAttackWeaponMult = multSetting->GetFloat();
            }
            multSetting->data.f = a_suppress ? 0.0f : g_origStaminaAttackWeaponMult;
        }
        g_capturedOriginalGmsts = true;
    }
}

inline float g_origInitialPowerAttackDelay = 0.25f;
inline bool g_capturedPowerAttackDelay = false;

inline void SuppressVanillaPowerAttackInput(bool a_disable) {
    if (auto* inis = RE::INISettingCollection::GetSingleton()) {
        if (auto* s = inis->GetSetting("fInitialPowerAttackDelay:Controls")) {
            if (!g_capturedPowerAttackDelay && s->GetFloat() < 500.0f) {
                g_origInitialPowerAttackDelay = s->GetFloat();
            }
            s->data.f = a_disable ? 999.0f : g_origInitialPowerAttackDelay;
            g_capturedPowerAttackDelay = true;
        }
    }
}

// =========================================================================
// STAMINA & MAGICKA REGENERATION SUBSYSTEM
// =========================================================================
class Stamina {
public:
    static Stamina& GetSingleton() {
        static Stamina singleton;
        return singleton;
    }

    Stamina* operator->() noexcept { return this; }
    const Stamina* operator->() const noexcept { return this; }

    enum class AttackType {
        kLight,
        kPower,
        kBash,
        kPowerBash
    };

    struct ActorAttackState {
        bool staminaDrained{ false };
        AttackType drainedType{ AttackType::kLight };
        float drainedCost{ 0.0f };
        std::int64_t lastConsumeTimeMs{ 0 };
    };

    static const char* AttackTypeToString(AttackType a_type) {
        switch (a_type) {
        case AttackType::kLight: return "LightAttack";
        case AttackType::kPower: return "PowerAttack";
        case AttackType::kBash: return "Bash";
        case AttackType::kPowerBash: return "PowerBash";
        default: return "Unknown";
        }
    }

    static std::string FormatWeaponInfo(RE::TESObjectWEAP* a_weapon) {
        if (!a_weapon) return "None / Unarmed";
        const char* name = a_weapon->GetName();
        if (!name || name[0] == '\0') name = "<Unnamed Weapon>";
        const char* typeStr = "Unknown";
        switch (a_weapon->GetWeaponType()) {
        case RE::WEAPON_TYPE::kHandToHandMelee: typeStr = "HandToHand"; break;
        case RE::WEAPON_TYPE::kOneHandSword: typeStr = "1H Sword"; break;
        case RE::WEAPON_TYPE::kOneHandDagger: typeStr = "1H Dagger"; break;
        case RE::WEAPON_TYPE::kOneHandAxe: typeStr = "1H War Axe"; break;
        case RE::WEAPON_TYPE::kOneHandMace: typeStr = "1H Mace"; break;
        case RE::WEAPON_TYPE::kTwoHandSword: typeStr = "2H Greatsword"; break;
        case RE::WEAPON_TYPE::kTwoHandAxe: typeStr = "2H Battleaxe/Warhammer"; break;
        case RE::WEAPON_TYPE::kBow: typeStr = "Bow"; break;
        case RE::WEAPON_TYPE::kStaff: typeStr = "Staff"; break;
        case RE::WEAPON_TYPE::kCrossbow: typeStr = "Crossbow"; break;
        default: break;
        }
        return std::format("'{}' (FormID: {:08X}, Type: {}, Weight: {:.1f})", name, a_weapon->GetFormID(), typeStr, a_weapon->GetWeight());
    }

    void OnAttackFinished(RE::Actor* a_actor, const char* a_reason = nullptr) {
        if (!a_actor) return;
        const auto now = GetCurrentTimeMs();
        if (a_actor->IsPlayerRef()) {
            if (_playerAttackState.staminaDrained) {
                const auto elapsed = (now > _playerAttackState.lastConsumeTimeMs) ? (now - _playerAttackState.lastConsumeTimeMs) : 0;
                if (elapsed < 100) {
                    StaminaLogInfo("[StaminaDbg] [Player] IGNORED early attack finish event '{}' (activeFor={:.0f}ms < 100ms) to prevent double drain.",
                                   a_reason ? a_reason : "Unknown", static_cast<float>(elapsed));
                    return;
                }
                float dur = static_cast<float>(elapsed);
                StaminaLogInfo("[StaminaDbg] [Player] Attack FINISHED (reason='{}', type='{}', cost={:.1f}, activeFor={:.0f}ms) -> ready for next attack.",
                               a_reason ? a_reason : "Unknown",
                               AttackTypeToString(_playerAttackState.drainedType),
                               _playerAttackState.drainedCost,
                               dur);
            }
            _playerAttackState.staminaDrained = false;
        } else {
            std::scoped_lock lock(_npcAttackMutex);
            auto it = _npcAttackStateMap.find(a_actor->GetFormID());
            if (it != _npcAttackStateMap.end()) {
                if (it->second.staminaDrained) {
                    const auto elapsed = (now > it->second.lastConsumeTimeMs) ? (now - it->second.lastConsumeTimeMs) : 0;
                    if (elapsed < 100) {
                        return;
                    }
                }
                it->second.staminaDrained = false;
            }
        }
    }

    void SetPlayerRegenCooldown(float a_time, RE::Actor* a_actor) {
        if (a_actor && a_actor->IsPlayerRef()) {
            _playerRegenCooldownTimer = (std::max)(_playerRegenCooldownTimer, a_time);
            _wasRegenSuppressed = (_playerRegenCooldownTimer > 0.0f);
            if (auto* avOwner = a_actor->AsActorValueOwner()) {
                _staminaBeforeUpdate = avOwner->GetActorValue(RE::ActorValue::kStamina);
            }
        }
    }

    bool IsPlayerRegenInCooldown() const {
        return _playerRegenCooldownTimer > 0.0f;
    }

    float GetPlayerRegenCooldownTimer() const {
        return _playerRegenCooldownTimer;
    }

    bool IsActorSprinting(RE::Actor* a_actor) const {
        if (!a_actor) return false;
        if (auto* state = a_actor->AsActorState()) {
            if (state->actorState1.sprinting == 1) return true;
        }
        bool graphSprinting = false;
        if (a_actor->GetGraphVariableBool("bIsSprinting", graphSprinting) && graphSprinting) {
            return true;
        }
        return false;
    }

    float GetMaxStamina(RE::Actor* a_actor) const {
        if (!a_actor) return 100.0f;
        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return 100.0f;

        float baseStam = avOwner->GetBaseActorValue(RE::ActorValue::kStamina);
        float permMod = a_actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kStamina);
        float tempMod = a_actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kStamina);
        float maxStam = baseStam + permMod + tempMod;
        if (maxStam <= 0.0f) {
            maxStam = avOwner->GetPermanentActorValue(RE::ActorValue::kStamina);
        }
        if (maxStam <= 0.0f) {
            maxStam = 100.0f;
        }
        return (std::max)(1.0f, maxStam);
    }

    float GetMaxMagicka(RE::Actor* a_actor) const {
        if (!a_actor) return 100.0f;
        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return 100.0f;

        float baseMag = avOwner->GetBaseActorValue(RE::ActorValue::kMagicka);
        float permMod = a_actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kMagicka);
        float tempMod = a_actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kMagicka);
        float maxMag = baseMag + permMod + tempMod;
        if (maxMag <= 0.0f) {
            maxMag = avOwner->GetPermanentActorValue(RE::ActorValue::kMagicka);
        }
        if (maxMag <= 0.0f) {
            maxMag = 100.0f;
        }
        return (std::max)(1.0f, maxMag);
    }

    bool HasSufficientStamina(RE::Actor* a_actor, float a_cost) const {
        if (!a_actor) return false;
        if (a_actor->IsPlayerRef() && RE::PlayerCharacter::GetSingleton()->IsGodMode()) return true;
        auto* avOwner = a_actor->AsActorValueOwner();
        return avOwner && avOwner->GetActorValue(RE::ActorValue::kStamina) >= a_cost;
    }

    enum class ModWeaponType {
        kHandToHand,
        kDagger,
        kSword,
        kWarAxe,
        kMace,
        kGreatsword,
        kBattleaxe,
        kWarhammer,
        kBow,
        kCrossbow,
        // Modded types:
        kSpear,
        kHalberd,
        kGlaive,
        kRapier,
        kPike,
        kQuarterstaff,
        kClaw,
        kWhip,
        kKatana,
        // Fallbacks for non-keyword / unclassified:
        kOneHandGeneric,
        kTwoHandGeneric
    };

    static std::string ToLowerStr(std::string_view a_str) {
        std::string out;
        out.reserve(a_str.size());
        for (char c : a_str) {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        return out;
    }

    static bool WeaponMatchesNameOrKeyword(RE::TESObjectWEAP* a_weapon, const std::string& a_lowerName,
                                           const std::initializer_list<std::string_view>& a_keywords,
                                           const std::initializer_list<std::string_view>& a_nameSubstrings) {
        if (!a_weapon) return false;

        bool hasKeyword = false;
        a_weapon->ForEachKeyword([&](const RE::BGSKeyword* kw) {
            if (!kw) return RE::BSContainer::ForEachResult::kContinue;
            std::string_view edid = kw->formEditorID;
            if (edid.empty()) return RE::BSContainer::ForEachResult::kContinue;
            for (auto targetKw : a_keywords) {
                auto it = std::search(
                    edid.begin(), edid.end(),
                    targetKw.begin(), targetKw.end(),
                    [](char ch1, char ch2) { return std::tolower(static_cast<unsigned char>(ch1)) == std::tolower(static_cast<unsigned char>(ch2)); }
                );
                if (it != edid.end()) {
                    hasKeyword = true;
                    return RE::BSContainer::ForEachResult::kStop;
                }
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });

        if (hasKeyword) return true;

        for (auto sub : a_nameSubstrings) {
            if (a_lowerName.find(sub) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

    static ModWeaponType DetectModWeaponType(RE::TESObjectWEAP* a_weapon) {
        if (!a_weapon) return ModWeaponType::kHandToHand;

        std::string lowerName = ToLowerStr(a_weapon->GetName());

        // 1. Modded weapon types (tested first because mods often assign vanilla sword/axe types as their base)
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "spear", "weaptypespear", "shortspear" }, { "spear", "trident" })) {
            return ModWeaponType::kSpear;
        }
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "halberd", "weaptypehalberd" }, { "halberd" })) {
            return ModWeaponType::kHalberd;
        }
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "glaive", "weaptypeglaive" }, { "glaive" })) {
            return ModWeaponType::kGlaive;
        }
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "rapier", "weaptyperapier" }, { "rapier", "estoc" })) {
            return ModWeaponType::kRapier;
        }
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "pike", "weaptypepike", "lance" }, { "pike", "lance" })) {
            return ModWeaponType::kPike;
        }
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "quarterstaff", "weaptypeqstave", "weaptypequarterstaff", "qstave" }, { "quarterstaff", "q-stave" })) {
            return ModWeaponType::kQuarterstaff;
        }
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "claw", "weaptypeclaw", "weaptypeclaws", "katar" }, { "claw", "katar" })) {
            return ModWeaponType::kClaw;
        }
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "whip", "weaptypewhip", "flail" }, { "whip", "flail" })) {
            return ModWeaponType::kWhip;
        }
        if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "katana", "weaptypekatana", "nodachi", "wakizashi", "tanto" }, { "katana", "nodachi", "wakizashi", "tanto", "dai-katana", "daikatana" })) {
            return ModWeaponType::kKatana;
        }

        // 2. Standard vanilla weapon types
        auto wt = a_weapon->GetWeaponType();
        switch (wt) {
        case RE::WEAPON_TYPE::kOneHandDagger:
            return ModWeaponType::kDagger;
        case RE::WEAPON_TYPE::kOneHandSword:
            return ModWeaponType::kSword;
        case RE::WEAPON_TYPE::kOneHandAxe:
            return ModWeaponType::kWarAxe;
        case RE::WEAPON_TYPE::kOneHandMace:
            return ModWeaponType::kMace;
        case RE::WEAPON_TYPE::kTwoHandSword:
            return ModWeaponType::kGreatsword;
        case RE::WEAPON_TYPE::kTwoHandAxe:
            if (WeaponMatchesNameOrKeyword(a_weapon, lowerName, { "warhammer", "weaptypewarhammer", "hammer", "maul" }, { "warhammer", "hammer", "maul" })) {
                return ModWeaponType::kWarhammer;
            }
            return ModWeaponType::kBattleaxe;
        case RE::WEAPON_TYPE::kBow:
            return ModWeaponType::kBow;
        case RE::WEAPON_TYPE::kCrossbow:
            return ModWeaponType::kCrossbow;
        case RE::WEAPON_TYPE::kHandToHandMelee:
            return ModWeaponType::kHandToHand;
        default:
            break;
        }

        // 3. Fallbacks for non-keyword / unclassified weapons: default to 1H or 2H values
        if (a_weapon->IsTwoHandedSword() || a_weapon->IsTwoHandedAxe() ||
            wt == RE::WEAPON_TYPE::kTwoHandSword || wt == RE::WEAPON_TYPE::kTwoHandAxe ||
            wt == RE::WEAPON_TYPE::kBow || wt == RE::WEAPON_TYPE::kCrossbow) {
            return ModWeaponType::kTwoHandGeneric;
        }
        return ModWeaponType::kOneHandGeneric;
    }

    static float GetWeaponTypeStaminaCost(RE::Actor* a_actor, RE::TESObjectWEAP* a_weapon) {
        (void)a_actor;
        auto type = DetectModWeaponType(a_weapon);
        switch (type) {
        case ModWeaponType::kDagger:            return Settings::fStamCostDagger;
        case ModWeaponType::kSword:             return Settings::fStamCostSword;
        case ModWeaponType::kWarAxe:            return Settings::fStamCostWarAxe;
        case ModWeaponType::kMace:              return Settings::fStamCostMace;
        case ModWeaponType::kGreatsword:        return Settings::fStamCostGreatsword;
        case ModWeaponType::kBattleaxe:         return Settings::fStamCostBattleaxe;
        case ModWeaponType::kWarhammer:         return Settings::fStamCostWarhammer;
        case ModWeaponType::kBow:               return Settings::fStamCostBow;
        case ModWeaponType::kCrossbow:          return Settings::fStamCostCrossbow;
        case ModWeaponType::kHandToHand:        return Settings::fStamCostHandToHand;
        case ModWeaponType::kSpear:             return Settings::fStamCostSpear;
        case ModWeaponType::kHalberd:           return Settings::fStamCostHalberd;
        case ModWeaponType::kGlaive:            return Settings::fStamCostGlaive;
        case ModWeaponType::kRapier:            return Settings::fStamCostRapier;
        case ModWeaponType::kPike:              return Settings::fStamCostPike;
        case ModWeaponType::kQuarterstaff:      return Settings::fStamCostQuarterstaff;
        case ModWeaponType::kClaw:              return Settings::fStamCostClaw;
        case ModWeaponType::kWhip:              return Settings::fStamCostWhip;
        case ModWeaponType::kKatana:            return Settings::fStamCostKatana;
        case ModWeaponType::kOneHandGeneric:    return Settings::fStamCostOneHandedGeneric;
        case ModWeaponType::kTwoHandGeneric:    return Settings::fStamCostTwoHandedGeneric;
        }
        return Settings::fStamCostOneHandedGeneric;
    }

    float CalculateAttackCost(RE::Actor* a_actor, AttackType a_type, RE::TESObjectWEAP* a_weapon) {
        if (!a_weapon && a_actor) {
            if (auto* rightObj = a_actor->GetEquippedObject(false)) {
                a_weapon = rightObj->As<RE::TESObjectWEAP>();
            }
            if (!a_weapon) {
                if (auto* leftObj = a_actor->GetEquippedObject(true)) {
                    a_weapon = leftObj->As<RE::TESObjectWEAP>();
                }
            }
        }

        float maxStam = GetMaxStamina(a_actor);

        if (a_actor) {
            const auto beastForm = GetPlayerBeastForm(a_actor);
            if (beastForm == BeastFormType::kWerewolf) {
                float cost = (a_type == AttackType::kPower) ? Settings::fWerewolfPowerAttackStaminaCost : Settings::fWerewolfLightAttackStaminaCost;
                if (a_type == AttackType::kLight && Settings::bLightAttackMaxStaminaPct && Settings::fLightAttackMaxStaminaPct > 0.0f) {
                    cost += maxStam * (Settings::fLightAttackMaxStaminaPct / 100.0f);
                } else if (a_type == AttackType::kPower && Settings::bPowerAttackMaxStaminaPct && Settings::fPowerAttackMaxStaminaPct > 0.0f) {
                    cost += maxStam * (Settings::fPowerAttackMaxStaminaPct / 100.0f);
                }
                return (std::max)(0.0f, cost);
            }

            bool isVampireMelee = (beastForm == BeastFormType::kVampireLord);
            if (!isVampireMelee && !a_weapon) {
                if (a_actor->HasKeywordString("Vampire") || (a_actor->GetRace() && a_actor->GetRace()->HasKeywordString("Vampire"))) {
                    isVampireMelee = true;
                }
            }
            if (isVampireMelee) {
                float cost = (a_type == AttackType::kPower) ? Settings::fVampirePowerAttackStaminaCost : Settings::fVampireLightAttackStaminaCost;
                if (a_type == AttackType::kLight && Settings::bLightAttackMaxStaminaPct && Settings::fLightAttackMaxStaminaPct > 0.0f) {
                    cost += maxStam * (Settings::fLightAttackMaxStaminaPct / 100.0f);
                } else if (a_type == AttackType::kPower && Settings::bPowerAttackMaxStaminaPct && Settings::fPowerAttackMaxStaminaPct > 0.0f) {
                    cost += maxStam * (Settings::fPowerAttackMaxStaminaPct / 100.0f);
                }
                return (std::max)(0.0f, cost);
            }
        }

        float baseCost = 0.0f;
        float weaponWeight = a_weapon ? a_weapon->GetWeight() : 5.0f;

        if (a_type == AttackType::kLight) {
            switch (Settings::uLightAttackStaminaMode) {
            case 0: // Base weapon Cost + Percentage
                baseCost = GetWeaponTypeStaminaCost(a_actor, a_weapon);
                break;
            case 1: // Base weapon cost + Percentage + Mass
                baseCost = GetWeaponTypeStaminaCost(a_actor, a_weapon) + (Settings::fAttackStaminaCostPerMass * weaponWeight);
                break;
            case 2: // Mass + Percentage
            default:
                baseCost = Settings::fAttackStaminaCostPerMass * weaponWeight;
                break;
            }
        }

        float finalCost = 0.0f;
        switch (a_type) {
        case AttackType::kLight:
            finalCost = baseCost;
            if (Settings::bLightAttackMaxStaminaPct && Settings::fLightAttackMaxStaminaPct > 0.0f) {
                finalCost += maxStam * (Settings::fLightAttackMaxStaminaPct / 100.0f);
            }
            break;
        case AttackType::kPower: {
            float lightCost = CalculateAttackCost(a_actor, AttackType::kLight, a_weapon);
            float mult = (std::max)(1.0f, Settings::fPowerAttackStaminaCostMult);
            float unreducedTotal = lightCost * mult;
            float extraCost = (std::max)(0.0f, unreducedTotal - lightCost);

            if (Settings::bPowerAttackMaxStaminaPct && Settings::fPowerAttackMaxStaminaPct > 0.0f) {
                extraCost += maxStam * (Settings::fPowerAttackMaxStaminaPct / 100.0f);
            }

            if (a_actor && extraCost > 0.001f) {
                bool isTwoHanded = false;
                if (a_weapon) {
                    auto wt = a_weapon->GetWeaponType();
                    isTwoHanded = a_weapon->IsTwoHandedSword() || a_weapon->IsTwoHandedAxe() ||
                                  wt == RE::WEAPON_TYPE::kTwoHandSword || wt == RE::WEAPON_TYPE::kTwoHandAxe;
                }

                if (isTwoHanded) {
                    if (g_perkChampionsStance && a_actor->HasPerk(g_perkChampionsStance)) {
                        extraCost *= 0.75f;
                    }
                } else {
                    if (g_perkFightingStance && a_actor->HasPerk(g_perkFightingStance)) {
                        extraCost *= 0.75f;
                    }
                }
            }

            finalCost = lightCost + extraCost;
            break;
        }
        case AttackType::kBash:
            finalCost = 20.0f * Settings::fBashStaminaCostMult;
            break;
        case AttackType::kPowerBash:
            finalCost = 40.0f * Settings::fPowerBashStaminaCostMult;
            break;
        }
        return (std::max)(0.0f, finalCost);
    }

    bool TryConsumeAttackStamina(RE::Actor* a_actor, AttackType a_type, RE::TESObjectWEAP* a_weapon, const char* a_context = nullptr) {
        if (!Settings::enableMod || !Settings::enableStaminaModule || !Settings::bUseAttackStaminaSystem) return true;
        if (!a_actor || !IsValidCombatant(a_actor)) return false;

        SuppressVanillaPowerAttackStamina(true);
        if (Settings::disableVanillaPowerAttack) {
            SuppressVanillaPowerAttackInput(true);
        }

        const bool isPlayer = a_actor->IsPlayerRef();
        if (isPlayer && DodgePoseEngine::HasExternalBlendingMod() && Settings::staminaPriority == 1) {
            return true;
        }
        const auto now = GetCurrentTimeMs();

        if (isPlayer && RE::PlayerCharacter::GetSingleton()->IsGodMode()) {
            StaminaLogInfo("[StaminaDbg] [Player] SKIPPED: Player in GodMode [Trigger: {}]", a_context ? a_context : "None");
            return true;
        }

        if (!Settings::bConsumeStaminaOutCombat && !a_actor->IsInCombat()) {
            StaminaLogInfo("[StaminaDbg] [{}] SKIPPED: Not in combat and 'Consume Stamina Out of Combat' is disabled [Trigger: {}]",
                           isPlayer ? "Player" : "NPC", a_context ? a_context : "None");
            return true;
        }

        // =========================================================================
        // ONE STAMINA DRAIN PER ATTACK SWING GUARANTEE
        // Any duplicate triggers within 280ms of a swing start are ignored.
        // Each separate attack swing (combos, chains, follow-ups >= 280ms) drains its own stamina!
        // =========================================================================
        if (isPlayer) {
            if (_playerAttackState.staminaDrained) {
                const auto elapsed = (now > _playerAttackState.lastConsumeTimeMs) ? (now - _playerAttackState.lastConsumeTimeMs) : 0;
                if (elapsed < 1200) {
                    StaminaLogInfo("[StaminaDbg] [Player] REJECTED duplicate stamina trigger for current attack! (Requested '{}', already drained {:.1f} as '{}' {:.0f}ms ago) [Trigger: {} | Weapon: {}]",
                                   AttackTypeToString(a_type),
                                   _playerAttackState.drainedCost,
                                   AttackTypeToString(_playerAttackState.drainedType),
                                   static_cast<float>(elapsed),
                                   a_context ? a_context : "Unknown",
                                   FormatWeaponInfo(a_weapon));
                    return true;
                }
                _playerAttackState.staminaDrained = false;
            }
        } else {
            std::scoped_lock lock(_npcAttackMutex);
            auto formID = a_actor->GetFormID();
            auto& npcState = _npcAttackStateMap[formID];
            if (npcState.staminaDrained) {
                const auto elapsed = (now > npcState.lastConsumeTimeMs) ? (now - npcState.lastConsumeTimeMs) : 0;
                if (elapsed < 1200) {
                    StaminaLogInfo("[StaminaDbg] [NPC {:08X}] REJECTED duplicate stamina trigger for current attack! (Requested '{}', already drained {:.1f} as '{}' {:.0f}ms ago) [Trigger: {}]",
                                   formID,
                                   AttackTypeToString(a_type),
                                   npcState.drainedCost,
                                   AttackTypeToString(npcState.drainedType),
                                   static_cast<float>(elapsed),
                                   a_context ? a_context : "Unknown");
                    return true;
                }
                npcState.staminaDrained = false;
            }
            if (_npcAttackStateMap.size() > 64) {
                for (auto mapIt = _npcAttackStateMap.begin(); mapIt != _npcAttackStateMap.end(); ) {
                    if ((now - mapIt->second.lastConsumeTimeMs) > 4000) {
                        mapIt = _npcAttackStateMap.erase(mapIt);
                    } else {
                        ++mapIt;
                    }
                }
            }
        }

        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return false;

        float cost = CalculateAttackCost(a_actor, a_type, a_weapon);
        if (cost <= 0.001f) {
            StaminaLogInfo("[StaminaDbg] [{}] SKIPPED: Calculated attack cost is <= 0.0 ({:.2f}) [Type: {} | Trigger: {} | Weapon: {}]",
                           isPlayer ? "Player" : "NPC", cost, AttackTypeToString(a_type), a_context ? a_context : "None", FormatWeaponInfo(a_weapon));
            return true;
        }

        float currentStamina = avOwner->GetActorValue(RE::ActorValue::kStamina);
        float actualDrained = (currentStamina >= cost) ? cost : currentStamina;

        if (actualDrained > 0.0f) {
            DamageAV(avOwner, RE::ActorValue::kStamina, actualDrained);
        }

        float remainingStamina = avOwner->GetActorValue(RE::ActorValue::kStamina);

        if (isPlayer) {
            _playerAttackState.staminaDrained = true;
            _playerAttackState.drainedType = a_type;
            _playerAttackState.drainedCost = actualDrained;
            _playerAttackState.lastConsumeTimeMs = now;
            SetPlayerRegenCooldown(Settings::fStaminaRegenDelay, a_actor);

            StaminaLogInfo("[StaminaDbg] [Player] CONSUMED {:.1f} stamina for {} (Stamina: {:.1f} -> {:.1f}) [Regen cooldown={:.2f}s | Trigger: {} | Weapon: {}]",
                           actualDrained, AttackTypeToString(a_type), currentStamina, remainingStamina, Settings::fStaminaRegenDelay,
                           a_context ? a_context : "Unknown", FormatWeaponInfo(a_weapon));
        } else {
            std::scoped_lock lock(_npcAttackMutex);
            auto formID = a_actor->GetFormID();
            auto& npcState = _npcAttackStateMap[formID];
            npcState.staminaDrained = true;
            npcState.drainedType = a_type;
            npcState.drainedCost = actualDrained;
            npcState.lastConsumeTimeMs = now;
            SetNPCRegenCooldown(a_actor, Settings::fNPCStaminaRegenDelay);

            StaminaLogInfo("[StaminaDbg] [NPC {:08X}] CONSUMED {:.1f} stamina for {} (Stamina: {:.1f} -> {:.1f}) [Trigger: {} | Weapon: {}]",
                           formID, actualDrained, AttackTypeToString(a_type), currentStamina, remainingStamina,
                           a_context ? a_context : "Unknown", FormatWeaponInfo(a_weapon));
        }

        return true;
    }

    void ApplyMagickaRegeneration(RE::Actor* a_actor, float a_delta) {
        if (!Settings::enableMod || !Settings::enableWardModule || !Settings::enableMagickaRegenModule) return;
        if (!a_actor || !a_actor->IsPlayerRef() || !IsValidCombatant(a_actor)) return;

        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return;

        bool inCombat = a_actor->IsInCombat();
        float targetMult = inCombat ? Settings::fMagickaRegenInCombatMult : Settings::fMagickaRegenOutCombatMult;

        if (std::abs(targetMult - 1.0f) > 0.001f) {
            float baseRate = avOwner->GetActorValue(RE::ActorValue::kMagickaRate);
            float rateMult = avOwner->GetActorValue(RE::ActorValue::kMagickaRateMult);
            if (baseRate > 0.0f && rateMult > 0.0f) {
                float maxMag = GetMaxMagicka(a_actor);
                float combatMult = 0.33f;
                if (auto* gmsts = RE::GameSettingCollection::GetSingleton()) {
                    if (auto* s = gmsts->GetSetting("fCombatMagickaRegenRateMult")) {
                        combatMult = s->GetFloat();
                    }
                }
                float vanillaPerSec = maxMag * (baseRate * 0.01f) * (rateMult * 0.01f);
                if (inCombat) {
                    vanillaPerSec *= combatMult;
                }
                float deltaMag = vanillaPerSec * (targetMult - 1.0f) * a_delta;
                if (deltaMag > 0.0f) {
                    RestoreAV(avOwner, RE::ActorValue::kMagicka, deltaMag);
                } else if (deltaMag < 0.0f) {
                    float curMag = avOwner->GetActorValue(RE::ActorValue::kMagicka);
                    DamageAV(avOwner, RE::ActorValue::kMagicka, (std::min)(curMag, -deltaMag));
                }
            }
        }
    }

    float GetVanillaStaminaRegenPerSec(RE::Actor* a_actor) const {
        if (!a_actor) return 0.0f;
        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return 0.0f;

        float baseRate = avOwner->GetActorValue(RE::ActorValue::kStaminaRate);
        if (baseRate <= 0.0f) {
            baseRate = 5.0f;
        }
        float rateMult = avOwner->GetActorValue(RE::ActorValue::kStaminaRateMult);
        if (rateMult <= 0.0f) {
            rateMult = 100.0f;
        }

        float maxStam = GetMaxStamina(a_actor);
        float combatMult = 0.35f;
        float outCombatMult = 1.0f;

        if (auto* gmsts = RE::GameSettingCollection::GetSingleton()) {
            if (auto* s = gmsts->GetSetting("fCombatStaminaRegenRateMult")) {
                combatMult = s->GetFloat();
            }
            if (auto* s = gmsts->GetSetting("fStaminaRegenRateMult")) {
                outCombatMult = s->GetFloat();
            }
        }

        float rateScale = a_actor->IsInCombat() ? combatMult : outCombatMult;
        return (std::max)(0.0f, maxStam * (baseRate * 0.01f) * (rateMult * 0.01f) * rateScale);
    }

    void PreUpdate(RE::PlayerCharacter* a_player, float a_delta, bool a_ignoreFakeRollSprint) {
        ApplyMagickaRegeneration(a_player, a_delta);

        if (!Settings::enableMod || !Settings::enableStaminaModule || !a_player || !IsValidCombatant(a_player)) {
            _wasRegenSuppressed = false;
            _lastPostUpdateStamina = -1.0f;
            return;
        }
        if (DodgePoseEngine::HasExternalBlendingMod() && Settings::staminaPriority == 1) {
            _wasRegenSuppressed = false;
            _lastPostUpdateStamina = -1.0f;
            return;
        }

        auto* avOwner = a_player->AsActorValueOwner();
        if (!avOwner) {
            _wasRegenSuppressed = false;
            _lastPostUpdateStamina = -1.0f;
            return;
        }

        if (DodgePoseEngine::HasExternalBlendingMod() && Settings::staminaPriority == 0 &&
            _playerRegenCooldownTimer > 0.0f && _lastPostUpdateStamina >= 0.0f && !a_player->IsGodMode()) {
            const float curPre = avOwner->GetActorValue(RE::ActorValue::kStamina);
            const float leaked = curPre - _lastPostUpdateStamina;
            const float vanillaPerSec = GetVanillaStaminaRegenPerSec(a_player);
            const float maxTickLeak = (std::max)(2.5f * a_delta, vanillaPerSec * a_delta * 3.0f) + 0.05f;
            if (leaked > 0.0001f && leaked <= maxTickLeak) {
                DamageAV(avOwner, RE::ActorValue::kStamina, leaked);
            }
        }

        bool sprinting = !a_ignoreFakeRollSprint && IsActorSprinting(a_player);

        if (sprinting) {
            // While actively sprinting, lock the cooldown timer at the full setting delay
            _playerRegenCooldownTimer = Settings::fStaminaRegenDelay;

            if (!a_player->IsGodMode() &&
                (Settings::bConsumeStaminaOutCombat || a_player->IsInCombat())) {
                float currentStam = avOwner->GetActorValue(RE::ActorValue::kStamina);
                if (_lastRecordedSprintStamina > 0.0f && currentStam >= _lastRecordedSprintStamina - 0.01f) {
                    float sprintDrain = 12.0f * a_delta;
                    DamageAV(avOwner, RE::ActorValue::kStamina, (std::min)(currentStam, sprintDrain));
                }
                _lastRecordedSprintStamina = avOwner->GetActorValue(RE::ActorValue::kStamina);

                if (_lastRecordedSprintStamina <= 0.05f) {
                    if (auto* state = a_player->AsActorState()) {
                        state->actorState1.sprinting = 0;
                    }
                }
            }
        } else {
            _lastRecordedSprintStamina = -1.0f;
            if (_playerRegenCooldownTimer > 0.0f) {
                _playerRegenCooldownTimer = (std::max)(0.0f, _playerRegenCooldownTimer - a_delta);
            }
        }

        _wasRegenSuppressed = (_playerRegenCooldownTimer > 0.0f) || sprinting;
        _staminaBeforeUpdate = avOwner->GetActorValue(RE::ActorValue::kStamina);
    }

    void PostUpdate(RE::PlayerCharacter* a_player, float a_delta) {
        if (!Settings::enableMod || !Settings::enableStaminaModule || !a_player || !IsValidCombatant(a_player)) {
            _lastPostUpdateStamina = -1.0f;
            return;
        }
        if (DodgePoseEngine::HasExternalBlendingMod() && Settings::staminaPriority == 1) {
            _lastPostUpdateStamina = -1.0f;
            return;
        }
        if (a_player->IsGodMode()) {
            _lastPostUpdateStamina = -1.0f;
            return;
        }

        auto* avOwner = a_player->AsActorValueOwner();
        if (!avOwner) return;

        float staminaAfter = avOwner->GetActorValue(RE::ActorValue::kStamina);
        float gained = staminaAfter - _staminaBeforeUpdate;
        float vanillaPerSec = GetVanillaStaminaRegenPerSec(a_player);

        // If stamina did not increase (e.g. fCombatStaminaRegenRateMult == 0 or another mod zeroed regen),
        // still apply Mebeblockin's player regen rate once Mebeblockin's cooldown has expired.
        if (gained <= 0.0001f) {
            if (!_wasRegenSuppressed && Settings::fPlayerStaminaRegenMult > 0.001f &&
                a_player->GetRegenDelay(RE::ActorValue::kStamina) <= 0.0f) {
                const float maxStam = GetMaxStamina(a_player);
                if (staminaAfter < maxStam - 0.01f) {
                    const float fallbackRate = (vanillaPerSec > 0.001f) ? vanillaPerSec : (maxStam * 0.05f * 0.35f);
                    const float add = fallbackRate * a_delta * Settings::fPlayerStaminaRegenMult;
                    if (add > 0.0f) {
                        RestoreAV(avOwner, RE::ActorValue::kStamina, (std::min)(maxStam - staminaAfter, add));
                    }
                }
            }
            _lastPostUpdateStamina = avOwner->GetActorValue(RE::ActorValue::kStamina);
            return;
        }

        // Generous upper bound for natural regen (2.0x) so we never mistake an instant potion for natural regen
        float maxNaturalGained = (vanillaPerSec > 0.0f) ? (vanillaPerSec * a_delta * 2.0f) : (2.0f * a_delta);
        float naturalGained = (std::min)(gained, maxNaturalGained);

        if (_wasRegenSuppressed) {
            // Stamina delay cooldown is active: completely neutralize leaking vanilla natural stamina regen!
            DamageAV(avOwner, RE::ActorValue::kStamina, naturalGained);
        } else {
            // Cooldown delay expired: apply custom player stamina regen multiplier
            float mult = Settings::fPlayerStaminaRegenMult;
            if (mult > 1.001f) {
                float extra = naturalGained * (mult - 1.0f);
                RestoreAV(avOwner, RE::ActorValue::kStamina, extra);
            } else if (mult < 0.999f) {
                float excess = naturalGained * (1.0f - mult);
                DamageAV(avOwner, RE::ActorValue::kStamina, (std::min)(staminaAfter, excess));
            }
        }
        _lastPostUpdateStamina = avOwner->GetActorValue(RE::ActorValue::kStamina);
    }

    void SetNPCRegenCooldown(RE::Actor* a_actor, float a_time) {
        if (!a_actor || a_actor->IsPlayerRef()) return;
        std::scoped_lock lock(_npcRegenMutex);
        auto formID = a_actor->GetFormID();
        auto& state = _npcRegenStateMap[formID];
        state.cooldownTimer = (std::max)(state.cooldownTimer, a_time);
        state.lastActiveMs = GetCurrentTimeMs();
    }

    void PreUpdateNPC(RE::Actor* a_actor, float a_delta) {
        if (!Settings::enableMod || !Settings::enableStaminaModule || !a_actor || a_actor->IsPlayerRef() || !IsValidCombatant(a_actor)) {
            return;
        }

        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return;

        auto formID = a_actor->GetFormID();
        auto now = GetCurrentTimeMs();

        std::scoped_lock lock(_npcRegenMutex);
        auto& state = _npcRegenStateMap[formID];
        state.lastActiveMs = now;
        if (state.cooldownTimer > 0.0f) {
            state.cooldownTimer = (std::max)(0.0f, state.cooldownTimer - a_delta);
        }
        state.wasRegenSuppressed = (state.cooldownTimer > 0.0f);
        state.staminaBeforeUpdate = avOwner->GetActorValue(RE::ActorValue::kStamina);
    }

    void PostUpdateNPC(RE::Actor* a_actor, float a_delta) {
        if (!Settings::enableMod || !Settings::enableStaminaModule || !a_actor || a_actor->IsPlayerRef() || !IsValidCombatant(a_actor)) {
            return;
        }

        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return;

        auto formID = a_actor->GetFormID();
        auto now = GetCurrentTimeMs();

        if (a_actor->IsDead()) {
            std::scoped_lock lock(_npcRegenMutex);
            auto it = _npcRegenStateMap.find(formID);
            if (it != _npcRegenStateMap.end() && std::abs(it->second.appliedRateMultBonus) > 0.1f) {
                avOwner->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kStaminaRateMult, -it->second.appliedRateMultBonus);
                it->second.appliedRateMultBonus = 0.0f;
            }
            return;
        }

        bool isSuppressed = false;
        float currentBonus = 0.0f;
        {
            std::scoped_lock lock(_npcRegenMutex);
            auto& state = _npcRegenStateMap[formID];
            state.lastActiveMs = now;
            if (state.cooldownTimer > 0.0f) {
                state.cooldownTimer = (std::max)(0.0f, state.cooldownTimer - a_delta);
                isSuppressed = true;
            }
            currentBonus = state.appliedRateMultBonus;

            if (_npcRegenStateMap.size() > 128) {
                for (auto mapIt = _npcRegenStateMap.begin(); mapIt != _npcRegenStateMap.end(); ) {
                    if ((now - mapIt->second.lastActiveMs) > 10000) {
                        if (std::abs(mapIt->second.appliedRateMultBonus) > 0.1f) {
                            if (auto* cleanupActor = RE::TESForm::LookupByID<RE::Actor>(mapIt->first)) {
                                if (auto* cleanupOwner = cleanupActor->AsActorValueOwner()) {
                                    cleanupOwner->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kStaminaRateMult, -mapIt->second.appliedRateMultBonus);
                                }
                            }
                        }
                        mapIt = _npcRegenStateMap.erase(mapIt);
                    } else {
                        ++mapIt;
                    }
                }
            }
        }

        // Active blocking or sprinting suppresses stamina regeneration
        if (auto* actorState = a_actor->AsActorState()) {
            if (a_actor->IsBlocking() || actorState->actorState2.wantBlocking == 1 || actorState->actorState1.sprinting == 1) {
                isSuppressed = true;
            }
        }

        float mult = (std::max)(0.0f, Settings::fNPCStaminaRegenMult);
        // Approach A: Native kStaminaRateMult scaling
        // Vanilla base is 100.0%. Target mult e.g. 20.0x => 2000.0% (targetBonus = +1900.0%).
        float targetBonus = isSuppressed ? 0.0f : ((mult - 1.0f) * 100.0f);
        float diff = targetBonus - currentBonus;
        if (std::abs(diff) > 0.5f) {
            avOwner->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kStaminaRateMult, diff);
            std::scoped_lock lock(_npcRegenMutex);
            _npcRegenStateMap[formID].appliedRateMultBonus = targetBonus;
        }

        // Periodic logging when stamina is regenerating below max
        float currentStam = avOwner->GetActorValue(RE::ActorValue::kStamina);
        float maxStam = avOwner->GetPermanentActorValue(RE::ActorValue::kStamina);
        if (maxStam <= 0.0f) maxStam = 100.0f;

        if (currentStam < maxStam - 0.5f) {
            bool shouldLog = false;
            {
                std::scoped_lock lock(_npcRegenMutex);
                auto& state = _npcRegenStateMap[formID];
                if (now - state.lastLogMs > 500) {
                    state.lastLogMs = now;
                    shouldLog = true;
                }
            }
            if (shouldLog) {
                float effectiveRateMult = avOwner->GetActorValue(RE::ActorValue::kStaminaRateMult);
                SKSE::log::info("[StaminaDbg] [NPC 0x{:08X}] native regen: curStam={:.1f}/{:.1f}, kStaminaRateMult={:.1f} (mult={:.2f}x, suppressed={})",
                                formID, currentStam, maxStam, effectiveRateMult, mult, isSuppressed ? "true" : "false");
            }
        }
    }

    void UpdateNPCRegeneration(RE::Actor* a_actor, float a_delta) {
        PostUpdateNPC(a_actor, a_delta);
    }

    void ApplyRegeneration(RE::Actor* a_actor, float a_delta, bool a_ignoreFakeRollSprint) {
        if (a_actor && a_actor->IsPlayerRef()) {
            PreUpdate(static_cast<RE::PlayerCharacter*>(a_actor), a_delta, a_ignoreFakeRollSprint);
        }
    }

    void ApplyNPCRegeneration(RE::Actor* a_actor, float a_delta) {
        UpdateNPCRegeneration(a_actor, a_delta);
    }

private:
    float _playerRegenCooldownTimer = 0.0f;
    float _staminaBeforeUpdate = 0.0f;
    float _lastPostUpdateStamina = -1.0f;
    bool _wasRegenSuppressed = false;
    float _lastRecordedSprintStamina = -1.0f;
    ActorAttackState _playerAttackState;
    std::mutex _npcAttackMutex;
    std::unordered_map<RE::FormID, ActorAttackState> _npcAttackStateMap;

    struct NPCRegenState {
        float cooldownTimer = 0.0f;
        float staminaBeforeUpdate = 0.0f;
        bool wasRegenSuppressed = false;
        std::int64_t lastActiveMs = 0;
        std::int64_t lastLogMs = 0;
        float appliedRateMultBonus = 0.0f;
    };
    std::mutex _npcRegenMutex;
    std::unordered_map<RE::FormID, NPCRegenState> _npcRegenStateMap;
};

// =========================================================================
// MOVEMENT SPEED SUBSYSTEM (Walking, Crouching, Running, Sprinting & Weapons)
// =========================================================================
class MovementManager {
public:
    static MovementManager& GetSingleton() {
        static MovementManager singleton;
        return singleton;
    }

    float GetActorDesiredSpeedMult(RE::Actor* a_actor) {
        if (!a_actor) return 1.0f;

        auto* state = a_actor->AsActorState();
        bool isSprinting = false;
        if (a_actor->IsPlayerRef()) {
            isSprinting = Stamina::GetSingleton().IsActorSprinting(a_actor);
        } else if (state) {
            isSprinting = (state->actorState1.sprinting == 1);
        }
        bool isSneaking = a_actor->IsSneaking() || (state && state->IsSneaking());
        bool isWalking = state && (state->actorState1.walking == 1) && (state->actorState1.running == 0);

        float stateMult = 1.0f;
        if (isSprinting) {
            stateMult = Settings::fSprintSpeedMult;
        } else if (isSneaking) {
            stateMult = Settings::fCrouchSpeedMult;
        } else if (isWalking) {
            stateMult = Settings::fWalkSpeedMult;
        } else {
            stateMult = Settings::fRunSpeedMult;
        }

        float weaponMult = 1.0f;
        bool weaponDrawnCheck = !Settings::bMoveSpeedWeaponsDrawnOnly || (state && state->IsWeaponDrawn());

        if (weaponDrawnCheck) {
            auto* rightObj = a_actor->GetEquippedObject(false);
            auto* leftObj = a_actor->GetEquippedObject(true);

            // 1. Bow / Crossbow
            bool isBow = false;
            if (rightObj && rightObj->IsWeapon()) {
                if (auto* w = rightObj->As<RE::TESObjectWEAP>()) {
                    if (w->IsBow() || w->IsCrossbow() || w->GetWeaponType() == RE::WEAPON_TYPE::kBow || w->GetWeaponType() == RE::WEAPON_TYPE::kCrossbow) {
                        isBow = true;
                    }
                }
            }
            if (!isBow && leftObj && leftObj->IsWeapon()) {
                if (auto* w = leftObj->As<RE::TESObjectWEAP>()) {
                    if (w->IsBow() || w->IsCrossbow() || w->GetWeaponType() == RE::WEAPON_TYPE::kBow || w->GetWeaponType() == RE::WEAPON_TYPE::kCrossbow) {
                        isBow = true;
                    }
                }
            }

            // 2. Two-Handed
            bool isTwoHanded = false;
            if (!isBow && rightObj && rightObj->IsWeapon()) {
                if (auto* w = rightObj->As<RE::TESObjectWEAP>()) {
                    auto wt = w->GetWeaponType();
                    if (w->IsTwoHandedSword() || w->IsTwoHandedAxe() || wt == RE::WEAPON_TYPE::kTwoHandSword || wt == RE::WEAPON_TYPE::kTwoHandAxe) {
                        isTwoHanded = true;
                    }
                }
            }

            // 3. Magicka: requires staff, double staff, double spell, 1 staff and 1 spell, or 1 spell and unarmed
            bool isMagicka = false;
            if (!isBow && !isTwoHanded) {
                auto isStaff = [](RE::TESForm* f) -> bool {
                    return f && f->IsWeapon() && f->As<RE::TESObjectWEAP>()->IsStaff();
                };
                auto isSpell = [](RE::TESForm* f) -> bool {
                    return f && f->IsMagicItem();
                };
                auto isUnarmedOrEmpty = [](RE::TESForm* f) -> bool {
                    if (!f) return true;
                    if (f->IsWeapon()) {
                        return f->As<RE::TESObjectWEAP>()->GetWeaponType() == RE::WEAPON_TYPE::kHandToHandMelee;
                    }
                    return false;
                };

                bool rStaff = isStaff(rightObj);
                bool lStaff = isStaff(leftObj);
                bool rSpell = isSpell(rightObj);
                bool lSpell = isSpell(leftObj);
                bool rUnarmed = isUnarmedOrEmpty(rightObj);
                bool lUnarmed = isUnarmedOrEmpty(leftObj);

                if ((rStaff && lStaff) ||
                    (rSpell && lSpell) ||
                    (rStaff && lSpell) || (rSpell && lStaff) ||
                    (rSpell && lUnarmed) || (lSpell && rUnarmed) ||
                    (rStaff && lUnarmed) || (lStaff && rUnarmed) ||
                    (rStaff && leftObj && leftObj->IsArmor()) ||
                    (lStaff && rightObj && rightObj->IsArmor())) {
                    isMagicka = true;
                }
            }

            // 4. One-Handed
            bool isOneHanded = false;
            if (!isBow && !isTwoHanded && !isMagicka) {
                auto is1H = [](RE::TESForm* f) -> bool {
                    if (!f || !f->IsWeapon()) return false;
                    auto* w = f->As<RE::TESObjectWEAP>();
                    if (!w || w->IsStaff() || w->IsBow() || w->IsCrossbow()) return false;
                    auto wt = w->GetWeaponType();
                    return w->IsOneHandedSword() || w->IsOneHandedDagger() || w->IsOneHandedAxe() || w->IsOneHandedMace() ||
                           wt == RE::WEAPON_TYPE::kOneHandSword || wt == RE::WEAPON_TYPE::kOneHandDagger ||
                           wt == RE::WEAPON_TYPE::kOneHandAxe || wt == RE::WEAPON_TYPE::kOneHandMace;
                };
                if (is1H(rightObj) || is1H(leftObj)) {
                    isOneHanded = true;
                }
            }

            if (isBow) {
                weaponMult = Settings::fMoveSpeedBowMult;
            } else if (isTwoHanded) {
                weaponMult = Settings::fMoveSpeedTwoHandedMult;
            } else if (isMagicka) {
                weaponMult = Settings::fMoveSpeedMagickaMult;
            } else if (isOneHanded) {
                weaponMult = Settings::fMoveSpeedOneHandedMult;
            }
        }

        return stateMult * weaponMult;
    }

    void Update(RE::PlayerCharacter* a_player) {
        if (!a_player || !IsValidCombatant(a_player)) return;
        auto* avOwner = a_player->AsActorValueOwner();
        if (!avOwner) return;

        if (std::abs(_appliedSpeedMultBonus) <= 0.001f) {
            float rawBase = avOwner->GetBaseActorValue(RE::ActorValue::kSpeedMult);
            if (std::abs(rawBase - 100.0f) > 0.5f && rawBase > 10.0f && rawBase <= 300.0f) {
                avOwner->SetBaseActorValue(RE::ActorValue::kSpeedMult, 100.0f);
            }
        }

        float desiredMult = 1.0f;
        if (Settings::enableMod && Settings::enableMovementModule) {
            desiredMult = GetActorDesiredSpeedMult(a_player);
        }

        float targetBonus = (desiredMult - 1.0f) * 100.0f;
        float diff = targetBonus - _appliedSpeedMultBonus;

        if (std::abs(diff) > 0.05f) {
            avOwner->SetBaseActorValue(RE::ActorValue::kSpeedMult, (std::max)(10.0f, 100.0f + targetBonus));
            _appliedSpeedMultBonus = targetBonus;

            avOwner->SetBaseActorValue(RE::ActorValue::kCarryWeight, avOwner->GetBaseActorValue(RE::ActorValue::kCarryWeight) + 0.01f);
            avOwner->SetBaseActorValue(RE::ActorValue::kCarryWeight, avOwner->GetBaseActorValue(RE::ActorValue::kCarryWeight) - 0.01f);
        }
    }

    void UpdateNPC(RE::Character* a_npc) {
        if (!a_npc || !IsValidCombatant(a_npc)) return;
        auto* avOwner = a_npc->AsActorValueOwner();
        if (!avOwner) return;

        auto formID = a_npc->GetFormID();
        const auto now = GetCurrentTimeMs();

        float desiredMult = 1.0f;
        if (Settings::enableMod && Settings::enableMovementModule && Settings::bEnableNPCMovementSpeed) {
            desiredMult = GetActorDesiredSpeedMult(a_npc);
        }

        float targetBonus = (desiredMult - 1.0f) * 100.0f;

        std::scoped_lock lock(_npcSpeedMutex);
        auto it = _npcSpeedMap.find(formID);
        float currentBonus = (it != _npcSpeedMap.end()) ? it->second.appliedBonus : 0.0f;

        float diff = targetBonus - currentBonus;
        if (std::abs(diff) > 0.1f) {
            float currentBase = avOwner->GetBaseActorValue(RE::ActorValue::kSpeedMult);
            float originalBase = currentBase - currentBonus;
            if (originalBase < 10.0f || originalBase > 300.0f) {
                originalBase = 100.0f;
            }
            avOwner->SetBaseActorValue(RE::ActorValue::kSpeedMult, (std::max)(10.0f, originalBase + targetBonus));
            _npcSpeedMap[formID] = { targetBonus, now };

            avOwner->SetBaseActorValue(RE::ActorValue::kCarryWeight, avOwner->GetBaseActorValue(RE::ActorValue::kCarryWeight) + 0.01f);
            avOwner->SetBaseActorValue(RE::ActorValue::kCarryWeight, avOwner->GetBaseActorValue(RE::ActorValue::kCarryWeight) - 0.01f);
        } else if (it != _npcSpeedMap.end()) {
            it->second.lastSeenMs = now;
        }

        if (_npcSpeedMap.size() > 128) {
            for (auto mapIt = _npcSpeedMap.begin(); mapIt != _npcSpeedMap.end(); ) {
                if ((now - mapIt->second.lastSeenMs) > 10000) {
                    mapIt = _npcSpeedMap.erase(mapIt);
                } else {
                    ++mapIt;
                }
            }
        }
    }

    void ResetAllNPCs() {
        std::scoped_lock lock(_npcSpeedMutex);
        for (auto& [formID, entry] : _npcSpeedMap) {
            if (std::abs(entry.appliedBonus) > 0.01f) {
                if (auto* form = RE::TESForm::LookupByID(formID)) {
                    if (auto* actor = form->As<RE::Actor>()) {
                        if (auto* avOwner = actor->AsActorValueOwner()) {
                            float currentBase = avOwner->GetBaseActorValue(RE::ActorValue::kSpeedMult);
                            float restored = (std::max)(10.0f, currentBase - entry.appliedBonus);
                            avOwner->SetBaseActorValue(RE::ActorValue::kSpeedMult, restored);
                            avOwner->SetBaseActorValue(RE::ActorValue::kCarryWeight, avOwner->GetBaseActorValue(RE::ActorValue::kCarryWeight) + 0.01f);
                            avOwner->SetBaseActorValue(RE::ActorValue::kCarryWeight, avOwner->GetBaseActorValue(RE::ActorValue::kCarryWeight) - 0.01f);
                        }
                    }
                }
            }
        }
        _npcSpeedMap.clear();
    }

    void ForceReset(RE::PlayerCharacter* a_player) {
        if (!a_player || !IsValidCombatant(a_player)) return;
        if (auto* avOwner = a_player->AsActorValueOwner()) {
            avOwner->SetBaseActorValue(RE::ActorValue::kSpeedMult, 100.0f);
            avOwner->SetBaseActorValue(RE::ActorValue::kCarryWeight, avOwner->GetBaseActorValue(RE::ActorValue::kCarryWeight) + 0.01f);
            avOwner->SetBaseActorValue(RE::ActorValue::kCarryWeight, avOwner->GetBaseActorValue(RE::ActorValue::kCarryWeight) - 0.01f);
        }
        _appliedSpeedMultBonus = 0.0f;
    }

private:
    struct NPCSpeedEntry {
        float appliedBonus{ 0.0f };
        std::int64_t lastSeenMs{ 0 };
    };

    float _appliedSpeedMultBonus = 0.0f;
    std::unordered_map<RE::FormID, NPCSpeedEntry> _npcSpeedMap;
    std::mutex _npcSpeedMutex;
};

// =========================================================================
// UI HARDWARE BINDING SYSTEM & PHYSICAL KEY CHECK
// =========================================================================
namespace UI {
    inline std::chrono::steady_clock::time_point bindStartTime;

    inline bool IsBindingReady() {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::milliseconds>(now - bindStartTime).count() > 200;
    }

    inline bool IsMappedKeyPhysicallyHeld(std::uint32_t a_mappedCode) {
        if (a_mappedCode == 0) return false;

        if (a_mappedCode >= 256 && a_mappedCode <= 260) {
            int i = static_cast<int>(a_mappedCode - 256);
            int vk = (i == 0) ? VK_LBUTTON : (i == 1) ? VK_RBUTTON : (i == 2) ? VK_MBUTTON : (i == 3) ? VK_XBUTTON1 : VK_XBUTTON2;
            return (GetAsyncKeyState(vk) & 0x8000) != 0;
        }

        if (a_mappedCode >= 266) {
            if (!IsControllerInputAllowed()) return false;
            XINPUT_STATE state;
            ZeroMemory(&state, sizeof(XINPUT_STATE));
            if (XInputGetState(0, &state) == ERROR_SUCCESS) {
                WORD btns = state.Gamepad.wButtons;
                switch (a_mappedCode) {
                case 266: return (btns & XINPUT_GAMEPAD_DPAD_UP) != 0;
                case 267: return (btns & XINPUT_GAMEPAD_DPAD_DOWN) != 0;
                case 268: return (btns & XINPUT_GAMEPAD_DPAD_LEFT) != 0;
                case 269: return (btns & XINPUT_GAMEPAD_DPAD_RIGHT) != 0;
                case 270: return (btns & XINPUT_GAMEPAD_START) != 0;
                case 271: return (btns & XINPUT_GAMEPAD_BACK) != 0;
                case 272: return (btns & XINPUT_GAMEPAD_LEFT_THUMB) != 0;
                case 273: return (btns & XINPUT_GAMEPAD_RIGHT_THUMB) != 0;
                case 274: return (btns & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0;
                case 275: return (btns & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
                case 276: return (btns & XINPUT_GAMEPAD_A) != 0;
                case 277: return (btns & XINPUT_GAMEPAD_B) != 0;
                case 278: return (btns & XINPUT_GAMEPAD_X) != 0;
                case 279: return (btns & XINPUT_GAMEPAD_Y) != 0;
                case 280: return state.Gamepad.bLeftTrigger > 128;
                case 281: return state.Gamepad.bRightTrigger > 128;
                default: return false;
                }
            }
            return false;
        }

        int vk = 0;
        switch (a_mappedCode) {
        case 200: vk = VK_UP; break;
        case 208: vk = VK_DOWN; break;
        case 203: vk = VK_LEFT; break;
        case 205: vk = VK_RIGHT; break;
        case 210: vk = VK_INSERT; break;
        case 211: vk = VK_DELETE; break;
        case 199: vk = VK_HOME; break;
        case 207: vk = VK_END; break;
        case 201: vk = VK_PRIOR; break;
        case 209: vk = VK_NEXT; break;
        case 56:  vk = VK_LMENU; break;
        case 184: vk = VK_RMENU; break;
        case 29:  vk = VK_LCONTROL; break;
        case 157: vk = VK_RCONTROL; break;
        case 42:  vk = VK_LSHIFT; break;
        case 54:  vk = VK_RSHIFT; break;
        default:
            vk = static_cast<int>(MapVirtualKeyA(a_mappedCode, MAPVK_VSC_TO_VK));
            break;
        }

        if (vk != 0) {
            return (GetAsyncKeyState(vk) & 0x8000) != 0;
        }
        return false;
    }

    inline bool PollHardwareInput(std::uint32_t& outKey) {
        for (int i = 0; i < 5; ++i) {
            int vk = (i == 0) ? VK_LBUTTON : (i == 1) ? VK_RBUTTON : (i == 2) ? VK_MBUTTON : (i == 3) ? VK_XBUTTON1 : VK_XBUTTON2;
            if (GetAsyncKeyState(vk) & 0x8000) {
                outKey = 256 + i;
                return true;
            }
        }

        if (IsControllerInputAllowed()) {
            XINPUT_STATE state;
            ZeroMemory(&state, sizeof(XINPUT_STATE));
            if (XInputGetState(0, &state) == ERROR_SUCCESS) {
                WORD btns = state.Gamepad.wButtons;
                if (btns & XINPUT_GAMEPAD_DPAD_UP) { outKey = 266; return true; }
                if (btns & XINPUT_GAMEPAD_DPAD_DOWN) { outKey = 267; return true; }
                if (btns & XINPUT_GAMEPAD_DPAD_LEFT) { outKey = 268; return true; }
                if (btns & XINPUT_GAMEPAD_DPAD_RIGHT) { outKey = 269; return true; }
                if (btns & XINPUT_GAMEPAD_START) { outKey = 270; return true; }
                if (btns & XINPUT_GAMEPAD_BACK) { outKey = 271; return true; }
                if (btns & XINPUT_GAMEPAD_LEFT_THUMB) { outKey = 272; return true; }
                if (btns & XINPUT_GAMEPAD_RIGHT_THUMB) { outKey = 273; return true; }
                if (btns & XINPUT_GAMEPAD_LEFT_SHOULDER) { outKey = 274; return true; }
                if (btns & XINPUT_GAMEPAD_RIGHT_SHOULDER) { outKey = 275; return true; }
                if (btns & XINPUT_GAMEPAD_A) { outKey = 276; return true; }
                if (btns & XINPUT_GAMEPAD_B) { outKey = 277; return true; }
                if (btns & XINPUT_GAMEPAD_X) { outKey = 278; return true; }
                if (btns & XINPUT_GAMEPAD_Y) { outKey = 279; return true; }
                if (state.Gamepad.bLeftTrigger > 128) { outKey = 280; return true; }
                if (state.Gamepad.bRightTrigger > 128) { outKey = 281; return true; }
            }
        }

        for (int vk = 8; vk <= 255; ++vk) {
            if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2) continue;
            if (GetAsyncKeyState(vk) & 0x8000) {
                if (vk == VK_ESCAPE) {
                    outKey = 0; 
                    return true;
                }
                outKey = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
                if (vk == VK_UP) outKey = 200;
                else if (vk == VK_DOWN) outKey = 208;
                else if (vk == VK_LEFT) outKey = 203;
                else if (vk == VK_RIGHT) outKey = 205;
                else if (vk == VK_INSERT) outKey = 210;
                else if (vk == VK_DELETE) outKey = 211;
                else if (vk == VK_HOME) outKey = 199;
                else if (vk == VK_END) outKey = 207;
                else if (vk == VK_PRIOR) outKey = 201; 
                else if (vk == VK_NEXT) outKey = 209;  
                if (outKey != 0) {
                    return true;
                }
            }
        }
        return false;
    }

    inline bool IsVanillaBlockKeyPhysicallyHeld() {
        if (auto* cmap = RE::ControlMap::GetSingleton()) {
            RE::INPUT_DEVICE dev = IsControllerInputAllowed() ? RE::INPUT_DEVICE::kGamepad : RE::INPUT_DEVICE::kMouse;
            auto code = cmap->GetMappedKey("Left Attack/Block", dev);
            if (code != RE::ControlMap::kInvalid) {
                std::uint32_t mapped = code;
                if (dev == RE::INPUT_DEVICE::kMouse) {
                    mapped += 256;
                } else if (dev == RE::INPUT_DEVICE::kGamepad) {
                    switch (code) {
                    case 0x0001: mapped = 266; break;
                    case 0x0002: mapped = 267; break;
                    case 0x0004: mapped = 268; break;
                    case 0x0008: mapped = 269; break;
                    case 0x0010: mapped = 270; break;
                    case 0x0020: mapped = 271; break;
                    case 0x0040: mapped = 272; break;
                    case 0x0080: mapped = 273; break;
                    case 0x0100: mapped = 274; break;
                    case 0x0200: mapped = 275; break;
                    case 0x1000: mapped = 276; break;
                    case 0x2000: mapped = 277; break;
                    case 0x4000: mapped = 278; break;
                    case 0x8000: mapped = 279; break;
                    case 0x0009: mapped = 280; break;
                    case 0x000A: mapped = 281; break;
                    default: mapped = 0; break;
                    }
                }
                if (mapped != 0 && IsMappedKeyPhysicallyHeld(mapped)) {
                    return true;
                }
            }
        }
        if (IsMappedKeyPhysicallyHeld(257)) {
            return true;
        }
        if (IsMappedKeyPhysicallyHeld(280)) {
            return true;
        }
        return false;
    }

    inline bool IsAnyBlockKeyPhysicallyHeld() {
        if (Settings::alternateBlockKey != 0 && IsMappedKeyPhysicallyHeld(Settings::alternateBlockKey)) {
            return true;
        }
        return IsVanillaBlockKeyPhysicallyHeld();
    }
}

// =========================================================================
// INPUT TRACKER
// =========================================================================
class InputTracker : public RE::BSTEventSink<RE::InputEvent*> {
public:
    static InputTracker* GetSingleton() {
        static InputTracker singleton;
        return &singleton;
    }

    RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override;

    void ForceResetAltBlockState() {
        _altBlockKeyDown = false;
        _bashReleasePending = false;
    }

    void ResetSprintTapState() {
        _sprintKeyDown = false;
        g_sprintButtonHeld = false;
    }

private:
    InputTracker() = default;

    bool _powerAttackKeyDown = false;
    bool _dualWieldPAKeyDown = false;
    bool _dodgeKeyDown = false;
    bool _systemToggleKeyDown = false;
    bool _altBlockKeyDown = false;
    bool _sprintKeyDown = false;
    bool _bashReleasePending = false;
};

inline void ReleaseStuckBlock(RE::PlayerCharacter* a_player) {
    Settings::isCurrentlyBlocking = false;
    g_vanillaBlockButtonHeld = false;
    g_wantsBlockAfterCancel = false;
    InputTracker::GetSingleton()->ForceResetAltBlockState();

    if (IsValidCombatant(a_player)) {
        if (auto* state = a_player->AsActorState()) {
            state->actorState2.wantBlocking = 0;
        }
        a_player->SetGraphVariableBool("IsBlocking", false);
        a_player->SetGraphVariableBool("bIsBlocking", false);
        a_player->NotifyAnimationGraph("blockStop");
        a_player->NotifyAnimationGraph("SBF_BlockStop");
    }
}

inline void CancelAttackIntoBlock(RE::PlayerCharacter* a_player) {
    if (!a_player || IsPureMageOrStaffLoadout(a_player)) return;

    a_player->NotifyAnimationGraph("attackStop");
    a_player->NotifyAnimationGraph("bashStop");
    a_player->NotifyAnimationGraph("Collision_Cancel");
    a_player->NotifyAnimationGraph("AttackWinEnd");
    a_player->NotifyAnimationGraph("BFCO_DIY_EndLoop");
    a_player->NotifyAnimationGraph("MCO_Recovery");

    a_player->SetGraphVariableBool("bIsAttacking", false);
    a_player->SetGraphVariableBool("bIsPowerAttacking", false);
    a_player->SetGraphVariableBool("IsAttacking", false);

    g_lastAttackStopMs = GetCurrentTimeMs();
    g_wantsPowerAttack = false;
    g_wantsDualWieldPowerAttack = false;
    g_powerAttackBufferTimer = 0.0f;
    g_wantsBlockAfterCancel = true;

    if (auto* state = a_player->AsActorState()) {
        state->actorState2.wantBlocking = 1;
    }

    a_player->SetGraphVariableBool("IsBlocking", true);
    a_player->SetGraphVariableBool("bIsBlocking", true);
    a_player->NotifyAnimationGraph("blockStart");
    a_player->NotifyAnimationGraph("SBF_BlockStart");
}

inline void SetSkillExpSuppressed(RE::ActorValue a_skill, bool a_suppress) {
    struct SavedSkillExpState {
        bool suppressed = false;
        float savedUseMult = 1.0f;
        float savedOffsetMult = 0.0f;
        bool hasSavedXp = false;
        float savedXp = 0.0f;
    };
    static std::mutex s_mtx;
    static std::unordered_map<std::uint32_t, SavedSkillExpState> s_states;

    std::lock_guard<std::mutex> lock(s_mtx);
    auto& state = s_states[static_cast<std::uint32_t>(a_skill)];

    auto clampSneakXpIfNeeded = [&](bool a_capture) {
        if (a_skill != RE::ActorValue::kSneak) return;
        auto* pc = RE::PlayerCharacter::GetSingleton();
        if (!pc) return;
        auto* skills = pc->GetPlayerRuntimeData().skills;
        if (!skills || !skills->data) return;
        auto& sneakData = skills->data->skills[RE::PlayerCharacter::PlayerSkills::Data::Skill::kSneak];
        if (a_capture) {
            state.savedXp = sneakData.xp;
            state.hasSavedXp = true;
        } else if (state.hasSavedXp && sneakData.xp > state.savedXp) {
            sneakData.xp = state.savedXp;
        }
    };

    if (a_suppress == state.suppressed) {
        if (a_suppress) {
            clampSneakXpIfNeeded(false);
        }
        return;
    }

    auto* avi = RE::ActorValueList::GetActorValueInfo(a_skill);
    if (!avi || !avi->skill) return;

    if (a_suppress) {
        state.savedUseMult = avi->skill->useMult;
        state.savedOffsetMult = avi->skill->offsetMult;
        avi->skill->useMult = 0.0f;
        avi->skill->offsetMult = 0.0f;
        clampSneakXpIfNeeded(true);
        state.suppressed = true;
    } else {
        clampSneakXpIfNeeded(false);
        state.hasSavedXp = false;
        avi->skill->useMult = state.savedUseMult;
        avi->skill->offsetMult = state.savedOffsetMult;
        state.suppressed = false;
    }
}

inline void SetDodgeSneakExpSuppressed(bool a_suppress) {
    SetSkillExpSuppressed(RE::ActorValue::kSneak, a_suppress);
}

inline void SetWardRestoExpSuppressed(bool a_suppress) {
    SetSkillExpSuppressed(RE::ActorValue::kRestoration, a_suppress);
}

class ExhaustionManager
{
public:
    static ExhaustionManager& GetSingleton()
    {
        static ExhaustionManager instance;
        return instance;
    }

    void Reset()
    {
        bool shouldRevert = false;
        {
            std::lock_guard<std::mutex> lock(_mtx);
            _exhaustedUntilMs.clear();
            _lastPruneMs = 0;
            _lastPlayerFlashMs = 0;
            _lastPlayerColorPulseMs = 0;
            shouldRevert = _playerBarColorOverridden;
            _playerBarColorOverridden = false;
            _playerWasExhausted = false;
        }
        if (shouldRevert) {
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                if (auto* trueHUD = GetTrueHUDAPI()) {
                    trueHUD->RevertBarColor(player->GetHandle(), RE::ActorValue::kStamina, TRUEHUD_API::BarColorType::BarColor);
                }
            }
        }
    }

    void UpdateActor(RE::Actor* a_actor)
    {
        if (!a_actor) return;
        const bool isPlayer = a_actor->IsPlayerRef();
        if (!Settings::enableMod || !Settings::enableExhaustion) {
            if (isPlayer) {
                bool shouldRevert = false;
                {
                    std::lock_guard<std::mutex> lock(_mtx);
                    shouldRevert = _playerBarColorOverridden;
                    _playerBarColorOverridden = false;
                    _playerWasExhausted = false;
                    _lastPlayerFlashMs = 0;
                    _lastPlayerColorPulseMs = 0;
                }
                if (shouldRevert) {
                    if (auto* trueHUD = GetTrueHUDAPI()) {
                        trueHUD->RevertBarColor(a_actor->GetHandle(), RE::ActorValue::kStamina, TRUEHUD_API::BarColorType::BarColor);
                    }
                }
            }
            return;
        }
        if (!isPlayer && !Settings::enableExhaustionNPC) return;

        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return;

        const auto nowMs = GetCurrentTimeMs();
        const float stamina = avOwner->GetActorValue(RE::ActorValue::kStamina);
        const auto formID = a_actor->GetFormID();
        if (formID == 0) return;

        bool shouldFlashPlayer = false;
        bool shouldSetColor = false;
        bool shouldRevertColor = false;
        bool loggedStart = false;
        bool loggedEnd = false;
        {
            std::lock_guard<std::mutex> lock(_mtx);
            if (stamina <= 0.01f) {
                const auto delayMs = static_cast<std::int64_t>((std::max)(0.0f, Settings::exhaustionDelaySec) * 1000.0f);
                // Keep at least nowMs+1 when delay==0 so an immediate 0-stamina hit still sees exhaustion.
                _exhaustedUntilMs[formID] = (delayMs > 0) ? (nowMs + delayMs) : (nowMs + 1);
            }

            if (isPlayer) {
                auto it = _exhaustedUntilMs.find(formID);
                const bool exhaustedNow = (it != _exhaustedUntilMs.end() && nowMs < it->second);
                if (exhaustedNow) {
                    if (!_playerWasExhausted) {
                        _playerWasExhausted = true;
                        loggedStart = true;
                    }
                    // Pulse native long flash animation every ~1000ms without clipping it mid-tween.
                    if (_lastPlayerFlashMs == 0 || (nowMs - _lastPlayerFlashMs) >= 1000) {
                        _lastPlayerFlashMs = nowMs;
                        shouldFlashPlayer = true;
                    }
                    // Also alternate BarColor override every 250ms so the flash is unmistakable in any TrueHUD skin.
                    if (_lastPlayerColorPulseMs == 0 || (nowMs - _lastPlayerColorPulseMs) >= 250) {
                        _lastPlayerColorPulseMs = nowMs;
                        _playerBarColorOverridden = !_playerBarColorOverridden;
                        shouldSetColor = _playerBarColorOverridden;
                        shouldRevertColor = !_playerBarColorOverridden;
                    }
                } else {
                    if (_playerWasExhausted) {
                        _playerWasExhausted = false;
                        loggedEnd = true;
                    }
                    if (_playerBarColorOverridden) {
                        _playerBarColorOverridden = false;
                        shouldRevertColor = true;
                    }
                    _lastPlayerFlashMs = 0;
                    _lastPlayerColorPulseMs = 0;
                }
            }

            if (nowMs - _lastPruneMs > 5000) {
                _lastPruneMs = nowMs;
                for (auto it = _exhaustedUntilMs.begin(); it != _exhaustedUntilMs.end();) {
                    if (nowMs >= it->second) {
                        it = _exhaustedUntilMs.erase(it);
                    } else {
                        ++it;
                    }
                }
            }
        }

        if (loggedStart) {
            ModLogInfo("[ExhaustionDbg] Player exhausted (delay={:.1f}s, mult={:.2f}x)",
                       Settings::exhaustionDelaySec, Settings::exhaustionPlayerDamageMult);
        } else if (loggedEnd) {
            ModLogInfo("[ExhaustionDbg] Player exhaustion ended");
        }

        if (shouldFlashPlayer || shouldSetColor || shouldRevertColor) {
            if (auto* trueHUD = GetTrueHUDAPI()) {
                const auto handle = a_actor->GetHandle();
                if (shouldFlashPlayer) {
                    trueHUD->FlashActorValue(handle, RE::ActorValue::kStamina, true);
                }
                if (shouldSetColor) {
                    trueHUD->OverrideBarColor(handle, RE::ActorValue::kStamina, TRUEHUD_API::BarColorType::BarColor, 0xFF4500);
                } else if (shouldRevertColor) {
                    trueHUD->RevertBarColor(handle, RE::ActorValue::kStamina, TRUEHUD_API::BarColorType::BarColor);
                }
            }
        }
    }

    bool IsExhausted(RE::Actor* a_actor)
    {
        if (!Settings::enableMod || !Settings::enableExhaustion || !a_actor) return false;
        const bool isPlayer = a_actor->IsPlayerRef();
        if (!isPlayer && !Settings::enableExhaustionNPC) return false;

        UpdateActor(a_actor);

        const auto formID = a_actor->GetFormID();
        if (formID == 0) return false;

        const auto nowMs = GetCurrentTimeMs();
        std::lock_guard<std::mutex> lock(_mtx);
        auto it = _exhaustedUntilMs.find(formID);
        if (it == _exhaustedUntilMs.end()) return false;
        if (nowMs >= it->second) {
            _exhaustedUntilMs.erase(it);
            return false;
        }
        return true;
    }

    float GetRemainingSeconds(RE::Actor* a_actor)
    {
        if (!Settings::enableMod || !Settings::enableExhaustion || !a_actor) return 0.0f;
        const bool isPlayer = a_actor->IsPlayerRef();
        if (!isPlayer && !Settings::enableExhaustionNPC) return 0.0f;

        UpdateActor(a_actor);

        const auto formID = a_actor->GetFormID();
        if (formID == 0) return 0.0f;

        const auto nowMs = GetCurrentTimeMs();
        std::lock_guard<std::mutex> lock(_mtx);
        auto it = _exhaustedUntilMs.find(formID);
        if (it == _exhaustedUntilMs.end()) return 0.0f;
        if (nowMs >= it->second) {
            _exhaustedUntilMs.erase(it);
            return 0.0f;
        }
        return static_cast<float>(it->second - nowMs) / 1000.0f;
    }

    float GetDamageMultiplier(RE::Actor* a_actor)
    {
        if (!IsExhausted(a_actor)) return 1.0f;
        const float mult = a_actor->IsPlayerRef()
            ? Settings::exhaustionPlayerDamageMult
            : Settings::exhaustionNPCDamageMult;
        return std::clamp(mult, 0.0f, 1.0f);
    }

private:
    ExhaustionManager() = default;
    std::mutex _mtx;
    std::unordered_map<RE::FormID, std::int64_t> _exhaustedUntilMs;
    std::int64_t _lastPruneMs = 0;
    std::int64_t _lastPlayerFlashMs = 0;
    std::int64_t _lastPlayerColorPulseMs = 0;
    bool _playerBarColorOverridden = false;
    bool _playerWasExhausted = false;
};

