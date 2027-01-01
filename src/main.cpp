#include "pch.h"
#include "Shared.h"
#include "Dodge.h"
#include "DodgeClipLoader.h"
#include "DodgePoseEngine.h"
#include "WeightManager.h"
#include "SoundMenu.h"
#include <RE/B/bhkCharProxyController.h>
#include <RE/H/hkpSimplexSolver.h>


inline bool IsPlayerActivelyHoldingBlockKey(RE::Actor* a_actor);

// Returns Skyrim's normalized [0.0..1.0] staggerDirection relative to a_source
// (0.0 = hit from front -> stagger backward; 0.25 = right; 0.5 = behind -> stagger forward).
inline float ComputeStaggerDirection(RE::Actor* a_defender, const RE::TESObjectREFR* a_source) noexcept
{
    if (!a_defender || !a_source || a_source == a_defender) {
        return 0.0f;
    }
    float headingAngle = a_defender->GetHeadingAngle(a_source->GetPosition(), false);
    if (std::isnan(headingAngle)) {
        return 0.0f;
    }
    const float dir = (headingAngle >= 0.0f) ? (headingAngle / 360.0f) : ((360.0f + headingAngle) / 360.0f);
    return std::clamp(dir, 0.0f, 1.0f);
}

// =========================================================================
// WARD SUBSYSTEM (Strictly Controlled by Block Button & Sprint-Safe)
// =========================================================================
class WardSubsystem {
public:
    static WardSubsystem& GetSingleton() {
        static WardSubsystem singleton;
        return singleton;
    }

    void Update(RE::Actor* a_actor, bool a_wantWard, float a_delta) {
        if (!Settings::enableMod || !Settings::enableWardModule) {
            if (_isCastingWard) {
                StopWardChannel(a_actor);
            }
            SetWardRestoExpSuppressed(false);
            return;
        }
        if (!a_actor || !IsValidCombatant(a_actor)) {
            SetWardRestoExpSuppressed(false);
            return;
        }

        if (_concentrationThrottleTimer > 0.0f) {
            _concentrationThrottleTimer -= a_delta;
            if (_concentrationThrottleTimer < 0.0f) _concentrationThrottleTimer = 0.0f;
        }

        if (_breakCooldownTimer > 0.0f) {
            _breakCooldownTimer -= a_delta;
            if (_breakCooldownTimer <= 0.0f) {
                _breakCooldownTimer = 0.0f;
                _isBroken = false;
                PlayFeedbackSound(SOUND_WARD_READY);
            }
        }

        if (!a_wantWard) {
            if (_isCastingWard) {
                StopWardChannel(a_actor);
            }
            if (_breakCooldownTimer <= 0.0f) {
                _isBroken = false;
            }
            return;
        }

        if (_isBroken || _breakCooldownTimer > 0.0f) {
            if (_isCastingWard) {
                StopWardChannel(a_actor);
            }
            return;
        }

        auto* avOwner = a_actor->AsActorValueOwner();
        if (!avOwner) return;

        float currentMagicka = avOwner->GetActorValue(RE::ActorValue::kMagicka);
        if (currentMagicka <= 0.0f) {
            if (_isCastingWard) StopWardChannel(a_actor);
            _isBroken = true;
            _breakCooldownTimer = Settings::wardBreakCooldown;
            TriggerWardBreakStagger(a_actor);
            return;
        }

        if (!_isCastingWard) {
            StartWardChannel(a_actor);
        } else {
            if (!HasWardActiveEffect(a_actor)) {
                if (_currentWardSpell) {
                    if (auto* caster = a_actor->GetMagicCaster(RE::MagicSystem::CastingSource::kOther)) {
                        caster->CastSpellImmediate(_currentWardSpell, false, a_actor, 1.0f, false, 0.0f, a_actor);
                    }
                }
            }

            if (_currentWardSpell) {
                float vanillaCostPerSec = static_cast<float>(_currentWardSpell->CalculateMagickaCost(a_actor));
                if (vanillaCostPerSec > 0.0f) {
                    RestoreAV(avOwner, RE::ActorValue::kMagicka, vanillaCostPerSec * a_delta);
                }
            }
        }
        SetWardRestoExpSuppressed(IsWardActive(a_actor));
    }

    bool IsWardActive(RE::Actor* a_actor) const {
        return Settings::enableMod && Settings::enableWardModule && _isCastingWard && !_isBroken && _breakCooldownTimer <= 0.0f && a_actor && a_actor == _activeActor;
    }

    std::string DescribeState(RE::Actor* a_actor) const {
        return std::format("casting={} broken={} cooldown={:.1f} activeActorMatch={} wardEffectPresent={}",
                           _isCastingWard, _isBroken, _breakCooldownTimer, (a_actor && a_actor == _activeActor),
                           HasWardActiveEffect(a_actor));
    }

    bool IsOnBreakCooldown() const {
        return _breakCooldownTimer > 0.0f;
    }

    float GetBreakCooldownRemaining() const {
        return _breakCooldownTimer;
    }

    void StartWardChannel(RE::Actor* a_actor) {
        if (!Settings::enableMod || !Settings::enableWardModule || _isBroken || _breakCooldownTimer > 0.0f || !a_actor || _isCastingWard) return;

        float currentMagicka = a_actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kMagicka);
        if (currentMagicka <= 0.0f) return;

        RE::SpellItem* targetWard = GetBestOwnedWard(a_actor);
        if (!targetWard) return;

        if (auto* caster = a_actor->GetMagicCaster(RE::MagicSystem::CastingSource::kOther)) {
            caster->CastSpellImmediate(targetWard, false, a_actor, 1.0f, false, 0.0f, a_actor);
            _currentWardSpell = targetWard;
            _activeActor = a_actor;
            _isCastingWard = true;
        }
    }

    void StopWardChannel(RE::Actor* a_actor) {
        if (!a_actor) return;

        if (auto* caster = a_actor->GetMagicCaster(RE::MagicSystem::CastingSource::kOther)) {
            caster->InterruptCast(false);
        }
        if (auto* target = a_actor->AsMagicTarget()) {
            auto handle = a_actor->GetHandle();
            if (_currentWardSpell) {
                target->DispelEffect(_currentWardSpell, handle);
            }
            static auto* greater   = RE::TESDataHandler::GetSingleton()->LookupForm<RE::SpellItem>(0x000211f0, "Skyrim.esm");
            static auto* steadfast = RE::TESDataHandler::GetSingleton()->LookupForm<RE::SpellItem>(0x000211f1, "Skyrim.esm");
            static auto* lesser    = RE::TESDataHandler::GetSingleton()->LookupForm<RE::SpellItem>(0x00013018, "Skyrim.esm");
            for (auto* w : { greater, steadfast, lesser }) {
                if (w) target->DispelEffect(w, handle);
            }
        }

        if (!Settings::isCurrentlyBlocking && !g_vanillaBlockButtonHeld) {
            if (auto* state = a_actor->AsActorState()) {
                state->actorState2.wantBlocking = 0;
            }
            a_actor->SetGraphVariableBool("IsBlocking", false);
        }

        _currentWardSpell = nullptr;
        _activeActor = nullptr;
        _isCastingWard = false;
        SetWardRestoExpSuppressed(false);
    }

    // a_wardWasActiveAtImpact: the projectile hook decides "ward absorbs this" on the physics thread, but the
    // charge is applied a frame later on the main thread. If you released block in between, IsWardActive() was
    // false by then and the (already absorbed) spell cost NOTHING. The caller passes true to charge it anyway.
    bool ProcessMagickaHit(RE::Actor* a_defender, float a_incomingDamage, bool a_isConcentrationSpell, bool a_isSpell = false,
                           bool a_wardWasActiveAtImpact = false, const RE::TESObjectREFR* a_source = nullptr) {
        if (!Settings::enableMod || !Settings::enableWardModule || !a_defender || a_incomingDamage <= 0.0f) return false;
        const bool wardActiveNow = IsWardActive(a_defender);
        if (!wardActiveNow && !a_wardWasActiveAtImpact) return false;

        auto* avOwner = a_defender->AsActorValueOwner();
        if (!avOwner) return false;

        if (a_isConcentrationSpell) {
            if (_concentrationThrottleTimer > 0.0f) {
                return true;
            }
            _concentrationThrottleTimer = 0.50f;
        }

        float effectiveDamage;
        if (a_isConcentrationSpell) {
            // Concentration magnitude is PER SECOND but a hit is only charged every 0.5 s -> charge half.
            effectiveDamage = a_incomingDamage * 0.5f;
        } else {
            effectiveDamage = (std::max)(a_incomingDamage, Settings::minMagickaDrain);
        }
        // Magicka spent per point of absorbed damage (ratio) x user multiplier x Restoration-skill discount.
        float magickaCost = effectiveDamage * Settings::wardAbsorbRatio * Settings::wardDrainCostMult *
                            GetWardSkillMultiplier(avOwner);
        float currentMagicka = avOwner->GetActorValue(RE::ActorValue::kMagicka);

        ModLogInfo("[WardDbg] ProcessMagickaHit: incoming={:.1f} conc={} spell={} cost={:.1f} magicka={:.1f}",
                        a_incomingDamage, a_isConcentrationSpell, a_isSpell, magickaCost, currentMagicka);

        if (currentMagicka >= magickaCost) {
            DamageAV(avOwner, RE::ActorValue::kMagicka, magickaCost);
            if (a_defender->IsPlayerRef()) {
                AwardWardExperienceSafe(a_defender, std::clamp(effectiveDamage * 0.8f, 10.0f, 60.0f));
            }
            PlayFeedbackSound(SOUND_WARD_ABSORB);
            PlayBlockHitAnimation(a_defender);
            if (a_isSpell && !g_wardDeflectModel.empty()) {
                static std::int64_t s_lastWardVfxMs = 0;
                const auto nowMs = GetCurrentTimeMs();
                if (!a_isConcentrationSpell || (nowMs - s_lastWardVfxMs) >= 150) {
                    s_lastWardVfxMs = nowMs;
                    if (auto* cell = a_defender->GetParentCell(); cell && cell->IsAttached()) {
                        const float yaw = a_defender->data.angle.z;
                        const bool is1st = (a_defender->IsPlayerRef() && RE::PlayerCamera::GetSingleton() &&
                                            RE::PlayerCamera::GetSingleton()->IsInFirstPerson());
                        RE::NiPoint3 pos = a_defender->GetPosition();
                        pos.x += std::sin(yaw) * 52.0f;
                        pos.y += std::cos(yaw) * 52.0f;
                        pos.z += is1st ? 96.0f : 82.0f;
                        RE::NiPoint3 rot{ 0.0f, 0.0f, yaw };
                        RE::BSTempEffectParticle::Spawn(cell, g_wardDeflectDur, g_wardDeflectModel.c_str(), rot, pos, 1.35f, 7, nullptr);
                    }
                }
            }
            return true;
        } else if (!wardActiveNow) {
            // Ward was dropped after the impact: it still absorbed the spell, take what magicka there is.
            DamageAV(avOwner, RE::ActorValue::kMagicka, currentMagicka);
            if (a_defender->IsPlayerRef()) {
                AwardWardExperienceSafe(a_defender, std::clamp(effectiveDamage * 0.8f, 10.0f, 60.0f));
            }
            return true;
        } else {
            DamageAV(avOwner, RE::ActorValue::kMagicka, currentMagicka);
            _isBroken = true;
            _breakCooldownTimer = Settings::wardBreakCooldown;
            StopWardChannel(a_defender);
            TriggerWardBreakStagger(a_defender, a_source);
            return false;
        }
    }

