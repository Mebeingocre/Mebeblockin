#pragma once

#include <RE/Skyrim.h>
#include <cstdint>
#include <mutex>

class DodgeManager
{
public:
	static DodgeManager* GetSingleton()
	{
		static DodgeManager singleton;
		return &singleton;
	}

	bool TryExecuteDodge(RE::PlayerCharacter* a_player);
	void Update(float a_delta);
	void ForceCancelDodge(RE::PlayerCharacter* a_player);
	void ReleaseAllTDMControls();

	bool IsDodgeActive() const noexcept { return _isDodgeActive; }
	bool IsActivelyRolling() const noexcept { return _isDodgeActive && (_activeAnimStyle == 4 || _activeAnimStyle == 7); }
	bool IsInSneakRollOrRecovery() const noexcept { return _isDodgeActive; }
	bool IsInIFrame() const noexcept { return _isDodgeActive && _elapsed < _iFrameEnd; }
	bool TryTriggerPerfectDodge();
	bool IsOnCooldown() const noexcept { return _cooldownRemaining > 0.0f; }

	int  GetActiveAnimStyle() const noexcept { return _activeAnimStyle; }
	int  GetActiveDodgeDir() const noexcept { return static_cast<int>(_activeDir8); }

	bool IsPlayerMidAttackAnim(RE::PlayerCharacter* a_player, std::int64_t a_nowMs = 0) const noexcept;

	bool TryGetPhysicsVelocity(const RE::hkpCharacterContext& a_ctx, float& a_outVx, float& a_outVy, float* a_outGameBlend = nullptr) const;

	static float GetEquippedCoreArmorWeight(RE::PlayerCharacter* a_player);
	static void InstallPhysicsHooks();

private:
	DodgeManager() = default;
	~DodgeManager() = default;
	DodgeManager(const DodgeManager&) = delete;
	DodgeManager& operator=(const DodgeManager&) = delete;

	void EndDodge(RE::PlayerCharacter* a_player, bool a_cancelled = false);
	float ComputeDodgeStaminaCost(RE::PlayerCharacter* a_player, bool a_useSheathed) const;

	bool         _isDodgeActive{ false };
	int          _activeAnimStyle{ 4 };
	std::uint8_t _activeDir8{ 4 };
	float        _worldDirX{ 0.0f };
	float        _worldDirY{ -1.0f };
	float        _lockedYaw{ 0.0f };
	bool         _ownsTDMYawControl{ false };
	RE::NiPoint3 _startPos{};
	float        _elapsed{ 0.0f };
	float        _duration{ 0.40f };
	float        _iFrameEnd{ 0.25f };
	float        _impulseSpeed{ 550.0f };
	float        _cooldownRemaining{ 0.0f };
	float        _blendOutStart{ -1.0f };
	float        _blendOutDur{ 0.12f };
	bool         _ghostActive{ false };
	bool         _perfectDodgeTriggered{ false };
	mutable std::recursive_mutex _stateMutex;
};
