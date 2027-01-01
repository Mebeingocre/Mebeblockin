#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <algorithm>

inline std::int64_t GetCurrentTimeMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

namespace Settings
{
    // Master Toggle (.dll wide)
    inline bool enableMod = true;
    inline bool enableLogging = true;
    inline bool bIgnoreGamepadKeybinds = false;

    // Section Master Toggles
    inline bool enableBlockModule = true;
    inline bool enableStaminaModule = true;
    inline bool enableDodge = true;
    inline bool enableMovementModule = false;
    inline bool enablePowerAttackModule = true;
    inline bool enableWardModule = true;
    inline bool enableParryModule = true;
    inline bool enableExhaustion = true;
    inline bool enableWeightModule = true;
    inline bool enableSoundModule = true;
    inline bool enableAnimBlending = true;
    inline bool animBlendingNPCs = false;
    inline float animBlendMult = 1.00f;
    inline int animBlendingPriority = 0; // 0 = Mebeblockin, 1 = External Mod
    inline int bashPriority = 0;         // 0 = Mebeblockin, 1 = External Mod
    inline int staminaPriority = 0;      // 0 = Mebeblockin, 1 = External Mod
    inline int meleeBlockPriority = 0;   // 0 = Mebeblockin, 1 = External Mod
    inline int slowMoPriority = 0;       // 0 = Mebeblockin, 1 = External Mod
    inline float blockAngleDegrees = 70.0f;
    inline bool snapToAttackerOnBlock = false;

    // Sound Settings
    inline bool soundOverrideExternalMelee = true;
    inline bool soundMuteDefaultPerfectThud = true;
    inline std::uint32_t soundArrowNormalId = 0x00097783;
    inline float soundArrowNormalFreq = 1.0f;
    inline float soundArrowNormalVol = 1.0f;
    inline std::uint32_t soundArrowPerfectId = 0x0003C73C;
    inline float soundArrowPerfectFreq = 5.0f;
    inline float soundArrowPerfectVol = 1.0f;
    inline std::uint32_t soundMeleeNormalId = 0x00097783;
    inline float soundMeleeNormalFreq = 1.0f;
    inline float soundMeleeNormalVol = 1.0f;
    inline std::uint32_t soundShieldNormalId = 0x0003E5E3;
    inline float soundShieldNormalFreq = 1.0f;
    inline float soundShieldNormalVol = 1.0f;
    inline std::uint32_t soundMeleePerfectId = 0x0003C73C;
    inline float soundMeleePerfectFreq = 1.0f;
    inline float soundMeleePerfectVol = 1.0f;
    inline std::uint32_t soundMeleeParryId = 0x0003C73C;
    inline float soundMeleeParryFreq = 1.0f;
    inline float soundMeleeParryVol = 1.0f;

    // Weight Settings
    inline float carryWeightPerLevel = 10.0f;
    inline float weightMultWeapon = 1.0f;
    inline float weightMultArmor = 1.0f;
    inline float weightMultAmmo = 1.0f;
    inline float weightMultAlchemy = 1.0f;
    inline float weightMultIngredient = 1.0f;
    inline float weightMultBook = 1.0f;
    inline float weightMultScroll = 1.0f;
    inline float weightMultSoulGem = 1.0f;
    inline float weightMultMisc = 1.0f;
    inline float weightMultKey = 1.0f;
    inline float weightMultLight = 1.0f;
    inline float weightMultApparatus = 1.0f;

    // Exhaustion Settings
    inline bool enableExhaustionNPC = true;
    inline float exhaustionPlayerDamageMult = 0.75f;
    inline float exhaustionNPCDamageMult = 0.75f;
    inline float exhaustionDelaySec = 3.0f;

    // Feature Toggles & Block Restrictions
    inline bool enableStaminaBlocking = true;
    inline bool bEnableNPCStaminaBlocking = true;
    inline float fNPCStaminaBlockCostMult = 1.0f;
    inline bool bEnableNPCBlockChipDamage = false;
    inline float fNPCBlockChipDamagePct = 25.0f;
    inline bool bEnableNPCGuardBreak = true;
    inline float fNPCGuardBreakStaggerMagnitude = 1.0f;
    inline float fNPCGuardBreakCooldown = 4.0f;
    inline bool enableStaminaChipDamage = false;
    inline float fStaminaBlockChipDamagePct = 25.0f;
    inline bool enableChipDamageOnPerfectBlock = false;
    inline float fPerfectBlockChipDamagePct = 10.0f;
    inline bool enableArrowDeflection = true;
    inline bool enableMagicBlocking = true;
    inline bool enableAttackCancellation = true;
    inline bool allowBlockInMidAir = false;
    inline bool allowBlockWhileSwimming = false;
    inline bool bEnableBlockCommitment = false;
    inline float fBlockCommitmentSec = 0.25f;
    inline bool bDisableBlockRecoil = false;

    // Block Skill Scaling & Feedback
    inline bool bEnableBlockSkillScaling = true;
    inline float blockSkillReductionPerLevelPct = 0.50f;
    inline bool enableFeedbackCues = true;
    inline bool enablePerfectBlockSlowTime = true;
    inline float fPerfectBlockSlowTimeSec = 0.08f;

    // Dodge Settings (Unsheathed / Default Profile)
    // Styles: 0=None, 1=Knee-Dip Dir, 2=Knee-Dip Std, 3=Combat Duck, 4=Sneak Roll, 5=Shadow Ghost Fade, 6=Smooth's Step Dodge 8-Way, 7=Smooth's Roll 8-Way
    inline std::uint32_t dodgeKey = 0;
    inline bool bSeparateSheathedDodge = false;
    inline float dodgeIFrameDuration = 0.25f;
    inline float dodgeStaminaCost = 15.0f;
    inline bool bDodgeCostMaxStaminaPct = false;
    inline float fDodgeMaxStaminaPct = 15.0f;
    inline float dodgeCooldown = 0.0f;
    inline float dodgeImpulseSpeed = 550.0f;
    inline float dodgeDuration = 0.40f;
    inline int dodgeAnimStyle = 4;
    inline std::string dodgePackId = "";

    // Dodge Settings (Sheathed / Holstered Profile when bSeparateSheathedDodge == true)
    inline float sheathedDodgeIFrameDuration = 0.25f;
    inline float sheathedDodgeStaminaCost = 0.0f;
    inline bool bSheathedDodgeCostMaxStaminaPct = false;
    inline float fSheathedDodgeMaxStaminaPct = 10.0f;
    inline float sheathedDodgeCooldown = 0.0f;
    inline float sheathedDodgeImpulseSpeed = 550.0f;
    inline float sheathedDodgeDuration = 0.40f;
    inline int sheathedDodgeAnimStyle = 4;
    inline std::string sheathedDodgePackId = "";

    // Dodge Armor Weight Stamina Scaling
    inline bool bDodgeArmorWeightCost = false;
    inline float fDodgeArmorWeightMult = 0.0f;
    inline bool bSheathedDodgeArmorWeightCost = false;
    inline float fSheathedDodgeArmorWeightMult = 0.0f;

    inline bool allowDodgeInMidAir = false;
    inline bool allowDodgeWhileSwimming = false;


    // Perfect Dodge & Slow-Motion (Reflex Dilation)
    inline bool enablePerfectDodge = true;
    inline float perfectDodgeWindowMs = 150.0f;
    inline float dodgeSlowTimeSpeed = 0.35f;
    inline float dodgeSlowTimeDuration = 0.25f;

    // Dodge Collision & Bounds Tuning
    inline bool enableDodgeCollisionCheck = true;
    inline bool enableDodgeBackcheck = false;
    inline float dodgeWallBuffer = 12.0f;
    inline float dodgeRayHeightOffset = 45.0f;
    inline float dodgeHitFractionThreshold = 1.0f;
    inline float dodgeMaxStepElevation = 55.0f;
    inline bool enableDodgeGravity = true;
    inline float dodgeGravityMult = 3.0f;

    // Power Attack Settings
    inline bool enableDedicatedPowerAttack = true;
    inline std::uint32_t powerAttackKey = 0;
    inline std::uint32_t dualWieldPowerAttackKey = 0;
    inline bool disableVanillaPowerAttack = false;
    inline bool enableDirectionalPowerAttack = true;

    // Ward & Magicka Regeneration Configuration
    inline bool enableWardOnBlock = true;
    inline std::uint32_t wardSystemToggleKey = 0; 
    inline bool g_toggleMode = false;
    inline bool g_autoCastOnBlock = false;
    inline float wardDrainCostMult = 1.0f; 
    inline float minMagickaDrain = 0.0f;
    inline float wardResistInfluencePct = 100.0f; // 0-100: how much of the defender's resistances the ward counts
    inline float wardAbsorbRatio = 1.0f;       // magicka spent per point of absorbed spell damage
    inline float wardSkillMaxReduction = 0.5f; // fraction of ward drain removed at Restoration 100
    inline float wardBreakCooldown = 10.0f;
    inline bool enableMagickaRegenModule = true;
    inline float fMagickaRegenInCombatMult = 1.0f;
    inline float fMagickaRegenOutCombatMult = 1.0f;
    inline std::uint32_t g_mainKey = 56;    
    inline bool g_requireModifier = false;
    inline std::uint32_t g_modifierKey = 0;
    inline bool g_gamepadEnable = false;
    inline std::int32_t g_gamepadMainButton = -1;
    inline std::int32_t g_gamepadModifierButton = -1;

    // Movement Speed Settings
    inline float fWalkSpeedMult = 1.0f;
    inline float fCrouchSpeedMult = 1.0f;
    inline float fRunSpeedMult = 1.0f;
    inline float fSprintSpeedMult = 1.0f;
    inline bool bEnableNPCMovementSpeed = false;
    inline bool bMoveSpeedWeaponsDrawnOnly = true;
    inline float fMoveSpeedOneHandedMult = 1.0f;
    inline float fMoveSpeedTwoHandedMult = 1.0f;
    inline float fMoveSpeedMagickaMult = 1.0f;
    inline float fMoveSpeedBowMult = 1.0f;

    // Balancing & Combat Mechanics
    inline bool bUseAttackStaminaSystem = true;
    inline bool bConsumeStaminaOutCombat = true;
    inline bool bEnableNPCAttackStamina = true;
    inline float staminaCostMultiplier = 1.0f;
    inline float perfectBlockWindowMs = 250.0f;
    inline float perfectBlockAbsorptionPct = 100.0f;