private:
    // Restoration skill makes the ward cheaper: 15 -> no reduction, 100 -> fWardSkillMaxReduction (default 50%).
    static float GetWardSkillMultiplier(RE::ActorValueOwner* a_avOwner) {
        if (!a_avOwner) return 1.0f;
        const float resto = a_avOwner->GetActorValue(RE::ActorValue::kRestoration);
        const float t = std::clamp((resto - 15.0f) / 85.0f, 0.0f, 1.0f);
        return std::clamp(1.0f - Settings::wardSkillMaxReduction * t, 0.0f, 1.0f);
    }

    void TriggerWardBreakStagger(RE::Actor* a_actor, const RE::TESObjectREFR* a_source = nullptr) {
        if (!a_actor) return;
        PlayFeedbackSound(SOUND_WARD_BREAK);
        ComboStaggerBypassScope bypassScope;
        a_actor->SetGraphVariableFloat("staggerDirection", ComputeStaggerDirection(a_actor, a_source));
        a_actor->SetGraphVariableFloat("StaggerMagnitude", 1.0f);
        a_actor->NotifyAnimationGraph("staggerStart");
    }

    bool HasWardActiveEffect(RE::Actor* a_actor) const {
        if (!a_actor || !_currentWardSpell) return false;
        if (auto* target = a_actor->AsMagicTarget()) {
            if (auto* list = target->GetActiveEffectList()) {
                for (auto* eff : *list) {
                    if (eff && eff->spell == _currentWardSpell) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    RE::SpellItem* GetBestOwnedWard(RE::Actor* a_actor) const {
        static auto* greater   = RE::TESDataHandler::GetSingleton()->LookupForm<RE::SpellItem>(0x000211f0, "Skyrim.esm");
        static auto* steadfast = RE::TESDataHandler::GetSingleton()->LookupForm<RE::SpellItem>(0x000211f1, "Skyrim.esm");
        static auto* lesser    = RE::TESDataHandler::GetSingleton()->LookupForm<RE::SpellItem>(0x00013018, "Skyrim.esm");

        for (auto* ward : { greater, steadfast, lesser }) {
            if (ward && a_actor->HasSpell(ward)) {
                return ward;
            }
        }
        return lesser;
    }

    bool _isBroken = false;
    bool _isCastingWard = false;
    float _breakCooldownTimer = 0.0f;
    float _concentrationThrottleTimer = 0.0f;
    RE::SpellItem* _currentWardSpell = nullptr;
    RE::Actor* _activeActor = nullptr;
};

namespace WardCleanup {
    inline void Tick() {
        auto toProcess = PopUnprocessedMainThreadKills();
        for (const auto& item : toProcess) {
            // 1) Process Magicka drain on the Main Thread so DamageAV / DispelEffect / Stagger never race with Havok
            if (item.defenderFormID != 0) {
                if (auto* defForm = RE::TESForm::LookupByID(item.defenderFormID)) {
                    if (auto* defender = defForm->As<RE::Actor>()) {
                        if (IsValidCombatant(defender)) {
                            const RE::TESObjectREFR* staggerSource = nullptr;
                            if (auto* srcForm = RE::TESForm::LookupByID(item.projFormID)) {
                                if (auto* srcProj = srcForm->As<RE::Projectile>()) {
                                    auto* shooter = srcProj->GetProjectileRuntimeData().shooter.get()
                                        ? srcProj->GetProjectileRuntimeData().shooter.get()->As<RE::Actor>()
                                        : nullptr;
                                    staggerSource = (shooter && shooter != defender) ? static_cast<const RE::TESObjectREFR*>(shooter) : srcProj;
                                }
                            }
                            auto* avOwner = defender->AsActorValueOwner();
                            float magBefore = avOwner ? avOwner->GetActorValue(RE::ActorValue::kMagicka) : -1.0f;
                            bool held = WardSubsystem::GetSingleton().ProcessMagickaHit(defender, item.spellDamage, item.isConcentration, true, true, staggerSource);
                            float magAfter = avOwner ? avOwner->GetActorValue(RE::ActorValue::kMagicka) : -1.0f;
                            ModLogInfo("[WardCleanup] Absorbed spell proj {:08X}: dmg={:.1f} conc={} held={} magBefore={:.1f} magAfter={:.1f}",
                                            item.projFormID, item.spellDamage, item.isConcentration, held, magBefore, magAfter);
                        }
                    }
                }
            }

            // 2) Kill and delete the projectile safely on the Main Thread
            if (auto* form = RE::TESForm::LookupByID(item.projFormID)) {
                if (auto* proj = form->As<RE::Projectile>()) {
                    auto& rt = proj->GetProjectileRuntimeData();
                    rt.linearVelocity = { 0.0f, 0.0f, 0.0f };
                    rt.velocity = { 0.0f, 0.0f, 0.0f };
                    rt.weaponDamage = 0.0f;
                    rt.explosion = nullptr;
                    rt.desiredTarget.reset();

                    if (auto* root3D = proj->Get3D()) {
                        PurgeProjectileSceneGraph(root3D);
                    }

                    RE::NiPoint3 sinkPos = item.impactPos;
                    sinkPos.z = -30000.0f;
                    proj->SetPosition(sinkPos);

                    CallProjectileKill(proj);
                    proj->Disable();
                    proj->SetDelete(true);
                }
            }

            SweepTempEffects(item.projHandle, item.impactPos);
        }

        SweepExpiredEntries();
    }
}

inline bool IsPlayerActivelyHoldingBlockKey(RE::Actor* a_actor) {
    if (!a_actor) return false;
    if (IsActorStaggered(a_actor)) return false;
    if (WardSubsystem::GetSingleton().IsWardActive(a_actor)) return false;
    if (!a_actor->IsPlayerRef()) {
        return a_actor->IsBlocking();
    }
    if (DodgeManager::GetSingleton()->IsDodgeActive()) {
        return false;
    }
    return Settings::isCurrentlyBlocking || g_vanillaBlockButtonHeld || a_actor->IsBlocking();
}

// =========================================
// PARRY MANAGER & ANIMATION GRAPH LISTENER
// =========================================
inline std::unordered_map<RE::FormID, std::int64_t> g_npcGuardBreakCooldownUntilMs;

class ParryManager
{
public:
    struct ParryTracker {
        float timer{ 0.0f };
        bool expired{ false };
    };

    static ParryManager* GetSingleton() {
        static ParryManager singleton;
        return &singleton;
    }

    void init() {
        _precision_API = reinterpret_cast<PRECISION_API::IVPrecision1*>(PRECISION_API::RequestPluginAPI());
        if (_precision_API) {
            if (_precision_API->AddPreHitCallback(SKSE::GetPluginHandle(), precisionPrehitCallbackFunc) == PRECISION_API::APIResult::OK) {
                SKSE::log::info("Mebeblockin: Successfully registered Precision PreHit callback.");
            }
        } else {
            SKSE::log::info("Mebeblockin: Precision API not detected. Native collision hook will be used.");
        }

        float halfAngleDeg = 75.0f;
        if (auto* gmst = RE::GameSettingCollection::GetSingleton()) {
            if (auto* setting = gmst->GetSetting("fCombatHitConeAngle")) {
                halfAngleDeg = setting->GetFloat();
            }
        }
        float halfAngleRad = halfAngleDeg * 0.0174532925f;
        _parryCosThreshold = std::cos(halfAngleRad);
    }

    bool HasPrecision() const noexcept {
        return _precision_API != nullptr;
    }

    void playParryImpact(RE::Actor* a_defender, RE::TESObjectREFR* a_attacker, bool a_isPerfectBlock = false, bool a_isParry = false) {
        if (!IsValidCombatant(a_defender)) return;

        auto* cam = RE::PlayerCamera::GetSingleton();
        bool is1stPerson = a_defender->IsPlayerRef() && cam && cam->IsInFirstPerson();
        auto* root3D = a_defender->Get3D(is1stPerson);
        if (!root3D) root3D = a_defender->Get3D(false);
        if (!root3D) return;

        // 1. Locate the blocking weapon / shield node for precise clash contact point
        RE::NiAVObject* blockNode = nullptr;
        if ((blockNode = root3D->GetObjectByName("SHIELD")) == nullptr) {
            if ((blockNode = root3D->GetObjectByName("WeaponShield")) == nullptr) {
                if ((blockNode = root3D->GetObjectByName("Weapon")) == nullptr) {
                    if ((blockNode = root3D->GetObjectByName("WEAPON")) == nullptr) {
                        if ((blockNode = root3D->GetObjectByName("NPC L Hand [LHnd]")) == nullptr) {
                            blockNode = root3D->GetObjectByName("NPC R Hand [RHnd]");
                        }
                    }
                }
            }
        }

        float yaw = a_defender->data.angle.z;
        RE::NiPoint3 fwdDir{ std::sin(yaw), std::cos(yaw), 0.0f };

        RE::NiPoint3 sparkPos;
        if (blockNode) {
            sparkPos = blockNode->world.translate;
            sparkPos.x += fwdDir.x * 10.0f;
            sparkPos.y += fwdDir.y * 10.0f;
        } else {
            sparkPos = a_defender->GetPosition();
            sparkPos.x += fwdDir.x * 40.0f;
            sparkPos.y += fwdDir.y * 40.0f;
            sparkPos.z += is1stPerson ? 45.0f : 55.0f;
        }

        RE::NiPoint3 pickDir = fwdDir;
        if (a_attacker) {
            auto aPos = a_attacker->GetPosition();
            float dx = aPos.x - sparkPos.x;
            float dy = aPos.y - sparkPos.y;
            float dist = std::sqrt(dx * dx + dy * dy);
            if (dist > 0.001f) {
                pickDir.x = dx / dist;
                pickDir.y = dy / dist;
                pickDir.z = 0.0f;
            }
        }

        // 2. Spawn spark particle directly at contact point (works for arrows/projectiles without needing Havok surface geometry)
        {
            const char* sparkModel = (g_bladeClashImpactData && g_bladeClashImpactData->GetModel() && g_bladeClashImpactData->GetModel()[0] != '\0')
                ? g_bladeClashImpactData->GetModel()
                : "Effects\\ImpactEffects\\FXSparkImpact.nif";
            const float dur = (g_bladeClashImpactData && g_bladeClashImpactData->data.effectDuration > 0.05f)
                ? g_bladeClashImpactData->data.effectDuration
                : 1.0f;
            const bool isProjectile = (a_attacker && a_attacker->AsProjectile() != nullptr);
            RE::NiPoint3 effectPos = sparkPos;
            if (isProjectile) {
                if (is1stPerson || !blockNode) {
                    effectPos = a_defender->GetPosition();
                    effectPos.x += fwdDir.x * 52.0f;
                    effectPos.y += fwdDir.y * 52.0f;
                    effectPos.z += is1stPerson ? 96.0f : 82.0f;
                } else {
                    effectPos = blockNode->world.translate;
                    effectPos.x += fwdDir.x * 15.0f;
                    effectPos.y += fwdDir.y * 15.0f;
                }
            }
            RE::NiPoint3 sparkRot{ 0.0f, 0.0f, yaw };
            if (isProjectile) {
                auto defenderHandle = a_defender->GetHandle();
                std::string modelCopy = sparkModel;
                const SoundMenu::SoundSlot slot = a_isPerfectBlock ? SoundMenu::g_arrowPerfect : SoundMenu::g_arrowNormal;
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([defenderHandle, dur, modelCopy, sparkRot, effectPos, slot, a_isPerfectBlock]() {
                        auto defenderPtr = defenderHandle.get();
                        auto* actor = defenderPtr ? defenderPtr->As<RE::Actor>() : nullptr;
                        auto* cell = actor ? actor->GetParentCell() : nullptr;
                        if (cell && cell->IsAttached()) {
                            RE::BSTempEffectParticle::Spawn(cell, dur, modelCopy.c_str(), sparkRot, effectPos, a_isPerfectBlock ? 1.5f : 1.25f, 7, nullptr);
                        }
                        if (Settings::enableSoundModule) {
                            SoundMenu::PlaySlot(slot, &effectPos);
                        }
                    });
                }
            } else if (auto* cell = a_defender->GetParentCell(); cell && cell->IsAttached()) {
                RE::BSTempEffectParticle::Spawn(cell, dur, sparkModel, sparkRot, effectPos, 1.0f, 7, nullptr);
            }
        }

        // 3. Play impact effect via BGSImpactManager (for surface marks, sound, and extra Havok decals)
        if (g_bladeClashImpact) {
            if (auto* impactMgr = RE::BGSImpactManager::GetSingleton()) {
                const char* nodeName = "NPC Spine1 [Spn1]";
                if (blockNode) {
                    nodeName = blockNode->name.c_str();
                } else if (!root3D->GetObjectByName("NPC Spine1 [Spn1]")) {
                    if (auto* rootNode = root3D->GetObjectByName("NPC Root [Root]")) {
                        nodeName = "NPC Root [Root]";
                    } else {
                        nodeName = root3D->name.c_str();
                    }
                }
                impactMgr->PlayImpactEffect(
                    a_defender,
                    g_bladeClashImpact,
                    nodeName,
                    pickDir,
                    96.0f,
                    false,
                    false
                );
            }
        }

        // 4. Play configured melee / shield block / perfect block / parry sound (projectiles play in AddTask above)
        if (Settings::enableSoundModule && (!a_attacker || a_attacker->AsProjectile() == nullptr)) {
            bool hasShield = false;
            if (auto* leftEquip = a_defender->GetEquippedObject(true); leftEquip && leftEquip->IsArmor()) {
                if (auto* armor = leftEquip->As<RE::TESObjectARMO>(); armor && armor->IsShield()) {
                    hasShield = true;
                }
            }
            const SoundMenu::SoundSlot slot = a_isParry
                ? SoundMenu::g_meleeParry
                : (a_isPerfectBlock ? SoundMenu::g_meleePerfect : (hasShield ? SoundMenu::g_shieldNormal : SoundMenu::g_meleeNormal));
            if (auto* tasks = SKSE::GetTaskInterface()) {
                RE::NiPoint3 posCopy = sparkPos;
                tasks->AddTask([slot, posCopy]() {
                    SoundMenu::PlaySlot(slot, &posCopy);
                });
            }
        }
    }

    bool IsOnParryCooldown(RE::Actor* a_actor) const {
        if (!a_actor) return false;
        std::shared_lock<std::shared_mutex> lock(mtx_parryTimer);
        auto it = _parryCooldowns.find(a_actor->GetFormID());
        return (it != _parryCooldowns.end() && it->second > 0.0f);
    }

    float GetParryCooldownRemaining(RE::Actor* a_actor) const {
        if (!a_actor) return 0.0f;
        std::shared_lock<std::shared_mutex> lock(mtx_parryTimer);
        auto it = _parryCooldowns.find(a_actor->GetFormID());
        return (it != _parryCooldowns.end()) ? it->second : 0.0f;
    }

    void startTimingParry(RE::Actor* a_actor) {
        if (!Settings::enableMod || !Settings::enableParryModule) return;
        if (!IsValidCombatant(a_actor)) return;

        RE::FormID id = a_actor->GetFormID();
        std::unique_lock<std::shared_mutex> lock(mtx_parryTimer);

        auto cdIt = _parryCooldowns.find(id);
        if (cdIt != _parryCooldowns.end() && cdIt->second > 0.0f) {
            _bUpdate = true;
            return;
        }

        if (_parryTrackers.find(id) == _parryTrackers.end()) {
            _parryTrackers[id] = { 0.0f, false };
            _bUpdate = true;
        }
    }

    void finishTimingParry(RE::Actor* a_actor, bool a_succeeded = false) {
        if (!IsValidCombatant(a_actor)) return;
        RE::FormID id = a_actor->GetFormID();
        
        std::unique_lock<std::shared_mutex> wLock(mtx_parryTimer);
        auto it = _parryTrackers.find(id);
        if (it != _parryTrackers.end()) {
            if (!a_succeeded && Settings::fParryCooldownSec > 0.0f) {
                _parryCooldowns[id] = (std::max)(_parryCooldowns[id], Settings::fParryCooldownSec);
                _bUpdate = true;
            }
            _parryTrackers.erase(it);
        }
        if (a_succeeded) {
            _parryCooldowns.erase(id);
        }
    }

    void update(float a_delta) {
        if (!Settings::enableMod || !Settings::enableParryModule || !_bUpdate) return;

        std::unique_lock<std::shared_mutex> lock(mtx_parryTimer);
        if (_parryTrackers.empty() && _parryCooldowns.empty()) {
            _bUpdate = false;
            return;
        }

        for (auto it = _parryCooldowns.begin(); it != _parryCooldowns.end();) {
            it->second -= a_delta;
            if (it->second <= 0.0f) {
                it = _parryCooldowns.erase(it);
            } else {
                ++it;
            }
        }

        for (auto it = _parryTrackers.begin(); it != _parryTrackers.end();) {
            it->second.timer += a_delta;
            if (!it->second.expired && it->second.timer > Settings::fParryWindow_End) {
                it->second.expired = true;
                if (Settings::fParryCooldownSec > 0.0f) {
                    _parryCooldowns[it->first] = (std::max)(_parryCooldowns[it->first], Settings::fParryCooldownSec);
                }
            }
            if (it->second.timer > (Settings::fParryWindow_End + 1.0f)) {
                it = _parryTrackers.erase(it);
            } else {
                ++it;
            }
        }
    }

    bool inBlockAngle(RE::Actor* a_blocker, RE::TESObjectREFR* a_obj, float* a_outBodyDot = nullptr, float* a_outCamDot = nullptr) {
        if (!IsValidCombatant(a_blocker) || !a_obj) return false;

        auto defenderPos = a_blocker->GetPosition();
        auto attackerPos = a_obj->GetPosition();

        float dx = attackerPos.x - defenderPos.x;
        float dy = attackerPos.y - defenderPos.y;
        float distSq = dx * dx + dy * dy;

        if (distSq < 0.0001f) {
            if (a_outBodyDot) *a_outBodyDot = 1.0f;
            if (a_outCamDot) *a_outCamDot = 1.0f;
            return true;
        }

        float invDist = 1.0f / std::sqrt(distSq);
        float dirX = dx * invDist;
        float dirY = dy * invDist;

        float yaw = a_blocker->data.angle.z;
        float forwardX = std::sin(yaw);
        float forwardY = std::cos(yaw);

        float dotProduct = (forwardX * dirX) + (forwardY * dirY);
        if (a_outBodyDot) *a_outBodyDot = dotProduct;
        if (a_outCamDot) {
            if (auto* pc = a_blocker->As<RE::PlayerCharacter>()) {
                float camYaw = GetTrueCameraYaw(pc);
                *a_outCamDot = (std::sin(camYaw) * dirX) + (std::cos(camYaw) * dirY);
            } else {
                *a_outCamDot = dotProduct;
            }
        }
        float cosThreshold = _parryCosThreshold;
        if (a_blocker->IsPlayerRef()) {
            const float deg = std::clamp(Settings::blockAngleDegrees, 30.0f, 360.0f);
            if (deg >= 359.5f) {
                return true;
            }
            const float halfRad = (deg * 0.5f) * (3.14159265f / 180.0f);
            cosThreshold = std::cos(halfRad);
        }
        return dotProduct >= cosThreshold;
    }

    static void SnapBlockerToSource(RE::Actor* a_blocker, RE::TESObjectREFR* a_source, bool a_deferToMainThread = false) {
        if (!Settings::snapToAttackerOnBlock || !a_blocker || !a_blocker->IsPlayerRef() || !a_source || a_source == a_blocker) {
            return;
        }
        const auto blockerPos = a_blocker->GetPosition();
        const auto sourcePos = a_source->GetPosition();
        const float dx = sourcePos.x - blockerPos.x;
        const float dy = sourcePos.y - blockerPos.y;
        if ((dx * dx + dy * dy) < 0.0001f) {
            return;
        }
        const float targetYaw = std::atan2(dx, dy);
        if (a_deferToMainThread) {
            const auto blockerID = a_blocker->GetFormID();
            if (auto* tasks = SKSE::GetTaskInterface()) {
                tasks->AddTask([blockerID, targetYaw]() {
                    if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && pc->GetFormID() == blockerID && !pc->IsDead()) {
                        auto ang = pc->data.angle;
                        ang.z = targetYaw;
                        pc->SetAngle(ang);
                    }
                });
            }
        } else {
            auto ang = a_blocker->data.angle;
            ang.z = targetYaw;
            a_blocker->SetAngle(ang);
        }
    }

    void logPlayerBlockDbg(RE::Actor* a_defender, RE::TESObjectREFR* a_source, const char* a_outcome,
                           float a_rawDmg, float a_postDmg, float a_stamCost, float a_curStam,
                           bool a_engBlocked = false, bool a_isPowerAtk = false, bool a_isBashHit = false) {
        if (!Settings::enableLogging || !a_defender || !a_defender->IsPlayerRef()) return;

        auto* pc = a_defender->As<RE::PlayerCharacter>();
        auto* st = a_defender->AsActorState();
        auto* dm = DodgeManager::GetSingleton();
        bool gIsBlk = false, gBBlk = false, gIsStag = false, gBStag = false, gRecoil = false;
        a_defender->GetGraphVariableBool("IsBlocking", gIsBlk);
        a_defender->GetGraphVariableBool("bIsBlocking", gBBlk);
        a_defender->GetGraphVariableBool("IsStaggering", gIsStag);
        a_defender->GetGraphVariableBool("bIsStaggering", gBStag);
        a_defender->GetGraphVariableBool("bInRecoil", gRecoil);

        float bodyDot = 1.0f, camDot = 1.0f;
        if (a_source) {
            inBlockAngle(a_defender, a_source, &bodyDot, &camDot);
        }
        const auto now = GetCurrentTimeMs();
        const auto stagAgeMs = (g_lastStaggerMs > 0 && now >= g_lastStaggerMs) ? (now - g_lastStaggerMs) : -1;
        const auto pbAgeMs = (Settings::blockStartTimeMs > 0 && now >= Settings::blockStartTimeMs) ? (now - Settings::blockStartTimeMs) : -1;
        const auto commitRemMs = (Settings::blockCommitUntilMs > now) ? (Settings::blockCommitUntilMs - now) : 0;

        ModLogInfo(
            "[BlockDbg] {} dmg={:.1f}->{:.1f} stam={:.1f}(cost={:.1f}) dot(body={:.2f},cam={:.2f}>={:.2f}) blk(alt={},van={},eng={},act={},want={},g={}/{},phys={},commitRem={}ms,pbAge={}ms) stag(state={},rec={},g={}/{},age={}ms) dodge(act={},rollRec={},stand={}) atkSt={} flags(engBlk={},pa={},bash={}) src={:08X}",
            a_outcome ? a_outcome : "?",
            a_rawDmg, a_postDmg, a_curStam, a_stamCost,
            bodyDot, camDot, _parryCosThreshold,
            Settings::isCurrentlyBlocking, g_vanillaBlockButtonHeld, a_engBlocked, a_defender->IsBlocking(),
            st ? static_cast<int>(st->actorState2.wantBlocking) : -1,
            gIsBlk, gBBlk,
            pc ? UI::IsAnyBlockKeyPhysicallyHeld() : false,
            commitRemMs, pbAgeMs,
            st ? static_cast<int>(st->actorState2.staggered) : -1,
            st ? static_cast<int>(st->actorState2.recoil) : -1,
            gIsStag, gBStag, stagAgeMs,
            dm->IsDodgeActive(), dm->IsActivelyRolling(), false,
            st ? static_cast<int>(st->GetAttackState()) : -1,
            a_engBlocked, a_isPowerAtk, a_isBashHit,
            a_source ? a_source->GetFormID() : 0);
    }

    bool inParryState(RE::Actor* a_actor) {
        if (!Settings::enableMod || !Settings::enableParryModule || !IsValidCombatant(a_actor)) return false;
        std::shared_lock<std::shared_mutex> lock(mtx_parryTimer);
        RE::FormID id = a_actor->GetFormID();

        auto cdIt = _parryCooldowns.find(id);
        if (cdIt != _parryCooldowns.end() && cdIt->second > 0.0f) {
            return false;
        }

        auto it = _parryTrackers.find(id);
        if (it != _parryTrackers.end()) {
            return !it->second.expired && 
                   it->second.timer >= Settings::fParryWindow_Start && 
                   it->second.timer <= Settings::fParryWindow_End;
        }
        return false;
    }

    bool canParry(RE::Actor* a_parrier, RE::TESObjectREFR* a_obj) {
        if (IsPureMageOrStaffLoadout(a_parrier)) return false;
        return Settings::enableMod && Settings::enableParryModule && inParryState(a_parrier) && inBlockAngle(a_parrier, a_obj);
    }

    void triggerMaxStagger(RE::Actor* a_parrier, RE::Actor* a_attacker) {
        if (!IsValidCombatant(a_parrier)) return;

        ComboStaggerBypassScope bypassScope;

        if (IsValidCombatant(a_attacker) && a_attacker != a_parrier) {
            static const RE::BSFixedString s_staggerDirection = "staggerDirection";
            static const RE::BSFixedString s_staggerMagnitude = "StaggerMagnitude";
            static const RE::BSFixedString s_staggerStart     = "staggerStart";
            static const RE::BSFixedString s_isAttacking      = "isAttacking";

            a_attacker->SetGraphVariableBool(s_isAttacking, false);
            const float direction = ComputeStaggerDirection(a_attacker, a_parrier);
            float parryMag = (std::max)(Settings::parryStaggerMagnitude, 2.0f);
            int staggerDurationMs = static_cast<int>(std::clamp(parryMag * 800.0f, 1000.0f, 2200.0f));
            g_parriedVictimFormID.store(a_attacker->GetFormID());
            g_parriedVictimStaggerEndMs.store(GetCurrentTimeMs() + staggerDurationMs);

            {
                std::lock_guard<std::mutex> lock(g_antiStaggerMtx);
                for (auto it = g_antiStaggerList.begin(); it != g_antiStaggerList.end();) {
                    if (it->actorId == a_attacker->GetFormID()) {
                        it = g_antiStaggerList.erase(it);
                    } else {
                        ++it;
                    }
                }
            }

            a_attacker->SetGraphVariableFloat(s_staggerDirection, direction);
            a_attacker->SetGraphVariableFloat(s_staggerMagnitude, parryMag);
            a_attacker->NotifyAnimationGraph(s_staggerStart);
        } else {
            a_parrier->SetGraphVariableFloat("staggerDirection", 0.0f);
            a_parrier->SetGraphVariableFloat("StaggerMagnitude", 1.0f);
            a_parrier->NotifyAnimationGraph("staggerStart");
        }
    }

    bool processMeleeParry(RE::Actor* a_attacker, RE::Actor* a_parrier) {
        if (!Settings::enableMod || !Settings::enableParryModule || !Settings::enableBashParry || !IsValidCombatant(a_attacker) || !IsValidCombatant(a_parrier)) return false;

        if (canParry(a_parrier, a_attacker)) {
            SoundMenu::BeginMeleeAudioSuppression(80);
            finishTimingParry(a_parrier, true);
            triggerMaxStagger(a_parrier, a_attacker); 
            playParryImpact(a_parrier, a_attacker, true, true);
            PlayBlockHitAnimation(a_parrier);
            TriggerPerfectBlockFeedback(a_parrier, !Settings::enableSoundModule || !Settings::soundMuteDefaultPerfectThud);

            if (Settings::enableBlockExperience && a_parrier->IsPlayerRef()) {
                if (auto* player = a_parrier->As<RE::PlayerCharacter>()) {
                    player->AddSkillExperience(RE::ActorValue::kBlock, 50.0f * Settings::blockExperienceMult);
                }
            }
            return true;
        }
        return false;
    }

    bool processProjectileParry(RE::Actor* a_blocker, RE::Projectile* a_projectile) {
        if (!Settings::enableMod || !Settings::enableParryModule || !IsValidCombatant(a_blocker) || !a_projectile) return false;
        if (!canParry(a_blocker, a_projectile)) return false;

        finishTimingParry(a_blocker, true);
        playParryImpact(a_blocker, a_projectile, true);
        PlayBlockHitAnimation(a_blocker);
        TriggerPerfectBlockFeedback(a_blocker, false);
        DeflectProjectileOffWeapon(a_blocker, a_projectile, true);

        if (Settings::enableBlockExperience && a_blocker->IsPlayerRef()) {
            AwardBlockExperienceSafe(a_blocker, 30.0f * Settings::blockExperienceMult);
        }
        return true;
    }

    bool processHitDataStaminaBlock(RE::Actor* a_defender, RE::HitData& a_hitData) {
        if (!Settings::enableMod || !Settings::enableBlockModule) return false;

        auto* defender = a_defender ? a_defender : (a_hitData.target.get() ? a_hitData.target.get()->As<RE::Actor>() : nullptr);
        auto* attacker = a_hitData.aggressor.get() ? a_hitData.aggressor.get()->As<RE::Actor>() : nullptr;

        if (!IsValidCombatant(defender)) return false;
        bool isPlayer = defender->IsPlayerRef();
        if (!isPlayer && !Settings::bEnableNPCStaminaBlocking) return false;

        bool isWardActive = WardSubsystem::GetSingleton().IsWardActive(defender);
        bool staminaBlockEnabled = isPlayer ? Settings::enableStaminaBlocking : Settings::bEnableNPCStaminaBlocking;
        if (isPlayer && DodgePoseEngine::HasExternalBlendingMod() && Settings::meleeBlockPriority == 1 && !isWardActive) {
            return false;
        }
        const bool isMageOrStaff = IsPureMageOrStaffLoadout(defender);
        auto* avOwner = defender->AsActorValueOwner();
        const float dbgRawDmg = a_hitData.totalDamage;
        const float dbgCurStam = avOwner ? avOwner->GetActorValue(RE::ActorValue::kStamina) : -1.0f;
        const bool dbgEngBlk = a_hitData.flags.any(RE::HitData::Flag::kBlocked);
        const bool dbgPa = a_hitData.flags.any(RE::HitData::Flag::kPowerAttack);
        const bool dbgBash = a_hitData.flags.any(RE::HitData::Flag::kBash);

        if (!staminaBlockEnabled && !isWardActive) {
            if (isPlayer) logPlayerBlockDbg(defender, attacker, "Melee:StaminaDisabled", dbgRawDmg, dbgRawDmg, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
            return false;
        }
        if (isMageOrStaff && !isWardActive) {
            if (isPlayer) logPlayerBlockDbg(defender, attacker, "Melee:MageNoWard", dbgRawDmg, dbgRawDmg, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
            return false;
        }

        bool isBlocking = false;
        if (isPlayer) {
            if (IsActorStaggered(defender)) {
                logPlayerBlockDbg(defender, attacker, "Melee:RejStaggered", dbgRawDmg, dbgRawDmg, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
                return false;
            }
            if (!Settings::allowBlockInMidAir && IsActorInMidAir(defender)) {
                logPlayerBlockDbg(defender, attacker, "Melee:RejMidAir", dbgRawDmg, dbgRawDmg, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
                return false;
            }
            if (!Settings::allowBlockWhileSwimming && IsActorSwimming(defender)) {
                logPlayerBlockDbg(defender, attacker, "Melee:RejSwimming", dbgRawDmg, dbgRawDmg, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
                return false;
            }
            isBlocking = IsPlayerActivelyHoldingBlockKey(defender);
            if (!isBlocking && !isWardActive) {
                logPlayerBlockDbg(defender, attacker, "Melee:RejNoBlockHeld", dbgRawDmg, dbgRawDmg, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
                return false;
            }
            if (attacker && !inBlockAngle(defender, attacker)) {
                logPlayerBlockDbg(defender, attacker, "Melee:RejAngle", dbgRawDmg, dbgRawDmg, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
                return false;
            }
        } else {
            bool isEngineBlocked = a_hitData.flags.any(RE::HitData::Flag::kBlocked);
            auto* defState = defender->AsActorState();
            bool npcHoldingBlock = defender->IsBlocking() || (defState && defState->actorState2.wantBlocking == 1);
            bool npcFacingAttacker = !attacker || inBlockAngle(defender, attacker);
            isBlocking = isEngineBlocked || (npcHoldingBlock && npcFacingAttacker);
            if (!isBlocking && !isWardActive) return false;
        }

        auto* defState = defender->AsActorState();
        if (defState && defState->GetAttackState() == RE::ATTACK_STATE_ENUM::kBash) {
            if (isPlayer) logPlayerBlockDbg(defender, attacker, "Melee:RejBashState", dbgRawDmg, dbgRawDmg, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
            return false;
        }

        if (!avOwner) return false;

        float incomingBase = a_hitData.physicalDamage > 0.0f ? a_hitData.physicalDamage : (a_hitData.totalDamage > 0.0f ? a_hitData.totalDamage : 20.0f);

        auto now = GetCurrentTimeMs();
        bool isPerfectBlock = false;
        if (Settings::blockStartTimeMs > 0 && (now - Settings::blockStartTimeMs) <= static_cast<std::int64_t>(Settings::perfectBlockWindowMs)) {
            isPerfectBlock = true;
        }

        if (isWardActive && isMageOrStaff) {
            float unblockedHealthDamage = incomingBase * GetPhysicalArmorReductionMultiplier(defender);
            if (WardSubsystem::GetSingleton().ProcessMagickaHit(defender, unblockedHealthDamage, false, false, false, attacker)) {
                a_hitData.flags.set(RE::HitData::Flag::kBlocked);
                bool applyChip = isPerfectBlock ? Settings::enableChipDamageOnPerfectBlock : Settings::enableStaminaChipDamage;
                float chipPct = isPerfectBlock ? Settings::fPerfectBlockChipDamagePct : Settings::fStaminaBlockChipDamagePct;
                if (applyChip && chipPct > 0.001f) {
                    float chipMultiplier = std::clamp(chipPct / 100.0f, 0.0f, 1.0f);
                    a_hitData.totalDamage *= chipMultiplier;
                    a_hitData.physicalDamage *= chipMultiplier;
                    return (chipMultiplier <= 0.001f);
                } else {
                    a_hitData.totalDamage = 0.0f;
                    a_hitData.physicalDamage = 0.0f;
                    return true;
                }
            } else {
                return false;
            }
        }

        // Pure mage / staff loadouts rely exclusively on wards for defense; they have NO access to physical stamina blocking.
        if (isMageOrStaff) {
            return false;
        }

        if (!staminaBlockEnabled) return false;

        float remainingFractionToBlock = 1.0f;

        if (isPerfectBlock && Settings::perfectBlockAbsorptionPct > 0.0f) {
            TriggerPerfectBlockFeedback(defender, !Settings::enableSoundModule || !Settings::soundMuteDefaultPerfectThud);
            if (Settings::enableBlockExperience && isPlayer) {
                if (auto* player = defender->As<RE::PlayerCharacter>()) {
                    player->AddSkillExperience(RE::ActorValue::kBlock, 25.0f * Settings::blockExperienceMult);
                }
            }
            float absorbFraction = std::clamp(Settings::perfectBlockAbsorptionPct / 100.0f, 0.0f, 1.0f);
            remainingFractionToBlock = 1.0f - absorbFraction;

            if (remainingFractionToBlock <= 0.001f) {
                SoundMenu::BeginMeleeAudioSuppression(80);
                PlayBlockHitAnimation(defender);
                playParryImpact(defender, attacker, true);
                a_hitData.flags.set(RE::HitData::Flag::kBlocked);
                a_hitData.flags.reset(RE::HitData::Flag::kPowerAttack);
                a_hitData.stagger = 0.0f;
                SnapBlockerToSource(defender, attacker);

                if (Settings::enableChipDamageOnPerfectBlock && Settings::fPerfectBlockChipDamagePct > 0.001f) {
                    float chipMultiplier = std::clamp(Settings::fPerfectBlockChipDamagePct / 100.0f, 0.0f, 1.0f);
                    a_hitData.totalDamage *= chipMultiplier;
                    a_hitData.physicalDamage *= chipMultiplier;
                    if (isPlayer) logPlayerBlockDbg(defender, attacker, "Melee:PerfectBlockChip", dbgRawDmg, a_hitData.totalDamage, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
                    return (chipMultiplier <= 0.001f);
                } else {
                    a_hitData.totalDamage = 0.0f;
                    a_hitData.physicalDamage = 0.0f;
                    if (isPlayer) logPlayerBlockDbg(defender, attacker, "Melee:PerfectBlock", dbgRawDmg, 0.0f, 0.0f, dbgCurStam, dbgEngBlk, dbgPa, dbgBash);
                    return true;
                }
            }
        }

        float skillMult = GetBlockSkillReductionMultiplier(defender);
        float staminaCost = incomingBase * remainingFractionToBlock * Settings::staminaCostMultiplier * skillMult;
        if (!isPlayer) {
            staminaCost *= Settings::fNPCStaminaBlockCostMult;
        }
        float currentStam = avOwner->GetActorValue(RE::ActorValue::kStamina);

        if (currentStam >= staminaCost) {
            DamageAV(avOwner, RE::ActorValue::kStamina, staminaCost);
            if (isPlayer) {
                Stamina::GetSingleton().SetPlayerRegenCooldown(Settings::fStaminaRegenDelay, defender);
            } else {
                Stamina::GetSingleton().SetNPCRegenCooldown(defender, Settings::fNPCStaminaRegenDelay);
                SKSE::log::info("[NPCBlock] NPC {:08X} blocked hit! Dmg: {:.1f}, StaminaCost: {:.1f}, Stamina: {:.1f} -> {:.1f}",
                    defender->GetFormID(), incomingBase, staminaCost, currentStam, avOwner->GetActorValue(RE::ActorValue::kStamina));
            }

            SoundMenu::BeginMeleeAudioSuppression(80);
            PlayBlockHitAnimation(defender);
            playParryImpact(defender, attacker);
            a_hitData.flags.set(RE::HitData::Flag::kBlocked);
            a_hitData.flags.reset(RE::HitData::Flag::kPowerAttack);
            a_hitData.stagger = 0.0f;
            SnapBlockerToSource(defender, attacker);

            bool applyChip = isPlayer ? (isPerfectBlock ? Settings::enableChipDamageOnPerfectBlock : Settings::enableStaminaChipDamage)
                                      : Settings::bEnableNPCBlockChipDamage;
            float chipPct = isPlayer ? (isPerfectBlock ? Settings::fPerfectBlockChipDamagePct : Settings::fStaminaBlockChipDamagePct)
                                     : Settings::fNPCBlockChipDamagePct;
            if (applyChip && chipPct > 0.001f) {
                float chipMultiplier = std::clamp(chipPct / 100.0f, 0.0f, 1.0f);
                a_hitData.totalDamage *= chipMultiplier;
                a_hitData.physicalDamage *= chipMultiplier;
                if (isPlayer) logPlayerBlockDbg(defender, attacker, "Melee:BlockedChip", dbgRawDmg, a_hitData.totalDamage, staminaCost, currentStam, dbgEngBlk, dbgPa, dbgBash);
                return (chipMultiplier <= 0.001f);
            } else {
                a_hitData.totalDamage = 0.0f;
                a_hitData.physicalDamage = 0.0f;
                if (isPlayer) logPlayerBlockDbg(defender, attacker, "Melee:Blocked", dbgRawDmg, 0.0f, staminaCost, currentStam, dbgEngBlk, dbgPa, dbgBash);
                return true;
            }
        } else {
            DamageAV(avOwner, RE::ActorValue::kStamina, currentStam);
            if (isPlayer) {
                Stamina::GetSingleton().SetPlayerRegenCooldown(Settings::fStaminaRegenDelay, defender);
            } else {
                Stamina::GetSingleton().SetNPCRegenCooldown(defender, Settings::fNPCStaminaRegenDelay);
            }

            float absorptionRatio = staminaCost > 0.0f ? (currentStam / staminaCost) : 0.0f;
            float unblockedRatio = (1.0f - std::clamp(absorptionRatio, 0.0f, 1.0f)) * remainingFractionToBlock;

            a_hitData.totalDamage = (std::max)(1.0f, a_hitData.totalDamage * unblockedRatio);
            a_hitData.physicalDamage = (std::max)(1.0f, a_hitData.physicalDamage * unblockedRatio);

            bool onCooldown = (!isPlayer && (now < g_npcGuardBreakCooldownUntilMs[defender->GetFormID()]));
            bool guardBreakEnabled = isPlayer ? true : (Settings::bEnableNPCGuardBreak && !onCooldown);

            if (guardBreakEnabled) {
                if (auto* state = defender->AsActorState()) {
                    state->actorState2.wantBlocking = 0;
                }
                defender->SetGraphVariableBool("IsBlocking", false);
                defender->SetGraphVariableBool("bIsBlocking", false);

                if (isPlayer) {
                    Settings::isCurrentlyBlocking = false;
                    g_wantsBlockAfterCancel = false;
                    InputTracker::GetSingleton()->ForceResetAltBlockState();
                } else {
                    g_npcGuardBreakCooldownUntilMs[defender->GetFormID()] = now + static_cast<std::int64_t>(Settings::fNPCGuardBreakCooldown * 1000.0f);
                }

                float stagMag = isPlayer ? 1.0f : Settings::fNPCGuardBreakStaggerMagnitude;
                const float stagDir = ComputeStaggerDirection(defender, attacker);

                ComboStaggerBypassScope bypassScope;
                defender->SetGraphVariableFloat("staggerDirection", stagDir);
                defender->SetGraphVariableFloat("StaggerMagnitude", stagMag);
                defender->SetGraphVariableFloat("staggerMagnitude", stagMag);
                defender->NotifyAnimationGraph("staggerStart");

                a_hitData.stagger = stagMag;
                a_hitData.flags.reset(RE::HitData::Flag::kBlocked);

                if (!isPlayer) {
                    SKSE::log::info("[NPCBlock] NPC {:08X} GUARD BROKEN! Cooldown: {:.1f}s, StaggerMag: {:.2f}",
                        defender->GetFormID(), Settings::fNPCGuardBreakCooldown, stagMag);
                }
            }

            if (isPlayer) logPlayerBlockDbg(defender, attacker, "Melee:GuardBreak", dbgRawDmg, a_hitData.totalDamage, staminaCost, currentStam, dbgEngBlk, dbgPa, dbgBash);
            playParryImpact(defender, attacker);
            return false;
        }
    }

    static PRECISION_API::PreHitCallbackReturn precisionPrehitCallbackFunc(const PRECISION_API::PrecisionHitData& a_data) {
        PRECISION_API::PreHitCallbackReturn ret;
        if (!Settings::enableMod) return ret;
        if (!a_data.target || !a_data.target->Is(RE::FormType::ActorCharacter)) {
            return ret;
        }

        auto* victim = a_data.target->As<RE::Actor>();
        auto* attacker = a_data.attacker;

        if (IsValidCombatant(victim) && IsValidCombatant(attacker)) {
            if (victim->IsPlayerRef() && DodgeManager::GetSingleton()->IsInIFrame()) {
                DodgeManager::GetSingleton()->TryTriggerPerfectDodge();
                ret.bIgnoreHit = true;
                return ret;
            }

            if (GetSingleton()->processMeleeParry(attacker, victim)) {
                ret.bIgnoreHit = true;
            }
        }
        return ret;
    }

private:
    PRECISION_API::IVPrecision1* _precision_API{ nullptr };
    std::unordered_map<RE::FormID, ParryTracker> _parryTrackers;
    std::unordered_map<RE::FormID, float> _parryCooldowns;
    mutable std::shared_mutex mtx_parryTimer;
    float _parryCosThreshold{ 0.2588f };
    bool _bUpdate{ false };
};

inline void ExecutePowerAttack(RE::PlayerCharacter* a_player, bool a_isDualWield) {
    if (!a_player) return;
    auto* avOwner = a_player->AsActorValueOwner();
    bool hasStam = a_player->IsGodMode() || (!avOwner || avOwner->GetActorValue(RE::ActorValue::kStamina) > 0.5f);
    if (!hasStam || IsActorInRestrictedActionState(a_player)) {
        g_wantsPowerAttack = false;
        g_wantsDualWieldPowerAttack = false;
        g_powerAttackBufferTimer = 0.0f;
        return;
    }

    a_player->SetGraphVariableBool("bIsPowerAttacking", true);
    g_isPlayerBashing = false;

    auto* state = a_player->AsActorState();
    const bool isSprinting = (state && state->actorState1.sprinting != 0) ||
                             Stamina::GetSingleton().IsActorSprinting(a_player);
    const auto beastForm = GetPlayerBeastForm(a_player);

    if (beastForm == BeastFormType::kWerewolf) {
        if (isSprinting) {
            RE::TESIdleForm* idleToPlay = g_wwPowerAttackRightSprint ? g_wwPowerAttackRightSprint : g_wwPowerAttackLeftSprint;
            if (idleToPlay) {
                auto* savedHead = idleToPlay->conditions.head;
                idleToPlay->conditions.head = nullptr;
                if (auto* processMgr = a_player->GetActorRuntimeData().currentProcess) {
                    processMgr->PlayIdle(a_player, idleToPlay, a_player);
                }
                idleToPlay->conditions.head = savedHead;
            }
            a_player->NotifyAnimationGraph("AttackStartDualSprinting");
            a_player->NotifyAnimationGraph("AttackStartRightSprinting");
            a_player->NotifyAnimationGraph("AttackStartLeftSprinting");
            a_player->NotifyAnimationGraph("SprintAttack");
            a_player->NotifyAnimationGraph("attackPowerStart_Sprint");
            a_player->NotifyAnimationGraph("attackStartSprint");
        } else {
            enum class AttackDir { kInPlace, kForward, kBackward, kLeft, kRight };
            AttackDir dir = AttackDir::kInPlace;

            if (Settings::enableDirectionalPowerAttack && !a_isDualWield) {
                float rightIn = 0.0f;
                float forwardIn = 0.0f;
                GetUnifiedMovementInput(rightIn, forwardIn);

                if (std::abs(rightIn) > 0.15f || std::abs(forwardIn) > 0.15f) {
                    if (std::abs(forwardIn) >= std::abs(rightIn)) {
                        dir = (forwardIn >= 0.0f) ? AttackDir::kForward : AttackDir::kBackward;
                    } else {
                        dir = (rightIn >= 0.0f) ? AttackDir::kRight : AttackDir::kLeft;
                    }
                } else {
                    float speed = 0.0f;
                    a_player->GetGraphVariableFloat("Speed", speed);
                    if (speed > 0.1f) {
                        float graphDir = 0.0f;
                        a_player->GetGraphVariableFloat("Direction", graphDir);
                        if (graphDir >= -45.0f && graphDir <= 45.0f) dir = AttackDir::kForward;
                        else if (graphDir > 45.0f && graphDir <= 135.0f) dir = AttackDir::kRight;
                        else if (graphDir < -45.0f && graphDir >= -135.0f) dir = AttackDir::kLeft;
                        else dir = AttackDir::kBackward;
                    }
                }
            }

            if (state) {
                state->actorState1.movingForward = (dir == AttackDir::kForward) ? 1 : 0;
                state->actorState1.movingBack    = (dir == AttackDir::kBackward) ? 1 : 0;
                state->actorState1.movingRight   = (dir == AttackDir::kRight) ? 1 : 0;
                state->actorState1.movingLeft    = (dir == AttackDir::kLeft) ? 1 : 0;
            }

            float graphDirectionDeg = 0.0f;
            if (dir == AttackDir::kRight) graphDirectionDeg = 90.0f;
            else if (dir == AttackDir::kLeft) graphDirectionDeg = -90.0f;
            else if (dir == AttackDir::kBackward) graphDirectionDeg = 180.0f;
            a_player->SetGraphVariableFloat("Direction", graphDirectionDeg);
            if (dir != AttackDir::kInPlace) {
                a_player->SetGraphVariableFloat("Speed", 200.0f);
            }

            RE::TESIdleForm* idleToPlay = nullptr;
            switch (dir) {
            case AttackDir::kForward:
                idleToPlay = g_wwPowerAttackRightRunning ? g_wwPowerAttackRightRunning : g_wwPowerAttackLeftRunning;
                a_player->NotifyAnimationGraph("AttackStartDualRunning");
                a_player->NotifyAnimationGraph("AttackStartRightRunningPower");
                a_player->NotifyAnimationGraph("AttackStartLeftRunningPower");
                a_player->NotifyAnimationGraph("AttackStartRightPower");
                break;
            case AttackDir::kLeft:
                idleToPlay = g_wwPowerAttackLeft ? g_wwPowerAttackLeft : g_wwPowerAttackLeftRunning;
                a_player->NotifyAnimationGraph("AttackStartLeftPower");
                a_player->NotifyAnimationGraph("AttackStartLeftSide");
                break;
            case AttackDir::kRight:
                idleToPlay = g_wwPowerAttackRight ? g_wwPowerAttackRight : g_wwPowerAttackRightRunning;
                a_player->NotifyAnimationGraph("AttackStartRightPower");
                a_player->NotifyAnimationGraph("AttackStartRightSide");
                break;
            case AttackDir::kBackward:
                idleToPlay = g_wwPowerAttackDual ? g_wwPowerAttackDual : g_wwPowerAttackLeft;
                a_player->NotifyAnimationGraph("AttackStartBackHand");
                a_player->NotifyAnimationGraph("AttackStartDual");
                a_player->NotifyAnimationGraph("AttackStartLeftPower");
                break;
            case AttackDir::kInPlace:
            default:
                idleToPlay = g_wwPowerAttackDual ? g_wwPowerAttackDual : g_wwPowerAttackRight;
                a_player->NotifyAnimationGraph("AttackStartDual");
                a_player->NotifyAnimationGraph("AttackDualPowerComboAD");
                a_player->NotifyAnimationGraph("AttackStartRightPower");
                a_player->NotifyAnimationGraph("AttackStartLeftPower");
                break;
            }

            if (idleToPlay) {
                auto* savedHead = idleToPlay->conditions.head;
                idleToPlay->conditions.head = nullptr;
                if (auto* processMgr = a_player->GetActorRuntimeData().currentProcess) {
                    processMgr->PlayIdle(a_player, idleToPlay, a_player);
                }
                idleToPlay->conditions.head = savedHead;
            }

            a_player->NotifyAnimationGraph("InitiatePowerAttack");
            a_player->NotifyAnimationGraph("attackPowerStart");
            a_player->NotifyAnimationGraph("attackStart");
        }

        g_wantsPowerAttack = false;
        g_wantsDualWieldPowerAttack = false;
        g_powerAttackBufferTimer = 0.0f;
        return;
    }

    if (beastForm == BeastFormType::kVampireLord) {
        bool isLevitating = false;
        if (a_player->GetGraphVariableBool("isLevitating", isLevitating) && isLevitating) {
            // Hover / flight mode is magical casting mode; no melee claw power attacks while flying.
            g_wantsPowerAttack = false;
            g_wantsDualWieldPowerAttack = false;
            g_powerAttackBufferTimer = 0.0f;
            return;
        }

        if (isSprinting) {
            a_player->NotifyAnimationGraph("BatSprintStart");
            a_player->NotifyAnimationGraph("AttackStartDual");
            a_player->NotifyAnimationGraph("AttackPowerStart_Right");
            a_player->NotifyAnimationGraph("AttackPowerStart_Left");
            a_player->NotifyAnimationGraph("attackPowerStart_Sprint");
            a_player->NotifyAnimationGraph("attackStartSprint");
        } else {
            enum class AttackDir { kInPlace, kForward, kBackward, kLeft, kRight };
            AttackDir dir = AttackDir::kInPlace;

            if (Settings::enableDirectionalPowerAttack && !a_isDualWield) {
                float rightIn = 0.0f;
                float forwardIn = 0.0f;
                GetUnifiedMovementInput(rightIn, forwardIn);

                if (std::abs(rightIn) > 0.15f || std::abs(forwardIn) > 0.15f) {
                    if (std::abs(forwardIn) >= std::abs(rightIn)) {
                        dir = (forwardIn >= 0.0f) ? AttackDir::kForward : AttackDir::kBackward;
                    } else {
                        dir = (rightIn >= 0.0f) ? AttackDir::kRight : AttackDir::kLeft;
                    }
                } else {
                    float speed = 0.0f;
                    a_player->GetGraphVariableFloat("Speed", speed);
                    if (speed > 0.1f) {
                        float graphDir = 0.0f;
                        a_player->GetGraphVariableFloat("Direction", graphDir);
                        if (graphDir >= -45.0f && graphDir <= 45.0f) dir = AttackDir::kForward;
                        else if (graphDir > 45.0f && graphDir <= 135.0f) dir = AttackDir::kRight;
                        else if (graphDir < -45.0f && graphDir >= -135.0f) dir = AttackDir::kLeft;
                        else dir = AttackDir::kBackward;
                    }
                }
            }

            if (state) {
                state->actorState1.movingForward = (dir == AttackDir::kForward) ? 1 : 0;
                state->actorState1.movingBack    = (dir == AttackDir::kBackward) ? 1 : 0;
                state->actorState1.movingRight   = (dir == AttackDir::kRight) ? 1 : 0;
                state->actorState1.movingLeft    = (dir == AttackDir::kLeft) ? 1 : 0;
            }

            float graphDirectionDeg = 0.0f;
            if (dir == AttackDir::kRight) graphDirectionDeg = 90.0f;
            else if (dir == AttackDir::kLeft) graphDirectionDeg = -90.0f;
            else if (dir == AttackDir::kBackward) graphDirectionDeg = 180.0f;
            a_player->SetGraphVariableFloat("Direction", graphDirectionDeg);
            if (dir != AttackDir::kInPlace) {
                a_player->SetGraphVariableFloat("Speed", 200.0f);
            }

            RE::TESIdleForm* idleToPlay = nullptr;
            switch (dir) {
            case AttackDir::kForward:
                idleToPlay = g_vlPowerAttackRight ? g_vlPowerAttackRight : g_vlPowerAttackLeft;
                a_player->NotifyAnimationGraph("AttackPowerStart_Right");
                a_player->NotifyAnimationGraph("AttackPowerStart_Left");
                a_player->NotifyAnimationGraph("MT_PowerAttackRight");
                a_player->NotifyAnimationGraph("RunForwardAttackRight");
                break;
            case AttackDir::kLeft:
                idleToPlay = g_vlPowerAttackLeft ? g_vlPowerAttackLeft : g_vlPowerAttackRight;
                a_player->NotifyAnimationGraph("AttackPowerStart_Left");
                a_player->NotifyAnimationGraph("MT_PowerAttackLeft");
                a_player->NotifyAnimationGraph("RunLeftAttackLeft");
                break;
            case AttackDir::kRight:
                idleToPlay = g_vlPowerAttackRight ? g_vlPowerAttackRight : g_vlPowerAttackLeft;
                a_player->NotifyAnimationGraph("AttackPowerStart_Right");
                a_player->NotifyAnimationGraph("MT_PowerAttackRight");
                a_player->NotifyAnimationGraph("RunRightAttackRight");
                break;
            case AttackDir::kBackward:
            case AttackDir::kInPlace:
            default:
                idleToPlay = (g_vlPowerAttackRight && a_isDualWield) ? g_vlPowerAttackRight : g_vlPowerAttackLeft;
                a_player->NotifyAnimationGraph("AttackStartDual");
                a_player->NotifyAnimationGraph("AttackPowerStart_Right");
                a_player->NotifyAnimationGraph("AttackPowerStart_Left");
                a_player->NotifyAnimationGraph("MT_PowerAttackRight");
                break;
            }

            if (idleToPlay) {
                auto* savedHead = idleToPlay->conditions.head;
                idleToPlay->conditions.head = nullptr;
                if (auto* processMgr = a_player->GetActorRuntimeData().currentProcess) {
                    processMgr->PlayIdle(a_player, idleToPlay, a_player);
                }
                idleToPlay->conditions.head = savedHead;
            }

            a_player->NotifyAnimationGraph("attackPowerStart");
            a_player->NotifyAnimationGraph("attackStart");
        }

        g_wantsPowerAttack = false;
        g_wantsDualWieldPowerAttack = false;
        g_powerAttackBufferTimer = 0.0f;
        return;
    }

    const bool isDualWield = a_isDualWield || IsActorDualWieldingWeapons(a_player);

    if (isSprinting) {
        RE::TESIdleForm* idleToPlay = g_powerAttackSprint ? g_powerAttackSprint : g_powerAttackForward;
        if (idleToPlay) {
            auto* savedHead = idleToPlay->conditions.head;
            idleToPlay->conditions.head = nullptr;
            if (auto* processMgr = a_player->GetActorRuntimeData().currentProcess) {
                processMgr->PlayIdle(a_player, idleToPlay, a_player);
            }
            idleToPlay->conditions.head = savedHead;
        }

        a_player->NotifyAnimationGraph("MCO_SprintAttack");
        a_player->NotifyAnimationGraph("MCO_PowerSprintAttack");
        a_player->NotifyAnimationGraph("BFCO_SprintAttack");
        a_player->NotifyAnimationGraph("BFCO_PowerAttackSprint");
        a_player->NotifyAnimationGraph("BFCO_PowerSprintAttack");
        a_player->NotifyAnimationGraph("SBF_SprintAttack");
        if (isDualWield) {
            a_player->NotifyAnimationGraph("MCO_DualPowerAttack");
            a_player->NotifyAnimationGraph("BFCO_PowerAttackDual");
        }
        a_player->NotifyAnimationGraph("attackPowerStart_Sprint");
        a_player->NotifyAnimationGraph("attackPowerStartForwardSprint");
        a_player->NotifyAnimationGraph("attackStartSprint");
        a_player->NotifyAnimationGraph("attackPowerStart_2HMSprint");
        a_player->NotifyAnimationGraph("attackPowerStart_2HWSprint");
    } else {
        enum class AttackDir { kInPlace, kForward, kBackward, kLeft, kRight };
        AttackDir dir = AttackDir::kInPlace;

        if (Settings::enableDirectionalPowerAttack && !a_isDualWield) {
            float rightIn = 0.0f;
            float forwardIn = 0.0f;
            GetUnifiedMovementInput(rightIn, forwardIn);

            if (std::abs(rightIn) > 0.15f || std::abs(forwardIn) > 0.15f) {
                if (std::abs(forwardIn) >= std::abs(rightIn)) {
                    dir = (forwardIn >= 0.0f) ? AttackDir::kForward : AttackDir::kBackward;
                } else {
                    dir = (rightIn >= 0.0f) ? AttackDir::kRight : AttackDir::kLeft;
                }
            } else {
                float speed = 0.0f;
                a_player->GetGraphVariableFloat("Speed", speed);
                if (speed > 0.1f) {
                    float graphDir = 0.0f;
                    a_player->GetGraphVariableFloat("Direction", graphDir);
                    if (graphDir >= -45.0f && graphDir <= 45.0f) dir = AttackDir::kForward;
                    else if (graphDir > 45.0f && graphDir <= 135.0f) dir = AttackDir::kRight;
                    else if (graphDir < -45.0f && graphDir >= -135.0f) dir = AttackDir::kLeft;
                    else dir = AttackDir::kBackward;
                }
            }
        }

        if (state) {
            state->actorState1.movingForward = (dir == AttackDir::kForward) ? 1 : 0;
            state->actorState1.movingBack    = (dir == AttackDir::kBackward) ? 1 : 0;
            state->actorState1.movingRight   = (dir == AttackDir::kRight) ? 1 : 0;
            state->actorState1.movingLeft    = (dir == AttackDir::kLeft) ? 1 : 0;
        }

        float graphDirectionDeg = 0.0f;
        if (dir == AttackDir::kRight) graphDirectionDeg = 90.0f;
        else if (dir == AttackDir::kLeft) graphDirectionDeg = -90.0f;
        else if (dir == AttackDir::kBackward) graphDirectionDeg = 180.0f;
        a_player->SetGraphVariableFloat("Direction", graphDirectionDeg);
        if (dir != AttackDir::kInPlace) {
            a_player->SetGraphVariableFloat("Speed", 200.0f);
        }

        RE::TESIdleForm* idleToPlay = nullptr;
        const char* animEvent = nullptr;
        const char* bfcoEvent = nullptr;

        switch (dir) {
        case AttackDir::kForward:
            idleToPlay = g_powerAttackForward;
            animEvent = "attackPowerStartForward";
            bfcoEvent = "BFCO_PowerAttackForward";
            break;
        case AttackDir::kBackward:
            idleToPlay = g_powerAttackBackward;
            animEvent = "attackPowerStartBackward";
            bfcoEvent = "BFCO_PowerAttackBackward";
            break;
        case AttackDir::kLeft:
            idleToPlay = g_powerAttackLeft;
            animEvent = "attackPowerStartLeft";
            bfcoEvent = "BFCO_PowerAttackLeft";
            break;
        case AttackDir::kRight:
            idleToPlay = g_powerAttackRight;
            animEvent = "attackPowerStartRight";
            bfcoEvent = "BFCO_PowerAttackRight";
            break;
        case AttackDir::kInPlace:
        default:
            idleToPlay = isDualWield ? (g_powerAttackDualWield ? g_powerAttackDualWield : g_powerAttackStanding) : g_powerAttackStanding;
            animEvent = isDualWield ? "DualWieldPowerAttackStart" : "attackPowerStartInPlace";
            bfcoEvent = isDualWield ? "BFCO_PowerAttackDual" : "BFCO_PowerAttackStart";
            break;
        }

        if (idleToPlay) {
            auto* savedHead = idleToPlay->conditions.head;
            idleToPlay->conditions.head = nullptr;
            if (auto* processMgr = a_player->GetActorRuntimeData().currentProcess) {
                processMgr->PlayIdle(a_player, idleToPlay, a_player);
            }
            idleToPlay->conditions.head = savedHead;
        }

        if (bfcoEvent) a_player->NotifyAnimationGraph(bfcoEvent);

        if (isDualWield) {
            if (dir == AttackDir::kInPlace) {
                a_player->NotifyAnimationGraph("DualWieldPowerAttackStart");
                a_player->NotifyAnimationGraph("attackPowerStartDualWield");
                a_player->NotifyAnimationGraph("attackStartDualWield");
                a_player->NotifyAnimationGraph("attackPowerStartDual");
                a_player->NotifyAnimationGraph("attackStartDual");
                a_player->NotifyAnimationGraph("MCO_DualPowerAttack");
                a_player->NotifyAnimationGraph("MCO_DualAttack");
                a_player->NotifyAnimationGraph("MCO_PowerAttack");
                a_player->NotifyAnimationGraph("BFCO_PowerAttackStart");
                a_player->NotifyAnimationGraph("BFCO_PowerAttackDual");
            } else {
                a_player->NotifyAnimationGraph("MCO_PowerAttack");
                a_player->NotifyAnimationGraph("MCO_DualPowerAttack");
                a_player->NotifyAnimationGraph(animEvent);
                if (dir == AttackDir::kForward) {
                    a_player->NotifyAnimationGraph("attackPowerStartDualWieldForward");
                    a_player->NotifyAnimationGraph("attackPowerStartDualForward");
                } else if (dir == AttackDir::kBackward) {
                    a_player->NotifyAnimationGraph("attackPowerStartDualWieldBackward");
                    a_player->NotifyAnimationGraph("attackPowerStartDualBackward");
                } else if (dir == AttackDir::kLeft) {
                    a_player->NotifyAnimationGraph("attackPowerStartDualWieldLeft");
                    a_player->NotifyAnimationGraph("attackPowerStartDualLeft");
                } else if (dir == AttackDir::kRight) {
                    a_player->NotifyAnimationGraph("attackPowerStartDualWieldRight");
                    a_player->NotifyAnimationGraph("attackPowerStartDualRight");
                }
                a_player->NotifyAnimationGraph("attackPowerStart");
            }
        } else {
            a_player->NotifyAnimationGraph("MCO_PowerAttack");
            a_player->NotifyAnimationGraph(animEvent);
            if (dir == AttackDir::kInPlace) {
                a_player->NotifyAnimationGraph("BFCO_PowerAttackStart");
            }
            a_player->NotifyAnimationGraph("attackPowerStart");
            a_player->NotifyAnimationGraph("attackStart");
        }
    }

    g_wantsPowerAttack = false;
    g_wantsDualWieldPowerAttack = false;
    g_powerAttackBufferTimer = 0.0f;
}

inline void TriggerPowerAttackCombo(RE::PlayerCharacter* a_player, bool a_isDualWield) {
    ExecutePowerAttack(a_player, a_isDualWield);
}

class AnimGraphListener : public RE::BSTEventSink<RE::BSAnimationGraphEvent> {
public:
    static AnimGraphListener* GetSingleton() {
        static AnimGraphListener singleton;
        return &singleton;
    }

    RE::BSEventNotifyControl ProcessEvent(const RE::BSAnimationGraphEvent* a_event, RE::BSTEventSource<RE::BSAnimationGraphEvent>*) override {
        if (!Settings::enableMod) return RE::BSEventNotifyControl::kContinue;
        if (!a_event || !a_event->holder) {
            return RE::BSEventNotifyControl::kContinue;
        }

        auto* actor = const_cast<RE::Actor*>(a_event->holder->As<RE::Actor>());
        if (!actor || !IsValidCombatant(actor)) {
            return RE::BSEventNotifyControl::kContinue;
        }

        auto player = RE::PlayerCharacter::GetSingleton();
        if (actor == player) {
        std::string_view eventName = a_event->tag.c_str();

            const auto nowEvt = GetCurrentTimeMs();

            auto containsCI = [](std::string_view a_hay, std::string_view a_needle) {
                if (a_needle.empty() || a_hay.size() < a_needle.size()) return false;
                for (std::size_t i = 0; i + a_needle.size() <= a_hay.size(); ++i) {
                    if (StartsWithCaseInsensitive(a_hay.substr(i), a_needle)) return true;
                }
                return false;
            };

            const bool isEquipUnequipEnd = eventName == "tailUnequipEnd" ||
                                           eventName == "tailEquipEnd" ||
                                           eventName == "MTState" ||
                                           eventName == "tailMTState" ||
                                           eventName == "tailCombatState" ||
                                           eventName == "SBF_ReadyStart" ||
                                           eventName == "SBF_UnequipStop" ||
                                           eventName == "SBF_EquipStop" ||
                                           (containsCI(eventName, "equip") &&
                                            (containsCI(eventName, "stop") || containsCI(eventName, "end")));
            const bool isEquipUnequipEvent = !isEquipUnequipEnd && (
                                             StartsWithCaseInsensitive(eventName, "weapequip") ||
                                             StartsWithCaseInsensitive(eventName, "weapunequip") ||
                                             StartsWithCaseInsensitive(eventName, "weapsheathe") ||
                                             StartsWithCaseInsensitive(eventName, "weaponsheathe") ||
                                             StartsWithCaseInsensitive(eventName, "weapondraw") ||
                                             StartsWithCaseInsensitive(eventName, "beginweapon") ||
                                             StartsWithCaseInsensitive(eventName, "tailequip") ||
                                             StartsWithCaseInsensitive(eventName, "tailunequip") ||
                                             StartsWithCaseInsensitive(eventName, "unequip") ||
                                             StartsWithCaseInsensitive(eventName, "equip_") ||
                                             StartsWithCaseInsensitive(eventName, "sbf_equip") ||
                                             StartsWithCaseInsensitive(eventName, "sbf_unequip"));
            if (isEquipUnequipEvent) {
                g_lastEquipUnequipAnimMs = nowEvt;
                g_equipUnequipClipActive.store(true, std::memory_order_release);
            } else if (isEquipUnequipEnd) {
                if (containsCI(eventName, "equip") || eventName == "SBF_ReadyStart" ||
                    eventName == "MTState" || eventName == "tailMTState" || eventName == "tailCombatState") {
                    g_equipUnequipClipActive.store(false, std::memory_order_release);
                }
                if (eventName == "SBF_UnequipStop" || eventName == "SBF_EquipStop" ||
                    eventName == "tailUnequipEnd" || eventName == "tailEquipEnd" ||
                    (containsCI(eventName, "equip") && (containsCI(eventName, "stop") || containsCI(eventName, "end")))) {
                    g_lastEquipUnequipAnimMs = nowEvt;
                }
            }

            const bool isBlockOrRecoilEvent = StartsWithCaseInsensitive(eventName, "blockhit") ||
                                              StartsWithCaseInsensitive(eventName, "maxsu_blockhit");
            const bool isStaggerExitEvent = containsCI(eventName, "stop") || containsCI(eventName, "end") ||
                                            containsCI(eventName, "cancel") || containsCI(eventName, "failsafe");
            const bool isStaggerEvent = !isStaggerExitEvent &&
                                        (StartsWithCaseInsensitive(eventName, "stagger") ||
                                         StartsWithCaseInsensitive(eventName, "msl_stagger") ||
                                         StartsWithCaseInsensitive(eventName, "poise_stagger") ||
                                         StartsWithCaseInsensitive(eventName, "collision_srecoil") ||
                                         StartsWithCaseInsensitive(eventName, "collision_recoil") ||
                                         StartsWithCaseInsensitive(eventName, "recoil") ||
                                         StartsWithCaseInsensitive(eventName, "getup") ||
                                         StartsWithCaseInsensitive(eventName, "knockdown"));

            const bool isComboWinOpen = eventName == "AttackWinStart" ||
                                        eventName == "MCO_WinOpen" ||
                                        eventName == "MCO_PowerWinOpen" ||
                                        eventName == "BFCO_AttackWinStart" ||
                                        eventName == "BFCO_PowerAttackWinStart" ||
                                        eventName == "BFCO_NextWinStart" ||
                                        eventName == "BFCO_DefWinStart" ||
                                        StartsWithCaseInsensitive(eventName, "mco_winopen") ||
                                        StartsWithCaseInsensitive(eventName, "mco_powerwinopen") ||
                                        StartsWithCaseInsensitive(eventName, "bfco_attackwinstart") ||
                                        StartsWithCaseInsensitive(eventName, "bfco_nextwinstart") ||
                                        eventName == "WinOpen" ||
                                        eventName == "NextAttack";

            const bool isIgnoredStopEvent = containsCI(eventName, "ready") ||
                                            containsCI(eventName, "castok") ||
                                            containsCI(eventName, "sprint") ||
                                            containsCI(eventName, "sneak") ||
                                            containsCI(eventName, "swim") ||
                                            containsCI(eventName, "headtracking") ||
                                            containsCI(eventName, "speed") ||
                                            containsCI(eventName, "collision") ||
                                            containsCI(eventName, "camera") ||
                                            containsCI(eventName, "start_end");

            const bool isExplicitAttackStop = eventName == "attackStop" ||
                                              eventName == "bashStop" ||
                                              eventName == "bashExit" ||
                                              eventName == "staggerStop" ||
                                              eventName == "SBF_NormalAttackStop" ||
                                              eventName == "SBF_PowerAttackStop" ||
                                              eventName == "BFCO_AttackEnd" ||
                                              eventName == "MCO_AttackEnd" ||
                                              eventName == "AttackWinEnd" ||
                                              eventName == "MCO_Recovery" ||
                                              eventName == "InitiateEnd";

            const bool isAttackStopEvent = !isEquipUnequipEvent && !isComboWinOpen && !isIgnoredStopEvent && (
                                           isExplicitAttackStop ||
                                           (containsCI(eventName, "attack") && (containsCI(eventName, "stop") || containsCI(eventName, "end"))));

            const bool isBashEvent = !isAttackStopEvent &&
                                     (StartsWithCaseInsensitive(eventName, "bashstart") ||
                                      StartsWithCaseInsensitive(eventName, "powerbash") ||
                                      StartsWithCaseInsensitive(eventName, "sbf_bash"));

            const bool isAttackOrBashEvent = !isAttackStopEvent && (
                                             isBashEvent ||
                                             StartsWithCaseInsensitive(eventName, "attackstart") ||
                                             StartsWithCaseInsensitive(eventName, "attackpower") ||
                                             StartsWithCaseInsensitive(eventName, "weaponswing") ||
                                             StartsWithCaseInsensitive(eventName, "weaponleftswing") ||
                                             StartsWithCaseInsensitive(eventName, "bfco_playerattack") ||
                                             StartsWithCaseInsensitive(eventName, "bfco_attack") ||
                                             StartsWithCaseInsensitive(eventName, "bfco_powerattack") ||
                                             StartsWithCaseInsensitive(eventName, "bfco_sprintattack") ||
                                             StartsWithCaseInsensitive(eventName, "bfco_powersprintattack") ||
                                             StartsWithCaseInsensitive(eventName, "sbf_normalattack") ||
                                             StartsWithCaseInsensitive(eventName, "sbf_powerattack") ||
                                             StartsWithCaseInsensitive(eventName, "sbf_sprintattack") ||
                                             StartsWithCaseInsensitive(eventName, "mco_attack") ||
                                             StartsWithCaseInsensitive(eventName, "mco_powerattack") ||
                                             StartsWithCaseInsensitive(eventName, "mco_sprintattack") ||
                                             StartsWithCaseInsensitive(eventName, "mco_powersprintattack") ||
                                             StartsWithCaseInsensitive(eventName, "sprintattack") ||
                                             StartsWithCaseInsensitive(eventName, "initiatestart") ||
                                             StartsWithCaseInsensitive(eventName, "wolf"));

            const bool isStandingLocoOrIdle = StartsWithCaseInsensitive(eventName, "tailcombatlocomotion") ||
                                              StartsWithCaseInsensitive(eventName, "tailcombatidle") ||
                                              StartsWithCaseInsensitive(eventName, "tailmtlocomotion") ||
                                              StartsWithCaseInsensitive(eventName, "tailmtidle");

            const bool isStandingLocomotionEvent = isStandingLocoOrIdle ||
                                                   StartsWithCaseInsensitive(eventName, "tailcombatstate");

            const std::string_view animPayload = a_event->payload.c_str();

            if (isBlockOrRecoilEvent || isStaggerEvent || isAttackOrBashEvent) {
                g_lastDisruptionMs = GetCurrentTimeMs();
                if (isBlockOrRecoilEvent) {
                    g_lastBlockHitMs = g_lastDisruptionMs;
                    if (Settings::enableBlockModule && Settings::bEnableBlockCommitment &&
                        (Settings::blockCommitWasAlt || Settings::blockCommitWasVanilla) &&
                        g_lastDisruptionMs < Settings::blockCommitUntilMs) {
                        Settings::blockCommitUntilMs = 0;
                        Settings::blockCommitWasAlt = false;
                        Settings::blockCommitWasVanilla = false;
                        g_blockCommitNeedsRestart.store(false, std::memory_order_release);
                        CrouchLogInfo("[BlockCommit] Cleared early on blockHit '{}'", eventName);
                    }
                }
                if (isStaggerEvent) g_lastStaggerMs = g_lastDisruptionMs;
                if (isAttackOrBashEvent) g_lastAttackAnimMs = g_lastDisruptionMs;
                if (isBashEvent) g_lastPlayerBashTimeMs = g_lastDisruptionMs;
            }

            const bool isMagicCastEvent = !containsCI(eventName, "castok") && (
                                          eventName == "InterruptCast" ||
                                          eventName == "CastStop" ||
                                          eventName == "castStop" ||
                                          eventName == "MagicStop" ||
                                          eventName == "SBF_CastStop" ||
                                          StartsWithCaseInsensitive(eventName, "spellcast") ||
                                          StartsWithCaseInsensitive(eventName, "spellfire") ||
                                          StartsWithCaseInsensitive(eventName, "mag_"));
            if (isMagicCastEvent) {
                g_lastCastTimeMs.store(GetCurrentTimeMs(), std::memory_order_release);
            }

            if (eventName == "SBF_BlockStart" || eventName == "blockStart" || eventName == "blockStartOut") {
                if (DodgeManager::GetSingleton()->IsDodgeActive()) {
                    if (auto* state = player->AsActorState()) {
                        state->actorState2.wantBlocking = 0;
                    }
                    Settings::isCurrentlyBlocking = false;
                    g_vanillaBlockButtonHeld = false;
                    g_wantsBlockAfterCancel = false;
                    InputTracker::GetSingleton()->ForceResetAltBlockState();
                    player->SetGraphVariableBool("IsBlocking", false);
                    player->SetGraphVariableBool("bIsBlocking", false);
                    player->NotifyAnimationGraph("blockStop");
                    player->NotifyAnimationGraph("SBF_BlockStop");
                }
            }

            if (isAttackOrBashEvent) {
                g_lastAttackStopMs = 0;
            }

            const bool isBlockExitEvent = eventName == "blockStop" ||
                                          eventName == "BlockStop" ||
                                          eventName == "BlockHitEnd" ||
                                          eventName == "blockHitEnd" ||
                                          eventName == "BlockHitExit" ||
                                          eventName == "blockHitExit" ||
                                          eventName == "Maxsu_BlockHitEnd" ||
                                          eventName == "Maxsu_BlockHitWinOpen" ||
                                          (StartsWithCaseInsensitive(eventName, "ai_myanimationset_") && containsCI(eventName, "exit"));
            if (isBlockExitEvent || eventName == "SBF_BlockStop") {
                if (Settings::enableBlockModule && Settings::bEnableBlockCommitment &&
                    (Settings::blockCommitWasAlt || Settings::blockCommitWasVanilla) &&
                    GetCurrentTimeMs() < Settings::blockCommitUntilMs &&
                    !DodgeManager::GetSingleton()->IsDodgeActive() && !IsActorStaggered(player)) {
                    g_blockCommitNeedsRestart.store(true, std::memory_order_release);
                }
            }

            if (GetCurrentTimeMs() < g_dodgeDebugUntilMs) {
                CrouchLogInfo("[DodgeDbg] player anim event: {} | payload: {}", eventName, a_event->payload.c_str());
            }

            if ((eventName == "blockStart" || eventName == "SBF_BlockStart" || eventName == "blockStartOut") &&
                Settings::enableBlockModule && Settings::bEnableBlockCommitment && Settings::fBlockCommitmentSec > 0.0f &&
                !DodgeManager::GetSingleton()->IsDodgeActive() && !IsActorStaggered(player)) {
                if (Settings::blockCommitUntilMs == 0) {
                    const auto nowCommit = GetCurrentTimeMs();
                    Settings::blockCommitUntilMs = nowCommit + static_cast<std::int64_t>(Settings::fBlockCommitmentSec * 1000.0f);
                    if (!Settings::blockCommitWasAlt) {
                        Settings::blockCommitWasVanilla = true;
                        g_vanillaBlockButtonHeld = true;
                    }
                    CrouchLogInfo("[BlockCommit] Started via anim '{}' for {:.2f}s (until={}ms)",
                                  eventName, Settings::fBlockCommitmentSec, Settings::blockCommitUntilMs);
                }
            }

            if (eventName == "SprintStart") {
                if (!DodgeManager::GetSingleton()->IsInSneakRollOrRecovery()) {
                    Stamina::GetSingleton().SetPlayerRegenCooldown(Settings::fStaminaRegenDelay, player);
                }
            }
            else if (eventName == "bashStart") {
                g_isPlayerBashing = true;
                g_lastPlayerBashTimeMs = GetCurrentTimeMs();
                g_pendingPlayerLightAttack.store(false, std::memory_order_relaxed);
                ParryManager::GetSingleton()->startTimingParry(player);
                Stamina::GetSingleton().TryConsumeAttackStamina(player, Stamina::AttackType::kBash, nullptr, "AnimGraph:PlayerBash");
            }
            else if (eventName == "powerBashStart") {
                g_isPlayerBashing = true;
                g_lastPlayerBashTimeMs = GetCurrentTimeMs();
                g_pendingPlayerLightAttack.store(false, std::memory_order_relaxed);
                ParryManager::GetSingleton()->startTimingParry(player);
                Stamina::GetSingleton().TryConsumeAttackStamina(player, Stamina::AttackType::kPowerBash, nullptr, "AnimGraph:PlayerPowerBash");
            }
            else if (isAttackStopEvent || eventName == "tailCombatState") {
                if (eventName == "staggerStop") {
                    g_lastStaggerMs = 0;
                    if (auto* st = player->AsActorState()) {
                        st->actorState2.staggered = 0;
                    }
                    player->SetGraphVariableBool("IsStaggering", false);
                    player->SetGraphVariableBool("bIsStaggering", false);
                    player->SetGraphVariableFloat("StaggerMagnitude", 0.0f);
                    player->SetGraphVariableFloat("staggerMagnitude", 0.0f);
                }
                Stamina::GetSingleton().OnAttackFinished(player, eventName.data());
                if (g_isPlayerBashing && (eventName == "bashStop" || eventName == "bashExit")) {
                    g_isPlayerBashing = false;
                    ParryManager::GetSingleton()->finishTimingParry(player, false);
                }
                if ((eventName == "attackStop" || eventName == "bashStop" || eventName == "staggerStop") &&
                    GetCurrentTimeMs() >= g_suppressBlockRestartUntilMs &&
                    Settings::isCurrentlyBlocking && !IsPureMageOrStaffLoadout(player)) {
                    if (UI::IsAnyBlockKeyPhysicallyHeld() || (Settings::enableBlockModule && Settings::bEnableBlockCommitment && (Settings::blockCommitWasAlt || Settings::blockCommitWasVanilla) && GetCurrentTimeMs() < Settings::blockCommitUntilMs)) {
                        player->NotifyAnimationGraph("blockStart");
                        player->NotifyAnimationGraph("SBF_BlockStart");
                    } else {
                        Settings::isCurrentlyBlocking = false;
                        g_vanillaBlockButtonHeld = false;
                    }
                }
            }
            else if (IsPowerAttackAnimEvent(eventName) || IsGeneralAttackStartAnimEvent(eventName)) {
                const bool isPowerEvt = IsPowerAttackAnimEvent(eventName);
                if (isPowerEvt) {
                    g_isPlayerBashing = false;
                    g_lastPlayerBashTimeMs = 0;
                    const auto now = GetCurrentTimeMs();
                    g_lastPlayerPowerAttackTimeMs.store(now, std::memory_order_relaxed);
                    g_pendingPlayerLightAttack.store(false, std::memory_order_relaxed);
                    auto* weaponEntry = player->GetAttackingWeapon();
                    auto* weaponObj = weaponEntry ? weaponEntry->object : nullptr;
                    RE::TESObjectWEAP* weap = (weaponObj && weaponObj->IsWeapon()) ? weaponObj->As<RE::TESObjectWEAP>() : nullptr;
                    if (!weap && g_pendingPlayerAttackWeaponId.load(std::memory_order_relaxed) != 0) {
                        if (auto* form = RE::TESForm::LookupByID(g_pendingPlayerAttackWeaponId.load(std::memory_order_relaxed))) {
                            weap = form->As<RE::TESObjectWEAP>();
                        }
                    }
                    if (!weap && g_leftAttackButtonHeld.load(std::memory_order_relaxed)) {
                        if (auto* leftObj = player->GetEquippedObject(true)) {
                            weap = leftObj->As<RE::TESObjectWEAP>();
                        }
                    }
                    if (!weap) {
                        if (auto* rightObj = player->GetEquippedObject(false)) {
                            weap = rightObj->As<RE::TESObjectWEAP>();
                        }
                    }
                    std::string ctx = std::format("AnimGraph:PlayerPowerAttack:{}", eventName);
                    Stamina::GetSingleton().TryConsumeAttackStamina(player, Stamina::AttackType::kPower, weap, ctx.c_str());
                } else {
                    g_isPlayerBashing = false;
                    g_lastPlayerBashTimeMs = 0;
                    const auto now = GetCurrentTimeMs();
                    const bool isPowerAttack = IsActorGraphPowerAttacking(player) || g_wantsPowerAttack || g_wantsDualWieldPowerAttack;

                    auto* weaponEntry = player->GetAttackingWeapon();
                    auto* weaponObj = weaponEntry ? weaponEntry->object : nullptr;
                    RE::TESObjectWEAP* weap = (weaponObj && weaponObj->IsWeapon()) ? weaponObj->As<RE::TESObjectWEAP>() : nullptr;
                    if (!weap && g_leftAttackButtonHeld.load(std::memory_order_relaxed)) {
                        if (auto* leftObj = player->GetEquippedObject(true)) {
                            weap = leftObj->As<RE::TESObjectWEAP>();
                        }
                    }
                    if (!weap) {
                        if (auto* rightObj = player->GetEquippedObject(false)) {
                            weap = rightObj->As<RE::TESObjectWEAP>();
                        }
                    }

                    if (isPowerAttack) {
                        g_lastPlayerPowerAttackTimeMs.store(now, std::memory_order_relaxed);
                        std::string ctx = std::format("AnimGraph:PlayerGeneralAttack(Power):{}", eventName);
                        Stamina::GetSingleton().TryConsumeAttackStamina(player, Stamina::AttackType::kPower, weap, ctx.c_str());
                    } else {
                        player->SetGraphVariableBool("bIsPowerAttacking", false);
                        std::string ctx = std::format("AnimGraph:PlayerGeneralAttack(Light):{}", eventName);
                        Stamina::GetSingleton().TryConsumeAttackStamina(player, Stamina::AttackType::kLight, weap, ctx.c_str());
                    }
                }
            }
        }
        else if (Settings::bEnableNPCAttackStamina && Settings::enableStaminaModule && Settings::bUseAttackStaminaSystem) {
            std::string_view eventName = a_event->tag.c_str();

            if (IsAttackStopAnimEvent(eventName)) {
                Stamina::GetSingleton().OnAttackFinished(actor, eventName.data());
            }
            else if (eventName == "bashStart") {
                Stamina::GetSingleton().TryConsumeAttackStamina(actor, Stamina::AttackType::kBash, nullptr, "AnimGraph:NPCBash");
            }
            else if (eventName == "powerBashStart") {
                Stamina::GetSingleton().TryConsumeAttackStamina(actor, Stamina::AttackType::kPowerBash, nullptr, "AnimGraph:NPCPowerBash");
            }
            else if (IsPowerAttackAnimEvent(eventName)) {
                auto* weaponEntry = actor->GetAttackingWeapon();
                auto* weaponObj = weaponEntry ? weaponEntry->object : nullptr;
                RE::TESObjectWEAP* weap = (weaponObj && weaponObj->IsWeapon()) ? weaponObj->As<RE::TESObjectWEAP>() : nullptr;
                if (!weap) {
                    if (auto* rightObj = actor->GetEquippedObject(false)) {
                        weap = rightObj->As<RE::TESObjectWEAP>();
                    }
                }
                if (!weap) {
                    if (auto* leftObj = actor->GetEquippedObject(true)) {
                        weap = leftObj->As<RE::TESObjectWEAP>();
                    }
                }
                Stamina::GetSingleton().TryConsumeAttackStamina(actor, Stamina::AttackType::kPower, weap, "AnimGraph:NPCPowerAttack");
            }
            else if (IsGeneralAttackStartAnimEvent(eventName) ||
                     eventName == "weaponSwing" ||
                     eventName == "preHitFrame" ||
                     eventName == "Collision_AttackStart") {
                const bool isPowerAttack = IsActorGraphPowerAttacking(actor);

                auto* weaponEntry = actor->GetAttackingWeapon();
                auto* weaponObj = weaponEntry ? weaponEntry->object : nullptr;
                RE::TESObjectWEAP* weap = (weaponObj && weaponObj->IsWeapon()) ? weaponObj->As<RE::TESObjectWEAP>() : nullptr;
                if (!weap && StartsWithCaseInsensitive(eventName, "weaponleftswing")) {
                    if (auto* leftObj = actor->GetEquippedObject(true)) {
                        weap = leftObj->As<RE::TESObjectWEAP>();
                    }
                }
                if (!weap) {
                    if (auto* rightObj = actor->GetEquippedObject(false)) {
                        weap = rightObj->As<RE::TESObjectWEAP>();
                    }
                }
                if (!weap) {
                    if (auto* leftObj = actor->GetEquippedObject(true)) {
                        weap = leftObj->As<RE::TESObjectWEAP>();
                    }
                }

                if (!isPowerAttack) {
                    std::string ctx = std::format("AnimGraph:NPCGeneralAttack(Light):{}", eventName);
                    Stamina::GetSingleton().TryConsumeAttackStamina(actor, Stamina::AttackType::kLight, weap, ctx.c_str());
                } else {
                    std::string ctx = std::format("AnimGraph:NPCGeneralAttack(Power):{}", eventName);
                    Stamina::GetSingleton().TryConsumeAttackStamina(actor, Stamina::AttackType::kPower, weap, ctx.c_str());
                }
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

// =========================================
// ENGINE HOOKS
// =========================================
namespace Hooks
{
    class MeleeCollision
    {
    public:
        static void install()
        {
            REL::Relocation<uintptr_t> hook{ RELOCATION_ID(37650, 38603) };
            auto& trampoline = SKSE::GetTrampoline();
            _ProcessHit = trampoline.write_call<5>(hook.address() + RELOCATION_OFFSET(0x38B, 0x45A), processHit);
            SKSE::log::info("Mebeblockin: Native Melee Collision fallback hook installed (Precision not detected).");
        }

    private:
        static void processHit(RE::Actor* a_aggressor, RE::Actor* a_victim, std::int64_t a_int1, bool a_bool, void* a_unkptr)
        {
            if (Settings::enableMod) {
                if (IsValidCombatant(a_aggressor) && IsValidCombatant(a_victim)) {
                    if (a_victim->IsPlayerRef() && DodgeManager::GetSingleton()->IsInIFrame()) {
                        DodgeManager::GetSingleton()->TryTriggerPerfectDodge();
                        return;
                    }

                    if (ParryManager::GetSingleton()->inParryState(a_victim)) {
                        if (a_victim->IsPlayerRef() || Settings::bEnableNPCParry) {
                            if (ParryManager::GetSingleton()->processMeleeParry(a_aggressor, a_victim)) {
                                return;
                            }
                        }
                    }
                }
            }

            _ProcessHit(a_aggressor, a_victim, a_int1, a_bool, a_unkptr);
        }

        static inline REL::Relocation<decltype(processHit)> _ProcessHit;
    };

    class CombatHitHook
    {
    public:
        static void install()
        {
            REL::Relocation<uintptr_t> hook{ RELOCATION_ID(37673, 38627) };
            auto& trampoline = SKSE::GetTrampoline();
            _ProcessHitData = trampoline.write_call<5>(hook.address() + RELOCATION_OFFSET(0x3C0, 0x4A8), ProcessHitData);
            SKSE::log::info("Mebeblockin: Combat HitData hook installed.");
        }

    private:
        static void ProcessHitData(RE::Actor* a_victim, RE::HitData& a_hitData)
        {
            if (!Settings::enableMod || !IsValidCombatant(a_victim)) {
                _ProcessHitData(a_victim, a_hitData);
                return;
            }

            if (a_victim->IsPlayerRef() && DodgeManager::GetSingleton()->IsInIFrame()) {
                DodgeManager::GetSingleton()->TryTriggerPerfectDodge();
                return;
            }


            auto* aggressor = a_hitData.aggressor.get() ? a_hitData.aggressor.get()->As<RE::Actor>() : nullptr;

            bool isSpellDamage = false;
            bool isConcentrationSpell = false;
            float resolvedSpellDamage = a_hitData.totalDamage;
            RE::MagicItem* resolvedSpellItem = nullptr;

            auto sourceRefPtr = a_hitData.sourceRef.get();
            if (sourceRefPtr && sourceRefPtr->GetFormType() == RE::FormType::Spell) {
                isSpellDamage = true;
                if (auto* spell = sourceRefPtr->As<RE::SpellItem>()) {
                    resolvedSpellItem = spell;
                    isConcentrationSpell = (spell->GetCastingType() == RE::MagicSystem::CastingType::kConcentration);
                    if (isConcentrationSpell && !spell->effects.empty() && spell->effects[0]) {
                        resolvedSpellDamage = (std::max)(1.0f, spell->effects[0]->effectItem.magnitude);
                    }
                }
            } else if (aggressor) {
                for (int i = 0; i < 2; ++i) {
                    auto src = (i == 0) ? RE::MagicSystem::CastingSource::kLeftHand : RE::MagicSystem::CastingSource::kRightHand;
                    if (auto* caster = aggressor->GetMagicCaster(src)) {
                        if (caster->currentSpell && caster->currentSpell->GetFormType() == RE::FormType::Spell) {
                            if (caster->state.get() == RE::MagicCaster::State::kCasting) {
                                isSpellDamage = true;
                                resolvedSpellItem = caster->currentSpell;
                                if (caster->currentSpell->GetCastingType() == RE::MagicSystem::CastingType::kConcentration) {
                                    isConcentrationSpell = true;
                                    if (!caster->currentSpell->effects.empty() && caster->currentSpell->effects[0]) {
                                        resolvedSpellDamage = (std::max)(1.0f, caster->currentSpell->effects[0]->effectItem.magnitude);
                                    }
                                }
                                break;
                            }
                        }
                    }
                }
            }

            if (isSpellDamage && isConcentrationSpell && resolvedSpellItem && WardSubsystem::GetSingleton().IsWardActive(a_victim)) {
                resolvedSpellDamage *= WardCleanup::ComputeWardResistMultiplier(a_victim, resolvedSpellItem);
                if (a_victim->IsPlayerRef()) {
                    resolvedSpellDamage *= GetDifficultyMultiplierToPlayer();
                }
            }

            if (isSpellDamage && WardSubsystem::GetSingleton().IsWardActive(a_victim)) {
                if (!aggressor || ParryManager::GetSingleton()->inBlockAngle(a_victim, aggressor)) {
                    if (WardSubsystem::GetSingleton().ProcessMagickaHit(a_victim, resolvedSpellDamage, isConcentrationSpell, true)) {
                        ParryManager::SnapBlockerToSource(a_victim, aggressor);
                        a_hitData.totalDamage = 0.0f;
                        a_hitData.physicalDamage = 0.0f;
                        return;
                    }
                }
            }

            if (!isSpellDamage && Settings::enableExhaustion && IsValidCombatant(aggressor)) {
                const bool isNonWeaponExplosion = !a_hitData.weapon && a_hitData.flags.any(RE::HitData::Flag::kExplosion);
                if (!isNonWeaponExplosion) {
                    const float exhaustMult = ExhaustionManager::GetSingleton().GetDamageMultiplier(aggressor);
                    if (exhaustMult < 0.9999f) {
                        a_hitData.totalDamage *= exhaustMult;
                        a_hitData.physicalDamage *= exhaustMult;
                        ModLogInfo("[ExhaustionDbg] '{}' hit reduced to {:.0f}% (dmg={:.1f})",
                                   aggressor->GetName(), exhaustMult * 100.0f, a_hitData.totalDamage);
                    }
                }
            }

            if (IsValidCombatant(aggressor) && aggressor->IsPlayerRef()) {
                auto* aggState = aggressor->AsActorState();
                auto now = GetCurrentTimeMs();

                bool isVictimParryStaggered = (a_victim->GetFormID() == g_parriedVictimFormID.load()) && 
                                              (now < g_parriedVictimStaggerEndMs.load());

                if (isVictimParryStaggered) {
                    // Victim is reeling from a parry. Zero incoming hit stagger to prevent Skyrim's engine
                    // from cancelling the 2.0 parry stagger with a weak light-attack micro-flinch,
                    // and bypass normal bash suppression so staggerStop is NEVER sent to this victim.
                    a_hitData.stagger = 0.0f;
                    _ProcessHitData(a_victim, a_hitData);
                    return;
                }

                bool attackDataIsBash = a_hitData.attackData &&
                                        a_hitData.attackData->data.flags.any(RE::AttackData::AttackFlag::kBashAttack);
                bool attackIsNormalSwing = !attackDataIsBash &&
                                           !a_hitData.flags.any(RE::HitData::Flag::kBash) &&
                                           ((a_hitData.attackData != nullptr) ||
                                            (aggState && (aggState->GetAttackState() == RE::ATTACK_STATE_ENUM::kSwing ||
                                                          aggState->GetAttackState() == RE::ATTACK_STATE_ENUM::kDraw)));

                bool recentBashWindow = !attackIsNormalSwing && (g_lastPlayerBashTimeMs > 0) && ((now - g_lastPlayerBashTimeMs) <= 400);

                bool isDualWieldingBlockingBash = IsActorDualWieldingWeapons(aggressor) && !attackIsNormalSwing &&
                                                  (Settings::isCurrentlyBlocking || aggressor->IsBlocking() ||
                                                   (aggState && aggState->actorState2.wantBlocking == 1) ||
                                                   g_isPlayerBashing || recentBashWindow);

                bool isBash = attackDataIsBash ||
                              a_hitData.flags.any(RE::HitData::Flag::kBash) ||
                              (aggState && aggState->GetAttackState() == RE::ATTACK_STATE_ENUM::kBash) ||
                              (g_isPlayerBashing && !attackIsNormalSwing) ||
                              recentBashWindow ||
                              isDualWieldingBlockingBash;

                if (isBash) {
                    auto* vicState = a_victim->AsActorState();
                    bool victimInActiveSwing = false;
                    if (vicState) {
                        auto atkState = vicState->GetAttackState();
                        victimInActiveSwing = (atkState == RE::ATTACK_STATE_ENUM::kDraw ||
                                               atkState == RE::ATTACK_STATE_ENUM::kSwing);
                    }

                    bool playerInActiveParryWindow = ParryManager::GetSingleton()->inParryState(aggressor);

                    if (victimInActiveSwing && playerInActiveParryWindow && Settings::enableParryModule && Settings::enableBashParry) {
                        SoundMenu::BeginMeleeAudioSuppression(80);
                        ParryManager::GetSingleton()->finishTimingParry(aggressor, true);
                        g_isPlayerBashing = false;
                        g_lastPlayerBashTimeMs = 0;
                        ParryManager::GetSingleton()->triggerMaxStagger(aggressor, a_victim);
                        ParryManager::GetSingleton()->playParryImpact(aggressor, a_victim, true, true);
                        TriggerPerfectBlockFeedback(aggressor, !Settings::enableSoundModule || !Settings::soundMuteDefaultPerfectThud);
                        if (Settings::enableBlockExperience) {
                            if (auto* player = aggressor->As<RE::PlayerCharacter>()) {
                                player->AddSkillExperience(RE::ActorValue::kBlock, 50.0f * Settings::blockExperienceMult);
                            }
                        }
                        return;
                    }

                    if (isDualWieldingBlockingBash || (Settings::enableParryModule && Settings::disableNormalBashStagger)) {
                        g_isPlayerBashing = false;
                        g_lastPlayerBashTimeMs = 0;
                        a_hitData.stagger = 0.0f;
                        a_hitData.flags.reset(RE::HitData::Flag::kBash);
                        a_hitData.flags.reset(RE::HitData::Flag::kPowerAttack);
                        // Do NOT reset a_hitData.attackData! Downstream combat hooks (Precision, SCAR, MCO, Valhalla)
                        // dereference attackData without null checks and will crash if attackData is nullptr.

                        if (IsValidCombatant(a_victim)) {
                            QueueAntiStaggerSuppression(a_victim->GetFormID(), 6);
                            g_suppressBashStaggerVictim = a_victim->GetFormID();
                        }

                        _ProcessHitData(a_victim, a_hitData);
                        g_suppressBashStaggerVictim = 0;

                        if (IsValidCombatant(a_victim)) {
                            a_victim->SetGraphVariableFloat("StaggerMagnitude", 0.0f);
                            a_victim->NotifyAnimationGraph("staggerStop");
                        }
                        return;
                    }
                }
            }

            if (IsValidCombatant(aggressor)) {
                if (ParryManager::GetSingleton()->processMeleeParry(aggressor, a_victim)) {
                    return;
                }
            }

            ParryManager::GetSingleton()->processHitDataStaminaBlock(a_victim, a_hitData);

            if (a_victim->IsPlayerRef()) {
                if (a_hitData.stagger > 0.0f ||
                    a_hitData.flags.any(RE::HitData::Flag::kPowerAttack) ||
                    a_hitData.flags.any(RE::HitData::Flag::kBash)) {
                    g_lastStaggerMs = GetCurrentTimeMs();
                    g_dodgeDebugUntilMs = g_lastStaggerMs + 1500;
                }
            }

            _ProcessHitData(a_victim, a_hitData);

            if (Settings::enableMod && Settings::enableBlockModule && Settings::bDisableBlockRecoil && aggressor) {
                if (auto* aggState = aggressor->AsActorState(); aggState && aggState->actorState2.recoil != 0) {
                    aggState->actorState2.recoil = 0;
                }
            }
        }

        static inline REL::Relocation<decltype(ProcessHitData)> _ProcessHitData;
    };

    class RecoilGraphHook
    {
    public:
        static void install()
        {
            REL::Relocation<std::uintptr_t> pcHolder{ RE::VTABLE_PlayerCharacter[3] };
            _PlayerNotify = pcHolder.write_vfunc(0x01, NotifyPlayer);

            REL::Relocation<std::uintptr_t> npcHolder{ RE::VTABLE_Character[3] };
            _NPCNotify = npcHolder.write_vfunc(0x01, NotifyNPC);

            SKSE::log::info("Mebeblockin: RecoilGraphHook (IAnimationGraphManagerHolder [3]::NotifyAnimationGraph) installed.");
        }

    private:
        static bool ContainsCI(const char* a_str, const char* a_sub)
        {
            if (!a_str || !a_sub) return false;
            const std::size_t subLen = std::strlen(a_sub);
            if (subLen == 0) return true;
            for (const char* p = a_str; *p; ++p) {
                if (_strnicmp(p, a_sub, subLen) == 0) {
                    return true;
                }
            }
            return false;
        }

        static bool ShouldSuppressRecoil(RE::IAnimationGraphManagerHolder* a_holder, const RE::BSFixedString& a_eventName)
        {
            if (!Settings::enableMod || !Settings::enableBlockModule || !Settings::bDisableBlockRecoil) {
                return false;
            }
            const char* name = a_eventName.c_str();
            if (!name) {
                return false;
            }
            if (ContainsCI(name, "recoil") &&
                !ContainsCI(name, "stop") &&
                !ContainsCI(name, "exit") &&
                !ContainsCI(name, "end")) {
                if (auto* actor = static_cast<RE::Actor*>(a_holder)) {
                    if (auto* st = actor->AsActorState()) {
                        st->actorState2.recoil = 0;
                    }
                    if (Settings::enableLogging) {
                        ModLogInfo("[BlockDbg] Suppressed recoil event '{}' on {:08X} (isPlayer={})",
                            name, actor->GetFormID(), actor->IsPlayerRef());
                    }
                }
                return true;
            }
            return false;
        }

        static bool ShouldSuppressBashStagger(RE::IAnimationGraphManagerHolder* a_holder, const RE::BSFixedString& a_eventName)
        {
            const char* name = a_eventName.c_str();
            if (!name || !ContainsCI(name, "stagger") ||
                ContainsCI(name, "stop") || ContainsCI(name, "exit") || ContainsCI(name, "end")) {
                return false;
            }
            auto* actor = static_cast<RE::Actor*>(a_holder);
            if (!actor) return false;
            const RE::FormID id = actor->GetFormID();
            if (g_suppressBashStaggerVictim == id) {
                return true;
            }
            std::lock_guard<std::mutex> lock(g_antiStaggerMtx);
            for (const auto& entry : g_antiStaggerList) {
                if (entry.actorId == id && entry.framesRemaining > 0) {
                    return true;
                }
            }
            return false;
        }

        static bool NotifyPlayer(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_eventName)
        {
            if (ShouldSuppressRecoil(a_this, a_eventName)) {
                return true;
            }
            return _PlayerNotify(a_this, a_eventName);
        }

        static bool NotifyNPC(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_eventName)
        {
            if (ShouldSuppressRecoil(a_this, a_eventName) || ShouldSuppressBashStagger(a_this, a_eventName)) {
                return true;
            }
            return _NPCNotify(a_this, a_eventName);
        }

        static inline REL::Relocation<decltype(NotifyPlayer)> _PlayerNotify;
        static inline REL::Relocation<decltype(NotifyNPC)> _NPCNotify;
    };

    class ProjectileCollision
    {
    public:
        static void install()
        {
            REL::Relocation<std::uintptr_t> arrowProjectileVtbl{ RE::VTABLE_ArrowProjectile[0] };
            REL::Relocation<std::uintptr_t> missileProjectileVtbl{ RE::VTABLE_MissileProjectile[0] };

            _arrowCollision = arrowProjectileVtbl.write_vfunc(190, OnArrowCollision);
            _missileCollision = missileProjectileVtbl.write_vfunc(190, OnMissileCollision);
            SKSE::log::info("Mebeblockin: Projectile Collision hooks installed.");
        }

    private:
        static inline std::unordered_map<RE::FormID, std::int64_t> _deflectedProjectiles;
        static inline std::mutex _mtxProjectiles;

        static inline float EstimateProjectileDamage(RE::Projectile* a_projectile)
        {
            if (!a_projectile) return 0.0f;
            auto& rt = a_projectile->GetProjectileRuntimeData();
            RE::Actor* shooter = rt.shooter.get() ? rt.shooter.get()->As<RE::Actor>() : nullptr;
            return ReflectedArrowManager::ComputeProjectileDamage(a_projectile, shooter);
        }

        static inline void ApplyProjectileChipDamage(RE::Actor* a_defender, RE::Projectile* a_projectile, float a_pct)
        {
            if (!IsValidCombatant(a_defender) || a_pct <= 0.001f) return;
            if (a_defender->IsPlayerRef() && RE::PlayerCharacter::GetSingleton()->IsGodMode()) return;

            auto* avOwner = a_defender->AsActorValueOwner();
            if (!avOwner) return;

            float baseDmg = EstimateProjectileDamage(a_projectile);
            if (Settings::enableExhaustion && a_projectile && !a_projectile->GetProjectileRuntimeData().spell) {
                auto* shooter = a_projectile->GetProjectileRuntimeData().shooter.get()
                    ? a_projectile->GetProjectileRuntimeData().shooter.get()->As<RE::Actor>()
                    : nullptr;
                if (IsValidCombatant(shooter)) {
                    baseDmg *= ExhaustionManager::GetSingleton().GetDamageMultiplier(shooter);
                }
            }
            float chipDmg = (std::max)(0.5f, baseDmg * std::clamp(a_pct / 100.0f, 0.0f, 1.0f));
            DamageAV(avOwner, RE::ActorValue::kHealth, chipDmg);
        }

        static inline bool processBlockedProjectile(RE::Actor* a_defender, RE::Projectile* a_projectile)
        {
            if (!IsValidCombatant(a_defender) || !a_projectile) return false;

            auto* avOwner = a_defender->AsActorValueOwner();
            if (!avOwner) return false;

            auto now = GetCurrentTimeMs();
            bool isPerfectBlock = false;
            if (Settings::blockStartTimeMs > 0 && (now - Settings::blockStartTimeMs) <= static_cast<std::int64_t>(Settings::perfectBlockWindowMs)) {
                isPerfectBlock = true;
            }

            bool isBlocking = IsPlayerActivelyHoldingBlockKey(a_defender);
            const bool isMageOrStaff = IsPureMageOrStaffLoadout(a_defender);

            if (isMageOrStaff) {
                if (isBlocking && WardSubsystem::GetSingleton().IsWardActive(a_defender)) {
                    auto* shooter = a_projectile->GetProjectileRuntimeData().shooter.get()
                        ? a_projectile->GetProjectileRuntimeData().shooter.get()->As<RE::Actor>()
                        : nullptr;
                    const RE::TESObjectREFR* staggerSource = (shooter && shooter != a_defender)
                        ? static_cast<const RE::TESObjectREFR*>(shooter)
                        : static_cast<const RE::TESObjectREFR*>(a_projectile);
                    float arrowDmg = EstimateProjectileDamage(a_projectile) * GetPhysicalArmorReductionMultiplier(a_defender);
                    if (WardSubsystem::GetSingleton().ProcessMagickaHit(a_defender, arrowDmg, false, false, false, staggerSource)) {
                        if (isPerfectBlock) {
                            TriggerPerfectBlockFeedback(a_defender, !Settings::enableSoundModule || !Settings::soundMuteDefaultPerfectThud);
                        }
                        bool applyChip = isPerfectBlock ? Settings::enableChipDamageOnPerfectBlock : Settings::enableStaminaChipDamage;
                        float chipPct = isPerfectBlock ? Settings::fPerfectBlockChipDamagePct : Settings::fStaminaBlockChipDamagePct;
                        if (applyChip && chipPct > 0.001f) {
                            ApplyProjectileChipDamage(a_defender, a_projectile, chipPct);
                        }
                        DeflectProjectileOffWeapon(a_defender, a_projectile, isPerfectBlock);
                    } else {
                        ApplyProjectileChipDamage(a_defender, a_projectile, 100.0f);
                        DeflectProjectileOffWeapon(a_defender, a_projectile, false);
                    }
                    return true;
                }
                // Pure mages / staff loadouts rely exclusively on wards for defense; no physical stamina arrow blocking.
                return false;
            }

            float remainingFractionToBlock = 1.0f;

            if (isPerfectBlock && Settings::perfectBlockAbsorptionPct > 0.0f) {
                if (Settings::enableBlockExperience && a_defender->IsPlayerRef()) {
                    AwardBlockExperienceSafe(a_defender, 25.0f * Settings::blockExperienceMult);
                }

                TriggerPerfectBlockFeedback(a_defender, !Settings::enableSoundModule || !Settings::soundMuteDefaultPerfectThud);
                float absorbFraction = std::clamp(Settings::perfectBlockAbsorptionPct / 100.0f, 0.0f, 1.0f);
                remainingFractionToBlock = 1.0f - absorbFraction;

                if (remainingFractionToBlock <= 0.001f) {
                    if (Settings::enableChipDamageOnPerfectBlock && Settings::fPerfectBlockChipDamagePct > 0.001f) {
                        ApplyProjectileChipDamage(a_defender, a_projectile, Settings::fPerfectBlockChipDamagePct);
                    }

                    PlayBlockHitAnimation(a_defender);
                    ParryManager::GetSingleton()->playParryImpact(a_defender, a_projectile, true);
                    DeflectProjectileOffWeapon(a_defender, a_projectile, true);
                    return true;
                }
            }

            bool isPlayer = a_defender->IsPlayerRef();
            if (!isPlayer && !Settings::bEnableNPCStaminaBlocking) {
                PlayBlockHitAnimation(a_defender);
                ParryManager::GetSingleton()->playParryImpact(a_defender, a_projectile, isPerfectBlock);
                ParryManager::SnapBlockerToSource(a_defender, a_projectile, true);
                DeflectProjectileOffWeapon(a_defender, a_projectile, isPerfectBlock);
                return true;
            }

            bool staminaBlockEnabled = isPlayer ? Settings::enableStaminaBlocking : Settings::bEnableNPCStaminaBlocking;
            if (staminaBlockEnabled) {
                float currentStamina = avOwner->GetActorValue(RE::ActorValue::kStamina);
                float baseArrowCost = EstimateProjectileDamage(a_projectile) * remainingFractionToBlock;
                float skillMult = GetBlockSkillReductionMultiplier(a_defender);
                float cost = baseArrowCost * Settings::staminaCostMultiplier * skillMult;
                if (!isPlayer) {
                    cost *= Settings::fNPCStaminaBlockCostMult;
                }

                if (currentStamina >= cost) {
                    DamageAV(avOwner, RE::ActorValue::kStamina, cost);
                    if (isPlayer) {
                        Stamina::GetSingleton().SetPlayerRegenCooldown(Settings::fStaminaRegenDelay, a_defender);
                    } else {
                        Stamina::GetSingleton().SetNPCRegenCooldown(a_defender, Settings::fNPCStaminaRegenDelay);
                    }

                    if (Settings::enableBlockExperience && isPlayer) {
                        if (auto* pc = a_defender->As<RE::PlayerCharacter>()) {
                            pc->AddSkillExperience(RE::ActorValue::kBlock, 15.0f * Settings::blockExperienceMult);
                        }
                    }

                    bool applyChip = isPlayer ? (isPerfectBlock ? Settings::enableChipDamageOnPerfectBlock : Settings::enableStaminaChipDamage)
                                              : Settings::bEnableNPCBlockChipDamage;
                    float chipPct = isPlayer ? (isPerfectBlock ? Settings::fPerfectBlockChipDamagePct : Settings::fStaminaBlockChipDamagePct)
                                             : Settings::fNPCBlockChipDamagePct;
                    if (applyChip && chipPct > 0.001f) {
                        ApplyProjectileChipDamage(a_defender, a_projectile, chipPct);
                    }

                    PlayBlockHitAnimation(a_defender);
                    ParryManager::GetSingleton()->playParryImpact(a_defender, a_projectile, isPerfectBlock);
                    DeflectProjectileOffWeapon(a_defender, a_projectile, isPerfectBlock);
                } else {
                    DamageAV(avOwner, RE::ActorValue::kStamina, currentStamina);
                    if (isPlayer) {
                        Stamina::GetSingleton().SetPlayerRegenCooldown(Settings::fStaminaRegenDelay, a_defender);
                    } else {
                        Stamina::GetSingleton().SetNPCRegenCooldown(a_defender, Settings::fNPCStaminaRegenDelay);
                    }

                    float absorptionRatio = cost > 0.0f ? (currentStamina / cost) : 0.0f;
                    float unblockedPct = (1.0f - std::clamp(absorptionRatio, 0.0f, 1.0f)) * remainingFractionToBlock * 100.0f;
                    ApplyProjectileChipDamage(a_defender, a_projectile, unblockedPct);

                    bool onCooldown = (!isPlayer && (now < g_npcGuardBreakCooldownUntilMs[a_defender->GetFormID()]));
                    bool guardBreakEnabled = isPlayer ? true : (Settings::bEnableNPCGuardBreak && !onCooldown);
                    if (guardBreakEnabled) {
                        if (auto* state = a_defender->AsActorState()) {
                            state->actorState2.wantBlocking = 0;
                        }
                        a_defender->SetGraphVariableBool("IsBlocking", false);
                        a_defender->SetGraphVariableBool("bIsBlocking", false);

                        if (isPlayer) {
                            Settings::isCurrentlyBlocking = false;
                            g_wantsBlockAfterCancel = false;
                            InputTracker::GetSingleton()->ForceResetAltBlockState();
                        } else {
                            g_npcGuardBreakCooldownUntilMs[a_defender->GetFormID()] = now + static_cast<std::int64_t>(Settings::fNPCGuardBreakCooldown * 1000.0f);
                        }

                        float stagMag = isPlayer ? 1.0f : Settings::fNPCGuardBreakStaggerMagnitude;
                        auto* shooter = a_projectile->GetProjectileRuntimeData().shooter.get()
                            ? a_projectile->GetProjectileRuntimeData().shooter.get()->As<RE::Actor>()
                            : nullptr;
                        const RE::TESObjectREFR* staggerSource = (shooter && shooter != a_defender)
                            ? static_cast<const RE::TESObjectREFR*>(shooter)
                            : static_cast<const RE::TESObjectREFR*>(a_projectile);
                        const float stagDir = ComputeStaggerDirection(a_defender, staggerSource);
                        ComboStaggerBypassScope bypassScope;
                        a_defender->SetGraphVariableFloat("staggerDirection", stagDir);
                        a_defender->SetGraphVariableFloat("StaggerMagnitude", stagMag);
                        a_defender->SetGraphVariableFloat("staggerMagnitude", stagMag);
                        a_defender->NotifyAnimationGraph("staggerStart");
                    }

                    ParryManager::GetSingleton()->playParryImpact(a_defender, a_projectile, false);
                    DeflectProjectileOffWeapon(a_defender, a_projectile, false);
                }
            } else {
                PlayBlockHitAnimation(a_defender);
                ParryManager::GetSingleton()->playParryImpact(a_defender, a_projectile, isPerfectBlock);
                ParryManager::SnapBlockerToSource(a_defender, a_projectile, true);
                DeflectProjectileOffWeapon(a_defender, a_projectile, isPerfectBlock);
            }
            return true;
        }

        static inline bool handleProjectileHit(RE::Projectile* a_projectile, RE::hkpAllCdPointCollector* a_collector)
        {
            if (!Settings::enableMod) return false;
            if (!a_collector || !a_projectile) return false;

            {
                std::lock_guard<std::mutex> lock(_mtxProjectiles);
                const auto nowMs = GetCurrentTimeMs();

                {
                    std::lock_guard<std::mutex> forgetLock(WardCleanup::g_forgetMtx);
                    for (auto id : WardCleanup::g_forgetDeflected) _deflectedProjectiles.erase(id);
                    WardCleanup::g_forgetDeflected.clear();
                }

                // Expire deflected projectile IDs after 1000ms so recycled FormIDs never cause arrow immunity
                for (auto it = _deflectedProjectiles.begin(); it != _deflectedProjectiles.end();) {
                    if ((nowMs - it->second) >= 1000) {
                        it = _deflectedProjectiles.erase(it);
                    } else {
                        ++it;
                    }
                }

                if (_deflectedProjectiles.find(a_projectile->GetFormID()) != _deflectedProjectiles.end()) {
                    a_collector->Reset();
                    return true;
                }
            }

            for (auto& hit : a_collector->hits) {
                if (!hit.rootCollidableA || !hit.rootCollidableB) continue;

                auto refrA = RE::TESHavokUtilities::FindCollidableRef(*hit.rootCollidableA);
                auto refrB = RE::TESHavokUtilities::FindCollidableRef(*hit.rootCollidableB);

                RE::Actor* defender = nullptr;
                if (refrA && refrA->Is(RE::FormType::ActorCharacter)) defender = refrA->As<RE::Actor>();
                else if (refrB && refrB->Is(RE::FormType::ActorCharacter)) defender = refrB->As<RE::Actor>();

                if (IsValidCombatant(defender)) {
                    if (defender->IsPlayerRef() && DodgeManager::GetSingleton()->IsInIFrame()) {
                        return true;
                    }

                    if (a_projectile->GetProjectileRuntimeData().spell != nullptr) {
                        if (WardSubsystem::GetSingleton().IsWardActive(defender)) {
                            AbsorbSpellIntoWard(defender, a_projectile);
                            {
                                std::lock_guard<std::mutex> lock(_mtxProjectiles);
                                _deflectedProjectiles[a_projectile->GetFormID()] = GetCurrentTimeMs();
                            }
                            a_collector->Reset();
                            return true; 
                        }
                        if (defender->IsPlayerRef()) {
                            ModLogInfo("[WardDbg] spell projectile reached the player, mod ward NOT active -> vanilla handling, no magicka charged ({})",
                                            WardSubsystem::GetSingleton().DescribeState(defender));
                        }
                        return false; 
                    }

                    if (!Settings::enableBlockModule) return false;
                    if (!Settings::allowBlockInMidAir && IsActorInMidAir(defender)) return false;
                    if (!Settings::allowBlockWhileSwimming && IsActorSwimming(defender)) return false;

                    bool isBlocking = IsPlayerActivelyHoldingBlockKey(defender);
                    auto* defState = defender->AsActorState();
                    bool isBashing = (defState && defState->GetAttackState() == RE::ATTACK_STATE_ENUM::kBash) ||
                                     (defender->IsPlayerRef() && g_isPlayerBashing);

                    if (isBashing && Settings::enableParryModule && (Settings::enableArrowDeflection || Settings::enableBashParry)) {
                        if (ParryManager::GetSingleton()->processProjectileParry(defender, a_projectile)) {
                            if (Settings::enableChipDamageOnPerfectBlock && Settings::fPerfectBlockChipDamagePct > 0.001f) {
                                ApplyProjectileChipDamage(defender, a_projectile, Settings::fPerfectBlockChipDamagePct);
                            }
                            {
                                std::lock_guard<std::mutex> lock(_mtxProjectiles);
                                _deflectedProjectiles[a_projectile->GetFormID()] = GetCurrentTimeMs();
                            }
                            a_collector->Reset();
                            return true;
                        }
                    }

                    if ((isBlocking || isBashing) && Settings::enableArrowDeflection) {
                        if (ParryManager::GetSingleton()->inBlockAngle(defender, a_projectile)) {
                            if (processBlockedProjectile(defender, a_projectile)) {
                                if (defender->IsPlayerRef()) {
                                    auto* avOwn = defender->AsActorValueOwner();
                                    ParryManager::GetSingleton()->logPlayerBlockDbg(defender, a_projectile, "Proj:Blocked", 0.0f, 0.0f, 0.0f, avOwn ? avOwn->GetActorValue(RE::ActorValue::kStamina) : -1.0f);
                                }
                                {
                                    std::lock_guard<std::mutex> lock(_mtxProjectiles);
                                    _deflectedProjectiles[a_projectile->GetFormID()] = GetCurrentTimeMs();
                                }
                                a_collector->Reset();
                                return true;
                            }
                        } else if (defender->IsPlayerRef()) {
                            auto* avOwn = defender->AsActorValueOwner();
                            ParryManager::GetSingleton()->logPlayerBlockDbg(defender, a_projectile, "Proj:RejAngle", 0.0f, 0.0f, 0.0f, avOwn ? avOwn->GetActorValue(RE::ActorValue::kStamina) : -1.0f);
                        }
                    } else if (defender->IsPlayerRef() && Settings::enableBlockModule && Settings::enableArrowDeflection &&
                               (Settings::isCurrentlyBlocking || g_vanillaBlockButtonHeld || defender->IsBlocking() || UI::IsAnyBlockKeyPhysicallyHeld())) {
                        auto* avOwn = defender->AsActorValueOwner();
                        ParryManager::GetSingleton()->logPlayerBlockDbg(defender, a_projectile, "Proj:RejNotBlocking", 0.0f, 0.0f, 0.0f, avOwn ? avOwn->GetActorValue(RE::ActorValue::kStamina) : -1.0f);
                    }
                }
            }
            return false;
        }

        static void OnArrowCollision(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_collector)
        {
            if (handleProjectileHit(a_this, a_collector)) {
                return;
            }
            _arrowCollision(a_this, a_collector);
        }

        static void OnMissileCollision(RE::Projectile* a_this, RE::hkpAllCdPointCollector* a_collector)
        {
            if (handleProjectileHit(a_this, a_collector)) {
                return;
            }
            _missileCollision(a_this, a_collector);
        }

        static inline REL::Relocation<decltype(OnArrowCollision)> _arrowCollision;
        static inline REL::Relocation<decltype(OnMissileCollision)> _missileCollision;
    };

    class HUDMenuHook
    {
    public:
        static void install()
        {
            REL::Relocation<std::uintptr_t> hudMenuVtbl{ RE::VTABLE_HUDMenu[0] };
            _ProcessMessage = hudMenuVtbl.write_vfunc(0x04, ProcessMessage);
            SKSE::log::info("Mebeblockin: HUDMenu ProcessMessage hook installed.");
        }

    private:
        static RE::UI_MESSAGE_RESULTS ProcessMessage(RE::HUDMenu* a_this, RE::UIMessage& a_message)
        {
            if (a_message.type.get() == RE::UI_MESSAGE_TYPE::kUpdate && a_message.data) {
                auto* hudData = static_cast<RE::HUDData*>(a_message.data);
                if (hudData && hudData->type.get() == RE::HUD_MESSAGE_TYPE::kCrosshairSneak) {
                    auto* dm = DodgeManager::GetSingleton();
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    if (dm->IsDodgeActive() && player && !player->IsSneaking()) {
                        hudData->show = false;
                    }
                }
            }
            return _ProcessMessage(a_this, a_message);
        }

        static inline REL::Relocation<decltype(ProcessMessage)> _ProcessMessage;
    };

    class PlayerUpdate
    {
    public:
        static void install()
        {
            REL::Relocation<std::uintptr_t> PlayerCharacterVtbl{ RE::VTABLE_PlayerCharacter[0] };
            _Update = PlayerCharacterVtbl.write_vfunc(0xAD, Update);

            REL::Relocation<std::uintptr_t> AttackBlockHandlerVtbl{ RE::VTABLE_AttackBlockHandler[0] };
            _AttackBlockProcessButton = AttackBlockHandlerVtbl.write_vfunc(0x04, ProcessAttackBlockButton);

            SKSE::log::info("Mebeblockin: Player Update & AttackBlockHandler hooks installed.");
        }

    private:

        static bool IsBlockCommitmentActive() noexcept
        {
            return Settings::enableBlockModule &&
                   Settings::bEnableBlockCommitment &&
                   (Settings::blockCommitWasAlt || Settings::blockCommitWasVanilla) &&
                   (GetCurrentTimeMs() < Settings::blockCommitUntilMs);
        }

        static void ClearBlockCommitment() noexcept
        {
            Settings::blockCommitUntilMs = 0;
            Settings::blockCommitWasAlt = false;
            Settings::blockCommitWasVanilla = false;
        }

        static void ReleaseStuckBlock(RE::PlayerCharacter* a_player)
        {
            if (Settings::enableLogging && (Settings::isCurrentlyBlocking || g_vanillaBlockButtonHeld)) {
                ModLogInfo("[BlockDbg] ReleaseStuckBlock (alt={}, van={}, phys={}, commitRem={}ms)",
                           Settings::isCurrentlyBlocking, g_vanillaBlockButtonHeld,
                           UI::IsAnyBlockKeyPhysicallyHeld(),
                           (Settings::blockCommitUntilMs > GetCurrentTimeMs()) ? (Settings::blockCommitUntilMs - GetCurrentTimeMs()) : 0);
            }
            ClearBlockCommitment();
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

        static void ReleaseStuckAltBlock(RE::PlayerCharacter* a_player)
        {
            ReleaseStuckBlock(a_player);
        }

        static void Update(RE::PlayerCharacter* a_this, float a_delta)
        {
            if (!Settings::enableMod) {
                ForceRestoreNormalTime();
                MovementManager::GetSingleton().ForceReset(a_this);
                _Update(a_this, a_delta);
                return;
            }

            auto* ui = RE::UI::GetSingleton();
            bool isPausedOrMenu = ui && (ui->GameIsPaused() || ui->IsMenuOpen("Dialogue Menu") || ui->IsMenuOpen("Loading Menu"));
            if (isPausedOrMenu) {
                ForceRestoreNormalTime();
                g_rightAttackButtonHeld.store(false, std::memory_order_relaxed);
                g_leftAttackButtonHeld.store(false, std::memory_order_relaxed);
                g_pendingPlayerLightAttack.store(false, std::memory_order_relaxed);
            }

            if (Settings::isCurrentlyBlocking) {
                bool keyStillHeld = UI::IsMappedKeyPhysicallyHeld(Settings::alternateBlockKey) ||
                                    (Settings::blockCommitWasAlt && IsBlockCommitmentActive());
                bool restrictedAir = !Settings::allowBlockInMidAir && IsActorInMidAir(a_this);
                bool restrictedSwim = !Settings::allowBlockWhileSwimming && IsActorSwimming(a_this);
                bool restrictedAction = IsActorInRestrictedActionState(a_this);
                bool restrictedDodge = DodgeManager::GetSingleton()->IsActivelyRolling() ||
                                       DodgeManager::GetSingleton()->IsDodgeActive() ||
                                       DodgeManager::GetSingleton()->IsInSneakRollOrRecovery();

                if (!Settings::enableBlockModule || isPausedOrMenu || !a_this->GetParentCell() || !a_this->Is3DLoaded() ||
                    !keyStillHeld || restrictedAir || restrictedSwim || restrictedAction || restrictedDodge) {
                    ReleaseStuckAltBlock(a_this);
                }
            }

            if (DodgeManager::GetSingleton()->IsActivelyRolling() ||
                DodgeManager::GetSingleton()->IsDodgeActive() ||
                DodgeManager::GetSingleton()->IsInSneakRollOrRecovery()) {
                Settings::isCurrentlyBlocking = false;
                g_vanillaBlockButtonHeld = false;
                g_wantsBlockAfterCancel = false;
                InputTracker::GetSingleton()->ForceResetAltBlockState();
                if (auto* state = a_this->AsActorState()) {
                    state->actorState2.wantBlocking = 0;
                    state->actorState2.recoil = 0;
                }
                // Only clear the graph bools/actor flags here; initial blockStop/SBF_BlockStop is already sent on dodge start
                a_this->SetGraphVariableBool("IsBlocking", false);
                a_this->SetGraphVariableBool("bIsBlocking", false);
                a_this->SetGraphVariableBool("bInRecoil", false);
                a_this->SetGraphVariableBool("bIsRecoiling", false);
                if (auto* controls = RE::PlayerControls::GetSingleton()) {
                    if (controls->attackBlockHandler) {
                        controls->attackBlockHandler->SetHeldStateActive(false);
                        controls->attackBlockHandler->heldStateActive = false;
                    }
                }
            } else {
                if (auto* controls = RE::PlayerControls::GetSingleton()) {
                    if (controls->attackBlockHandler && !controls->attackBlockHandler->inputEventHandlingEnabled) {
                        controls->attackBlockHandler->inputEventHandlingEnabled = true;
                    }
                }
                const bool anyBlockHeld = UI::IsAnyBlockKeyPhysicallyHeld() || IsBlockCommitmentActive();
                if (!anyBlockHeld) {
                    if (g_vanillaBlockButtonHeld || Settings::isCurrentlyBlocking) {
                        ReleaseStuckBlock(a_this);
                    } else if (auto* state = a_this->AsActorState()) {
                        if (state->actorState2.wantBlocking != 0 || a_this->IsBlocking()) {
                            state->actorState2.wantBlocking = 0;
                            a_this->SetGraphVariableBool("IsBlocking", false);
                            a_this->SetGraphVariableBool("bIsBlocking", false);
                            a_this->NotifyAnimationGraph("blockStop");
                            a_this->NotifyAnimationGraph("SBF_BlockStop");
                        }
                    }
                }
            }

            if (g_slowTimeRestoreTimer > 0.0f) {
                g_slowTimeRestoreTimer -= (a_delta * 4.0f);
                if (g_slowTimeRestoreTimer <= 0.0f) {
                    ForceRestoreNormalTime();
                }
            } else if (g_slowTimeActive) {
                ForceRestoreNormalTime();
            }

            if (g_dodgeSlowTimeActive) {
                const auto now = GetCurrentTimeMs();
                if (now >= g_dodgeSlowTimeEndMs || (now - g_dodgeSlowTimeStartMs) > 3000) {
                    g_dodgeSlowTimeActive = false;
                    g_dodgeSlowTimeStartMs = 0;
                    g_dodgeSlowTimeEndMs = 0;
                    if (!g_slowTimeActive) {
                        SetGlobalTimeMultiplier(1.0f);
                    }
                }
            }

            if (g_powerAttackBufferTimer > 0.0f) {
                g_powerAttackBufferTimer -= a_delta;
                if (g_powerAttackBufferTimer <= 0.0f) {
                    g_powerAttackBufferTimer = 0.0f;
                    g_wantsPowerAttack = false;
                    g_wantsDualWieldPowerAttack = false;
                    if (auto* actorState = a_this ? a_this->AsActorState() : nullptr) {
                        if (actorState->GetAttackState() == RE::ATTACK_STATE_ENUM::kNone) {
                            a_this->SetGraphVariableBool("bIsPowerAttacking", false);
                        }
                    }
                }
            }

            {
                std::lock_guard<std::mutex> lock(g_antiStaggerMtx);
                for (auto it = g_antiStaggerList.begin(); it != g_antiStaggerList.end();) {
                    if (it->framesRemaining <= 0) {
                        it = g_antiStaggerList.erase(it);
                        continue;
                    }
                    it->framesRemaining--;
                    if (auto* form = RE::TESForm::LookupByID(it->actorId)) {
                        if (auto* vicActor = form->As<RE::Actor>()) {
                            if (IsValidCombatant(vicActor)) {
                                vicActor->SetGraphVariableFloat("StaggerMagnitude", 0.0f);
                                vicActor->NotifyAnimationGraph("staggerStop");
                            }
                        }
                    }
                    ++it;
                }
            }

            DodgeClipLoader::PollPendingLoads();
            ParryManager::GetSingleton()->update(a_delta);
            DodgeManager::GetSingleton()->Update(a_delta);
            ReflectedArrowManager::GetSingleton().UpdateMainThread(a_delta);
            MovementManager::GetSingleton().Update(a_this);
            WeightManager::GetSingleton().UpdatePlayerCarryWeight(a_this);

            bool holdingBlockKey = Settings::enableWardModule && Settings::enableWardOnBlock && (Settings::isCurrentlyBlocking || g_vanillaBlockButtonHeld);
            WardSubsystem::GetSingleton().Update(a_this, holdingBlockKey, a_delta);
            WardCleanup::Tick();

            // Clear stuck actorState2.recoil (e.g. when a no-recoil-on-block mod lets attacks continue without playing recoilStop)
            {
                static std::int64_t s_stuckRecoilSinceMs = 0;
                auto* st = a_this->AsActorState();
                if (st && st->actorState2.recoil != 0) {
                    bool gRec1 = false, gRec2 = false, gRec3 = false;
                    a_this->GetGraphVariableBool("bInRecoil", gRec1);
                    a_this->GetGraphVariableBool("bIsRecoiling", gRec2);
                    a_this->GetGraphVariableBool("IsRecoiling", gRec3);
                    if (gRec1 || gRec2 || gRec3) {
                        s_stuckRecoilSinceMs = 0;
                    } else {
                        const auto nowMs = GetCurrentTimeMs();
                        if (s_stuckRecoilSinceMs == 0) {
                            s_stuckRecoilSinceMs = nowMs;
                        } else if ((nowMs - s_stuckRecoilSinceMs) >= 100) {
                            if (Settings::enableLogging) {
                                ModLogInfo("[BlockDbg] Cleared stuck actorState2.recoil={} (no graph recoil for {}ms)",
                                    static_cast<int>(st->actorState2.recoil), nowMs - s_stuckRecoilSinceMs);
                            }
                            st->actorState2.recoil = 0;
                            s_stuckRecoilSinceMs = 0;
                        }
                    }
                } else {
                    s_stuckRecoilSinceMs = 0;
                }
            }

            const bool wardActive = WardSubsystem::GetSingleton().IsWardActive(a_this);
            const bool isStaggered = IsActorStaggered(a_this);
            const bool isDodging = DodgeManager::GetSingleton()->IsDodgeActive();
            if (isStaggered) {
                Settings::isCurrentlyBlocking = false;
                g_wantsBlockAfterCancel = false;
            }
            if (wardActive || isStaggered || isDodging) {
                ClearBlockCommitment();
            }
            if (wardActive || isStaggered) {
                if (auto* state = a_this->AsActorState()) {
                    if (state->actorState2.wantBlocking != 0) {
                        state->actorState2.wantBlocking = 0;
                    }
                }
                a_this->SetGraphVariableBool("IsBlocking", false);
                a_this->SetGraphVariableBool("bIsBlocking", false);
            } else if (Settings::enableBlockModule && Settings::bEnableBlockCommitment &&
                       (Settings::blockCommitWasAlt || Settings::blockCommitWasVanilla)) {
                const auto nowCommit = GetCurrentTimeMs();
                if (nowCommit < Settings::blockCommitUntilMs) {
                    if (Settings::blockCommitWasAlt) {
                        Settings::isCurrentlyBlocking = true;
                    }
                    if (Settings::blockCommitWasVanilla) {
                        g_vanillaBlockButtonHeld = true;
                        if (auto* controls = RE::PlayerControls::GetSingleton(); controls && controls->attackBlockHandler) {
                            controls->attackBlockHandler->SetHeldStateActive(true);
                            controls->attackBlockHandler->heldStateActive = true;
                        }
                    }
                    if (!IsPureMageOrStaffLoadout(a_this) && IsValidCombatant(a_this)) {
                        const bool wasBlockingBefore = a_this->IsBlocking();
                        if (auto* state = a_this->AsActorState()) {
                            state->actorState2.wantBlocking = 1;
                        }
                        a_this->SetGraphVariableBool("IsBlocking", true);
                        a_this->SetGraphVariableBool("bIsBlocking", true);
                        const bool stopSeen = g_blockCommitNeedsRestart.exchange(false, std::memory_order_acq_rel);
                        if ((!wasBlockingBefore || stopSeen) && (nowCommit - g_lastBlockCommitRestartMs) >= 35) {
                            g_lastBlockCommitRestartMs = nowCommit;
                            a_this->NotifyAnimationGraph("blockStart");
                            auto* leftObjCommit = a_this->GetEquippedObject(true);
                            if (!(leftObjCommit && leftObjCommit->Is(RE::FormType::Light))) {
                                a_this->NotifyAnimationGraph("SBF_BlockStart");
                            }
                            CrouchLogInfo("[BlockCommit] Re-asserted blockStart (wasBlocking={} stopSeen={} rem={}ms)",
                                          wasBlockingBefore, stopSeen, Settings::blockCommitUntilMs - nowCommit);
                        }
                    }
                } else {
                    CrouchLogInfo("[BlockCommit] Expired (physHeld={})", UI::IsAnyBlockKeyPhysicallyHeld());
                    ClearBlockCommitment();
                    g_blockCommitNeedsRestart.store(false, std::memory_order_release);
                    if (!UI::IsAnyBlockKeyPhysicallyHeld()) {
                        Settings::isCurrentlyBlocking = false;
                        g_vanillaBlockButtonHeld = false;
                        g_wantsBlockAfterCancel = false;
                        if (auto* controls = RE::PlayerControls::GetSingleton(); controls && controls->attackBlockHandler) {
                            controls->attackBlockHandler->SetHeldStateActive(false);
                            controls->attackBlockHandler->heldStateActive = false;
                        }
                        if (IsValidCombatant(a_this)) {
                            if (auto* state = a_this->AsActorState()) {
                                state->actorState2.wantBlocking = 0;
                            }
                            a_this->SetGraphVariableBool("IsBlocking", false);
                            a_this->SetGraphVariableBool("bIsBlocking", false);
                            auto* leftObjRelease = a_this->GetEquippedObject(true);
                            const bool hasTorchRelease = leftObjRelease && leftObjRelease->Is(RE::FormType::Light);
                            a_this->NotifyAnimationGraph("blockStop");
                            if (!hasTorchRelease) {
                                a_this->NotifyAnimationGraph("SBF_BlockStop");
                                if (HasWeaponOrShieldForBlock(a_this) && g_blockStopIdle) {
                                    if (auto* processManager = a_this->GetActorRuntimeData().currentProcess) {
                                        processManager->PlayIdle(a_this, g_blockStopIdle, a_this);
                                    }
                                }
                            }
                        }
                    }
                }
            }

            auto* leftEquipped = a_this->GetEquippedObject(true);
            bool hasLeftHandSpell = (leftEquipped && leftEquipped->IsMagicItem());
            if (!Settings::isCurrentlyBlocking && !g_vanillaBlockButtonHeld &&
                IsPureMageOrStaffLoadout(a_this) && !hasLeftHandSpell) {
                if (auto* state = a_this->AsActorState()) {
                    if (state->actorState2.wantBlocking != 0) {
                        state->actorState2.wantBlocking = 0;
                    }
                }
            }

            if (g_pendingPlayerBlockHitAnim.exchange(false, std::memory_order_relaxed)) {
                if (GetCurrentTimeMs() >= g_suppressBlockRestartUntilMs) {
                    ExecuteBlockHitAnimationNow(a_this);
                }
            }

            float pendingBlockExp = g_pendingBlockExp.exchange(0.0f, std::memory_order_relaxed);
            if (pendingBlockExp > 0.0f && IsValidCombatant(a_this)) {
                a_this->AddSkillExperience(RE::ActorValue::kBlock, pendingBlockExp);
            }

            float pendingWardExp = g_pendingWardExp.exchange(0.0f, std::memory_order_relaxed);
            if (pendingWardExp > 0.0f && IsValidCombatant(a_this)) {
                const bool wardWasActive = WardSubsystem::GetSingleton().IsWardActive(a_this);
                SetWardRestoExpSuppressed(false);
                a_this->AddSkillExperience(RE::ActorValue::kRestoration, pendingWardExp);
                SetWardRestoExpSuppressed(wardWasActive);
            }

            if (IsValidCombatant(a_this)) {
                ExhaustionManager::GetSingleton().UpdateActor(a_this);
                if (a_this->Is3DLoaded()) {
                    RE::BSAnimationGraphManagerPtr graphMgr;
                    if (a_this->GetAnimationGraphManager(graphMgr) && graphMgr && !graphMgr->graphs.empty()) {
                        if (const void* frontGraph = graphMgr->graphs.front().get()) {
                            static const void* s_lastPlayerGraph = nullptr;
                            const bool graphChanged = (frontGraph != s_lastPlayerGraph);
                            const bool forcedCheck = g_forceReattachPlayerAnimSink.exchange(false, std::memory_order_acq_rel);
                            if (graphChanged || forcedCheck) {
                                const bool added = a_this->AddAnimationGraphEventSink(AnimGraphListener::GetSingleton());
                                s_lastPlayerGraph = frontGraph;
                                if (added || graphChanged) {
                                    CrouchLogInfo("[DodgeDbg] AnimGraphListener attached/verified on player graph=0x{:x} (added={}, changed={})",
                                                  reinterpret_cast<std::uintptr_t>(frontGraph), added, graphChanged);
                                }
                            }
                        }
                    }
                }

                auto* state = a_this->AsActorState();

                if (g_wantsBlockAfterCancel && state) {
                    const auto now = GetCurrentTimeMs();
                    if (state->GetAttackState() == RE::ATTACK_STATE_ENUM::kNone || !DodgeManager::GetSingleton()->IsPlayerMidAttackAnim(a_this, now)) {
                        if (!IsPureMageOrStaffLoadout(a_this)) {
                            state->actorState2.wantBlocking = 1;
                            a_this->SetGraphVariableBool("IsBlocking", true);
                            a_this->SetGraphVariableBool("bIsBlocking", true);
                            a_this->NotifyAnimationGraph("blockStart");
                            a_this->NotifyAnimationGraph("SBF_BlockStart");
                        }
                        g_wantsBlockAfterCancel = false;
                    } else if (!IsPureMageOrStaffLoadout(a_this)) {
                        state->actorState2.wantBlocking = 1;
                        a_this->SetGraphVariableBool("IsBlocking", true);
                        a_this->SetGraphVariableBool("bIsBlocking", true);
                    }
                }

                if (state) {
                    if (Settings::enableParryModule && (state->GetAttackState() == RE::ATTACK_STATE_ENUM::kBash || g_isPlayerBashing)) {
                        ParryManager::GetSingleton()->startTimingParry(a_this);
                    } else {
                        ParryManager::GetSingleton()->finishTimingParry(a_this, false);
                    }
                }


                
                if (Settings::enablePowerAttackModule && (g_wantsPowerAttack || g_wantsDualWieldPowerAttack)) {
                    auto* avOwner = a_this->AsActorValueOwner();
                    bool hasStam = a_this->IsGodMode() || (!avOwner || avOwner->GetActorValue(RE::ActorValue::kStamina) > 0.5f);

                    if (!hasStam || IsActorInRestrictedActionState(a_this)) {
                        g_wantsPowerAttack = false;
                        g_wantsDualWieldPowerAttack = false;
                        g_powerAttackBufferTimer = 0.0f;
                    } else if (state && state->GetKnockState() == RE::KNOCK_STATE_ENUM::kNormal) {
                        auto atkState = state->GetAttackState();
                        bool canChainOrStart = (atkState == RE::ATTACK_STATE_ENUM::kNone ||
                                                atkState == RE::ATTACK_STATE_ENUM::kNextAttack ||
                                                atkState == RE::ATTACK_STATE_ENUM::kFollowThrough ||
                                                atkState == RE::ATTACK_STATE_ENUM::kBash);

                        if (canChainOrStart && !DodgeManager::GetSingleton()->IsDodgeActive()) {
                            ExecutePowerAttack(a_this, g_wantsDualWieldPowerAttack);
                        }
                    }
                }
            }

            Stamina::GetSingleton().PreUpdate(
                a_this,
                a_delta,
                DodgeManager::GetSingleton()->IsDodgeActive());

            _Update(a_this, a_delta);

            Stamina::GetSingleton().PostUpdate(a_this, a_delta);
        }

        static void ProcessAttackBlockButton(RE::AttackBlockHandler* a_this, RE::ButtonEvent* a_event, RE::PlayerControlsData* a_data)
        {
            if (Settings::enableMod && a_event) {
                if (Settings::enableBlockModule && Settings::bEnableBlockCommitment &&
                    a_event->userEvent == "Left Attack/Block" && IsBlockCommitmentActive()) {
                    return;
                }
                if (Settings::enableDodge && a_event->IsDown() &&
                    (a_event->userEvent == "Right Attack/Block" || a_event->userEvent == "Left Attack/Block")) {
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    if (player && DodgeManager::GetSingleton()->IsDodgeActive()) {
                        DodgeManager::GetSingleton()->ForceCancelDodge(player);
                    }
                }
            }
            _AttackBlockProcessButton(a_this, a_event, a_data);
        }

        static inline REL::Relocation<decltype(Update)> _Update;
        static inline REL::Relocation<decltype(ProcessAttackBlockButton)> _AttackBlockProcessButton;
    };

    class CharacterUpdate
    {
    public:
        static void install()
        {
            REL::Relocation<std::uintptr_t> CharacterVtbl{ RE::VTABLE_Character[0] };
            _Update = CharacterVtbl.write_vfunc(0xAD, Update);

            SKSE::log::info("Mebeblockin: Character Update hook installed.");
        }

    private:
        static void Update(RE::Character* a_this, float a_delta)
        {
            if (a_this && !a_this->IsPlayerRef() && IsValidCombatant(a_this)) {
                if (Settings::enableMod && Settings::enableMovementModule && Settings::bEnableNPCMovementSpeed) {
                    MovementManager::GetSingleton().UpdateNPC(a_this);
                }
                if (Settings::enableMod && Settings::enableStaminaModule && Settings::bUseAttackStaminaSystem && Settings::bEnableNPCAttackStamina) {
                    if (a_this->IsInCombat() || a_this->IsAttacking()) {
                        if (a_this->Is3DLoaded()) {
                            a_this->AddAnimationGraphEventSink(AnimGraphListener::GetSingleton());
                        }
                    }
                }
                if (Settings::enableMod && Settings::enableStaminaModule) {
                    Stamina::GetSingleton().PreUpdateNPC(a_this, a_delta);
                }
            }

            _Update(a_this, a_delta);

            if (a_this && !a_this->IsPlayerRef() && IsValidCombatant(a_this)) {
                if (Settings::enableMod && Settings::enableStaminaModule) {
                    Stamina::GetSingleton().PostUpdateNPC(a_this, a_delta);
                }
            }
        }

        static inline REL::Relocation<decltype(Update)> _Update;
    };
}

// ==========================================
// SKSEMenuFramework UI & INPUT TRACKING
// ==========================================

RE::BSEventNotifyControl InputTracker::ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) {
    if (!Settings::enableMod) return RE::BSEventNotifyControl::kContinue;
    if (!a_event) return RE::BSEventNotifyControl::kContinue;

    auto* ui = RE::UI::GetSingleton();
    if (ui && ui->GameIsPaused()) {
        return RE::BSEventNotifyControl::kContinue;
    }

    auto* player = RE::PlayerCharacter::GetSingleton();
    bool controllerAllowed = UI::IsControllerInputAllowed();

    for (auto event = *a_event; event; event = event->next) {
        auto button = event->AsButtonEvent();
        if (!button) continue;

        auto device = button->GetDevice();
        if (device == RE::INPUT_DEVICE::kGamepad && !controllerAllowed) continue; 

        bool isDown = button->IsPressed();
        bool isUp = button->IsUp();

        std::uint32_t mappedCode = button->GetIDCode();
        if (device == RE::INPUT_DEVICE::kMouse) {
            mappedCode += 256;
        } else if (device == RE::INPUT_DEVICE::kGamepad) {
            switch (button->GetIDCode()) {
                case 0x0001: mappedCode = 266; break; 
                case 0x0002: mappedCode = 267; break; 
                case 0x0004: mappedCode = 268; break; 
                case 0x0008: mappedCode = 269; break; 
                case 0x0010: mappedCode = 270; break; 
                case 0x0020: mappedCode = 271; break; 
                case 0x0040: mappedCode = 272; break; 
                case 0x0080: mappedCode = 273; break; 
                case 0x0100: mappedCode = 274; break; 
                case 0x0200: mappedCode = 275; break; 
                case 0x1000: mappedCode = 276; break; 
                case 0x2000: mappedCode = 277; break; 
                case 0x4000: mappedCode = 278; break; 
                case 0x8000: mappedCode = 279; break; 
                case 0x0009: mappedCode = 280; break; 
                case 0x000A: mappedCode = 281; break; 
                default: mappedCode = 0; break;
            }
        }

        if (player && IsValidCombatant(player)) {
            if (button->userEvent == "Right Attack/Block") {
                if (isDown) {
                    DodgePoseEngine::ClearPostDodgeSuppress();
                    g_rightAttackButtonHeld.store(true, std::memory_order_relaxed);
                    auto* dm = DodgeManager::GetSingleton();
                    if (dm->IsDodgeActive()) {
                        dm->ForceCancelDodge(player);
                    }
                    const bool isBlockingNow = (g_vanillaBlockButtonHeld || _altBlockKeyDown);
                    if (button->IsDown() && DodgePoseEngine::HasExternalBlendingMod()) {
                        auto* st = player->AsActorState();
                        if (st && st->IsWeaponDrawn() && !st->IsSwimming() &&
                            !IsActorInRestrictedActionState(player) && !IsActorStaggered(player) &&
                            !IsPureMageOrStaffLoadout(player)) {
                            const auto nowMs = GetCurrentTimeMs();
                            if (isBlockingNow && Settings::bashPriority == 0) {
                                if (!g_isPlayerBashing || (nowMs - g_lastPlayerBashTimeMs) > 250) {
                                    g_isPlayerBashing = true;
                                    g_lastPlayerBashTimeMs = nowMs;
                                    DodgePoseEngine::NotifyPlayerBash(nowMs);
                                    player->NotifyAnimationGraph("bashStart");
                                    _bashReleasePending = true;
                                }
                            } else if (!isBlockingNow && Settings::staminaPriority == 0 &&
                                       Settings::enableMod && Settings::enableStaminaModule && Settings::bUseAttackStaminaSystem) {
                                static std::int64_t s_lastExtAtkStamMs = 0;
                                if ((nowMs - s_lastExtAtkStamMs) >= 420) {
                                    s_lastExtAtkStamMs = nowMs;
                                    auto* rightObj = player->GetEquippedObject(false);
                                    auto* rightWeap = rightObj ? rightObj->As<RE::TESObjectWEAP>() : nullptr;
                                    Stamina::GetSingleton().TryConsumeAttackStamina(
                                        player, Stamina::AttackType::kLight, rightWeap, "ExternalCombat:RightAttack");
                                }
                            }
                        }
                    }
                } else if (isUp) {
                    g_rightAttackButtonHeld.store(false, std::memory_order_relaxed);
                    if (_bashReleasePending) {
                        _bashReleasePending = false;
                        player->NotifyAnimationGraph("bashRelease");
                    }
                }
            } else if (button->userEvent == "Left Attack/Block") {
                auto* rightHand = player->GetEquippedObject(false);
                auto* leftHand = player->GetEquippedObject(true);
                bool leftIsEmptyOrFists = !leftHand;
                if (leftHand && leftHand->IsWeapon()) {
                    if (auto* leftWeap = leftHand->As<RE::TESObjectWEAP>()) {
                        leftIsEmptyOrFists = (leftWeap->GetWeaponType() == RE::WEAPON_TYPE::kHandToHandMelee);
                    }
                }
                bool isTwoHandedMelee = false;
                if (rightHand && rightHand == leftHand && rightHand->IsWeapon()) {
                    if (auto* weap = rightHand->As<RE::TESObjectWEAP>()) {
                        isTwoHandedMelee = weap->IsTwoHandedSword() || weap->IsTwoHandedAxe();
                    }
                }
                const bool hasTorchInLeft = leftHand && leftHand->Is(RE::FormType::Light);
                bool canVanillaBlock = leftIsEmptyOrFists || (leftHand && leftHand->IsArmor()) || hasTorchInLeft || isTwoHandedMelee;
                if (isDown) {
                    DodgePoseEngine::ClearPostDodgeSuppress();
                    g_dodgeDebugUntilMs = GetCurrentTimeMs() + 1500;
                    CrouchLogInfo("[DodgeDbg] LeftAttack/Block DOWN: leftFormType={} rightFormType={} canVanillaBlock={} altBlockHeld={} dodgeActive={} wardActive={}",
                                    leftHand ? static_cast<int>(leftHand->GetFormType()) : -1,
                                    rightHand ? static_cast<int>(rightHand->GetFormType()) : -1,
                                    canVanillaBlock, Settings::isCurrentlyBlocking,
                                    DodgeManager::GetSingleton()->IsInSneakRollOrRecovery(),
                                    WardSubsystem::GetSingleton().IsWardActive(player));
                    if (!canVanillaBlock) {
                        g_leftAttackButtonHeld.store(true, std::memory_order_relaxed);
                        auto* dm = DodgeManager::GetSingleton();
                        if (dm->IsDodgeActive()) {
                            dm->ForceCancelDodge(player);
                        }
                    }
                }
                if (isDown && canVanillaBlock) {
                    bool activelyDodge = DodgeManager::GetSingleton()->IsDodgeActive();
                    bool isStaggered = IsActorStaggered(player);
                    if (!activelyDodge && !isStaggered) {
                        if (!g_vanillaBlockButtonHeld) {
                            Settings::blockStartTimeMs = GetCurrentTimeMs();
                        }
                        g_vanillaBlockButtonHeld = true;
                        if (Settings::enableBlockModule && Settings::bEnableBlockCommitment && Settings::fBlockCommitmentSec > 0.0f &&
                            Settings::blockCommitUntilMs == 0) {
                            Settings::blockCommitUntilMs = GetCurrentTimeMs() + static_cast<std::int64_t>(Settings::fBlockCommitmentSec * 1000.0f);
                            Settings::blockCommitWasVanilla = true;
                            CrouchLogInfo("[BlockCommit] Started via Vanilla Block for {:.2f}s (until={}ms)",
                                          Settings::fBlockCommitmentSec, Settings::blockCommitUntilMs);
                        }

                        const auto now = GetCurrentTimeMs();
                        const bool isAttacking = DodgeManager::GetSingleton()->IsPlayerMidAttackAnim(player, now);
                        if (Settings::enableAttackCancellation && isAttacking) {
                            CancelAttackIntoBlock(player);
                        }
                    } else {
                        ModLogInfo("[BlockDbg] LeftAttack/Block DOWN ignored (activelyDodge={}, isStaggered={})",
                                   activelyDodge, isStaggered);
                    }
                } else if (isUp) {
                    const bool commitActive = Settings::enableBlockModule && Settings::bEnableBlockCommitment &&
                                              Settings::blockCommitWasVanilla && (GetCurrentTimeMs() < Settings::blockCommitUntilMs);
                    if (!commitActive) {
                        g_vanillaBlockButtonHeld = false;
                    }
                    g_leftAttackButtonHeld.store(false, std::memory_order_relaxed);
                }
            } else if (button->userEvent == "Sprint") {
                if (isDown) {
                    DodgePoseEngine::ClearPostDodgeSuppress();
                    g_sprintButtonHeld = true;
                    if (!_sprintKeyDown) {
                        _sprintKeyDown = true;

                        if (!DodgeManager::GetSingleton()->IsInSneakRollOrRecovery()) {
                            Stamina::GetSingleton().SetPlayerRegenCooldown(Settings::fStaminaRegenDelay, player);
                        }
                    }
                } else if (isUp) {
                    g_sprintButtonHeld = false;
                    if (_sprintKeyDown) {
                        _sprintKeyDown = false;
                    }
                }
            }
        }

        if (Settings::enableDodge && Settings::dodgeKey != 0 && mappedCode == Settings::dodgeKey) {
            if (isDown) {
                if (!_dodgeKeyDown) {
                    _dodgeKeyDown = true;
                    if (player && IsValidCombatant(player)) {
                        if (Settings::isCurrentlyBlocking || g_vanillaBlockButtonHeld || player->IsBlocking()) {
                            Settings::isCurrentlyBlocking = false;
                            g_vanillaBlockButtonHeld = false;
                            Settings::blockCommitUntilMs = 0;
                            Settings::blockCommitWasAlt = false;
                            Settings::blockCommitWasVanilla = false;
                        }
                        DodgeManager::GetSingleton()->TryExecuteDodge(player);
                    }
                }
            } else if (isUp) {
                _dodgeKeyDown = false;
            }
        }

        if (Settings::enablePowerAttackModule && Settings::enableDedicatedPowerAttack && Settings::powerAttackKey != 0 && mappedCode == Settings::powerAttackKey) {
            if (isDown) {
                DodgePoseEngine::ClearPostDodgeSuppress();
                if (!_powerAttackKeyDown) {
                    _powerAttackKeyDown = true;
                    if (player && IsValidCombatant(player) && !IsActorInRestrictedActionState(player)) {
                        const auto beastForm = GetPlayerBeastForm(player);
                        bool isMelee = false;
                        if (beastForm == BeastFormType::kWerewolf) {
                            isMelee = true;
                        } else if (beastForm == BeastFormType::kVampireLord) {
                            bool isLevitating = false;
                            player->GetGraphVariableBool("isLevitating", isLevitating);
                            isMelee = !isLevitating;
                        } else {
                            auto rightHand = player->GetEquippedObject(false);
                            if (rightHand && rightHand->IsWeapon() && !rightHand->As<RE::TESObjectWEAP>()->IsStaff()) {
                                isMelee = rightHand->As<RE::TESObjectWEAP>()->IsMelee();
                            } else if (!rightHand && !IsPureMageOrStaffLoadout(player)) {
                                isMelee = true; 
                            }
                        }
                        if (isMelee && !Settings::isCurrentlyBlocking) {
                            auto* avOwner = player->AsActorValueOwner();
                            bool hasStam = player->IsGodMode() || (!avOwner || avOwner->GetActorValue(RE::ActorValue::kStamina) > 0.5f);
                            if (hasStam) {
                                g_wantsPowerAttack = true;
                                g_powerAttackBufferTimer = 0.85f;

                                auto* state = player->AsActorState();
                                auto atkState = state ? state->GetAttackState() : RE::ATTACK_STATE_ENUM::kNone;
                                bool isMidAttack = (atkState != RE::ATTACK_STATE_ENUM::kNone);
                                bool graphAttacking = false;
                                player->GetGraphVariableBool("bIsAttacking", graphAttacking);
                                const auto now = GetCurrentTimeMs();
                                const bool recentAttackAnim = (now - g_lastAttackAnimMs) < 1200 && (g_lastAttackStopMs == 0 || (now - g_lastAttackStopMs) > 100);

                                if (isMidAttack || graphAttacking || recentAttackAnim) {
                                    if (DodgeManager::GetSingleton()->IsDodgeActive()) {
                                        DodgeManager::GetSingleton()->ForceCancelDodge(player);
                                    }
                                    ExecutePowerAttack(player, false);
                                }
                            }
                        }
                    }
                }
            } else if (isUp) {
                _powerAttackKeyDown = false;
            }
        }

        if (Settings::enablePowerAttackModule && Settings::enableDedicatedPowerAttack && Settings::dualWieldPowerAttackKey != 0 && mappedCode == Settings::dualWieldPowerAttackKey) {
            if (isDown) {
                DodgePoseEngine::ClearPostDodgeSuppress();
                if (!_dualWieldPAKeyDown) {
                    _dualWieldPAKeyDown = true;
                    if (player && IsValidCombatant(player) && !IsActorInRestrictedActionState(player)) {
                        const auto beastForm = GetPlayerBeastForm(player);
                        bool canDualWield = false;
                        if (beastForm == BeastFormType::kWerewolf) {
                            canDualWield = true;
                        } else if (beastForm == BeastFormType::kVampireLord) {
                            bool isLevitating = false;
                            player->GetGraphVariableBool("isLevitating", isLevitating);
                            canDualWield = !isLevitating;
                        } else {
                            canDualWield = IsActorDualWieldingWeapons(player);
                        }
                        if (canDualWield && !Settings::isCurrentlyBlocking) {
                            auto* avOwner = player->AsActorValueOwner();
                            bool hasStam = player->IsGodMode() || (!avOwner || avOwner->GetActorValue(RE::ActorValue::kStamina) > 0.5f);
                            if (hasStam) {
                                g_wantsDualWieldPowerAttack = true;
                                g_powerAttackBufferTimer = 0.85f;

                                auto* state = player->AsActorState();
                                auto atkState = state ? state->GetAttackState() : RE::ATTACK_STATE_ENUM::kNone;
                                bool isMidAttack = (atkState != RE::ATTACK_STATE_ENUM::kNone);
                                bool graphAttacking = false;
                                player->GetGraphVariableBool("bIsAttacking", graphAttacking);
                                const auto now = GetCurrentTimeMs();
                                const bool recentAttackAnim = (now - g_lastAttackAnimMs) < 1200 && (g_lastAttackStopMs == 0 || (now - g_lastAttackStopMs) > 100);

                                if (isMidAttack || graphAttacking || recentAttackAnim) {
                                    if (DodgeManager::GetSingleton()->IsDodgeActive()) {
                                        DodgeManager::GetSingleton()->ForceCancelDodge(player);
                                    }
                                    ExecutePowerAttack(player, true);
                                }
                            }
                        }
                    }
                }
            } else if (isUp) {
                _dualWieldPAKeyDown = false;
            }
        }

        if (Settings::enableWardModule && Settings::wardSystemToggleKey != 0 && mappedCode == Settings::wardSystemToggleKey) {
            if (isDown) {
                if (!_systemToggleKeyDown) {
                    _systemToggleKeyDown = true;
                    Settings::enableWardOnBlock = !Settings::enableWardOnBlock;
                    if (Settings::enableWardOnBlock) ModLogInfo("Mebeblockin Ward System: Enabled");
                    else ModLogInfo("Mebeblockin Ward System: Disabled");
                    MebeBlockinConfig::Get().Save();
                }
            } else if (isUp) {
                _systemToggleKeyDown = false;
            }
        }

        if (Settings::enableBlockModule && Settings::alternateBlockKey != 0 && mappedCode == Settings::alternateBlockKey) {
            if (isDown) {
                DodgePoseEngine::ClearPostDodgeSuppress();
                const bool commitActiveAlt = Settings::bEnableBlockCommitment &&
                                             (Settings::blockCommitWasAlt || Settings::blockCommitWasVanilla) &&
                                             GetCurrentTimeMs() < Settings::blockCommitUntilMs;
                if (commitActiveAlt) {
                    _altBlockKeyDown = true;
                } else if (!_altBlockKeyDown && player && IsValidCombatant(player)) {
                    bool restrictedAir = !Settings::allowBlockInMidAir && IsActorInMidAir(player);
                    bool restrictedSwim = !Settings::allowBlockWhileSwimming && IsActorSwimming(player);
                    bool restrictedAction = IsActorInRestrictedActionState(player);
                    bool activelyDodge = DodgeManager::GetSingleton()->IsDodgeActive();
                    bool isStaggered = IsActorStaggered(player);
                    if (!restrictedAir && !restrictedSwim && !restrictedAction && !activelyDodge && !isStaggered) {
                        _altBlockKeyDown = true;
                        Settings::isCurrentlyBlocking = true;
                        Settings::blockStartTimeMs = GetCurrentTimeMs();
                        if (Settings::bEnableBlockCommitment && Settings::fBlockCommitmentSec > 0.0f) {
                            Settings::blockCommitUntilMs = Settings::blockStartTimeMs + static_cast<std::int64_t>(Settings::fBlockCommitmentSec * 1000.0f);
                            Settings::blockCommitWasAlt = true;
                        }

                        if (!IsPureMageOrStaffLoadout(player)) {
                            const auto now = GetCurrentTimeMs();
                            const bool isAttacking = DodgeManager::GetSingleton()->IsPlayerMidAttackAnim(player, now);
                            if (Settings::enableAttackCancellation && isAttacking) {
                                CancelAttackIntoBlock(player);
                            } else {
                                if (auto* state = player->AsActorState()) {
                                    state->actorState2.wantBlocking = 1;
                                }
                                player->NotifyAnimationGraph("blockStart");
                                auto* leftObjAltStart = player->GetEquippedObject(true);
                                if (!(leftObjAltStart && leftObjAltStart->Is(RE::FormType::Light))) {
                                    player->NotifyAnimationGraph("SBF_BlockStart");
                                }
                            }
                        }
                    } else {
                        ModLogInfo("[BlockDbg] AltBlock DOWN ignored (air={}, swim={}, act={}, dodge={}, stag={})",
                                   restrictedAir, restrictedSwim, restrictedAction, activelyDodge, isStaggered);
                    }
                }
            } else if (isUp) {
                if (_altBlockKeyDown) {
                    _altBlockKeyDown = false;
                    const bool commitActive = Settings::enableBlockModule && Settings::bEnableBlockCommitment &&
                                              Settings::blockCommitWasAlt && (GetCurrentTimeMs() < Settings::blockCommitUntilMs);
                    if (!commitActive) {
                        Settings::isCurrentlyBlocking = false;
                        g_wantsBlockAfterCancel = false;

                        if (player && IsValidCombatant(player)) {
                            auto* state = player->AsActorState();
                            if (state) {
                                state->actorState2.wantBlocking = 0;
                            }
                            player->SetGraphVariableBool("IsBlocking", false);
                            auto* leftObjAlt = player->GetEquippedObject(true);
                            const bool hasTorchAlt = leftObjAlt && leftObjAlt->Is(RE::FormType::Light);
                            player->NotifyAnimationGraph("blockStop");
                            if (!hasTorchAlt) {
                                player->NotifyAnimationGraph("SBF_BlockStop");
                                if (HasWeaponOrShieldForBlock(player) && g_blockStopIdle) {
                                    if (auto* processManager = player->GetActorRuntimeData().currentProcess) {
                                        processManager->PlayIdle(player, g_blockStopIdle, player);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return RE::BSEventNotifyControl::kContinue;
}

namespace UI
{
    std::string GetKeyName(std::uint32_t a_dxCode)
    {
        if (a_dxCode == 0) return "None";
        
        if (a_dxCode >= 256 && a_dxCode <= 265) return "Mouse " + std::to_string(a_dxCode - 256);
        
        if (a_dxCode >= 266) {
            switch(a_dxCode) {
                case 266: return "Gamepad DPad Up";
                case 267: return "Gamepad DPad Down";
                case 268: return "Gamepad DPad Left";
                case 269: return "Gamepad DPad Right";
                case 270: return "Gamepad Start";
                case 271: return "Gamepad Back";
                case 272: return "Gamepad L3";
                case 273: return "Gamepad R3";
                case 274: return "Gamepad LB";
                case 275: return "Gamepad RB";
                case 276: return "Gamepad A";
                case 277: return "Gamepad B";
                case 278: return "Gamepad X";
                case 279: return "Gamepad Y";
                case 280: return "Gamepad LT";
                case 281: return "Gamepad RT";
                default: return "Gamepad Unknown";
            }
        }

        LONG scanCode = static_cast<LONG>(a_dxCode) << 16;
        bool isExtended = (a_dxCode == 200 || a_dxCode == 208 || a_dxCode == 203 || a_dxCode == 205 || 
                           a_dxCode == 199 || a_dxCode == 207 || a_dxCode == 201 || a_dxCode == 209 || 
                           a_dxCode == 210 || a_dxCode == 211 || a_dxCode == 156 || a_dxCode == 184);  
        if (isExtended) scanCode |= 0x01000000;

        char name[64] = { 0 };
        if (GetKeyNameTextA(scanCode, name, sizeof(name)) > 0) return std::string(name);
        return "Key " + std::to_string(a_dxCode);
    }

    inline bool waitingForWardToggleKey = false;
    inline bool waitingForAltBlockKey = false;
    inline bool waitingForPowerAttackKey = false;
    inline bool waitingForDualWieldPAKey = false;
    inline bool waitingForDodgeKey = false;
    inline std::string g_iniStatusMessage = "";

    inline bool DrawKeybindRow(const char* a_actionName, const char* a_btnId, std::uint32_t& a_keyRef, bool& a_waitingFlag, const char* a_description = nullptr)
    {
        bool modified = false;
        bool controllerAllowed = UI::IsControllerInputAllowed();

        std::string btnText = a_waitingFlag ?
            (controllerAllowed ? "[Press Key/Btn...]" : "[Press Key...]") :
            ("[" + GetKeyName(a_keyRef) + "]");

        std::string fullBtnId = btnText + "##" + a_btnId;
        if (ImGui::Button(fullBtnId.c_str(), ImVec2(200.0f, 0.0f))) {
            UI::bindStartTime = std::chrono::steady_clock::now();
            waitingForAltBlockKey = false;
            waitingForDodgeKey = false;
            waitingForPowerAttackKey = false;
            waitingForDualWieldPAKey = false;
            waitingForWardToggleKey = false;
            a_waitingFlag = true;
        }
        if (a_description && a_description[0] != '\0' && ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", a_description);
        }

        ImGui::SameLine();
        std::string clearBtnId = "Clear##" + std::string(a_btnId);
        if (ImGui::Button(clearBtnId.c_str(), ImVec2(60.0f, 0.0f))) {
            a_keyRef = 0;
            a_waitingFlag = false;
            modified = true;
        }

        ImGui::SameLine();
        ImGui::Text("%s", a_actionName);
        if (a_description && a_description[0] != '\0' && ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", a_description);
        }

        if (a_waitingFlag && UI::IsBindingReady()) {
            std::uint32_t newKey = 0;
            if (UI::PollHardwareInput(newKey)) {
                a_keyRef = newKey;
                a_waitingFlag = false;
                modified = true;
            }
        }

        return modified;
    }

    void __stdcall RenderKeybindsMenu()
    {
        bool modified = false;

        ImGui::Text("Shortcuts & Keybinds");
        ImGui::Separator();

        if (DrawKeybindRow("Block Key", "Spread_AltBlock", Settings::alternateBlockKey, waitingForAltBlockKey,
            "Block regardless of loadout (dual-wield, weapon + spell, unarmed, etc.)")) {
            modified = true;
        }
        if (DrawKeybindRow("Ward Toggle", "Spread_WardToggle", Settings::wardSystemToggleKey, waitingForWardToggleKey,
            "Toggle the Ward protection system on/off")) {
            modified = true;
        }
        if (DrawKeybindRow("Dodge", "Spread_Dodge", Settings::dodgeKey, waitingForDodgeKey,
            "Directional dodge or sneak roll")) {
            modified = true;
        }
        if (DrawKeybindRow("Power Attack", "Spread_PowerAttack", Settings::powerAttackKey, waitingForPowerAttackKey,
            "One-tap power attack")) {
            modified = true;
        }
        if (DrawKeybindRow("Dual-Wield Power Attack", "Spread_DualWieldPA", Settings::dualWieldPowerAttackKey, waitingForDualWieldPAKey,
            "One-tap dual-wield power attack")) {
            modified = true;
        }

        ImGui::Separator();
        bool skyrimGamepadOn = UI::IsSkyrimGamepadEnabled();
        if (ImGui::Checkbox("Ignore Controller Inputs", &Settings::bIgnoreGamepadKeybinds)) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Ignore gamepad inputs during keybind capture even when Skyrim gamepad mode is active.");
        }
        ImGui::SameLine();
        ImGui::TextDisabled("(Controller: %s)", skyrimGamepadOn ? "On" : "Off");

        ImGui::Spacing();
        if (ImGui::Button("Clear All", ImVec2(130.0f, 0.0f))) {
            Settings::alternateBlockKey = 0;
            Settings::wardSystemToggleKey = 0;
            Settings::dodgeKey = 0;
            Settings::powerAttackKey = 0;
            Settings::dualWieldPowerAttackKey = 0;
            waitingForAltBlockKey = false;
            waitingForWardToggleKey = false;
            waitingForDodgeKey = false;
            waitingForPowerAttackKey = false;
            waitingForDualWieldPAKey = false;
            modified = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Save INI", ImVec2(130.0f, 0.0f))) {
            MebeBlockinConfig::Get().Save();
        }

        if (modified) MebeBlockinConfig::Get().Save();
    }

    void __stdcall RenderGeneralMenu()
    {
        bool modified = false;

        ImGui::Text("Mebeblockin - Global Mod & INI Control");
        ImGui::Separator();

        if (ImGui::Checkbox("Master Enable Whole Mod (.dll)", &Settings::enableMod)) {
            if (!Settings::enableMod) {
                ForceRestoreNormalTime();
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    MovementManager::GetSingleton().ForceReset(player);
                    DodgeManager::GetSingleton()->ForceCancelDodge(player);
                    WardSubsystem::GetSingleton().StopWardChannel(player);
                    WeightManager::GetSingleton().UpdatePlayerCarryWeight(player);
                }
            } else if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                WeightManager::GetSingleton().UpdatePlayerCarryWeight(player);
            }
            WeightManager::GetSingleton().ApplyAllItemWeights();
            modified = true;
        }

        ImGui::Separator();
        ImGui::Text("Module Master Toggles:");
        if (ImGui::Checkbox("Enable Block Module", &Settings::enableBlockModule)) modified = true;
        if (ImGui::Checkbox("Enable Stamina Module", &Settings::enableStaminaModule)) modified = true;
        if (ImGui::Checkbox("Enable Dodge Module", &Settings::enableDodge)) modified = true;
        if (ImGui::Checkbox("Enable Movement Speed Module", &Settings::enableMovementModule)) modified = true;
        if (ImGui::Checkbox("Enable Power Attack Module", &Settings::enablePowerAttackModule)) modified = true;
        if (ImGui::Checkbox("Enable Ward & Magicka Module", &Settings::enableWardModule)) modified = true;
        if (ImGui::Checkbox("Enable Parry Module", &Settings::enableParryModule)) modified = true;
        if (ImGui::Checkbox("Enable Exhaustion Module", &Settings::enableExhaustion)) modified = true;
        if (ImGui::Checkbox("Enable Weight Module", &Settings::enableWeightModule)) {
            WeightManager::GetSingleton().ApplyAllItemWeights();
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                WeightManager::GetSingleton().UpdatePlayerCarryWeight(player);
            }
            modified = true;
        }
        if (ImGui::Checkbox("Enable Sounds Module", &Settings::enableSoundModule)) modified = true;
        if (ImGui::Checkbox("Enable Animation Blending", &Settings::enableAnimBlending)) modified = true;

        ImGui::Separator();
        ImGui::Text("Debug & Logging Controls:");
        if (ImGui::Checkbox("Enable Debug Logging", &Settings::enableLogging)) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Master toggle for all mod logging (SKSE log, collision diagnostics, crouch/dodge tracking).");
        }

        ImGui::Separator();
        ImGui::Text("Input & Controller Settings:");
        bool skyrimGamepadOn = UI::IsSkyrimGamepadEnabled();
        ImGui::TextColored(skyrimGamepadOn ? ImGuiMCP::ImVec4(0.4f, 1.0f, 0.4f, 1.0f) : ImGuiMCP::ImVec4(1.0f, 0.8f, 0.4f, 1.0f),
                           "Skyrim Controller Mode: %s", skyrimGamepadOn ? "Active" : "Inactive (Keyboard Mode)");
        if (!skyrimGamepadOn) {
            ImGui::TextDisabled("Controller inputs in SKSE Menu keybinds are automatically ignored.");
        }
        if (ImGui::Checkbox("Force Ignore Controller Inputs in Keybinds", &Settings::bIgnoreGamepadKeybinds)) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("When checked, all controller/gamepad inputs are ignored during keybind capture,\neven if Skyrim's gamepad mode is active.");
        }

        ImGui::Separator();
        ImGui::Text("INI Configuration Management:");

        if (ImGui::Button("Save Current Settings to INI", ImVec2(260.0f, 0.0f))) {
            MebeBlockinConfig::Get().Save();
            g_iniStatusMessage = "Saved current settings to Data/SKSE/Plugins/Mebeblockin.ini!";
        }

        if (ImGui::Button("Reload Settings from INI", ImVec2(260.0f, 0.0f))) {
            MebeBlockinConfig::Get().Load();
    if (!Settings::dodgePackId.empty()) {
        int idx = DodgeClipLoader::FindScannedPackIndex(Settings::dodgePackId);
        if (idx >= 0) Settings::dodgeAnimStyle = 8 + idx;
        else if (Settings::dodgeAnimStyle >= 8) Settings::dodgeAnimStyle = 4;
    }
    if (!Settings::sheathedDodgePackId.empty()) {
        int idx = DodgeClipLoader::FindScannedPackIndex(Settings::sheathedDodgePackId);
        if (idx >= 0) Settings::sheathedDodgeAnimStyle = 8 + idx;
        else if (Settings::sheathedDodgeAnimStyle >= 8) Settings::sheathedDodgeAnimStyle = 4;
    }
            SoundMenu::SyncFromSettings();
            g_iniStatusMessage = "Reloaded settings from Data/SKSE/Plugins/Mebeblockin.ini!";
        }

        if (ImGui::Button("Reset All Settings to Default", ImVec2(260.0f, 0.0f))) {
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                MovementManager::GetSingleton().ForceReset(player);
            }
            Settings::ResetToDefaults();
            SoundMenu::SyncFromSettings();
            MebeBlockinConfig::Get().Save();
            g_iniStatusMessage = "All settings reset to default values and saved to INI!";
        }

        if (!g_iniStatusMessage.empty()) {
            ImGui::Separator();
            ImGui::TextColored(ImGuiMCP::ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "%s", g_iniStatusMessage.c_str());
        }

        if (modified) MebeBlockinConfig::Get().Save();
    }

    void __stdcall RenderDodgeMenu()
    {
        bool modified = false;

        if (ImGui::Checkbox("Enable Dodge Module", &Settings::enableDodge)) modified = true;
        if (DodgePoseEngine::HasExternalBlendingMod()) {
            ImGui::TextColored(ImGuiMCP::ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                "Note: %s detected. It hooks BShkbAnimationGraph::ProcessPose and Sprint/Dodge input,",
                DodgePoseEngine::GetExternalBlendingModName());
            ImGui::TextColored(ImGuiMCP::ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                "which can override Mebeblockin's dodge poses unless disabled or using a separate dodge key.");
        }
        ImGui::Separator();

        if (!Settings::enableDodge) {
            ImGui::TextDisabled("Dodge module is disabled.");
            if (modified) MebeBlockinConfig::Get().Save();
            return;
        }

        static const char* animStyles[] = {
            "0: None (Movement Only)",
            "1: Knee-Dip Directional (JumpLandDirectional)",
            "2: Knee-Dip Standard (JumpLand)",
            "3: Combat Duck (SneakStart -> SneakStop)",
            "4: Sneak Roll (Silent Roll Animation)",
            "5: Shadow Ghost Fade (Alpha Vanish / Ghost Step)",
            "6: Smooth's Step Dodge (8-Way Directional Dodge)",
            "7: Smooth's Roll (8-Way Directional Dodge)"
        };
        constexpr int numAnimStyles = static_cast<int>(sizeof(animStyles) / sizeof(animStyles[0]));

        if (ImGui::Button("Reset to Default Settings", ImVec2(240.0f, 0.0f))) {
            Settings::ResetDodgeDefaults(false);
            MebeBlockinConfig::Get().Save();
            modified = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Resets duration and speed according to the selected animation style:\n- Styles 4, 6, 7 (Rolls): Duration = 0.60s, Speed = 450\n- Other styles (Steps/Dip): Duration = 0.25s, Speed = 700\nAlso restores default iFrames, stamina cost, and cooldown.");
        }
        ImGui::Separator();

        if (ImGui::Checkbox("Allow Dodge in Mid-Air", &Settings::allowDodgeInMidAir)) modified = true;
        if (ImGui::Checkbox("Allow Dodge While Swimming", &Settings::allowDodgeWhileSwimming)) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Allows dodging while swimming in water.\nDodge trajectory maintains water buoyancy and is not pulled down by gravity.");
        }
        if (ImGui::Checkbox("Separate Sheathed / Unsheathed Dodge Settings", &Settings::bSeparateSheathedDodge)) modified = true;

        ImGui::Separator();
        if (Settings::bSeparateSheathedDodge) {
            ImGui::TextColored(ImGuiMCP::ImVec4(0.4f, 0.85f, 1.0f, 1.0f), "Unsheathed (Weapons Drawn) Dodge Settings:");
        } else {
            ImGui::Text("Unified Dodge Settings (Both Sheathed & Unsheathed):");
        }

        const int scannedCount = DodgeClipLoader::GetScannedPackCount();
        const int totalAnimStyles = numAnimStyles + scannedCount;
        auto getStyleLabel = [&](int a_idx) -> const char* {
            if (a_idx >= 0 && a_idx < numAnimStyles) return animStyles[a_idx];
            if (const auto* pack = DodgeClipLoader::GetScannedPack(a_idx - numAnimStyles)) {
                return pack->displayName.c_str();
            }
            return animStyles[0];
        };

        int currentStyle = std::clamp(Settings::dodgeAnimStyle, 0, totalAnimStyles - 1);
        if (ImGui::BeginCombo("Dodge Animation##Unsheathed", getStyleLabel(currentStyle))) {
            for (int i = 0; i < totalAnimStyles; ++i) {
                bool isSelected = (currentStyle == i);
                if (ImGui::Selectable(getStyleLabel(i), isSelected)) {
                    Settings::dodgeAnimStyle = i;
                    if (const auto* pack = DodgeClipLoader::GetScannedPack(i - numAnimStyles)) {
                        Settings::dodgePackId = pack->id;
                    } else {
                        Settings::dodgePackId.clear();
                    }
                    Settings::dodgeDuration = Settings::GetDefaultDodgeDuration(i);
                    Settings::dodgeImpulseSpeed = Settings::GetDefaultDodgeImpulseSpeed(i);
                    modified = true;
                }
                if (isSelected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        if (scannedCount > 0) {
            ImGui::TextDisabled("Scanned %d external dodge pack(s) from Data\\meshes\\actors\\character\\animations", scannedCount);
        }

        if (ImGui::SliderFloat("Invincibility Frames (s)##Unsheathed", &Settings::dodgeIFrameDuration, 0.05f, 1.0f, "%.2f s")) modified = true;
        if (ImGui::SliderFloat("Base Stamina Cost##Unsheathed", &Settings::dodgeStaminaCost, 0.0f, 100.0f, "%.0f")) modified = true;
        if (ImGui::Checkbox("Dodge Costs % of Max Stamina (in addition to base)##Unsheathed", &Settings::bDodgeCostMaxStaminaPct)) modified = true;
        if (Settings::bDodgeCostMaxStaminaPct) {
            if (ImGui::SliderFloat("Additional Max Stamina Cost (%)##Unsheathed", &Settings::fDodgeMaxStaminaPct, 1.0f, 100.0f, "%.1f%%")) modified = true;
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                float maxStam = Stamina::GetSingleton().GetMaxStamina(player);
                float totalCost = Settings::dodgeStaminaCost + (maxStam * (Settings::fDodgeMaxStaminaPct / 100.0f));
                ImGui::TextDisabled("Total Estimated Cost: %.0f Stamina (Base %.0f + %.1f%% of %.0f Max)",
                                    totalCost, Settings::dodgeStaminaCost, Settings::fDodgeMaxStaminaPct, maxStam);
            }
        }
        if (ImGui::Checkbox("Dodge Costs Equipped Armor Weight##Unsheathed", &Settings::bDodgeArmorWeightCost)) modified = true;
        if (Settings::bDodgeArmorWeightCost) {
            if (ImGui::SliderFloat("Armor Weight Multiplier##Unsheathed", &Settings::fDodgeArmorWeightMult, 0.0f, 5.0f, "%.2fx")) modified = true;
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Multiplies the total weight of equipped Head, Chest, Hands, and Feet armor and adds to dodge stamina cost.\nOnly considers Head, Body, Hands, and Feet slots (0.0x - 5.0x).");
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                float armorWeight = DodgeManager::GetSingleton()->GetEquippedCoreArmorWeight(player);
                float addedCost = armorWeight * Settings::fDodgeArmorWeightMult;
                ImGui::TextDisabled("Equipped Core Armor Weight (Head, Chest, Hands, Feet): %.1f | Added Cost: %.1f Stamina", armorWeight, addedCost);
            }
        }
        if (ImGui::SliderFloat("Dodge Cooldown (s)##Unsheathed", &Settings::dodgeCooldown, 0.0f, 2.0f, "%.2f s")) modified = true;
        if (ImGui::SliderFloat("Dodge Impulse Speed##Unsheathed", &Settings::dodgeImpulseSpeed, 100.0f, 2500.0f, "%.0f")) modified = true;
        if (ImGui::SliderFloat("Dodge Burst Duration (s)##Unsheathed", &Settings::dodgeDuration, 0.05f, 1.20f, "%.2f s")) modified = true;
 
        if (Settings::bSeparateSheathedDodge) {
            ImGui::Separator();
            ImGui::TextColored(ImGuiMCP::ImVec4(0.5f, 1.0f, 0.6f, 1.0f), "Sheathed (Weapons Holstered) Dodge Settings:");
 
            int sheathedStyle = std::clamp(Settings::sheathedDodgeAnimStyle, 0, totalAnimStyles - 1);
            if (ImGui::BeginCombo("Dodge Animation##Sheathed", getStyleLabel(sheathedStyle))) {
                for (int i = 0; i < totalAnimStyles; ++i) {
                    bool isSelected = (sheathedStyle == i);
                    if (ImGui::Selectable(getStyleLabel(i), isSelected)) {
                        Settings::sheathedDodgeAnimStyle = i;
                        if (const auto* pack = DodgeClipLoader::GetScannedPack(i - numAnimStyles)) {
                            Settings::sheathedDodgePackId = pack->id;
                        } else {
                            Settings::sheathedDodgePackId.clear();
                        }
                        Settings::sheathedDodgeDuration = Settings::GetDefaultDodgeDuration(i);
                        Settings::sheathedDodgeImpulseSpeed = Settings::GetDefaultDodgeImpulseSpeed(i);
                        modified = true;
                    }
                    if (isSelected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
 
            if (ImGui::SliderFloat("Invincibility Frames (s)##Sheathed", &Settings::sheathedDodgeIFrameDuration, 0.05f, 1.0f, "%.2f s")) modified = true;
            if (ImGui::SliderFloat("Base Stamina Cost##Sheathed", &Settings::sheathedDodgeStaminaCost, 0.0f, 100.0f, "%.0f")) modified = true;
            if (ImGui::Checkbox("Dodge Costs % of Max Stamina (in addition to base)##Sheathed", &Settings::bSheathedDodgeCostMaxStaminaPct)) modified = true;
            if (Settings::bSheathedDodgeCostMaxStaminaPct) {
                if (ImGui::SliderFloat("Additional Max Stamina Cost (%)##Sheathed", &Settings::fSheathedDodgeMaxStaminaPct, 1.0f, 100.0f, "%.1f%%")) modified = true;
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    float maxStam = Stamina::GetSingleton().GetMaxStamina(player);
                    float totalCost = Settings::sheathedDodgeStaminaCost + (maxStam * (Settings::fSheathedDodgeMaxStaminaPct / 100.0f));
                    ImGui::TextDisabled("Total Estimated Cost: %.0f Stamina (Base %.0f + %.1f%% of %.0f Max)",
                                        totalCost, Settings::sheathedDodgeStaminaCost, Settings::fSheathedDodgeMaxStaminaPct, maxStam);
                }
            }
            if (ImGui::Checkbox("Dodge Costs Equipped Armor Weight##Sheathed", &Settings::bSheathedDodgeArmorWeightCost)) modified = true;
            if (Settings::bSheathedDodgeArmorWeightCost) {
                if (ImGui::SliderFloat("Armor Weight Multiplier##Sheathed", &Settings::fSheathedDodgeArmorWeightMult, 0.0f, 5.0f, "%.2fx")) modified = true;
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Multiplies the total weight of equipped Head, Chest, Hands, and Feet armor and adds to sheathed dodge stamina cost.\nOnly considers Head, Body, Hands, and Feet slots (0.0x - 5.0x).");
                }
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    float armorWeight = DodgeManager::GetSingleton()->GetEquippedCoreArmorWeight(player);
                    float addedCost = armorWeight * Settings::fSheathedDodgeArmorWeightMult;
                    ImGui::TextDisabled("Equipped Core Armor Weight (Head, Chest, Hands, Feet): %.1f | Added Cost: %.1f Stamina", armorWeight, addedCost);
                }
            }
            if (ImGui::SliderFloat("Dodge Cooldown (s)##Sheathed", &Settings::sheathedDodgeCooldown, 0.0f, 2.0f, "%.2f s")) modified = true;
            if (ImGui::SliderFloat("Dodge Impulse Speed##Sheathed", &Settings::sheathedDodgeImpulseSpeed, 100.0f, 2500.0f, "%.0f")) modified = true;
            if (ImGui::SliderFloat("Dodge Burst Duration (s)##Sheathed", &Settings::sheathedDodgeDuration, 0.05f, 1.20f, "%.2f s")) modified = true;
         }
 
        ImGui::Separator();
        ImGui::TextColored(ImGuiMCP::ImVec4(0.4f, 0.85f, 1.0f, 1.0f), "Perfect Dodge & Slow-Motion");
        if (ImGui::Checkbox("Enable Perfect Dodge", &Settings::enablePerfectDodge)) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Dodging an incoming melee strike within the Perfect Dodge Window triggers slow-motion.");
        }
        if (Settings::enablePerfectDodge) {
            ImGui::Indent(15.0f);
            if (ImGui::SliderFloat("Perfect Dodge Window (ms)##Dodge", &Settings::perfectDodgeWindowMs, 50.0f, 600.0f, "%.0f ms")) modified = true;
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("How long after starting a dodge (or into an incoming attack) it counts as a Perfect Dodge.");
            }
            if (ImGui::SliderFloat("Slowdown Speed##Dodge", &Settings::dodgeSlowTimeSpeed, 0.05f, 0.95f, "%.2f x")) modified = true;
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("World game speed during the Perfect Dodge slow-motion window (e.g., 0.35x = 35% speed).");
            }
            if (ImGui::SliderFloat("Slowdown Length (s)##Dodge", &Settings::dodgeSlowTimeDuration, 0.05f, 1.50f, "%.2f s")) modified = true;
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Duration of the Perfect Dodge slow-motion effect in real-world seconds.");
            }
            ImGui::Unindent(15.0f);
        }

        if (Settings::enableDodgeGravity) {
            ImGui::Indent(15.0f);
            if (ImGui::SliderFloat("Dodge Gravity Multiplier", &Settings::dodgeGravityMult, 0.5f, 5.0f, "%.2fx")) modified = true;
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Scales the downward pull of gravity while airborne during a dodge (Default: 3.00x, Range: 0.5x - 5.0x).");
            }
            ImGui::Unindent(15.0f);
        }

        ImGui::Separator();
        if (DrawKeybindRow("Dodge Key", "Dodge_DodgeKey", Settings::dodgeKey, waitingForDodgeKey, "Executes directional burst dodge or sneak roll")) {
            modified = true;
        }

        ImGui::Separator();
        if (ImGui::Button("Reset to Default Settings##Bottom", ImVec2(240.0f, 0.0f))) {
            Settings::ResetDodgeDefaults(false);
            MebeBlockinConfig::Get().Save();
            modified = true;
        }

        if (modified) MebeBlockinConfig::Get().Save();
     }
 
    void __stdcall RenderPowerAttackMenu()
     {
         bool modified = false;
 
        if (ImGui::Checkbox("Enable Power Attack Module", &Settings::enablePowerAttackModule)) modified = true;
        ImGui::Separator();

        if (!Settings::enablePowerAttackModule) {
            ImGui::TextDisabled("Power Attack module is disabled.");
            if (modified) MebeBlockinConfig::Get().Save();
            return;
        }

        if (ImGui::Checkbox("Enable Dedicated Power Attack", &Settings::enableDedicatedPowerAttack)) modified = true;
        if (ImGui::Checkbox("Disable Vanilla Hold-To-Power-Attack (Melee)", &Settings::disableVanillaPowerAttack)) {
            SuppressVanillaPowerAttackInput(Settings::disableVanillaPowerAttack);
             modified = true;
         }
        if (ImGui::Checkbox("Enable Directional Power Attacks", &Settings::enableDirectionalPowerAttack)) modified = true;
 
        ImGui::Separator();
        if (DrawKeybindRow("Dedicated Power Attack Key", "PowerAttack_PAKey", Settings::powerAttackKey, waitingForPowerAttackKey, "Executes dedicated power attack without holding attack button")) {
             modified = true;
         }
 
        ImGui::Separator();
        if (DrawKeybindRow("Dual-Wield Power Attack Combo Shortcut Key", "PowerAttack_DWPAKey", Settings::dualWieldPowerAttackKey, waitingForDualWieldPAKey, "Instantly initiates dual-wield power attack animation sequence")) {
             modified = true;
         }
 
        if (modified) MebeBlockinConfig::Get().Save();
    }

    void __stdcall RenderStaminaMenu()
    {
        bool modified = false;

        if (ImGui::Checkbox("Enable Stamina Module", &Settings::enableStaminaModule)) modified = true;
         ImGui::Separator();
 
        if (!Settings::enableStaminaModule) {
            ImGui::TextDisabled("Stamina module is disabled.");
            if (modified) MebeBlockinConfig::Get().Save();
            return;
        }

        if (ImGui::Checkbox("Enable Attack Stamina Consumption", &Settings::bUseAttackStaminaSystem)) {
            if (auto* ui = RE::UI::GetSingleton()) {
        ui->AddEventSink(MenuWatcher::GetSingleton());
    }
 
    SuppressVanillaPowerAttackStamina(Settings::enableMod && Settings::enableStaminaModule && Settings::bUseAttackStaminaSystem);
            modified = true;
         }
        if (ImGui::Checkbox("Consume Stamina Out of Combat", &Settings::bConsumeStaminaOutCombat)) modified = true;
        if (ImGui::Checkbox("Affect NPCs with Attack Stamina Consumption", &Settings::bEnableNPCAttackStamina)) modified = true;
 
        ImGui::Separator();
        ImGui::Text("Light Attack Stamina Settings:");

        const char* const lightAttackModes[] = {
            "Base weapon Cost + Percentage",
            "Base weapon cost + Percentage + Mass",
            "Mass + Percentage"
        };
        int currentMode = std::clamp(Settings::uLightAttackStaminaMode, 0, 2);
        if (ImGui::BeginCombo("Light Attack Calculation Mode", lightAttackModes[currentMode])) {
            for (int i = 0; i < 3; ++i) {
                bool isSelected = (currentMode == i);
                if (ImGui::Selectable(lightAttackModes[i], isSelected)) {
                    Settings::uLightAttackStaminaMode = i;
                    Settings::bStaminaCostByWeaponType = (i != 2);
                    modified = true;
                }
                if (isSelected) {
                    ImGui::SetItemDefaultFocus();
                 }
            }
            ImGui::EndCombo();
        }
 
        if (ImGui::SliderFloat("Light Attack Max Stamina (%)", &Settings::fLightAttackMaxStaminaPct, 0.0f, 50.0f, "%.1f%%")) {
            if (Settings::fLightAttackMaxStaminaPct < 0.05f) {
                Settings::fLightAttackMaxStaminaPct = 0.0f;
            }
            Settings::bLightAttackMaxStaminaPct = (Settings::fLightAttackMaxStaminaPct > 0.0f);
            modified = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Additional percentage of total maximum stamina consumed per light attack.\nSet to 0 to disable.");
        }
 
        if (Settings::uLightAttackStaminaMode == 1 || Settings::uLightAttackStaminaMode == 2) {
            if (ImGui::SliderFloat("Light Attack Cost Per Mass", &Settings::fAttackStaminaCostPerMass, 0.0f, 2.0f, "%.2f")) modified = true;
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Multiplied by weapon weight/mass and added to the attack cost.");
            }
        }
 
        if (Settings::uLightAttackStaminaMode == 0 || Settings::uLightAttackStaminaMode == 1) {
            ImGui::Indent();
            ImGui::TextDisabled("Base Weapon Type Costs:");
            if (ImGui::SliderFloat("Dagger Cost", &Settings::fStamCostDagger, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Sword Cost", &Settings::fStamCostSword, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("War Axe Cost", &Settings::fStamCostWarAxe, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Mace Cost", &Settings::fStamCostMace, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Greatsword Cost", &Settings::fStamCostGreatsword, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Battleaxe Cost", &Settings::fStamCostBattleaxe, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Warhammer Cost", &Settings::fStamCostWarhammer, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Bow Cost", &Settings::fStamCostBow, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Crossbow Cost", &Settings::fStamCostCrossbow, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Unarmed / Hand-to-Hand Cost", &Settings::fStamCostHandToHand, 1.0f, 50.0f, "%.1f")) modified = true;

            ImGui::TextDisabled("Modded Weapon Types (Keywords & Names):");
            if (ImGui::SliderFloat("Spear Cost", &Settings::fStamCostSpear, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Halberd Cost", &Settings::fStamCostHalberd, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Glaive Cost", &Settings::fStamCostGlaive, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Rapier Cost", &Settings::fStamCostRapier, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Pike Cost", &Settings::fStamCostPike, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Quarterstaff Cost", &Settings::fStamCostQuarterstaff, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Claw Cost", &Settings::fStamCostClaw, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Whip Cost", &Settings::fStamCostWhip, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Katana Cost", &Settings::fStamCostKatana, 1.0f, 50.0f, "%.1f")) modified = true;

            ImGui::TextDisabled("Unclassified Fallbacks:");
            if (ImGui::SliderFloat("Generic 1-Handed Default", &Settings::fStamCostOneHandedGeneric, 1.0f, 50.0f, "%.1f")) modified = true;
            if (ImGui::SliderFloat("Generic 2-Handed Default", &Settings::fStamCostTwoHandedGeneric, 1.0f, 50.0f, "%.1f")) modified = true;
            ImGui::Unindent();
        }

        ImGui::Separator();
        ImGui::Text("Power Attack Stamina Settings:");
        if (Settings::uLightAttackStaminaMode == 2) {
            if (ImGui::SliderFloat("Power Attack Cost Per Mass", &Settings::fPowerAttackStaminaCostPerMass, 0.0f, 2.0f, "%.2f")) modified = true;
        }
        if (ImGui::SliderFloat("Power Attack Cost Multiplier", &Settings::fPowerAttackStaminaCostMult, 1.0f, 5.0f, "%.1fx")) modified = true;
        if (ImGui::Checkbox("Power Attack Also Costs % of Max Stamina", &Settings::bPowerAttackMaxStaminaPct)) modified = true;
        if (Settings::bPowerAttackMaxStaminaPct) {
            if (ImGui::SliderFloat("Power Attack Max Stamina (%)", &Settings::fPowerAttackMaxStaminaPct, 1.0f, 50.0f, "%.1f%%")) modified = true;
        }

        ImGui::Separator();
        ImGui::Text("Werewolf & Vampire Melee Stamina Settings:");
        if (ImGui::SliderFloat("Werewolf Light Attack Cost", &Settings::fWerewolfLightAttackStaminaCost, 0.0f, 100.0f, "%.1f")) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Stamina consumed per Werewolf melee light attack swing.");
        }
        if (ImGui::SliderFloat("Werewolf Power Attack Cost", &Settings::fWerewolfPowerAttackStaminaCost, 0.0f, 150.0f, "%.1f")) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Stamina consumed per Werewolf melee power attack.");
        }
        if (ImGui::SliderFloat("Vampire Light Attack Cost", &Settings::fVampireLightAttackStaminaCost, 0.0f, 100.0f, "%.1f")) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Stamina consumed per Vampire Lord / Vampire melee light attack swing.");
        }
        if (ImGui::SliderFloat("Vampire Power Attack Cost", &Settings::fVampirePowerAttackStaminaCost, 0.0f, 150.0f, "%.1f")) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Stamina consumed per Vampire Lord / Vampire melee power attack.");
        }

        ImGui::Separator();
        if (ImGui::SliderFloat("Bash Cost Multiplier", &Settings::fBashStaminaCostMult, 0.5f, 3.0f, "%.1fx")) modified = true;
        if (ImGui::SliderFloat("Power Bash Cost Multiplier", &Settings::fPowerBashStaminaCostMult, 1.0f, 5.0f, "%.1fx")) modified = true;

        ImGui::Separator();
        if (ImGui::SliderFloat("Regen Cooldown Delay (s)", &Settings::fStaminaRegenDelay, 0.0f, 5.0f, "%.2f s")) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Duration in seconds that stamina regeneration is completely frozen after attacks, bashes, dodges, sprint, or blocking hits.\nPrevents vanilla natural stamina regen from leaking during recovery (Default: 1.50s).");
        }
        if (ImGui::SliderFloat("Player Stamina Regen Mult", &Settings::fPlayerStaminaRegenMult, 0.0f, 50.0f, "%.2fx")) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Multiplier applied to player stamina recovery rate after the cooldown delay ends (Default: 1.00x).");
        }
        if (ImGui::SliderFloat("NPC Stamina Regen Delay (s)", &Settings::fNPCStaminaRegenDelay, 0.0f, 10.0f, "%.2f s")) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Duration in seconds that NPC stamina regeneration is completely frozen after attacking, blocking, or guard break (Default: 2.00s).");
        }
        if (ImGui::SliderFloat("NPC Stamina Regen Mult", &Settings::fNPCStaminaRegenMult, 0.0f, 50.0f, "%.2fx")) modified = true;

        if (modified) MebeBlockinConfig::Get().Save();
    }

    void __stdcall RenderMovementMenu()
    {
        bool modified = false;

        if (ImGui::Checkbox("Enable Movement Speed Module", &Settings::enableMovementModule)) {
            if (!Settings::enableMovementModule) {
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    MovementManager::GetSingleton().ForceReset(player);
                 }
                MovementManager::GetSingleton().ResetAllNPCs();
             }
            modified = true;
         }
        ImGui::Separator();
 
        if (!Settings::enableMovementModule) {
            ImGui::TextDisabled("Movement speed multipliers are disabled (using vanilla speeds).");
            if (modified) MebeBlockinConfig::Get().Save();
            return;
        }

        if (ImGui::Checkbox("Affect NPCs with Movement Speed", &Settings::bEnableNPCMovementSpeed)) {
            if (!Settings::bEnableNPCMovementSpeed) {
                MovementManager::GetSingleton().ResetAllNPCs();
            }
            modified = true;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Applies state and weapon movement speed multipliers to NPCs as well.");

        ImGui::Separator();
        ImGui::Text("Movement State Multipliers:");
        if (ImGui::SliderFloat("Walking Speed Multiplier", &Settings::fWalkSpeedMult, 0.20f, 3.00f, "%.2fx")) modified = true;
        if (ImGui::SliderFloat("Crouching (Sneak) Speed Multiplier", &Settings::fCrouchSpeedMult, 0.20f, 3.00f, "%.2fx")) modified = true;
        if (ImGui::SliderFloat("Running Speed Multiplier", &Settings::fRunSpeedMult, 0.20f, 3.00f, "%.2fx")) modified = true;
        if (ImGui::SliderFloat("Sprinting Speed Multiplier", &Settings::fSprintSpeedMult, 0.20f, 3.00f, "%.2fx")) modified = true;

        ImGui::Separator();
        ImGui::Text("Weapon / Loadout Speed Multipliers:");
        ImGui::TextDisabled("Applies as a factor of the movement state (e.g. 0.85x * 1.50x run = 1.275x).");
        if (ImGui::Checkbox("Apply Weapon Multipliers Only When Weapons Drawn", &Settings::bMoveSpeedWeaponsDrawnOnly)) modified = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("When checked, weapon multipliers only apply when combat weapons/spells are drawn.");

        if (ImGui::SliderFloat("One-Handed Speed Multiplier", &Settings::fMoveSpeedOneHandedMult, 0.20f, 3.00f, "%.2fx")) modified = true;
        if (ImGui::SliderFloat("Two-Handed Speed Multiplier", &Settings::fMoveSpeedTwoHandedMult, 0.20f, 3.00f, "%.2fx")) modified = true;
        if (ImGui::SliderFloat("Magicka Speed Multiplier", &Settings::fMoveSpeedMagickaMult, 0.20f, 3.00f, "%.2fx")) modified = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Active when wielding: staff, double staff, double spell, 1 staff + 1 spell, or 1 spell + unarmed.");
        if (ImGui::SliderFloat("Bow Speed Multiplier", &Settings::fMoveSpeedBowMult, 0.20f, 3.00f, "%.2fx")) modified = true;

        if (ImGui::Button("Reset All Speeds to 1.0x", ImVec2(220.0f, 0.0f))) {
            Settings::fWalkSpeedMult = 1.0f;
            Settings::fCrouchSpeedMult = 1.0f;
            Settings::fRunSpeedMult = 1.0f;
            Settings::fSprintSpeedMult = 1.0f;
            Settings::fMoveSpeedOneHandedMult = 1.0f;
            Settings::fMoveSpeedTwoHandedMult = 1.0f;
            Settings::fMoveSpeedMagickaMult = 1.0f;
            Settings::fMoveSpeedBowMult = 1.0f;
            modified = true;
         }

        if (modified) MebeBlockinConfig::Get().Save();
     }
 
    void __stdcall RenderCombatMenu()
     {
        bool modified = false;

        if (ImGui::Checkbox("Enable Block Module", &Settings::enableBlockModule)) modified = true;
        ImGui::Separator();

        if (!Settings::enableBlockModule) {
            ImGui::TextDisabled("Block module is disabled.");
            if (modified) MebeBlockinConfig::Get().Save();
            return;
        }

        if (ImGui::Checkbox("Enable Stamina Blocking", &Settings::enableStaminaBlocking)) modified = true;
        if (ImGui::Checkbox("Deflect Arrows & Projectiles", &Settings::enableArrowDeflection)) modified = true;
        if (ImGui::Checkbox("Enable Attack Cancellation", &Settings::enableAttackCancellation)) modified = true;
        if (ImGui::Checkbox("Allow Block in Mid-Air", &Settings::allowBlockInMidAir)) modified = true;
        if (ImGui::Checkbox("Allow Block While Swimming", &Settings::allowBlockWhileSwimming)) modified = true;
        if (ImGui::SliderFloat("Block Radius (Degrees)", &Settings::blockAngleDegrees, 30.0f, 360.0f, "%.0f deg")) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Total frontal arc in degrees where your block/parry/ward can intercept incoming attacks (Default: 70 deg, Max: 360 deg).");
        }
        if (ImGui::Checkbox("Snap Toward Incoming Attack on Block", &Settings::snapToAttackerOnBlock)) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Forces your character to immediately face the direction an incoming attack is received from when blocking.");
        }
        if (ImGui::Checkbox("Enable Block Commitment", &Settings::bEnableBlockCommitment)) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("When enabled, pressing Block keeps your guard raised for at least the commitment duration even if you release early.");
        }
        if (Settings::bEnableBlockCommitment) {
            if (ImGui::SliderFloat("Block Commitment Duration (s)", &Settings::fBlockCommitmentSec, 0.05f, 2.00f, "%.2f s")) modified = true;
        }
        if (ImGui::Checkbox("Disable Block Recoil", &Settings::bDisableBlockRecoil)) modified = true;
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Prevents attackers (player and NPCs) from recoiling when hitting a blocking target so attack combos continue through blocks.");
        }
        if (ImGui::Checkbox("Enable Audio & Hit-Stop Feedback Cues", &Settings::enableFeedbackCues)) modified = true;
        if (Settings::enableFeedbackCues) {
            if (ImGui::Checkbox("Enable Perfect Block Slow-Time Hit-Stop", &Settings::enablePerfectBlockSlowTime)) modified = true;
            if (Settings::enablePerfectBlockSlowTime) {
                if (ImGui::SliderFloat("Slow-Time Duration (s)", &Settings::fPerfectBlockSlowTimeSec, 0.01f, 0.50f, "%.2f s")) modified = true;
            }
        }

        ImGui::Separator();
        ImGui::Text("Stamina Block Cost & Skill Scaling:");
        if (ImGui::SliderFloat("Stamina Cost Multiplier", &Settings::staminaCostMultiplier, 0.1f, 5.0f, "%.1f")) modified = true;
        if (ImGui::Checkbox("Block Skill Reduces Stamina Block Cost", &Settings::bEnableBlockSkillScaling)) modified = true;
        if (Settings::bEnableBlockSkillScaling) {
            if (ImGui::SliderFloat("Cost Reduction Per Block Level (%)", &Settings::blockSkillReductionPerLevelPct, 0.0f, 2.0f, "%.2f%%")) modified = true;
        }

        ImGui::Separator();
        ImGui::Text("Perfect Block Window & Stamina Absorption:");
        if (ImGui::SliderFloat("Perfect Block Window (ms)", &Settings::perfectBlockWindowMs, 50.0f, 1000.0f, "%.0f ms")) modified = true;
        if (ImGui::SliderFloat("Perfect Block Stamina Cost Absorption (%)", &Settings::perfectBlockAbsorptionPct, 0.0f, 100.0f, "%.0f%%")) modified = true;

        ImGui::Separator();
        ImGui::Text("Health Chip Damage Bleedthrough (Separate from Stamina Absorption):");
        if (ImGui::Checkbox("Enable Normal Block Chip Damage", &Settings::enableStaminaChipDamage)) modified = true;
        if (Settings::enableStaminaChipDamage) {
            if (ImGui::SliderFloat("Normal Block Chip Damage (%)", &Settings::fStaminaBlockChipDamagePct, 0.0f, 100.0f, "%.0f%%")) modified = true;
        }
        if (ImGui::Checkbox("Enable Perfect Block Chip Damage", &Settings::enableChipDamageOnPerfectBlock)) modified = true;
        if (Settings::enableChipDamageOnPerfectBlock) {
            if (ImGui::SliderFloat("Perfect Block Chip Damage (%)", &Settings::fPerfectBlockChipDamagePct, 0.0f, 100.0f, "%.0f%%")) modified = true;
        }

        ImGui::Separator();
        ImGui::Text("NPC Stamina Blocking & Guard Break:");
        if (ImGui::Checkbox("Enable NPC Stamina Blocking", &Settings::bEnableNPCStaminaBlocking)) modified = true;
        if (Settings::bEnableNPCStaminaBlocking) {
            if (ImGui::SliderFloat("NPC Stamina Block Damage Mult", &Settings::fNPCStaminaBlockCostMult, 0.5f, 10.0f, "%.1fx")) modified = true;
            if (ImGui::Checkbox("Enable NPC Block Chip Damage", &Settings::bEnableNPCBlockChipDamage)) modified = true;
            if (Settings::bEnableNPCBlockChipDamage) {
                if (ImGui::SliderFloat("NPC Block Chip Damage (%)", &Settings::fNPCBlockChipDamagePct, 0.0f, 100.0f, "%.0f%%")) modified = true;
            }
            if (ImGui::Checkbox("Enable NPC Guard Break on Stamina Depleted", &Settings::bEnableNPCGuardBreak)) modified = true;
            if (Settings::bEnableNPCGuardBreak) {
                if (ImGui::SliderFloat("NPC Guard Break Stagger Magnitude", &Settings::fNPCGuardBreakStaggerMagnitude, 0.01f, 2.0f, "%.2f")) modified = true;
                if (ImGui::SliderFloat("NPC Guard Break Cooldown (s)", &Settings::fNPCGuardBreakCooldown, 0.5f, 15.0f, "%.1f s")) modified = true;
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Minimum cooldown in seconds before an NPC can be guard broken again (Default: 4.0s).");
                }
            }
        }

        ImGui::Separator();
        if (DrawKeybindRow("Alternate Block Key", "Combat_AltBlock", Settings::alternateBlockKey, waitingForAltBlockKey, "Triggers blocking regardless of current loadout (supports dual-wield, weapon+spell, etc.)")) {
            modified = true;
        }

        if (modified) MebeBlockinConfig::Get().Save();
     }
 
    void __stdcall RenderWardMenu()
     {
        bool modified = false;
 
        if (ImGui::Checkbox("Enable Ward & Magicka Module", &Settings::enableWardModule)) modified = true;
        ImGui::Separator();
 
        if (!Settings::enableWardModule) {
            ImGui::TextDisabled("Ward & Magicka module is disabled.");
            if (modified) MebeBlockinConfig::Get().Save();
            return;
        }
 
        if (ImGui::Checkbox("Enable Ward on Block", &Settings::enableWardOnBlock)) modified = true;
        if (ImGui::SliderFloat("Magicka Drain Multiplier", &Settings::wardDrainCostMult, 0.0f, 2.0f, "%.2fx")) modified = true;
        if (ImGui::SliderFloat("Min Magicka Absorption Floor", &Settings::minMagickaDrain, 0.0f, 25.0f, "%.1f")) modified = true;
        if (ImGui::SliderFloat("Resistances Counted By Ward", &Settings::wardResistInfluencePct, 0.0f, 100.0f, "%.0f%%")) modified = true;
        if (ImGui::SliderFloat("Magicka Per Absorbed Damage", &Settings::wardAbsorbRatio, 0.05f, 4.0f, "%.2f")) modified = true;
        if (ImGui::SliderFloat("Restoration Skill Drain Reduction", &Settings::wardSkillMaxReduction, 0.0f, 0.9f, "%.2f")) modified = true;
        if (ImGui::SliderFloat("Ward Break Cooldown (s)", &Settings::wardBreakCooldown, 0.0f, 60.0f, "%.1f s")) modified = true;
 
        if (WardSubsystem::GetSingleton().IsOnBreakCooldown()) {
            ImGui::TextColored(
                ImGuiMCP::ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                "Ward Broken! Cooldown Remaining: %.1f s",
                WardSubsystem::GetSingleton().GetBreakCooldownRemaining());
        }
 
        ImGui::Separator();
        ImGui::Text("Magicka Regeneration Settings");
        if (ImGui::Checkbox("Enable Custom Magicka Regeneration", &Settings::enableMagickaRegenModule)) modified = true;
        if (Settings::enableMagickaRegenModule) {
            if (ImGui::SliderFloat("Magicka Regen Mult (In Combat)", &Settings::fMagickaRegenInCombatMult, 0.0f, 20.0f, "%.2fx")) modified = true;
            if (ImGui::SliderFloat("Magicka Regen Mult (Out of Combat)", &Settings::fMagickaRegenOutCombatMult, 0.0f, 20.0f, "%.2fx")) modified = true;
        }
 
        ImGui::Separator();
        if (DrawKeybindRow("Ward System Toggle Key", "Ward_ToggleKey", Settings::wardSystemToggleKey, waitingForWardToggleKey, "Toggles the active Ward protection system on or off")) {
            modified = true;
         }
 
        ImGui::TextWrapped("Note: Ward activates ONLY when holding your Block or Alternate Block key. When using a Staff + Spell, Single Staff, Dual Staves, Dual Spells, or Spell + Unarmed, holding your Block key raises the Ward to block melee, arrows, and spells using Magicka!");
 
        if (modified) MebeBlockinConfig::Get().Save();
     }
 
    void __stdcall RenderParryMenu()
     {
        bool modified = false;
 
        if (ImGui::Checkbox("Enable Parry Module", &Settings::enableParryModule)) modified = true;
        ImGui::Separator();
 
        if (!Settings::enableParryModule) {
            ImGui::TextDisabled("Parry module is disabled.");
            if (modified) MebeBlockinConfig::Get().Save();
            return;
        }
 
        if (ImGui::Checkbox("Enable Bash Parry", &Settings::enableBashParry)) modified = true;
        if (ImGui::Checkbox("Disable Normal Bash Stagger", &Settings::disableNormalBashStagger)) modified = true;
        if (DodgePoseEngine::HasExternalBlendingMod()) {
            const char* extName = DodgePoseEngine::GetExternalBlendingModName();
            ImGui::Spacing();
            ImGui::TextColored(ImGuiMCP::ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "Detected External Mod: %s", extName);
            std::string extOption = std::string("1: ") + extName;
            const char* bashPriorityItems[] = { "0: Mebeblockin (Our Mod)", extOption.c_str() };
            int prio = std::clamp(Settings::bashPriority, 0, 1);
            if (ImGui::BeginCombo("Bash Priority##ParryMenu", bashPriorityItems[prio])) {
                for (int i = 0; i < 2; ++i) {
                    const bool selected = (prio == i);
                    if (ImGui::Selectable(bashPriorityItems[i], selected)) {
                        Settings::bashPriority = i;
                        modified = true;
                    }
                    if (selected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("0: Mebeblockin handles bash input & animation (works with AltBlock and overrides external combat mod bashes/counters).\n1: Let the external mod handle bash input & animation.");
            }
        }
 
        ImGui::Separator();
        if (ImGui::SliderFloat("Parry Window Start (Seconds)", &Settings::fParryWindow_Start, 0.0f, 0.50f, "%.2f s")) {
            if (Settings::fParryWindow_Start >= Settings::fParryWindow_End) {
                Settings::fParryWindow_End = Settings::fParryWindow_Start + 0.05f;
             }
            modified = true;
        }
        if (ImGui::SliderFloat("Parry Window End (Seconds)", &Settings::fParryWindow_End, 0.05f, 1.0f, "%.2f s")) {
            if (Settings::fParryWindow_End <= Settings::fParryWindow_Start) {
                Settings::fParryWindow_Start = (std::max)(0.0f, Settings::fParryWindow_End - 0.05f);
             }
            modified = true;
        }
        if (ImGui::SliderFloat("Parry Cooldown (Anti-Spam, s)", &Settings::fParryCooldownSec, 0.0f, 5.0f, "%.2f s")) modified = true;
        if (ImGui::SliderFloat("Parry Stagger Magnitude", &Settings::parryStaggerMagnitude, 1.0f, 20.0f, "%.1f")) modified = true;
 
        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            if (ParryManager::GetSingleton()->IsOnParryCooldown(player)) {
                ImGui::TextColored(
                    ImGuiMCP::ImVec4(1.0f, 0.5f, 0.2f, 1.0f),
                    "Parry Cooldown Active: %.2f s remaining",
                    ParryManager::GetSingleton()->GetParryCooldownRemaining(player));
             }
         }

        if (modified) MebeBlockinConfig::Get().Save();
     }

    void RenderExhaustionMenu()
    {
        bool modified = false;

        if (ImGui::Checkbox("Enable Exhaustion", &Settings::enableExhaustion)) modified = true;
        ImGui::Separator();

        if (!Settings::enableExhaustion) {
            ImGui::TextDisabled("Exhaustion is disabled.");
            if (modified) MebeBlockinConfig::Get().Save();
            return;
        }

        ImGui::TextWrapped("When stamina reaches 0, attacks (melee, power, bash, bow, crossbow — not spells) deal reduced damage until the delay expires.");
        ImGui::Separator();

        if (ImGui::SliderFloat("Player Damage Multiplier", &Settings::exhaustionPlayerDamageMult, 0.0f, 1.0f, "%.2fx")) modified = true;
        if (ImGui::SliderFloat("Debuff Delay (Seconds)", &Settings::exhaustionDelaySec, 0.0f, 15.0f, "%.1f s")) modified = true;

        ImGui::Separator();
        if (ImGui::Checkbox("Affect NPCs", &Settings::enableExhaustionNPC)) modified = true;
        if (Settings::enableExhaustionNPC) {
            if (ImGui::SliderFloat("NPC Damage Multiplier", &Settings::exhaustionNPCDamageMult, 0.0f, 1.0f, "%.2fx")) modified = true;
        }

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const float remaining = ExhaustionManager::GetSingleton().GetRemainingSeconds(player);
            if (remaining > 0.0f) {
                ImGui::TextColored(
                    ImGuiMCP::ImVec4(1.0f, 0.5f, 0.2f, 1.0f),
                    "Exhausted: %.2f s remaining (%.0f%% damage)",
                    remaining,
                    Settings::exhaustionPlayerDamageMult * 100.0f);
            }
        }

        if (modified) MebeBlockinConfig::Get().Save();
    }

    void RenderWeightMenu()
    {
        bool modified = false;
        bool weightsChanged = false;

        if (ImGui::Checkbox("Enable Weight Module", &Settings::enableWeightModule)) {
            modified = true;
            weightsChanged = true;
        }
        ImGui::Separator();

        if (!Settings::enableWeightModule) {
            ImGui::TextDisabled("Weight module is disabled. All item weights are at 1.0x and level carry bonus is 0.");
            if (modified) {
                MebeBlockinConfig::Get().Save();
                WeightManager::GetSingleton().ApplyAllItemWeights();
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    WeightManager::GetSingleton().UpdatePlayerCarryWeight(player);
                }
            }
            return;
        }

        if (ImGui::SliderFloat("Carry Weight Per Level", &Settings::carryWeightPerLevel, 0.0f, 100.0f, "%.0f")) {
            modified = true;
        }
        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const int lvl = (std::max)(0, static_cast<int>(player->GetLevel()));
            const float bonus = static_cast<float>(lvl) * Settings::carryWeightPerLevel;
            ImGui::TextDisabled("Player Level %d -> %+.0f Carry Weight Bonus", lvl, bonus);
        }

        ImGui::Separator();
        ImGui::Text("Item Category Weight Multipliers (0.0x - 5.0x):");

        if (ImGui::SliderFloat("Weapons", &Settings::weightMultWeapon, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Armor", &Settings::weightMultArmor, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Ammo (Arrows & Bolts)", &Settings::weightMultAmmo, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Potions & Food (Alchemy)", &Settings::weightMultAlchemy, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Ingredients", &Settings::weightMultIngredient, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Books", &Settings::weightMultBook, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Scrolls", &Settings::weightMultScroll, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Soul Gems", &Settings::weightMultSoulGem, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Misc Items (Clutter, Ingots, Gems)", &Settings::weightMultMisc, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Keys", &Settings::weightMultKey, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Torches & Lights", &Settings::weightMultLight, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }
        if (ImGui::SliderFloat("Apparatus", &Settings::weightMultApparatus, 0.0f, 5.0f, "%.2fx")) { modified = true; weightsChanged = true; }

        if (ImGui::Button("Reset Item Multipliers to 1.0x")) {
            Settings::weightMultWeapon = 1.0f;
            Settings::weightMultArmor = 1.0f;
            Settings::weightMultAmmo = 1.0f;
            Settings::weightMultAlchemy = 1.0f;
            Settings::weightMultIngredient = 1.0f;
            Settings::weightMultBook = 1.0f;
            Settings::weightMultScroll = 1.0f;
            Settings::weightMultSoulGem = 1.0f;
            Settings::weightMultMisc = 1.0f;
            Settings::weightMultKey = 1.0f;
            Settings::weightMultLight = 1.0f;
            Settings::weightMultApparatus = 1.0f;
            modified = true;
            weightsChanged = true;
        }

        if (weightsChanged) {
            WeightManager::GetSingleton().ApplyAllItemWeights();
        }
        if (modified) {
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                WeightManager::GetSingleton().UpdatePlayerCarryWeight(player);
            }
            MebeBlockinConfig::Get().Save();
        }
    }

    void __stdcall RenderAnimBlendingMenu()
    {
        bool modified = false;
        ImGui::Text("Global Animation Blending");
        ImGui::TextDisabled("Smoothly cross-fades abrupt animation transitions (attacks, blocks, idles, movement, OAR swaps).");
        ImGui::Separator();

        if (ImGui::Checkbox("Enable Animation Blending", &Settings::enableAnimBlending)) modified = true;
        if (Settings::enableAnimBlending) {
            ImGui::Indent(15.0f);
            if (ImGui::SliderFloat("Blend Smoothing Multiplier##AnimBlend", &Settings::animBlendMult, 0.25f, 2.50f, "%.2fx")) modified = true;
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Scales cross-fade smoothing around a 0.14s baseline (1.00x = 0.14s, <1.0x = snappier, >1.0x = smoother).");
            }
            if (ImGui::Checkbox("Apply to NPCs##AnimBlend", &Settings::animBlendingNPCs)) modified = true;
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Also smooth animation transitions on NPCs (uses slightly more CPU in large fights).");
            }
            if (DodgePoseEngine::HasExternalBlendingMod()) {
                const char* extName = DodgePoseEngine::GetExternalBlendingModName();
                ImGui::Spacing();
                ImGui::TextColored(ImGuiMCP::ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "Detected External Mod: %s", extName);
                std::string extOption = std::string("1: ") + extName;
                const char* priorityItems[] = { "0: Mebeblockin (Our Mod)", extOption.c_str() };
                int prio = std::clamp(Settings::animBlendingPriority, 0, 1);
                if (ImGui::BeginCombo("Animation Blending Priority##AnimBlend", priorityItems[prio])) {
                    for (int i = 0; i < 2; ++i) {
                        const bool selected = (prio == i);
                        if (ImGui::Selectable(priorityItems[i], selected)) {
                            Settings::animBlendingPriority = i;
                            modified = true;
                        }
                        if (selected) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
            }
            ImGui::Unindent(15.0f);
        }

        if (modified) MebeBlockinConfig::Get().Save();
    }

    void __stdcall RenderCompatibilityMenu()
    {
        bool modified = false;
        ImGui::Text("Compatibility & Priority");
        ImGui::TextDisabled("Scans for external mods sharing combat, pose, stamina, bash, or slow-motion hooks.");
        ImGui::Separator();

        const auto reports = DodgePoseEngine::GetDetectedExternalModReports();
        if (reports.empty()) {
            ImGui::TextDisabled("No external combat, pose, stamina, or dodge hook mods detected.");
        } else {
            ImGui::TextColored(ImGuiMCP::ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "Detected External Mods & Hooks (%zu):", reports.size());
            ImGui::Indent(12.0f);
            for (const auto& line : reports) {
                ImGui::BulletText("%s", line.c_str());
            }
            ImGui::Unindent(12.0f);
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Text("Feature Priority Controls");

        const char* extName = DodgePoseEngine::HasExternalBlendingMod()
            ? DodgePoseEngine::GetExternalBlendingModName()
            : "External Mod";
        std::string extOption = std::string("1: ") + extName;
        const char* items[] = { "0: Mebeblockin (Our Mod)", extOption.c_str() };

        auto drawPriorityCombo = [&](const char* label, const char* id, int& val, const char* tooltip) {
            int cur = std::clamp(val, 0, 1);
            std::string fullLabel = std::string(label) + "##" + id;
            if (ImGui::BeginCombo(fullLabel.c_str(), items[cur])) {
                for (int i = 0; i < 2; ++i) {
                    const bool selected = (cur == i);
                    if (ImGui::Selectable(items[i], selected)) {
                        val = i;
                        modified = true;
                    }
                    if (selected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered() && tooltip) {
                ImGui::SetTooltip("%s", tooltip);
            }
        };

        drawPriorityCombo("Animation & Dodge Pose Priority", "CompatAnim", Settings::animBlendingPriority,
            "0: Mebeblockin dodge poses & global animation blending take priority over external pose drivers.\n1: External mod drives poses & blending.");
        drawPriorityCombo("Stamina System Priority", "CompatStam", Settings::staminaPriority,
            "0: Mebeblockin drains stamina & enforces regen cooldown (suppresses external mod regen leaks).\n1: External mod handles player stamina drain & regen.");
        drawPriorityCombo("Melee Block & Parry Priority", "CompatBlock", Settings::meleeBlockPriority,
            "0: Mebeblockin handles melee blocking, perfect block, guard break & recoil.\n1: External mod handles melee blocking & parry (arrows/wards stay with Mebeblockin).");
        drawPriorityCombo("Bash Priority", "CompatBash", Settings::bashPriority,
            "0: Mebeblockin handles bash input (including AltBlock) & native bash animation.\n1: External mod handles bash input & animation.");
        drawPriorityCombo("Slow-Motion Priority", "CompatSlowMo", Settings::slowMoPriority,
            "0: Mebeblockin Perfect Dodge slow-motion controls global time scale.\n1: External mod controls global time scale exclusively.");

        if (!DodgePoseEngine::HasExternalBlendingMod()) {
            ImGui::Spacing();
            ImGui::TextDisabled("Note: No interfering combat/pose mod was detected, so Mebeblockin runs natively regardless of these toggles.");
        }

        if (modified) MebeBlockinConfig::Get().Save();
    }

    void Register()
    {
        SKSEMenuFramework::SetSection("Mebeblockin");
        SKSEMenuFramework::AddSectionItem("General & INI", RenderGeneralMenu);
        SKSEMenuFramework::AddSectionItem("Shortcuts & Keybinds", RenderKeybindsMenu);
        SKSEMenuFramework::AddSectionItem("Block Settings", RenderCombatMenu);
        SKSEMenuFramework::AddSectionItem("Stamina Settings", RenderStaminaMenu);
        SKSEMenuFramework::AddSectionItem("Dodge Settings", RenderDodgeMenu);
        SKSEMenuFramework::AddSectionItem("Movement Settings", RenderMovementMenu);
        SKSEMenuFramework::AddSectionItem("Power Attack", RenderPowerAttackMenu);
        SKSEMenuFramework::AddSectionItem("Ward & Magicka", RenderWardMenu);
        SKSEMenuFramework::AddSectionItem("Parry Settings", RenderParryMenu);
        SKSEMenuFramework::AddSectionItem("Exhaustion", RenderExhaustionMenu);
        SKSEMenuFramework::AddSectionItem("Weight", RenderWeightMenu);
        SKSEMenuFramework::AddSectionItem("Animation Blending", RenderAnimBlendingMenu);
        SKSEMenuFramework::AddSectionItem("Sounds", SoundMenu::RenderMenu);
        SKSEMenuFramework::AddSectionItem("Compatibility & Priority", RenderCompatibilityMenu);
    }
}

// ==========================================
// INITIALIZATION, SAVE-BAKE PROTECTION & SKSE PLUGIN LOAD
// ==========================================
void OnSaveOrPreLoadCleanup(SKSE::SerializationInterface*)
{
    ForceRestoreNormalTime();
    SetDodgeSneakExpSuppressed(false);
    SetWardRestoExpSuppressed(false);
    g_pendingWardExp.store(0.0f, std::memory_order_relaxed);
    ExhaustionManager::GetSingleton().Reset();
    g_forceReattachPlayerAnimSink.store(true, std::memory_order_release);
    DodgePoseEngine::ResetState();
    if (auto* player = RE::PlayerCharacter::GetSingleton()) {
        MovementManager::GetSingleton().ForceReset(player);
        if (auto* dodgeMgr = DodgeManager::GetSingleton()) {
            dodgeMgr->ForceCancelDodge(player);
        }
    }
    if (auto* ui = RE::UI::GetSingleton()) {
        ui->AddEventSink(MenuWatcher::GetSingleton());
    }
    InputTracker::GetSingleton()->ResetSprintTapState();

    SuppressVanillaPowerAttackStamina(Settings::enableMod && Settings::enableStaminaModule && Settings::bUseAttackStaminaSystem);
    if (Settings::disableVanillaPowerAttack) {
        SuppressVanillaPowerAttackInput(true);
    }
}
 
 void InitializePlugin()
 {
     MebeBlockinConfig::Get().Load();
    if (!Settings::dodgePackId.empty()) {
        int idx = DodgeClipLoader::FindScannedPackIndex(Settings::dodgePackId);
        if (idx >= 0) Settings::dodgeAnimStyle = 8 + idx;
        else if (Settings::dodgeAnimStyle >= 8) Settings::dodgeAnimStyle = 4;
    }
    if (!Settings::sheathedDodgePackId.empty()) {
        int idx = DodgeClipLoader::FindScannedPackIndex(Settings::sheathedDodgePackId);
        if (idx >= 0) Settings::sheathedDodgeAnimStyle = 8 + idx;
        else if (Settings::sheathedDodgeAnimStyle >= 8) Settings::sheathedDodgeAnimStyle = 4;
    }
     UI::Register();
    ParryManager::GetSingleton()->init();

    if (auto* ui = RE::UI::GetSingleton()) {
        ui->AddEventSink(MenuWatcher::GetSingleton());
    }

    SuppressVanillaPowerAttackStamina(Settings::enableMod && Settings::enableStaminaModule && Settings::bUseAttackStaminaSystem);
    if (Settings::disableVanillaPowerAttack) {
        SuppressVanillaPowerAttackInput(true);
    }

    if (!ParryManager::GetSingleton()->HasPrecision()) {
        Hooks::MeleeCollision::install();
    }

    if (auto* inputMgr = RE::BSInputDeviceManager::GetSingleton()) {
        inputMgr->AddEventSink(InputTracker::GetSingleton());
    }
 
    if (auto dataHandler = RE::TESDataHandler::GetSingleton()) {
        g_powerAttackStanding = dataHandler->LookupForm<RE::TESIdleForm>(0x19B26, "Skyrim.esm");
        g_powerAttackForward = dataHandler->LookupForm<RE::TESIdleForm>(0x19B25, "Skyrim.esm");
        g_powerAttackBackward = dataHandler->LookupForm<RE::TESIdleForm>(0x19B23, "Skyrim.esm");
        g_powerAttackLeft = dataHandler->LookupForm<RE::TESIdleForm>(0x19B22, "Skyrim.esm");
        g_powerAttackRight = dataHandler->LookupForm<RE::TESIdleForm>(0x19B24, "Skyrim.esm");
        g_powerAttackSprint = dataHandler->LookupForm<RE::TESIdleForm>(0x000EC3CC, "Skyrim.esm");
        g_powerAttackDualWield = dataHandler->LookupForm<RE::TESIdleForm>(0x0002E901, "Skyrim.esm");

        // Werewolf Power Attack Idles (Skyrim.esm)
        g_wwPowerAttackRight = dataHandler->LookupForm<RE::TESIdleForm>(0x0C1977, "Skyrim.esm");
        g_wwPowerAttackLeft = dataHandler->LookupForm<RE::TESIdleForm>(0x0C1975, "Skyrim.esm");
        g_wwPowerAttackDual = dataHandler->LookupForm<RE::TESIdleForm>(0x0613A5, "Skyrim.esm");
        g_wwPowerAttackRightRunning = dataHandler->LookupForm<RE::TESIdleForm>(0x0F1ACC, "Skyrim.esm");
        g_wwPowerAttackLeftRunning = dataHandler->LookupForm<RE::TESIdleForm>(0x0F1ACB, "Skyrim.esm");
        g_wwPowerAttackRightSprint = dataHandler->LookupForm<RE::TESIdleForm>(0x0D778D, "Skyrim.esm");
        g_wwPowerAttackLeftSprint = dataHandler->LookupForm<RE::TESIdleForm>(0x0D778C, "Skyrim.esm");

        // Vampire Lord Power Attack Idles (Dawnguard.esm)
        g_vlPowerAttackRight = dataHandler->LookupForm<RE::TESIdleForm>(0x008885, "Dawnguard.esm");
        g_vlPowerAttackLeft = dataHandler->LookupForm<RE::TESIdleForm>(0x008884, "Dawnguard.esm");
        g_vlAttackRight = dataHandler->LookupForm<RE::TESIdleForm>(0x002400, "Dawnguard.esm");
        g_vlAttackLeft = dataHandler->LookupForm<RE::TESIdleForm>(0x002404, "Dawnguard.esm");
        g_perkFightingStance = dataHandler->LookupForm<RE::BGSPerk>(0x00052D50, "Skyrim.esm");
        g_perkChampionsStance = dataHandler->LookupForm<RE::BGSPerk>(0x00052D51, "Skyrim.esm");
        g_blockStopIdle = dataHandler->LookupForm<RE::TESIdleForm>(0x13ACA, "Skyrim.esm");
        g_blockHitIdle = dataHandler->LookupForm<RE::TESIdleForm>(0x13AF3, "Skyrim.esm");
        g_dodgeIdleForm = dataHandler->LookupForm<RE::TESIdleForm>(0x0002A5F8, "Skyrim.esm");
        g_sneakRollIdle = dataHandler->LookupForm<RE::TESIdleForm>(0x001050F4, "Skyrim.esm");
        g_bladeClashImpact = dataHandler->LookupForm<RE::BGSImpactDataSet>(0x000185B2, "Skyrim.esm");
        g_bladeClashImpactData = dataHandler->LookupForm<RE::BGSImpactData>(0x000185B1, "Skyrim.esm");
        if ((!g_bladeClashImpactData || !g_bladeClashImpactData->GetModel() || g_bladeClashImpactData->GetModel()[0] == '\0') && g_bladeClashImpact) {
            for (const auto& [mat, impactData] : g_bladeClashImpact->impactMap) {
                if (impactData && impactData->GetModel() && impactData->GetModel()[0] != '\0') {
                    g_bladeClashImpactData = impactData;
                    break;
                }
            }
        }
        if (!g_bladeClashImpactData || !g_bladeClashImpactData->GetModel() || g_bladeClashImpactData->GetModel()[0] == '\0') {
            auto containsCI = [](const char* a_str, const char* a_sub) -> bool {
                if (!a_str || !a_sub) return false;
                std::string_view hay(a_str);
                std::string_view needle(a_sub);
                if (hay.size() < needle.size()) return false;
                for (size_t i = 0; i <= hay.size() - needle.size(); ++i) {
                    bool ok = true;
                    for (size_t j = 0; j < needle.size(); ++j) {
                        if (std::tolower(static_cast<unsigned char>(hay[i + j])) !=
                            std::tolower(static_cast<unsigned char>(needle[j]))) {
                            ok = false;
                            break;
                        }
                    }
                    if (ok) return true;
                }
                return false;
            };
            RE::BGSImpactData* fallbackSpark = nullptr;
            for (auto* impactData : dataHandler->GetFormArray<RE::BGSImpactData>()) {
                if (!impactData) continue;
                const char* mdl = impactData->GetModel();
                if (!mdl || mdl[0] == '\0') continue;
                if (containsCI(mdl, "spark")) {
                    if (!fallbackSpark) fallbackSpark = impactData;
                    if (containsCI(mdl, "metal") || containsCI(mdl, "blade") || containsCI(mdl, "sword") || containsCI(mdl, "block")) {
                        g_bladeClashImpactData = impactData;
                        break;
                    }
                }
            }
            if ((!g_bladeClashImpactData || !g_bladeClashImpactData->GetModel() || g_bladeClashImpactData->GetModel()[0] == '\0') && fallbackSpark) {
                g_bladeClashImpactData = fallbackSpark;
            }
        }
        g_bladeClashSound = dataHandler->LookupForm<RE::BGSSoundDescriptorForm>(0x000185AE, "Skyrim.esm");
        if (!g_bladeClashSound && g_bladeClashImpactData) {
            g_bladeClashSound = g_bladeClashImpactData->sound1 ? g_bladeClashImpactData->sound1 : g_bladeClashImpactData->sound2;
        }
        if (!g_bladeClashSound) {
            for (auto* impactData : dataHandler->GetFormArray<RE::BGSImpactData>()) {
                if (impactData && (impactData->sound1 || impactData->sound2) && impactData->GetModel() && impactData->GetModel()[0] != '\0') {
                    std::string_view mdl(impactData->GetModel());
                    if (mdl.find("Metal") != std::string_view::npos || mdl.find("metal") != std::string_view::npos ||
                        mdl.find("Spark") != std::string_view::npos || mdl.find("spark") != std::string_view::npos) {
                        g_bladeClashSound = impactData->sound1 ? impactData->sound1 : impactData->sound2;
                        break;
                    }
                }
            }
        }
        g_perfectBlockSound = nullptr;
        RE::BGSSoundDescriptorForm* fallbackPerfectSound = nullptr;
        const char* perfectSoundSourceModel = "";
        for (auto* impactData : dataHandler->GetFormArray<RE::BGSImpactData>()) {
            if (!impactData) continue;
            RE::BGSSoundDescriptorForm* cand = impactData->sound1 ? impactData->sound1 : impactData->sound2;
            if (!cand || cand == g_bladeClashSound || cand->GetFormID() == SOUND_PERFECT_BLOCK) continue;
            const char* mdl = impactData->GetModel();
            if (!mdl || mdl[0] == '\0') continue;
            std::string_view sv(mdl);
            auto hasCI = [&sv](std::string_view needle) {
                if (sv.size() < needle.size()) return false;
                for (size_t i = 0; i <= sv.size() - needle.size(); ++i) {
                    bool ok = true;
                    for (size_t j = 0; j < needle.size(); ++j) {
                        if (std::tolower(static_cast<unsigned char>(sv[i + j])) !=
                            std::tolower(static_cast<unsigned char>(needle[j]))) {
                            ok = false;
                            break;
                        }
                    }
                    if (ok) return true;
                }
                return false;
            };
            if (hasCI("glass") || hasCI("crystal") || hasCI("ice") || hasCI("dwemer")) {
                g_perfectBlockSound = cand;
                perfectSoundSourceModel = mdl;
                break;
            }
            if (!fallbackPerfectSound && (hasCI("metal") || hasCI("blade") || hasCI("spark"))) {
                fallbackPerfectSound = cand;
                perfectSoundSourceModel = mdl;
            }
        }
        if (!g_perfectBlockSound) {
            g_perfectBlockSound = fallbackPerfectSound ? fallbackPerfectSound : dataHandler->LookupForm<RE::BGSSoundDescriptorForm>(SOUND_WARD_ABSORB, "Skyrim.esm");
        }
        g_arrowBlockSound = dataHandler->LookupForm<RE::BGSSoundDescriptorForm>(0x00097783, "Skyrim.esm");
        g_arrowPerfectBlockSound = dataHandler->LookupForm<RE::BGSSoundDescriptorForm>(0x0003C73C, "Skyrim.esm");
        SoundMenu::InitOptions(dataHandler, g_bladeClashSound);
        DodgePoseEngine::DetectExternalBlendingMods();
        DodgePoseEngine::InstallProcessPoseHooks();

        g_wardDeflectModel.clear();
        g_wardDeflectDur = 0.6f;
        auto containsWardCI = [](std::string_view hay, std::string_view needle) {
            if (hay.size() < needle.size()) return false;
            for (size_t i = 0; i <= hay.size() - needle.size(); ++i) {
                bool ok = true;
                for (size_t j = 0; j < needle.size(); ++j) {
                    if (std::tolower(static_cast<unsigned char>(hay[i + j])) !=
                        std::tolower(static_cast<unsigned char>(needle[j]))) {
                        ok = false;
                        break;
                    }
                }
                if (ok) return true;
            }
            return false;
        };
        for (auto* impact : dataHandler->GetFormArray<RE::BGSImpactData>()) {
            if (!impact) continue;
            const char* mdl = impact->GetModel();
            if (!mdl || mdl[0] == '\0') continue;
            if (containsWardCI(mdl, "ward") || containsWardCI(mdl, "dispel") || containsWardCI(mdl, "absorb")) {
                g_wardDeflectModel = mdl;
                g_wardDeflectDur = (impact->data.effectDuration > 0.1f) ? impact->data.effectDuration : 0.6f;
                if (containsWardCI(mdl, "ward") || containsWardCI(mdl, "deflect")) break;
            }
        }
        if (g_wardDeflectModel.empty()) {
            if (auto* lesserWard = dataHandler->LookupForm<RE::SpellItem>(0x00013018, "Skyrim.esm")) {
                for (auto* eff : lesserWard->effects) {
                    if (!eff || !eff->baseEffect) continue;
                    if (eff->baseEffect->data.impactDataSet) {
                        for (const auto& [mat, imp] : eff->baseEffect->data.impactDataSet->impactMap) {
                            if (imp && imp->GetModel() && imp->GetModel()[0] != '\0') {
                                g_wardDeflectModel = imp->GetModel();
                                g_wardDeflectDur = (imp->data.effectDuration > 0.1f) ? imp->data.effectDuration : 0.6f;
                                break;
                            }
                        }
                    }
                    if (!g_wardDeflectModel.empty()) break;
                }
            }
        }
        SKSE::log::info("Mebeblockin: WardDeflectModel='{}' dur={:.2f}", g_wardDeflectModel, g_wardDeflectDur);
        SKSE::log::info("Mebeblockin: BladeClashImpactSet={:08X} BladeClashImpactData={:08X} model='{}' dur={:.2f} sound={:08X} perfectSound={:08X} arrowSound={:08X} arrowPerfectSound={:08X}",
            g_bladeClashImpact ? g_bladeClashImpact->GetFormID() : 0,
            g_bladeClashImpactData ? g_bladeClashImpactData->GetFormID() : 0,
            (g_bladeClashImpactData && g_bladeClashImpactData->GetModel()) ? g_bladeClashImpactData->GetModel() : "",
            g_bladeClashImpactData ? g_bladeClashImpactData->data.effectDuration : 0.0f,
            g_bladeClashSound ? g_bladeClashSound->GetFormID() : 0,
            g_perfectBlockSound ? g_perfectBlockSound->GetFormID() : 0,
            g_arrowBlockSound ? g_arrowBlockSound->GetFormID() : 0,
            g_arrowPerfectBlockSound ? g_arrowPerfectBlockSound->GetFormID() : 0);
     }
 
    WeightManager::GetSingleton().CacheOriginalWeights();
    WeightManager::GetSingleton().ApplyAllItemWeights();

    SKSE::log::info("Mebeblockin: Successfully initialized.");
    SKSE::log::info("Mebeblockin: BUILD zero-crouch-walking-intercepted (complete elimination of tailSneakLocomotion/tailSneakIdle for standing dodges) compiled {} {}", __DATE__, __TIME__);
 }
 
void OnSaveCallback(SKSE::SerializationInterface* a_intfc)
{
    OnSaveOrPreLoadCleanup(a_intfc);
    WeightManager::GetSingleton().Save(a_intfc);
}

void OnLoadCallback(SKSE::SerializationInterface* a_intfc)
{
    WeightManager::GetSingleton().Load(a_intfc);
}

void OnRevertCallback(SKSE::SerializationInterface* a_intfc)
{
    OnSaveOrPreLoadCleanup(a_intfc);
    WeightManager::GetSingleton().ResetState();
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);

#pragma warning(push)
#pragma warning(disable: 4996)
    SKSE::AllocTrampoline(1 << 10);
#pragma warning(pop)

    if (auto* serialization = SKSE::GetSerializationInterface()) {
        serialization->SetUniqueID('MBBK');
        serialization->SetSaveCallback(OnSaveCallback);
        serialization->SetLoadCallback(OnLoadCallback);
        serialization->SetRevertCallback(OnRevertCallback);
    }

    DodgeClipLoader::Install();
    DodgePoseEngine::Install();
    DodgeManager::InstallPhysicsHooks();
    Hooks::PlayerUpdate::install();
    Hooks::CharacterUpdate::install();
    Hooks::CombatHitHook::install();
    Hooks::RecoilGraphHook::install();
    Hooks::ProjectileCollision::install();
    Hooks::HUDMenuHook::install();
    SoundMenu::InstallAudioOverrideHook();
 
    if (auto* messaging = SKSE::GetMessagingInterface()) {
        messaging->RegisterListener([](SKSE::MessagingInterface::Message* msg) {
            if (!msg) return;
            if (msg->type == SKSE::MessagingInterface::kDataLoaded) {
                 InitializePlugin();
                ForceRestoreNormalTime();
            } else if (msg->type == SKSE::MessagingInterface::kPreLoadGame ||
                       msg->type == SKSE::MessagingInterface::kPostLoadGame ||
                       msg->type == SKSE::MessagingInterface::kSaveGame ||
                       msg->type == SKSE::MessagingInterface::kNewGame) {
                ForceRestoreNormalTime();
                if (msg->type == SKSE::MessagingInterface::kPreLoadGame ||
                    msg->type == SKSE::MessagingInterface::kNewGame) {
                    WeightManager::GetSingleton().ResetState();
                }
                if (msg->type == SKSE::MessagingInterface::kPostLoadGame) {
                    WeightManager::GetSingleton().ApplyAllItemWeights();
                }
                if (msg->type != SKSE::MessagingInterface::kSaveGame) {
                    g_forceReattachPlayerAnimSink.store(true, std::memory_order_release);
                }
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    MovementManager::GetSingleton().ForceReset(player);
                    if (auto* dodgeMgr = DodgeManager::GetSingleton()) {
                        dodgeMgr->ForceCancelDodge(player);
                        dodgeMgr->ReleaseAllTDMControls();
                    }
                }
             }
         });
     }
     return true;
}