    // Stamina Cost Multipliers, Max Stamina %, & Regen
    inline float fPowerAttackStaminaCostMult = 2.0f;
    inline float fPowerAttackStaminaCostPerMass = 0.5f;
    inline float fAttackStaminaCostPerMass = 0.2f;
    inline bool bLightAttackMaxStaminaPct = false;
    inline float fLightAttackMaxStaminaPct = 5.0f;
    inline bool bPowerAttackMaxStaminaPct = false;
    inline float fPowerAttackMaxStaminaPct = 15.0f;
    inline float fBashStaminaCostMult = 1.0f;
    inline float fPowerBashStaminaCostMult = 2.0f;
    inline float fStaminaRegenDelay = 1.5f;
    inline float fNPCStaminaRegenDelay = 2.0f;
    inline float fPlayerStaminaRegenMult = 1.0f;
    inline float fNPCStaminaRegenMult = 1.0f;

    // Beast Form & Vampire Stamina Settings
    inline float fWerewolfLightAttackStaminaCost = 15.0f;
    inline float fWerewolfPowerAttackStaminaCost = 30.0f;
    inline float fVampireLightAttackStaminaCost = 12.0f;
    inline float fVampirePowerAttackStaminaCost = 25.0f;

    // Light attack stamina mode: 0 = Base weapon Cost + Percentage, 1 = Base weapon cost + Percentage + Mass, 2 = Mass + Percentage
    inline int uLightAttackStaminaMode = 0;

    // Weapon-Type-Based Stamina System
    inline bool bStaminaCostByWeaponType = false;

    // Vanilla Types
    inline float fStamCostDagger = 6.0f;
    inline float fStamCostSword = 8.0f;
    inline float fStamCostWarAxe = 9.0f;
    inline float fStamCostMace = 10.0f;
    inline float fStamCostGreatsword = 12.0f;
    inline float fStamCostBattleaxe = 13.0f;
    inline float fStamCostWarhammer = 14.0f;
    inline float fStamCostBow = 10.0f;
    inline float fStamCostCrossbow = 12.0f;
    inline float fStamCostHandToHand = 4.0f;

    // Modded Types
    inline float fStamCostSpear = 11.0f;
    inline float fStamCostHalberd = 13.0f;
    inline float fStamCostGlaive = 13.0f;
    inline float fStamCostRapier = 7.0f;
    inline float fStamCostPike = 12.0f;
    inline float fStamCostQuarterstaff = 10.0f;
    inline float fStamCostClaw = 5.0f;
    inline float fStamCostWhip = 7.0f;
    inline float fStamCostKatana = 9.0f;

    // Fallbacks for non-keyword / unclassified
    inline float fStamCostOneHandedGeneric = 8.0f;
    inline float fStamCostTwoHandedGeneric = 12.0f;

    // Experience
    inline bool enableBlockExperience = true;
    inline float blockExperienceMult = 1.0f;

    // Alternate Block Controls
    inline std::uint32_t alternateBlockKey = 0;

    // Parry Settings
    inline bool enableBashParry = true;
    inline bool disableNormalBashStagger = true;
    inline bool bEnableShieldParry = true;
    inline bool bEnableWeaponParry = true;
    inline bool bEnableNPCParry = false;
    inline float fParryWindow_Start = 0.0f;
    inline float fParryWindow_End = 0.35f;
    inline float fParryCooldownSec = 1.0f;
    inline float parryStaggerMagnitude = 1.0f;

    // Runtime States
    inline bool isCurrentlyBlocking = false;
    inline std::int64_t blockStartTimeMs = 0;
    inline std::int64_t blockCommitUntilMs = 0;
    inline bool blockCommitWasAlt = false;
    inline bool blockCommitWasVanilla = false;

    inline float GetDefaultDodgeDuration(int a_style)
    {
        if (a_style == 4 || a_style == 6) return 0.40f;
        if (a_style == 7) return 0.60f;
        if (a_style >= 8) return 0.45f;
        return 0.25f;
    }

    inline float GetDefaultDodgeImpulseSpeed(int a_style)
    {
        if (a_style == 4) return 550.0f;
        if (a_style == 6) return 600.0f;
        if (a_style == 7) return 450.0f;
        if (a_style >= 8) return 550.0f;
        return 700.0f;
    }

    inline void ResetDodgeDefaults(bool resetStyle = false)
    {
        if (resetStyle) {
            dodgeAnimStyle = 4;
            dodgePackId.clear();
            sheathedDodgeAnimStyle = 4;
            sheathedDodgePackId.clear();
        }

        dodgeDuration = GetDefaultDodgeDuration(dodgeAnimStyle);
        dodgeImpulseSpeed = GetDefaultDodgeImpulseSpeed(dodgeAnimStyle);
        dodgeIFrameDuration = 0.25f;
        dodgeStaminaCost = 15.0f;
        bDodgeCostMaxStaminaPct = false;
        fDodgeMaxStaminaPct = 15.0f;
        bDodgeArmorWeightCost = false;
        fDodgeArmorWeightMult = 0.0f;
        dodgeCooldown = 0.0f;

        sheathedDodgeDuration = GetDefaultDodgeDuration(sheathedDodgeAnimStyle);
        sheathedDodgeImpulseSpeed = GetDefaultDodgeImpulseSpeed(sheathedDodgeAnimStyle);
        sheathedDodgeIFrameDuration = 0.25f;
        sheathedDodgeStaminaCost = 0.0f;
        bSheathedDodgeCostMaxStaminaPct = false;
        fSheathedDodgeMaxStaminaPct = 10.0f;
        bSheathedDodgeArmorWeightCost = false;
        fSheathedDodgeArmorWeightMult = 0.0f;
        sheathedDodgeCooldown = 0.0f;

        allowDodgeInMidAir = false;
        allowDodgeWhileSwimming = false;

        enablePerfectDodge = true;
        perfectDodgeWindowMs = 150.0f;
        dodgeSlowTimeSpeed = 0.35f;
        dodgeSlowTimeDuration = 0.25f;

        enableDodgeCollisionCheck = true;
        enableDodgeBackcheck = false;
        dodgeWallBuffer = 12.0f;
        dodgeRayHeightOffset = 45.0f;
        dodgeHitFractionThreshold = 1.0f;
        dodgeMaxStepElevation = 55.0f;
        enableDodgeGravity = true;
        dodgeGravityMult = 3.0f;
    }

    inline void ResetToDefaults()
    {
        enableMod = true;
        bIgnoreGamepadKeybinds = false;

        enableBlockModule = true;
        enableStaminaModule = true;
        enableDodge = true;
        enableMovementModule = false;
        enablePowerAttackModule = true;
        enableWardModule = true;
        enableParryModule = true;
        enableExhaustion = true;
        enableWeightModule = true;
        enableSoundModule = true;
        enableAnimBlending = true;
        animBlendingNPCs = false;
        animBlendMult = 1.00f;
        animBlendingPriority = 0;
        bashPriority = 0;
        staminaPriority = 0;
        meleeBlockPriority = 0;
        slowMoPriority = 0;
        blockAngleDegrees = 70.0f;
        snapToAttackerOnBlock = false;
        soundOverrideExternalMelee = true;
        soundMuteDefaultPerfectThud = true;
        soundArrowNormalId = 0x00097783;
        soundArrowNormalFreq = 1.0f;
        soundArrowNormalVol = 1.0f;
        soundArrowPerfectId = 0x0003C73C;
        soundArrowPerfectFreq = 5.0f;
        soundArrowPerfectVol = 1.0f;
        soundMeleeNormalId = 0x00097783;
        soundMeleeNormalFreq = 1.0f;
        soundMeleeNormalVol = 1.0f;
        soundShieldNormalId = 0x0003E5E3;
        soundShieldNormalFreq = 1.0f;
        soundShieldNormalVol = 1.0f;
        soundMeleePerfectId = 0x0003C73C;
        soundMeleePerfectFreq = 1.0f;
        soundMeleePerfectVol = 1.0f;
        soundMeleeParryId = 0x0003C73C;
        soundMeleeParryFreq = 1.0f;
        soundMeleeParryVol = 1.0f;
        carryWeightPerLevel = 10.0f;
        weightMultWeapon = 1.0f;
        weightMultArmor = 1.0f;
        weightMultAmmo = 1.0f;
        weightMultAlchemy = 1.0f;
        weightMultIngredient = 1.0f;
        weightMultBook = 1.0f;
        weightMultScroll = 1.0f;
        weightMultSoulGem = 1.0f;
        weightMultMisc = 1.0f;
        weightMultKey = 1.0f;
        weightMultLight = 1.0f;
        weightMultApparatus = 1.0f;

        enableExhaustionNPC = true;
        exhaustionPlayerDamageMult = 0.75f;
        exhaustionNPCDamageMult = 0.75f;
        exhaustionDelaySec = 3.0f;

        enableStaminaBlocking = true;
        bEnableNPCStaminaBlocking = true;
        fNPCStaminaBlockCostMult = 1.0f;
        bEnableNPCBlockChipDamage = false;
        fNPCBlockChipDamagePct = 25.0f;
        bEnableNPCGuardBreak = true;
        fNPCGuardBreakStaggerMagnitude = 1.0f;
        fNPCGuardBreakCooldown = 4.0f;
        enableStaminaChipDamage = false;
        fStaminaBlockChipDamagePct = 25.0f;
        enableChipDamageOnPerfectBlock = false;
        fPerfectBlockChipDamagePct = 10.0f;
        enableArrowDeflection = true;
        enableMagicBlocking = true;
        enableAttackCancellation = true;
        allowBlockInMidAir = false;
        allowBlockWhileSwimming = false;
        bEnableBlockCommitment = false;
        fBlockCommitmentSec = 0.25f;
        bDisableBlockRecoil = false;

        bEnableBlockSkillScaling = true;
        blockSkillReductionPerLevelPct = 0.50f;
        enableFeedbackCues = true;
        enablePerfectBlockSlowTime = true;
        fPerfectBlockSlowTimeSec = 0.08f;

        dodgeKey = 0;
        bSeparateSheathedDodge = false;
        ResetDodgeDefaults(true);

        enableDedicatedPowerAttack = true;
        powerAttackKey = 0;
        dualWieldPowerAttackKey = 0;
        disableVanillaPowerAttack = false;
        enableDirectionalPowerAttack = true;

        enableWardOnBlock = true;
        wardSystemToggleKey = 0;
        g_toggleMode = false;
        g_autoCastOnBlock = false;
        wardDrainCostMult = 1.0f;
        minMagickaDrain = 0.0f;
        wardResistInfluencePct = 100.0f;
        wardAbsorbRatio = 1.0f;
        wardSkillMaxReduction = 0.5f;
        wardBreakCooldown = 10.0f;
        enableMagickaRegenModule = true;
        fMagickaRegenInCombatMult = 1.0f;
        fMagickaRegenOutCombatMult = 1.0f;

        fWalkSpeedMult = 1.0f;
        fCrouchSpeedMult = 1.0f;
        fRunSpeedMult = 1.0f;
        fSprintSpeedMult = 1.0f;
        bEnableNPCMovementSpeed = false;
        bMoveSpeedWeaponsDrawnOnly = true;
        fMoveSpeedOneHandedMult = 1.0f;
        fMoveSpeedTwoHandedMult = 1.0f;
        fMoveSpeedMagickaMult = 1.0f;
        fMoveSpeedBowMult = 1.0f;

        bUseAttackStaminaSystem = true;
        bConsumeStaminaOutCombat = true;
        bEnableNPCAttackStamina = true;
        staminaCostMultiplier = 1.0f;
        perfectBlockWindowMs = 250.0f;
        perfectBlockAbsorptionPct = 100.0f;

        fPowerAttackStaminaCostMult = 2.0f;
        fPowerAttackStaminaCostPerMass = 0.5f;
        fAttackStaminaCostPerMass = 0.2f;
        bLightAttackMaxStaminaPct = false;
        fLightAttackMaxStaminaPct = 5.0f;
        bPowerAttackMaxStaminaPct = false;
        fPowerAttackMaxStaminaPct = 15.0f;
        fBashStaminaCostMult = 1.0f;
        fPowerBashStaminaCostMult = 2.0f;
        fStaminaRegenDelay = 1.5f;
        fNPCStaminaRegenDelay = 2.0f;
        fPlayerStaminaRegenMult = 1.0f;
        fNPCStaminaRegenMult = 1.0f;

        fWerewolfLightAttackStaminaCost = 15.0f;
        fWerewolfPowerAttackStaminaCost = 30.0f;
        fVampireLightAttackStaminaCost = 12.0f;
        fVampirePowerAttackStaminaCost = 25.0f;

        uLightAttackStaminaMode = 0;
        bStaminaCostByWeaponType = false;
        fStamCostDagger = 6.0f;
        fStamCostSword = 8.0f;
        fStamCostWarAxe = 9.0f;
        fStamCostMace = 10.0f;
        fStamCostGreatsword = 12.0f;
        fStamCostBattleaxe = 13.0f;
        fStamCostWarhammer = 14.0f;
        fStamCostBow = 10.0f;
        fStamCostCrossbow = 12.0f;
        fStamCostHandToHand = 4.0f;
        fStamCostSpear = 11.0f;
        fStamCostHalberd = 13.0f;
        fStamCostGlaive = 13.0f;
        fStamCostRapier = 7.0f;
        fStamCostPike = 12.0f;
        fStamCostQuarterstaff = 10.0f;
        fStamCostClaw = 5.0f;
        fStamCostWhip = 7.0f;
        fStamCostKatana = 9.0f;
        fStamCostOneHandedGeneric = 8.0f;
        fStamCostTwoHandedGeneric = 12.0f;

        enableBlockExperience = true;
        blockExperienceMult = 1.0f;
        alternateBlockKey = 0;

        enableBashParry = true;
        disableNormalBashStagger = true;
        bEnableShieldParry = true;
        bEnableWeaponParry = true;
        bEnableNPCParry = false;
        fParryWindow_Start = 0.0f;
        fParryWindow_End = 0.35f;
        fParryCooldownSec = 1.0f;
        parryStaggerMagnitude = 1.0f;
    }
}

class MebeBlockinConfig
{
public:
    static MebeBlockinConfig& Get()
    {
        static MebeBlockinConfig instance;
        return instance;
    }

    static void ApplyGeneralAndDodgeSetting(const std::string& key, const std::string& val)
    {
        if (key == "bEnableMod") { Settings::enableMod = ParseBool(val); return; }
        if (key == "bEnableLogging" || key == "enableLogging" || key == "bEnableCrouchDebugLogging" || key == "enableCrouchDebugLogging") { Settings::enableLogging = ParseBool(val); return; }
        if (key == "bIgnoreGamepadKeybinds" || key == "ignoreGamepadKeybinds") { Settings::bIgnoreGamepadKeybinds = ParseBool(val); return; }
        if (key == "bEnableBlockModule") { Settings::enableBlockModule = ParseBool(val); return; }
        if (key == "bEnablePowerAttackModule") { Settings::enablePowerAttackModule = ParseBool(val); return; }
        if (key == "bEnableWardModule") { Settings::enableWardModule = ParseBool(val); return; }
        if (key == "bEnableParryModule") { Settings::enableParryModule = ParseBool(val); return; }
        if (key == "bEnableExhaustion") { Settings::enableExhaustion = ParseBool(val); return; }
        if (key == "bEnableWeightModule") { Settings::enableWeightModule = ParseBool(val); return; }
        if (key == "bEnableSoundModule") { Settings::enableSoundModule = ParseBool(val); return; }
        if (key == "bEnableAnimBlending") { Settings::enableAnimBlending = ParseBool(val); return; }
        if (key == "bAnimBlendingNPCs") { Settings::animBlendingNPCs = ParseBool(val); return; }
        if (key == "fAnimBlendMult") { Settings::animBlendMult = std::clamp(ParseFloat(val, 1.00f), 0.25f, 2.50f); return; }
        if (key == "fAnimBlendDurationSec") { Settings::animBlendMult = std::clamp(ParseFloat(val, 0.14f) / 0.14f, 0.25f, 2.50f); return; }
        if (key == "iAnimBlendingPriority") { Settings::animBlendingPriority = std::clamp(ParseInt(val, 0), 0, 1); return; }
        if (key == "iBashPriority") { Settings::bashPriority = std::clamp(ParseInt(val, 0), 0, 1); return; }
        if (key == "iStaminaPriority") { Settings::staminaPriority = std::clamp(ParseInt(val, 0), 0, 1); return; }
        if (key == "iMeleeBlockPriority") { Settings::meleeBlockPriority = std::clamp(ParseInt(val, 0), 0, 1); return; }
        if (key == "iSlowMoPriority") { Settings::slowMoPriority = std::clamp(ParseInt(val, 0), 0, 1); return; }
        if (key == "fBlockAngleDegrees") { Settings::blockAngleDegrees = std::clamp(ParseFloat(val, 70.0f), 30.0f, 360.0f); return; }
        if (key == "bSnapToAttackerOnBlock") { Settings::snapToAttackerOnBlock = ParseBool(val); return; }
        if (key == "bSoundOverrideExternalMelee") { Settings::soundOverrideExternalMelee = ParseBool(val); return; }
        if (key == "bSoundMuteDefaultPerfectThud") { Settings::soundMuteDefaultPerfectThud = ParseBool(val); return; }
        if (key == "uSoundArrowNormalId") { try { Settings::soundArrowNormalId = static_cast<std::uint32_t>(std::stoul(val, nullptr, 0)); } catch (...) {} return; }
        if (key == "fSoundArrowNormalFreq") { Settings::soundArrowNormalFreq = std::clamp(ParseFloat(val, 1.0f), 0.25f, 10.0f); return; }
        if (key == "fSoundArrowNormalVol") { Settings::soundArrowNormalVol = std::clamp(ParseFloat(val, 1.0f), 0.0f, 3.0f); return; }
        if (key == "uSoundArrowPerfectId") { try { Settings::soundArrowPerfectId = static_cast<std::uint32_t>(std::stoul(val, nullptr, 0)); } catch (...) {} return; }
        if (key == "fSoundArrowPerfectFreq") { Settings::soundArrowPerfectFreq = std::clamp(ParseFloat(val, 5.0f), 0.25f, 10.0f); return; }
        if (key == "fSoundArrowPerfectVol") { Settings::soundArrowPerfectVol = std::clamp(ParseFloat(val, 1.0f), 0.0f, 3.0f); return; }
        if (key == "uSoundMeleeNormalId") { try { Settings::soundMeleeNormalId = static_cast<std::uint32_t>(std::stoul(val, nullptr, 0)); } catch (...) {} return; }
        if (key == "fSoundMeleeNormalFreq") { Settings::soundMeleeNormalFreq = std::clamp(ParseFloat(val, 1.0f), 0.25f, 10.0f); return; }
        if (key == "fSoundMeleeNormalVol") { Settings::soundMeleeNormalVol = std::clamp(ParseFloat(val, 1.0f), 0.0f, 3.0f); return; }
        if (key == "uSoundShieldNormalId") { try { Settings::soundShieldNormalId = static_cast<std::uint32_t>(std::stoul(val, nullptr, 0)); } catch (...) {} return; }
        if (key == "fSoundShieldNormalFreq") { Settings::soundShieldNormalFreq = std::clamp(ParseFloat(val, 1.0f), 0.25f, 10.0f); return; }
        if (key == "fSoundShieldNormalVol") { Settings::soundShieldNormalVol = std::clamp(ParseFloat(val, 1.0f), 0.0f, 3.0f); return; }
        if (key == "uSoundMeleePerfectId") { try { Settings::soundMeleePerfectId = static_cast<std::uint32_t>(std::stoul(val, nullptr, 0)); } catch (...) {} return; }
        if (key == "fSoundMeleePerfectFreq") { Settings::soundMeleePerfectFreq = std::clamp(ParseFloat(val, 1.0f), 0.25f, 10.0f); return; }
        if (key == "fSoundMeleePerfectVol") { Settings::soundMeleePerfectVol = std::clamp(ParseFloat(val, 1.0f), 0.0f, 3.0f); return; }
        if (key == "uSoundMeleeParryId") { try { Settings::soundMeleeParryId = static_cast<std::uint32_t>(std::stoul(val, nullptr, 0)); } catch (...) {} return; }
        if (key == "fSoundMeleeParryFreq") { Settings::soundMeleeParryFreq = std::clamp(ParseFloat(val, 1.0f), 0.25f, 10.0f); return; }
        if (key == "fSoundMeleeParryVol") { Settings::soundMeleeParryVol = std::clamp(ParseFloat(val, 1.0f), 0.0f, 3.0f); return; }
        if (key == "fCarryWeightPerLevel") { Settings::carryWeightPerLevel = std::clamp(ParseFloat(val, Settings::carryWeightPerLevel), 0.0f, 100.0f); return; }
        if (key == "fWeightMultWeapon") { Settings::weightMultWeapon = std::clamp(ParseFloat(val, Settings::weightMultWeapon), 0.0f, 5.0f); return; }
        if (key == "fWeightMultArmor") { Settings::weightMultArmor = std::clamp(ParseFloat(val, Settings::weightMultArmor), 0.0f, 5.0f); return; }
        if (key == "fWeightMultAmmo") { Settings::weightMultAmmo = std::clamp(ParseFloat(val, Settings::weightMultAmmo), 0.0f, 5.0f); return; }
        if (key == "fWeightMultAlchemy") { Settings::weightMultAlchemy = std::clamp(ParseFloat(val, Settings::weightMultAlchemy), 0.0f, 5.0f); return; }
        if (key == "fWeightMultIngredient") { Settings::weightMultIngredient = std::clamp(ParseFloat(val, Settings::weightMultIngredient), 0.0f, 5.0f); return; }
        if (key == "fWeightMultBook") { Settings::weightMultBook = std::clamp(ParseFloat(val, Settings::weightMultBook), 0.0f, 5.0f); return; }
        if (key == "fWeightMultScroll") { Settings::weightMultScroll = std::clamp(ParseFloat(val, Settings::weightMultScroll), 0.0f, 5.0f); return; }
        if (key == "fWeightMultSoulGem") { Settings::weightMultSoulGem = std::clamp(ParseFloat(val, Settings::weightMultSoulGem), 0.0f, 5.0f); return; }
        if (key == "fWeightMultMisc") { Settings::weightMultMisc = std::clamp(ParseFloat(val, Settings::weightMultMisc), 0.0f, 5.0f); return; }
        if (key == "fWeightMultKey") { Settings::weightMultKey = std::clamp(ParseFloat(val, Settings::weightMultKey), 0.0f, 5.0f); return; }
        if (key == "fWeightMultLight") { Settings::weightMultLight = std::clamp(ParseFloat(val, Settings::weightMultLight), 0.0f, 5.0f); return; }
        if (key == "fWeightMultApparatus") { Settings::weightMultApparatus = std::clamp(ParseFloat(val, Settings::weightMultApparatus), 0.0f, 5.0f); return; }
        if (key == "bEnableExhaustionNPC") { Settings::enableExhaustionNPC = ParseBool(val); return; }
        if (key == "fExhaustionPlayerDamageMult") { Settings::exhaustionPlayerDamageMult = std::clamp(ParseFloat(val, Settings::exhaustionPlayerDamageMult), 0.0f, 1.0f); return; }
        if (key == "fExhaustionNPCDamageMult") { Settings::exhaustionNPCDamageMult = std::clamp(ParseFloat(val, Settings::exhaustionNPCDamageMult), 0.0f, 1.0f); return; }
        if (key == "fExhaustionDelaySec") { Settings::exhaustionDelaySec = std::clamp(ParseFloat(val, Settings::exhaustionDelaySec), 0.0f, 15.0f); return; }
        if (key == "bEnableStaminaBlocking") { Settings::enableStaminaBlocking = ParseBool(val); return; }
        if (key == "bEnableNPCStaminaBlocking") { Settings::bEnableNPCStaminaBlocking = ParseBool(val); return; }
        if (key == "fNPCStaminaBlockCostMult") { Settings::fNPCStaminaBlockCostMult = ParseFloat(val, Settings::fNPCStaminaBlockCostMult); return; }
        if (key == "bEnableNPCBlockChipDamage") { Settings::bEnableNPCBlockChipDamage = ParseBool(val); return; }
        if (key == "fNPCBlockChipDamagePct") { Settings::fNPCBlockChipDamagePct = ParseFloat(val, Settings::fNPCBlockChipDamagePct); return; }
        if (key == "bEnableNPCGuardBreak") { Settings::bEnableNPCGuardBreak = ParseBool(val); return; }
        if (key == "fNPCGuardBreakStaggerMagnitude") { Settings::fNPCGuardBreakStaggerMagnitude = ParseFloat(val, Settings::fNPCGuardBreakStaggerMagnitude); return; }
        if (key == "fNPCGuardBreakCooldown") { Settings::fNPCGuardBreakCooldown = ParseFloat(val, Settings::fNPCGuardBreakCooldown); return; }
        if (key == "bEnableStaminaChipDamage") { Settings::enableStaminaChipDamage = ParseBool(val); return; }
        if (key == "fStaminaBlockChipDamagePct") { Settings::fStaminaBlockChipDamagePct = ParseFloat(val, Settings::fStaminaBlockChipDamagePct); return; }
        if (key == "bEnableChipDamageOnPerfectBlock") { Settings::enableChipDamageOnPerfectBlock = ParseBool(val); return; }
        if (key == "fPerfectBlockChipDamagePct") { Settings::fPerfectBlockChipDamagePct = ParseFloat(val, Settings::fPerfectBlockChipDamagePct); return; }
        if (key == "bEnableArrowDeflection") { Settings::enableArrowDeflection = ParseBool(val); return; }
        if (key == "bEnableMagicBlocking") { Settings::enableMagicBlocking = ParseBool(val); return; }
        if (key == "bEnableAttackCancellation") { Settings::enableAttackCancellation = ParseBool(val); return; }
        if (key == "bAllowBlockInMidAir") { Settings::allowBlockInMidAir = ParseBool(val); return; }
        if (key == "bAllowBlockWhileSwimming") { Settings::allowBlockWhileSwimming = ParseBool(val); return; }
        if (key == "bEnableBlockCommitment") { Settings::bEnableBlockCommitment = ParseBool(val); return; }
        if (key == "fBlockCommitmentSec") { Settings::fBlockCommitmentSec = std::clamp(ParseFloat(val, Settings::fBlockCommitmentSec), 0.05f, 2.0f); return; }
        if (key == "bDisableBlockRecoil") { Settings::bDisableBlockRecoil = ParseBool(val); return; }
        if (key == "bEnableBlockSkillScaling") { Settings::bEnableBlockSkillScaling = ParseBool(val); return; }
        if (key == "bEnableFeedbackCues") { Settings::enableFeedbackCues = ParseBool(val); return; }
        if (key == "bEnablePerfectBlockSlowTime") { Settings::enablePerfectBlockSlowTime = ParseBool(val); return; }
        if (key == "fPerfectBlockSlowTimeSec") { Settings::fPerfectBlockSlowTimeSec = ParseFloat(val, Settings::fPerfectBlockSlowTimeSec); return; }

        if (key == "bEnableDodge") { Settings::enableDodge = ParseBool(val); return; }
        if (key == "uDodgeKey") { try { Settings::dodgeKey = static_cast<std::uint32_t>(std::stoul(val)); } catch (...) {} return; }
        if (key == "bSeparateSheathedDodge") { Settings::bSeparateSheathedDodge = ParseBool(val); return; }
        if (key == "fDodgeIFrameDuration") { Settings::dodgeIFrameDuration = ParseFloat(val, Settings::dodgeIFrameDuration); return; }
        if (key == "fDodgeStaminaCost") { Settings::dodgeStaminaCost = ParseFloat(val, Settings::dodgeStaminaCost); return; }
        if (key == "bDodgeCostMaxStaminaPct") { Settings::bDodgeCostMaxStaminaPct = ParseBool(val); return; }
        if (key == "fDodgeMaxStaminaPct") { Settings::fDodgeMaxStaminaPct = ParseFloat(val, Settings::fDodgeMaxStaminaPct); return; }
        if (key == "bDodgeArmorWeightCost") { Settings::bDodgeArmorWeightCost = ParseBool(val); return; }
        if (key == "fDodgeArmorWeightMult") { Settings::fDodgeArmorWeightMult = ParseFloat(val, Settings::fDodgeArmorWeightMult); return; }
        if (key == "fDodgeCooldown") { Settings::dodgeCooldown = ParseFloat(val, Settings::dodgeCooldown); return; }
        if (key == "fDodgeImpulseSpeed") { Settings::dodgeImpulseSpeed = ParseFloat(val, Settings::dodgeImpulseSpeed); return; }
        if (key == "fDodgeDuration") { Settings::dodgeDuration = ParseFloat(val, Settings::dodgeDuration); return; }
        if (key == "iDodgeAnimStyle") {
            try {
                int style = std::stoi(val);
                Settings::dodgeAnimStyle = (std::max)(0, style);
            } catch (...) {}
            return;
        }
        if (key == "sDodgePackId") { Settings::dodgePackId = val; return; }
        if (key == "fSheathedDodgeIFrameDuration") { Settings::sheathedDodgeIFrameDuration = ParseFloat(val, Settings::sheathedDodgeIFrameDuration); return; }
        if (key == "fSheathedDodgeStaminaCost") { Settings::sheathedDodgeStaminaCost = ParseFloat(val, Settings::sheathedDodgeStaminaCost); return; }
        if (key == "bSheathedDodgeCostMaxStaminaPct") { Settings::bSheathedDodgeCostMaxStaminaPct = ParseBool(val); return; }
        if (key == "fSheathedDodgeMaxStaminaPct") { Settings::fSheathedDodgeMaxStaminaPct = ParseFloat(val, Settings::fSheathedDodgeMaxStaminaPct); return; }
        if (key == "bSheathedDodgeArmorWeightCost") { Settings::bSheathedDodgeArmorWeightCost = ParseBool(val); return; }
        if (key == "fSheathedDodgeArmorWeightMult") { Settings::fSheathedDodgeArmorWeightMult = ParseFloat(val, Settings::fSheathedDodgeArmorWeightMult); return; }
        if (key == "fSheathedDodgeCooldown") { Settings::sheathedDodgeCooldown = ParseFloat(val, Settings::sheathedDodgeCooldown); return; }
        if (key == "fSheathedDodgeImpulseSpeed") { Settings::sheathedDodgeImpulseSpeed = ParseFloat(val, Settings::sheathedDodgeImpulseSpeed); return; }
        if (key == "fSheathedDodgeDuration") { Settings::sheathedDodgeDuration = ParseFloat(val, Settings::sheathedDodgeDuration); return; }
        if (key == "iSheathedDodgeAnimStyle") {
            try {
                int style = std::stoi(val);
                Settings::sheathedDodgeAnimStyle = (std::max)(0, style);
            } catch (...) {}
            return;
        }
        if (key == "sSheathedDodgePackId") { Settings::sheathedDodgePackId = val; return; }
        if (key == "bAllowDodgeInMidAir") { Settings::allowDodgeInMidAir = ParseBool(val); return; }
        if (key == "bAllowDodgeWhileSwimming") { Settings::allowDodgeWhileSwimming = ParseBool(val); return; }
        if (key == "bEnablePerfectDodge") { Settings::enablePerfectDodge = ParseBool(val); return; }
        if (key == "fPerfectDodgeWindowMs") { Settings::perfectDodgeWindowMs = std::clamp(ParseFloat(val, 150.0f), 50.0f, 600.0f); return; }
        if (key == "fDodgeSlowTimeSpeed") { Settings::dodgeSlowTimeSpeed = ParseFloat(val, Settings::dodgeSlowTimeSpeed); return; }
        if (key == "fDodgeSlowTimeDuration") { Settings::dodgeSlowTimeDuration = ParseFloat(val, Settings::dodgeSlowTimeDuration); return; }
        if (key == "bEnableDodgeCollisionCheck") { Settings::enableDodgeCollisionCheck = ParseBool(val); return; }
        if (key == "bEnableDodgeBackcheck") { Settings::enableDodgeBackcheck = ParseBool(val); return; }
        if (key == "fDodgeWallBuffer") { Settings::dodgeWallBuffer = ParseFloat(val, Settings::dodgeWallBuffer); return; }
        if (key == "fDodgeRayHeightOffset") { Settings::dodgeRayHeightOffset = ParseFloat(val, Settings::dodgeRayHeightOffset); return; }
        if (key == "fDodgeHitFractionThreshold") { Settings::dodgeHitFractionThreshold = ParseFloat(val, Settings::dodgeHitFractionThreshold); return; }
        if (key == "fDodgeMaxStepElevation") { Settings::dodgeMaxStepElevation = ParseFloat(val, Settings::dodgeMaxStepElevation); return; }
        if (key == "bEnableDodgeGravity") { Settings::enableDodgeGravity = ParseBool(val); return; }
        if (key == "fDodgeGravityMult") { Settings::dodgeGravityMult = ParseFloat(val, Settings::dodgeGravityMult); return; }

        if (key == "bEnableDedicatedPowerAttack") { Settings::enableDedicatedPowerAttack = ParseBool(val); return; }
        if (key == "uPowerAttackKey") { try { Settings::powerAttackKey = static_cast<std::uint32_t>(std::stoul(val)); } catch (...) {} return; }
        if (key == "uDualWieldPowerAttackKey") { try { Settings::dualWieldPowerAttackKey = static_cast<std::uint32_t>(std::stoul(val)); } catch (...) {} return; }
        if (key == "bDisableVanillaPowerAttack") { Settings::disableVanillaPowerAttack = ParseBool(val); return; }
        if (key == "bEnableDirectionalPowerAttack") { Settings::enableDirectionalPowerAttack = ParseBool(val); return; }
    }

    static void ApplyWardAndParrySetting(const std::string& key, const std::string& val)
    {
        if (key == "bEnableWardOnBlock") { Settings::enableWardOnBlock = ParseBool(val); return; }
        if (key == "bToggleMode") { Settings::g_toggleMode = ParseBool(val); return; }
        if (key == "bAutoCastOnBlock") { Settings::g_autoCastOnBlock = ParseBool(val); return; }
        if (key == "fWardDrainCostMult") { Settings::wardDrainCostMult = ParseFloat(val, Settings::wardDrainCostMult); return; }
        if (key == "fMinMagickaDrain") { Settings::minMagickaDrain = ParseFloat(val, Settings::minMagickaDrain); return; }
        if (key == "fWardResistInfluencePct") { Settings::wardResistInfluencePct = ParseFloat(val, Settings::wardResistInfluencePct); return; }
        if (key == "fWardAbsorbRatioV2") { Settings::wardAbsorbRatio = ParseFloat(val, Settings::wardAbsorbRatio); return; }
        if (key == "fWardSkillMaxReduction") { Settings::wardSkillMaxReduction = ParseFloat(val, Settings::wardSkillMaxReduction); return; }
        if (key == "fWardBreakCooldown") { Settings::wardBreakCooldown = ParseFloat(val, Settings::wardBreakCooldown); return; }
        if (key == "bEnableMagickaRegenModule") { Settings::enableMagickaRegenModule = ParseBool(val); return; }
        if (key == "fMagickaRegenInCombatMult") { Settings::fMagickaRegenInCombatMult = ParseFloat(val, Settings::fMagickaRegenInCombatMult); return; }
        if (key == "fMagickaRegenOutCombatMult") { Settings::fMagickaRegenOutCombatMult = ParseFloat(val, Settings::fMagickaRegenOutCombatMult); return; }
        if (key == "uWardMainKey") {
            try { Settings::g_mainKey = static_cast<std::uint32_t>(std::stoul(val)); } catch (...) {}
            return;
        }
        if (key == "uWardSystemToggleKey") {
            try { Settings::wardSystemToggleKey = static_cast<std::uint32_t>(std::stoul(val)); } catch (...) {}
            return;
        }
        if (key == "uAlternateBlockKey") {
            try { Settings::alternateBlockKey = static_cast<std::uint32_t>(std::stoul(val)); } catch (...) {}
            return;
        }

        if (key == "bEnableBlockExperience") { Settings::enableBlockExperience = ParseBool(val); return; }
        if (key == "fBlockExperienceMult") { Settings::blockExperienceMult = ParseFloat(val, Settings::blockExperienceMult); return; }
        if (key == "bEnableBashParry") { Settings::enableBashParry = ParseBool(val); return; }
        if (key == "bDisableNormalBashStagger") { Settings::disableNormalBashStagger = ParseBool(val); return; }
        if (key == "fParryWindowStart") { Settings::fParryWindow_Start = ParseFloat(val, Settings::fParryWindow_Start); return; }
        if (key == "fParryWindowEnd") { Settings::fParryWindow_End = ParseFloat(val, Settings::fParryWindow_End); return; }
        if (key == "fParryCooldownSec") { Settings::fParryCooldownSec = ParseFloat(val, Settings::fParryCooldownSec); return; }
        if (key == "fParryStaggerMagnitude") { Settings::parryStaggerMagnitude = ParseFloat(val, Settings::parryStaggerMagnitude); return; }
    }

    static void ApplyMovementAndStaminaSetting(const std::string& key, const std::string& val)
    {
        if (key == "bEnableMovementModule") { Settings::enableMovementModule = ParseBool(val); return; }
        if (key == "fWalkSpeedMult") { Settings::fWalkSpeedMult = ParseFloat(val, Settings::fWalkSpeedMult); return; }
        if (key == "fCrouchSpeedMult") { Settings::fCrouchSpeedMult = ParseFloat(val, Settings::fCrouchSpeedMult); return; }
        if (key == "fRunSpeedMult") { Settings::fRunSpeedMult = ParseFloat(val, Settings::fRunSpeedMult); return; }
        if (key == "fSprintSpeedMult") { Settings::fSprintSpeedMult = ParseFloat(val, Settings::fSprintSpeedMult); return; }
        if (key == "bEnableNPCMovementSpeed") { Settings::bEnableNPCMovementSpeed = ParseBool(val); return; }
        if (key == "bMoveSpeedWeaponsDrawnOnly") { Settings::bMoveSpeedWeaponsDrawnOnly = ParseBool(val); return; }
        if (key == "fMoveSpeedOneHandedMult") { Settings::fMoveSpeedOneHandedMult = ParseFloat(val, Settings::fMoveSpeedOneHandedMult); return; }
        if (key == "fMoveSpeedTwoHandedMult") { Settings::fMoveSpeedTwoHandedMult = ParseFloat(val, Settings::fMoveSpeedTwoHandedMult); return; }
        if (key == "fMoveSpeedMagickaMult") { Settings::fMoveSpeedMagickaMult = ParseFloat(val, Settings::fMoveSpeedMagickaMult); return; }
        if (key == "fMoveSpeedBowMult") { Settings::fMoveSpeedBowMult = ParseFloat(val, Settings::fMoveSpeedBowMult); return; }
        
        if (key == "bEnableStaminaModule") { Settings::enableStaminaModule = ParseBool(val); return; }
        if (key == "bUseAttackStaminaSystem") { Settings::bUseAttackStaminaSystem = ParseBool(val); return; }
        if (key == "bConsumeStaminaOutCombat") { Settings::bConsumeStaminaOutCombat = ParseBool(val); return; }
        if (key == "bEnableNPCAttackStamina") { Settings::bEnableNPCAttackStamina = ParseBool(val); return; }
        if (key == "fStaminaCostMultiplier") { Settings::staminaCostMultiplier = ParseFloat(val, Settings::staminaCostMultiplier); return; }
        if (key == "fPerfectBlockWindowMs") { Settings::perfectBlockWindowMs = ParseFloat(val, Settings::perfectBlockWindowMs); return; }
        if (key == "fPerfectBlockAbsorptionPct") { Settings::perfectBlockAbsorptionPct = ParseFloat(val, Settings::perfectBlockAbsorptionPct); return; }
        if (key == "fBlockSkillReductionPerLevelPct") { Settings::blockSkillReductionPerLevelPct = ParseFloat(val, Settings::blockSkillReductionPerLevelPct); return; }

        if (key == "fPowerAttackStaminaCostMult") { Settings::fPowerAttackStaminaCostMult = ParseFloat(val, Settings::fPowerAttackStaminaCostMult); return; }
        if (key == "fPowerAttackStaminaCostPerMass") { Settings::fPowerAttackStaminaCostPerMass = ParseFloat(val, Settings::fPowerAttackStaminaCostPerMass); return; }
        if (key == "uLightAttackStaminaMode") {
            Settings::uLightAttackStaminaMode = std::clamp(ParseInt(val, Settings::uLightAttackStaminaMode), 0, 2);
            Settings::bStaminaCostByWeaponType = (Settings::uLightAttackStaminaMode != 2);
            return;
        }
        if (key == "fAttackStaminaCostPerMass") { Settings::fAttackStaminaCostPerMass = ParseFloat(val, Settings::fAttackStaminaCostPerMass); return; }
        if (key == "bLightAttackMaxStaminaPct") { Settings::bLightAttackMaxStaminaPct = ParseBool(val); return; }
        if (key == "fLightAttackMaxStaminaPct") {
            Settings::fLightAttackMaxStaminaPct = ParseFloat(val, Settings::fLightAttackMaxStaminaPct);
            if (Settings::fLightAttackMaxStaminaPct < 0.05f) {
                Settings::fLightAttackMaxStaminaPct = 0.0f;
            }
            Settings::bLightAttackMaxStaminaPct = (Settings::fLightAttackMaxStaminaPct > 0.0f);
            return;
        }
        if (key == "bPowerAttackMaxStaminaPct") { Settings::bPowerAttackMaxStaminaPct = ParseBool(val); return; }
        if (key == "fPowerAttackMaxStaminaPct") { Settings::fPowerAttackMaxStaminaPct = ParseFloat(val, Settings::fPowerAttackMaxStaminaPct); return; }
        if (key == "fBashStaminaCostMult") { Settings::fBashStaminaCostMult = ParseFloat(val, Settings::fBashStaminaCostMult); return; }
        if (key == "fPowerBashStaminaCostMult") { Settings::fPowerBashStaminaCostMult = ParseFloat(val, Settings::fPowerBashStaminaCostMult); return; }
        if (key == "fStaminaRegenDelay") { Settings::fStaminaRegenDelay = ParseFloat(val, Settings::fStaminaRegenDelay); return; }
        if (key == "fNPCStaminaRegenDelay") { Settings::fNPCStaminaRegenDelay = ParseFloat(val, Settings::fNPCStaminaRegenDelay); return; }
        if (key == "fPlayerStaminaRegenMult") { Settings::fPlayerStaminaRegenMult = ParseFloat(val, Settings::fPlayerStaminaRegenMult); return; }
        if (key == "fNPCStaminaRegenMult") { Settings::fNPCStaminaRegenMult = ParseFloat(val, Settings::fNPCStaminaRegenMult); return; }

        if (key == "fWerewolfLightAttackStaminaCost") { Settings::fWerewolfLightAttackStaminaCost = ParseFloat(val, Settings::fWerewolfLightAttackStaminaCost); return; }
        if (key == "fWerewolfPowerAttackStaminaCost") { Settings::fWerewolfPowerAttackStaminaCost = ParseFloat(val, Settings::fWerewolfPowerAttackStaminaCost); return; }
        if (key == "fVampireLightAttackStaminaCost") { Settings::fVampireLightAttackStaminaCost = ParseFloat(val, Settings::fVampireLightAttackStaminaCost); return; }
        if (key == "fVampirePowerAttackStaminaCost") { Settings::fVampirePowerAttackStaminaCost = ParseFloat(val, Settings::fVampirePowerAttackStaminaCost); return; }

        if (key == "bStaminaCostByWeaponType") { Settings::bStaminaCostByWeaponType = ParseBool(val); return; }
        if (key == "fStamCostDagger") { Settings::fStamCostDagger = ParseFloat(val, Settings::fStamCostDagger); return; }
        if (key == "fStamCostSword") { Settings::fStamCostSword = ParseFloat(val, Settings::fStamCostSword); return; }
        if (key == "fStamCostWarAxe") { Settings::fStamCostWarAxe = ParseFloat(val, Settings::fStamCostWarAxe); return; }
        if (key == "fStamCostMace") { Settings::fStamCostMace = ParseFloat(val, Settings::fStamCostMace); return; }
        if (key == "fStamCostGreatsword") { Settings::fStamCostGreatsword = ParseFloat(val, Settings::fStamCostGreatsword); return; }
        if (key == "fStamCostBattleaxe") { Settings::fStamCostBattleaxe = ParseFloat(val, Settings::fStamCostBattleaxe); return; }
        if (key == "fStamCostWarhammer") { Settings::fStamCostWarhammer = ParseFloat(val, Settings::fStamCostWarhammer); return; }
        if (key == "fStamCostBow") { Settings::fStamCostBow = ParseFloat(val, Settings::fStamCostBow); return; }
        if (key == "fStamCostCrossbow") { Settings::fStamCostCrossbow = ParseFloat(val, Settings::fStamCostCrossbow); return; }
        if (key == "fStamCostHandToHand") { Settings::fStamCostHandToHand = ParseFloat(val, Settings::fStamCostHandToHand); return; }
        if (key == "fStamCostSpear") { Settings::fStamCostSpear = ParseFloat(val, Settings::fStamCostSpear); return; }
        if (key == "fStamCostHalberd") { Settings::fStamCostHalberd = ParseFloat(val, Settings::fStamCostHalberd); return; }
        if (key == "fStamCostGlaive") { Settings::fStamCostGlaive = ParseFloat(val, Settings::fStamCostGlaive); return; }
        if (key == "fStamCostRapier") { Settings::fStamCostRapier = ParseFloat(val, Settings::fStamCostRapier); return; }
        if (key == "fStamCostPike") { Settings::fStamCostPike = ParseFloat(val, Settings::fStamCostPike); return; }
        if (key == "fStamCostQuarterstaff") { Settings::fStamCostQuarterstaff = ParseFloat(val, Settings::fStamCostQuarterstaff); return; }
        if (key == "fStamCostClaw") { Settings::fStamCostClaw = ParseFloat(val, Settings::fStamCostClaw); return; }
        if (key == "fStamCostWhip") { Settings::fStamCostWhip = ParseFloat(val, Settings::fStamCostWhip); return; }
        if (key == "fStamCostKatana") { Settings::fStamCostKatana = ParseFloat(val, Settings::fStamCostKatana); return; }
        if (key == "fStamCostOneHandedGeneric") { Settings::fStamCostOneHandedGeneric = ParseFloat(val, Settings::fStamCostOneHandedGeneric); return; }
        if (key == "fStamCostTwoHandedGeneric") { Settings::fStamCostTwoHandedGeneric = ParseFloat(val, Settings::fStamCostTwoHandedGeneric); return; }
    }

    void Load()
    {
        std::ifstream file(configPath);
        if (!file.is_open()) {
            Save();
            return;
        }

        std::string line;
        while (std::getline(file, line)) {
            auto commentPos = line.find(';');
            if (commentPos != std::string::npos) line = line.substr(0, commentPos);
            commentPos = line.find('#');
            if (commentPos != std::string::npos) line = line.substr(0, commentPos);

            auto delimPos = line.find('=');
            if (delimPos == std::string::npos) continue;

            std::string key = Trim(line.substr(0, delimPos));
            std::string val = Trim(line.substr(delimPos + 1));

            ApplyGeneralAndDodgeSetting(key, val);
            ApplyWardAndParrySetting(key, val);
            ApplyMovementAndStaminaSetting(key, val);
        }

        if (Settings::dodgeDuration < 0.05f) {
            Settings::dodgeDuration = 0.05f;
        }
        if (Settings::sheathedDodgeDuration < 0.05f) {
            Settings::sheathedDodgeDuration = 0.05f;
        }
    }

    void Save()
    {
        std::filesystem::create_directories("Data/SKSE/Plugins");
        std::ofstream file(configPath);
        if (!file.is_open()) return;

        file << "[General]\n";
        file << "bEnableMod=" << (Settings::enableMod ? "true" : "false") << "\n";
        file << "bEnableLogging=" << (Settings::enableLogging ? "true" : "false") << "\n";
        file << "bIgnoreGamepadKeybinds=" << (Settings::bIgnoreGamepadKeybinds ? "true" : "false") << "\n";
        file << "bEnableBlockModule=" << (Settings::enableBlockModule ? "true" : "false") << "\n";
        file << "bEnablePowerAttackModule=" << (Settings::enablePowerAttackModule ? "true" : "false") << "\n";
        file << "bEnableWardModule=" << (Settings::enableWardModule ? "true" : "false") << "\n";
        file << "bEnableParryModule=" << (Settings::enableParryModule ? "true" : "false") << "\n";
        file << "bEnableStaminaBlocking=" << (Settings::enableStaminaBlocking ? "true" : "false") << "\n";
        file << "bEnableNPCStaminaBlocking=" << (Settings::bEnableNPCStaminaBlocking ? "true" : "false") << "\n";
        file << "fNPCStaminaBlockCostMult=" << Settings::fNPCStaminaBlockCostMult << "\n";
        file << "bEnableNPCBlockChipDamage=" << (Settings::bEnableNPCBlockChipDamage ? "true" : "false") << "\n";
        file << "fNPCBlockChipDamagePct=" << Settings::fNPCBlockChipDamagePct << "\n";
        file << "bEnableNPCGuardBreak=" << (Settings::bEnableNPCGuardBreak ? "true" : "false") << "\n";
        file << "fNPCGuardBreakStaggerMagnitude=" << Settings::fNPCGuardBreakStaggerMagnitude << "\n";
        file << "fNPCGuardBreakCooldown=" << Settings::fNPCGuardBreakCooldown << "\n";
        file << "bEnableStaminaChipDamage=" << (Settings::enableStaminaChipDamage ? "true" : "false") << "\n";
        file << "fStaminaBlockChipDamagePct=" << Settings::fStaminaBlockChipDamagePct << "\n";
        file << "bEnableChipDamageOnPerfectBlock=" << (Settings::enableChipDamageOnPerfectBlock ? "true" : "false") << "\n";
        file << "fPerfectBlockChipDamagePct=" << Settings::fPerfectBlockChipDamagePct << "\n";
        file << "bEnableArrowDeflection=" << (Settings::enableArrowDeflection ? "true" : "false") << "\n";
        file << "bEnableMagicBlocking=" << (Settings::enableMagicBlocking ? "true" : "false") << "\n";
        file << "bEnableAttackCancellation=" << (Settings::enableAttackCancellation ? "true" : "false") << "\n";
        file << "bAllowBlockInMidAir=" << (Settings::allowBlockInMidAir ? "true" : "false") << "\n";
        file << "bAllowBlockWhileSwimming=" << (Settings::allowBlockWhileSwimming ? "true" : "false") << "\n";
        file << "bEnableBlockCommitment=" << (Settings::bEnableBlockCommitment ? "true" : "false") << "\n";
        file << "fBlockCommitmentSec=" << Settings::fBlockCommitmentSec << "\n";
        file << "bDisableBlockRecoil=" << (Settings::bDisableBlockRecoil ? "true" : "false") << "\n";
        file << "bEnableBlockSkillScaling=" << (Settings::bEnableBlockSkillScaling ? "true" : "false") << "\n";
        file << "bEnableFeedbackCues=" << (Settings::enableFeedbackCues ? "true" : "false") << "\n";
        file << "bEnablePerfectBlockSlowTime=" << (Settings::enablePerfectBlockSlowTime ? "true" : "false") << "\n";
        file << "fPerfectBlockSlowTimeSec=" << Settings::fPerfectBlockSlowTimeSec << "\n\n";

        file << "[Dodge]\n";
        file << "bEnableDodge=" << (Settings::enableDodge ? "true" : "false") << "\n";
        file << "uDodgeKey=" << Settings::dodgeKey << "\n";
        file << "bSeparateSheathedDodge=" << (Settings::bSeparateSheathedDodge ? "true" : "false") << "\n";
        file << "fDodgeIFrameDuration=" << Settings::dodgeIFrameDuration << "\n";
        file << "fDodgeStaminaCost=" << Settings::dodgeStaminaCost << "\n";
        file << "bDodgeCostMaxStaminaPct=" << (Settings::bDodgeCostMaxStaminaPct ? "true" : "false") << "\n";
        file << "fDodgeMaxStaminaPct=" << Settings::fDodgeMaxStaminaPct << "\n";
        file << "bDodgeArmorWeightCost=" << (Settings::bDodgeArmorWeightCost ? "true" : "false") << "\n";
        file << "fDodgeArmorWeightMult=" << Settings::fDodgeArmorWeightMult << "\n";
        file << "fDodgeCooldown=" << Settings::dodgeCooldown << "\n";
        file << "fDodgeImpulseSpeed=" << Settings::dodgeImpulseSpeed << "\n";
        file << "fDodgeDuration=" << Settings::dodgeDuration << "\n";
        file << "iDodgeAnimStyle=" << Settings::dodgeAnimStyle << "\n";
        file << "sDodgePackId=" << Settings::dodgePackId << "\n";
        file << "fSheathedDodgeIFrameDuration=" << Settings::sheathedDodgeIFrameDuration << "\n";
        file << "fSheathedDodgeStaminaCost=" << Settings::sheathedDodgeStaminaCost << "\n";
        file << "bSheathedDodgeCostMaxStaminaPct=" << (Settings::bSheathedDodgeCostMaxStaminaPct ? "true" : "false") << "\n";
        file << "fSheathedDodgeMaxStaminaPct=" << Settings::fSheathedDodgeMaxStaminaPct << "\n";
        file << "bSheathedDodgeArmorWeightCost=" << (Settings::bSheathedDodgeArmorWeightCost ? "true" : "false") << "\n";
        file << "fSheathedDodgeArmorWeightMult=" << Settings::fSheathedDodgeArmorWeightMult << "\n";
        file << "fSheathedDodgeCooldown=" << Settings::sheathedDodgeCooldown << "\n";
        file << "fSheathedDodgeImpulseSpeed=" << Settings::sheathedDodgeImpulseSpeed << "\n";
        file << "fSheathedDodgeDuration=" << Settings::sheathedDodgeDuration << "\n";
        file << "iSheathedDodgeAnimStyle=" << Settings::sheathedDodgeAnimStyle << "\n";
        file << "sSheathedDodgePackId=" << Settings::sheathedDodgePackId << "\n";
        file << "bAllowDodgeInMidAir=" << (Settings::allowDodgeInMidAir ? "true" : "false") << "\n";
        file << "bAllowDodgeWhileSwimming=" << (Settings::allowDodgeWhileSwimming ? "true" : "false") << "\n";
        file << "bEnablePerfectDodge=" << (Settings::enablePerfectDodge ? "true" : "false") << "\n";
        file << "fPerfectDodgeWindowMs=" << Settings::perfectDodgeWindowMs << "\n";
        file << "fDodgeSlowTimeSpeed=" << Settings::dodgeSlowTimeSpeed << "\n";
        file << "fDodgeSlowTimeDuration=" << Settings::dodgeSlowTimeDuration << "\n";
        file << "bEnableDodgeCollisionCheck=" << (Settings::enableDodgeCollisionCheck ? "true" : "false") << "\n";
        file << "bEnableDodgeBackcheck=" << (Settings::enableDodgeBackcheck ? "true" : "false") << "\n";
        file << "fDodgeWallBuffer=" << Settings::dodgeWallBuffer << "\n";
        file << "fDodgeRayHeightOffset=" << Settings::dodgeRayHeightOffset << "\n";
        file << "fDodgeHitFractionThreshold=" << Settings::dodgeHitFractionThreshold << "\n";
        file << "fDodgeMaxStepElevation=" << Settings::dodgeMaxStepElevation << "\n";
        file << "bEnableDodgeGravity=" << (Settings::enableDodgeGravity ? "true" : "false") << "\n";
        file << "fDodgeGravityMult=" << Settings::dodgeGravityMult << "\n\n";

        file << "[PowerAttack]\n";
        file << "bEnableDedicatedPowerAttack=" << (Settings::enableDedicatedPowerAttack ? "true" : "false") << "\n";
        file << "uPowerAttackKey=" << Settings::powerAttackKey << "\n";
        file << "uDualWieldPowerAttackKey=" << Settings::dualWieldPowerAttackKey << "\n";
        file << "bDisableVanillaPowerAttack=" << (Settings::disableVanillaPowerAttack ? "true" : "false") << "\n";
        file << "bEnableDirectionalPowerAttack=" << (Settings::enableDirectionalPowerAttack ? "true" : "false") << "\n\n";

        file << "[Ward]\n";
        file << "bEnableWardOnBlock=" << (Settings::enableWardOnBlock ? "true" : "false") << "\n";
        file << "bToggleMode=" << (Settings::g_toggleMode ? "true" : "false") << "\n";
        file << "bAutoCastOnBlock=" << (Settings::g_autoCastOnBlock ? "true" : "false") << "\n";
        file << "fWardDrainCostMult=" << Settings::wardDrainCostMult << "\n";
        file << "fMinMagickaDrain=" << Settings::minMagickaDrain << "\n";
        file << "fWardResistInfluencePct=" << Settings::wardResistInfluencePct << "\n";
        file << "fWardAbsorbRatioV2=" << Settings::wardAbsorbRatio << "\n";
        file << "fWardSkillMaxReduction=" << Settings::wardSkillMaxReduction << "\n";
        file << "fWardBreakCooldown=" << Settings::wardBreakCooldown << "\n";
        file << "bEnableMagickaRegenModule=" << (Settings::enableMagickaRegenModule ? "true" : "false") << "\n";
        file << "fMagickaRegenInCombatMult=" << Settings::fMagickaRegenInCombatMult << "\n";
        file << "fMagickaRegenOutCombatMult=" << Settings::fMagickaRegenOutCombatMult << "\n\n";

        file << "[Movement]\n";
        file << "bEnableMovementModule=" << (Settings::enableMovementModule ? "true" : "false") << "\n";
        file << "fWalkSpeedMult=" << Settings::fWalkSpeedMult << "\n";
        file << "fCrouchSpeedMult=" << Settings::fCrouchSpeedMult << "\n";
        file << "fRunSpeedMult=" << Settings::fRunSpeedMult << "\n";
        file << "fSprintSpeedMult=" << Settings::fSprintSpeedMult << "\n";
        file << "bEnableNPCMovementSpeed=" << (Settings::bEnableNPCMovementSpeed ? "true" : "false") << "\n";
        file << "bMoveSpeedWeaponsDrawnOnly=" << (Settings::bMoveSpeedWeaponsDrawnOnly ? "true" : "false") << "\n";
        file << "fMoveSpeedOneHandedMult=" << Settings::fMoveSpeedOneHandedMult << "\n";
        file << "fMoveSpeedTwoHandedMult=" << Settings::fMoveSpeedTwoHandedMult << "\n";
        file << "fMoveSpeedMagickaMult=" << Settings::fMoveSpeedMagickaMult << "\n";
        file << "fMoveSpeedBowMult=" << Settings::fMoveSpeedBowMult << "\n\n";

        file << "[Controls]\n";
        file << "uWardSystemToggleKey=" << Settings::wardSystemToggleKey << "\n";
        file << "uWardMainKey=" << Settings::g_mainKey << "\n";
        file << "uAlternateBlockKey=" << Settings::alternateBlockKey << "\n\n";

        file << "[Balancing]\n";
        file << "bEnableStaminaModule=" << (Settings::enableStaminaModule ? "true" : "false") << "\n";
        file << "bUseAttackStaminaSystem=" << (Settings::bUseAttackStaminaSystem ? "true" : "false") << "\n";
        file << "bConsumeStaminaOutCombat=" << (Settings::bConsumeStaminaOutCombat ? "true" : "false") << "\n";
        file << "bEnableNPCAttackStamina=" << (Settings::bEnableNPCAttackStamina ? "true" : "false") << "\n";
        file << "fStaminaCostMultiplier=" << Settings::staminaCostMultiplier << "\n";
        file << "fPerfectBlockWindowMs=" << Settings::perfectBlockWindowMs << "\n";
        file << "fPerfectBlockAbsorptionPct=" << Settings::perfectBlockAbsorptionPct << "\n";
        file << "fBlockSkillReductionPerLevelPct=" << Settings::blockSkillReductionPerLevelPct << "\n";
        file << "fPowerAttackStaminaCostMult=" << Settings::fPowerAttackStaminaCostMult << "\n";
        file << "fPowerAttackStaminaCostPerMass=" << Settings::fPowerAttackStaminaCostPerMass << "\n";
        file << "uLightAttackStaminaMode=" << Settings::uLightAttackStaminaMode << "\n";
        file << "fAttackStaminaCostPerMass=" << Settings::fAttackStaminaCostPerMass << "\n";
        file << "bLightAttackMaxStaminaPct=" << (Settings::bLightAttackMaxStaminaPct ? "true" : "false") << "\n";
        file << "fLightAttackMaxStaminaPct=" << Settings::fLightAttackMaxStaminaPct << "\n";
        file << "bPowerAttackMaxStaminaPct=" << (Settings::bPowerAttackMaxStaminaPct ? "true" : "false") << "\n";
        file << "fPowerAttackMaxStaminaPct=" << Settings::fPowerAttackMaxStaminaPct << "\n";
        file << "fBashStaminaCostMult=" << Settings::fBashStaminaCostMult << "\n";
        file << "fPowerBashStaminaCostMult=" << Settings::fPowerBashStaminaCostMult << "\n";
        file << "fStaminaRegenDelay=" << Settings::fStaminaRegenDelay << "\n";
        file << "fNPCStaminaRegenDelay=" << Settings::fNPCStaminaRegenDelay << "\n";
        file << "fPlayerStaminaRegenMult=" << Settings::fPlayerStaminaRegenMult << "\n";
        file << "fNPCStaminaRegenMult=" << Settings::fNPCStaminaRegenMult << "\n";
        file << "fWerewolfLightAttackStaminaCost=" << Settings::fWerewolfLightAttackStaminaCost << "\n";
        file << "fWerewolfPowerAttackStaminaCost=" << Settings::fWerewolfPowerAttackStaminaCost << "\n";
        file << "fVampireLightAttackStaminaCost=" << Settings::fVampireLightAttackStaminaCost << "\n";
        file << "fVampirePowerAttackStaminaCost=" << Settings::fVampirePowerAttackStaminaCost << "\n\n";

        file << "[Weight]\n";
        file << "bEnableWeightModule=" << (Settings::enableWeightModule ? "true" : "false") << "\n";
        file << "fCarryWeightPerLevel=" << Settings::carryWeightPerLevel << "\n";
        file << "fWeightMultWeapon=" << Settings::weightMultWeapon << "\n";
        file << "fWeightMultArmor=" << Settings::weightMultArmor << "\n";
        file << "fWeightMultAmmo=" << Settings::weightMultAmmo << "\n";
        file << "fWeightMultAlchemy=" << Settings::weightMultAlchemy << "\n";
        file << "fWeightMultIngredient=" << Settings::weightMultIngredient << "\n";
        file << "fWeightMultBook=" << Settings::weightMultBook << "\n";
        file << "fWeightMultScroll=" << Settings::weightMultScroll << "\n";
        file << "fWeightMultSoulGem=" << Settings::weightMultSoulGem << "\n";
        file << "fWeightMultMisc=" << Settings::weightMultMisc << "\n";
        file << "fWeightMultKey=" << Settings::weightMultKey << "\n";
        file << "fWeightMultLight=" << Settings::weightMultLight << "\n";
        file << "fWeightMultApparatus=" << Settings::weightMultApparatus << "\n\n";

        file << "[StaminaWeaponType]\n";
        file << "bStaminaCostByWeaponType=" << (Settings::bStaminaCostByWeaponType ? "true" : "false") << "\n";
        file << "fStamCostDagger=" << Settings::fStamCostDagger << "\n";
        file << "fStamCostSword=" << Settings::fStamCostSword << "\n";
        file << "fStamCostWarAxe=" << Settings::fStamCostWarAxe << "\n";
        file << "fStamCostMace=" << Settings::fStamCostMace << "\n";
        file << "fStamCostGreatsword=" << Settings::fStamCostGreatsword << "\n";
        file << "fStamCostBattleaxe=" << Settings::fStamCostBattleaxe << "\n";
        file << "fStamCostWarhammer=" << Settings::fStamCostWarhammer << "\n";
        file << "fStamCostBow=" << Settings::fStamCostBow << "\n";
        file << "fStamCostCrossbow=" << Settings::fStamCostCrossbow << "\n";
        file << "fStamCostHandToHand=" << Settings::fStamCostHandToHand << "\n";
        file << "fStamCostSpear=" << Settings::fStamCostSpear << "\n";
        file << "fStamCostHalberd=" << Settings::fStamCostHalberd << "\n";
        file << "fStamCostGlaive=" << Settings::fStamCostGlaive << "\n";
        file << "fStamCostRapier=" << Settings::fStamCostRapier << "\n";
        file << "fStamCostPike=" << Settings::fStamCostPike << "\n";
        file << "fStamCostQuarterstaff=" << Settings::fStamCostQuarterstaff << "\n";
        file << "fStamCostClaw=" << Settings::fStamCostClaw << "\n";
        file << "fStamCostWhip=" << Settings::fStamCostWhip << "\n";
        file << "fStamCostKatana=" << Settings::fStamCostKatana << "\n";
        file << "fStamCostOneHandedGeneric=" << Settings::fStamCostOneHandedGeneric << "\n";
        file << "fStamCostTwoHandedGeneric=" << Settings::fStamCostTwoHandedGeneric << "\n\n";

        file << "[Experience]\n";
        file << "bEnableBlockExperience=" << (Settings::enableBlockExperience ? "true" : "false") << "\n";
        file << "fBlockExperienceMult=" << Settings::blockExperienceMult << "\n\n";

        file << "[Parry]\n";
        file << "bEnableBashParry=" << (Settings::enableBashParry ? "true" : "false") << "\n";
        file << "bDisableNormalBashStagger=" << (Settings::disableNormalBashStagger ? "true" : "false") << "\n";
        file << "fParryWindowStart=" << Settings::fParryWindow_Start << "\n";
        file << "fParryWindowEnd=" << Settings::fParryWindow_End << "\n";
        file << "fParryCooldownSec=" << Settings::fParryCooldownSec << "\n";
        file << "fParryStaggerMagnitude=" << Settings::parryStaggerMagnitude << "\n\n";

        file << "[Exhaustion]\n";
        file << "bEnableExhaustion=" << (Settings::enableExhaustion ? "true" : "false") << "\n";
        file << "bEnableExhaustionNPC=" << (Settings::enableExhaustionNPC ? "true" : "false") << "\n";
        file << "fExhaustionPlayerDamageMult=" << Settings::exhaustionPlayerDamageMult << "\n";
        file << "fExhaustionNPCDamageMult=" << Settings::exhaustionNPCDamageMult << "\n";
        file << "fExhaustionDelaySec=" << Settings::exhaustionDelaySec << "\n\n";

        file << "[Sounds]\n";
        file << "bEnableSoundModule=" << (Settings::enableSoundModule ? "true" : "false") << "\n";
        file << "bSoundOverrideExternalMelee=" << (Settings::soundOverrideExternalMelee ? "true" : "false") << "\n";
        file << "bSoundMuteDefaultPerfectThud=" << (Settings::soundMuteDefaultPerfectThud ? "true" : "false") << "\n";
        file << "uSoundArrowNormalId=" << Settings::soundArrowNormalId << "\n";
        file << "fSoundArrowNormalFreq=" << Settings::soundArrowNormalFreq << "\n";
        file << "fSoundArrowNormalVol=" << Settings::soundArrowNormalVol << "\n";
        file << "uSoundArrowPerfectId=" << Settings::soundArrowPerfectId << "\n";
        file << "fSoundArrowPerfectFreq=" << Settings::soundArrowPerfectFreq << "\n";
        file << "fSoundArrowPerfectVol=" << Settings::soundArrowPerfectVol << "\n";
        file << "uSoundMeleeNormalId=" << Settings::soundMeleeNormalId << "\n";
        file << "fSoundMeleeNormalFreq=" << Settings::soundMeleeNormalFreq << "\n";
        file << "fSoundMeleeNormalVol=" << Settings::soundMeleeNormalVol << "\n";
        file << "uSoundShieldNormalId=" << Settings::soundShieldNormalId << "\n";
        file << "fSoundShieldNormalFreq=" << Settings::soundShieldNormalFreq << "\n";
        file << "fSoundShieldNormalVol=" << Settings::soundShieldNormalVol << "\n";
        file << "uSoundMeleePerfectId=" << Settings::soundMeleePerfectId << "\n";
        file << "fSoundMeleePerfectFreq=" << Settings::soundMeleePerfectFreq << "\n";
        file << "fSoundMeleePerfectVol=" << Settings::soundMeleePerfectVol << "\n";
        file << "uSoundMeleeParryId=" << Settings::soundMeleeParryId << "\n";
        file << "fSoundMeleeParryFreq=" << Settings::soundMeleeParryFreq << "\n";
        file << "fSoundMeleeParryVol=" << Settings::soundMeleeParryVol << "\n\n";

        file << "[AnimationBlending]\n";
        file << "bEnableAnimBlending=" << (Settings::enableAnimBlending ? "true" : "false") << "\n";
        file << "bAnimBlendingNPCs=" << (Settings::animBlendingNPCs ? "true" : "false") << "\n";
        file << "fAnimBlendMult=" << Settings::animBlendMult << "\n";
        file << "iAnimBlendingPriority=" << Settings::animBlendingPriority << "\n";
        file << "iBashPriority=" << Settings::bashPriority << "\n";
        file << "iStaminaPriority=" << Settings::staminaPriority << "\n";
        file << "iMeleeBlockPriority=" << Settings::meleeBlockPriority << "\n";
        file << "iSlowMoPriority=" << Settings::slowMoPriority << "\n";
        file << "fBlockAngleDegrees=" << Settings::blockAngleDegrees << "\n";
        file << "bSnapToAttackerOnBlock=" << (Settings::snapToAttackerOnBlock ? "true" : "false") << "\n";
    }

private:
    std::string configPath = "Data/SKSE/Plugins/Mebeblockin.ini";

    static std::string Trim(const std::string& s)
    {
        auto start = s.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return "";
        auto end = s.find_last_not_of(" \t\r\n");
        return s.substr(start, end - start + 1);
    }

    static bool ParseBool(const std::string& s)
    {
        std::string lower = s;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return (lower == "true" || lower == "1");
    }

    static int ParseInt(const std::string& s, int def)
    {
        try { return std::stoi(s); } catch (...) { return def; }
    }

    static float ParseFloat(const std::string& s, float def)
    {
        try { return std::stof(s); } catch (...) { return def; }
    }
};