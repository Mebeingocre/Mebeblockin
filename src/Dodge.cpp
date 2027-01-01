#include "pch.h"
#include "Dodge.h"
#include "DodgePoseEngine.h"
#include "Mebeblockin.h"
#include "Shared.h"

#include <RE/B/bhkCharProxyController.h>
#include <RE/B/bhkCharRigidBodyController.h>
#include <RE/H/hkpSimplexSolver.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <shared_mutex>

namespace
{
	struct DodgePhysicsState
	{
		const RE::bhkCharacterController* ctrl{ nullptr };
		float vx{ 0.0f };
		float vy{ 0.0f };
		float gameBlend{ -1.0f };
		bool  active{ false };
	};

	std::shared_mutex g_physMutex;
	DodgePhysicsState g_physState{};
	std::atomic_bool  g_physMatchLogged{ false };

	void SetPhysicsVelocity(const RE::bhkCharacterController* a_ctrl, float a_vx, float a_vy, float a_gameBlend)
	{
		std::unique_lock lk(g_physMutex);
		g_physState.ctrl = a_ctrl;
		g_physState.vx = a_vx;
		g_physState.vy = a_vy;
		g_physState.gameBlend = a_gameBlend;
		g_physState.active = (a_ctrl != nullptr);
	}

	void ClearPhysicsVelocity()
	{
		std::unique_lock lk(g_physMutex);
		g_physState = DodgePhysicsState{};
		g_physMatchLogged.store(false, std::memory_order_relaxed);
	}

	bool ApplyVelocityToCharCtrl(const RE::bhkCharacterController& a_ctrl, float& a_vx, float& a_vy)
	{
		float dvx = 0.0f;
		float dvy = 0.0f;
		float gameBlend = -1.0f;
		if (!DodgeManager::GetSingleton()->TryGetPhysicsVelocity(a_ctrl.context, dvx, dvy, &gameBlend)) {
			return false;
		}
		if (gameBlend >= 0.0f) {
			a_vx = std::lerp(dvx, a_vx, gameBlend);
			a_vy = std::lerp(dvy, a_vy, gameBlend);
		} else {
			a_vx = dvx;
			a_vy = dvy;
		}
		if (Settings::enableLogging && !g_physMatchLogged.exchange(true, std::memory_order_relaxed)) {
			logger::info("[Dodge] Physics velocity applied: vx={:.3f} vy={:.3f} blend={:.2f}", a_vx, a_vy, gameBlend);
		}
		return true;
	}

	using ProxyConstraintsFn = void (*)(RE::bhkCharProxyController*, const RE::hkpCharacterProxy*,
		const RE::hkArray<RE::hkpRootCdPoint>&, RE::hkpSimplexSolverInput&);
	ProxyConstraintsFn g_origProxyConstraints{ nullptr };

	void HookedProxyConstraints(
		RE::bhkCharProxyController* a_self,
		const RE::hkpCharacterProxy* a_proxy,
		const RE::hkArray<RE::hkpRootCdPoint>& a_contacts,
		RE::hkpSimplexSolverInput& a_input)
	{
		g_origProxyConstraints(a_self, a_proxy, a_contacts, a_input);
		if (a_self) {
			ApplyVelocityToCharCtrl(*a_self, a_input.velocity.quad.m128_f32[0], a_input.velocity.quad.m128_f32[1]);
		}
	}

	using RigidVelocityFn = void (*)(RE::bhkCharacterController*, const RE::hkVector4&);
	RigidVelocityFn g_origRigidVelocity{ nullptr };

	void HookedRigidVelocity(RE::bhkCharacterController* a_self, const RE::hkVector4& a_velocity)
	{
		RE::hkVector4 requested = a_velocity;
		if (a_self) {
			ApplyVelocityToCharCtrl(*a_self, requested.quad.m128_f32[0], requested.quad.m128_f32[1]);
		}
		g_origRigidVelocity(a_self, requested);
	}

	template <int State>
	struct DodgeCharacterStateHook
	{
		using UpdateFn = void (*)(void*, RE::hkpCharacterContext&, const RE::hkpCharacterInput&, RE::hkpCharacterOutput&);
		static inline UpdateFn original{ nullptr };

		static void Update(void* a_state, RE::hkpCharacterContext& a_ctx, const RE::hkpCharacterInput& a_input, RE::hkpCharacterOutput& a_out)
		{
			original(a_state, a_ctx, a_input, a_out);

			float dvx = 0.0f;
			float dvy = 0.0f;
			float gameBlend = -1.0f;
			if (!DodgeManager::GetSingleton()->TryGetPhysicsVelocity(a_ctx, dvx, dvy, &gameBlend)) {
				return;
			}

			auto& v = a_out.velocity.quad.m128_f32;
			if (gameBlend >= 0.0f) {
				v[0] = std::lerp(dvx, v[0], gameBlend);
				v[1] = std::lerp(dvy, v[1], gameBlend);
			} else {
				v[0] = dvx;
				v[1] = dvy;
			}

			if constexpr (State == 0) {
				const auto& n = a_input.surfaceInfo.surfaceNormal.quad.m128_f32;
				const float nLen2 = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
				if (a_ctx.currentState == RE::hkpCharacterStateType::kOnGround && !a_input.wantJump &&
					a_input.surfaceInfo.supportedState.get() != RE::hkpSurfaceInfo::SupportedState::kUnsupported &&
					n[2] > 0.5f && nLen2 > 0.8f && nLen2 < 1.25f) {
					const float speed = std::hypot(v[0], v[1]);
					if (speed > 1e-3f) {
						const float follow = std::clamp(-(n[0] * v[0] + n[1] * v[1]) / n[2], -speed, speed);
						v[2] = (std::min)(v[2], follow - 0.02f * speed);
					}
				}
			}
		}

		static void Install(REL::VariantID a_vtblId)
		{
			REL::Relocation<std::uintptr_t> table{ a_vtblId };
			original = reinterpret_cast<UpdateFn>(table.write_vfunc(0x06, &Update));
		}
	};

	std::uint8_t AngleToDir8(float a_localX, float a_localY)
	{
		if (std::abs(a_localX) < 0.1f && std::abs(a_localY) < 0.1f) {
			return 0;
		}
		float deg = std::atan2(a_localX, a_localY) * (180.0f / 3.14159265f);
		if (deg < 0.0f) {
			deg += 360.0f;
		}
		return static_cast<std::uint8_t>(static_cast<int>(std::round(deg / 45.0f)) % 8);
	}

	bool GetRawMoveInput(RE::PlayerCharacter* /*a_player*/, float& a_outX, float& a_outY)
	{
		GetUnifiedMovementInput(a_outX, a_outY);
		return std::hypot(a_outX, a_outY) > 0.1f;
	}

	bool IsMidair(RE::Actor* a_actor)
	{
		if (!a_actor) {
			return false;
		}
		if (auto* ctrl = a_actor->GetCharController()) {
			const auto st = ctrl->context.currentState;
			if (st == RE::hkpCharacterStateType::kInAir || st == RE::hkpCharacterStateType::kJumping) {
				return true;
			}
		}
		return a_actor->IsInMidair();
	}

	bool IsActorBodyFree(RE::Actor* a_actor)
	{
		auto* st = a_actor ? a_actor->AsActorState() : nullptr;
		if (!st || a_actor->IsDead() || a_actor->IsInKillMove() || a_actor->IsOnMount() || st->IsFlying()) {
			return false;
		}
		if (st->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal ||
			st->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal ||
			st->GetLifeState() != RE::ACTOR_LIFE_STATE::kAlive) {
			return false;
		}
		return true;
	}

	float ComputeEquippedArmorWeight(RE::PlayerCharacter* a_player)
	{
		if (!a_player) {
			return 0.0f;
		}
		float totalWeight = 0.0f;
		const auto inv = a_player->GetInventory();
		for (const auto& [item, data] : inv) {
			if (!item || data.first <= 0 || !data.second || !data.second->IsWorn()) {
				continue;
			}
			if (item->IsArmor()) {
				totalWeight += item->GetWeight();
			}
		}
		return totalWeight;
	}
}

float DodgeManager::GetEquippedCoreArmorWeight(RE::PlayerCharacter* a_player)
{
	return ComputeEquippedArmorWeight(a_player);
}

void DodgeManager::InstallPhysicsHooks()
{
	REL::Relocation<std::uintptr_t> proxy{ RE::VTABLE_bhkCharProxyController[0] };
	g_origProxyConstraints = reinterpret_cast<ProxyConstraintsFn>(proxy.write_vfunc(0x01, &HookedProxyConstraints));
	REL::Relocation<std::uintptr_t> rigid{ RE::VTABLE_bhkCharRigidBodyController[0] };
	g_origRigidVelocity = reinterpret_cast<RigidVelocityFn>(rigid.write_vfunc(0x07, &HookedRigidVelocity));
	DodgeCharacterStateHook<0>::Install(RE::VTABLE_bhkCharacterStateOnGround[0]);
	DodgeCharacterStateHook<1>::Install(RE::VTABLE_bhkCharacterStateJumping[0]);
	DodgeCharacterStateHook<2>::Install(RE::VTABLE_bhkCharacterStateInAir[0]);
	logger::info("DodgeManager: Installed Havok proxy/rigid/state physics hooks.");
}

bool DodgeManager::TryGetPhysicsVelocity(const RE::hkpCharacterContext& a_ctx, float& a_outVx, float& a_outVy, float* a_outGameBlend) const
{
	std::shared_lock lk(g_physMutex);
	if (!g_physState.active || !g_physState.ctrl || &g_physState.ctrl->context != &a_ctx) {
		return false;
	}
	a_outVx = g_physState.vx;
	a_outVy = g_physState.vy;
	if (a_outGameBlend) {
		*a_outGameBlend = g_physState.gameBlend;
	}
	return true;
}

bool DodgeManager::IsPlayerMidAttackAnim(RE::PlayerCharacter* a_player, std::int64_t /*a_nowMs*/) const noexcept
{
	if (!a_player) {
		return false;
	}
	if (auto* st = a_player->AsActorState()) {
		if (st->GetAttackState() != RE::ATTACK_STATE_ENUM::kNone) {
			return true;
		}
	}
	bool attacking = false;
	if (a_player->GetGraphVariableBool("IsAttacking", attacking) && attacking) {
		return true;
	}
	bool bAttacking = false;
	return a_player->GetGraphVariableBool("bIsAttacking", bAttacking) && bAttacking;
}

float DodgeManager::ComputeDodgeStaminaCost(RE::PlayerCharacter* a_player, bool a_useSheathed) const
{
	float cost = a_useSheathed ? Settings::sheathedDodgeStaminaCost : Settings::dodgeStaminaCost;
	const bool usePct = a_useSheathed ? Settings::bSheathedDodgeCostMaxStaminaPct : Settings::bDodgeCostMaxStaminaPct;
	const float pct = a_useSheathed ? Settings::fSheathedDodgeMaxStaminaPct : Settings::fDodgeMaxStaminaPct;
	if (usePct && pct > 0.0f && a_player) {
		if (auto* avo = a_player->AsActorValueOwner()) {
			const float maxStam = avo->GetPermanentActorValue(RE::ActorValue::kStamina);
			cost += (maxStam * pct) / 100.0f;
		}
	}
	const bool useArmor = a_useSheathed ? Settings::bSheathedDodgeArmorWeightCost : Settings::bDodgeArmorWeightCost;
	const float armorMult = a_useSheathed ? Settings::fSheathedDodgeArmorWeightMult : Settings::fDodgeArmorWeightMult;
	if (useArmor && armorMult > 0.0f && a_player) {
		cost += ComputeEquippedArmorWeight(a_player) * armorMult;
	}
	return (std::max)(0.0f, cost);
}

bool DodgeManager::TryExecuteDodge(RE::PlayerCharacter* a_player)
{
	std::lock_guard lk(_stateMutex);
	if (!Settings::enableMod || !Settings::enableDodge || !a_player) {
		return false;
	}
	if (_isDodgeActive || _cooldownRemaining > 0.0f) {
		return false;
	}
	if (!IsActorBodyFree(a_player) || !a_player->GetCharController()) {
		return false;
	}

	auto* st = a_player->AsActorState();
	if (!st) {
		return false;
	}
	if (!Settings::allowDodgeWhileSwimming && st->IsSwimming()) {
		return false;
	}
	if (!Settings::allowDodgeInMidAir && IsMidair(a_player)) {
		return false;
	}

	const bool sheathed = !st->IsWeaponDrawn();
	const bool useSheathed = Settings::bSeparateSheathedDodge && sheathed;
	const int style = useSheathed ? Settings::sheathedDodgeAnimStyle : Settings::dodgeAnimStyle;
	if (style == 0) {
		return false;
	}

	const float cost = ComputeDodgeStaminaCost(a_player, useSheathed);
	if (cost > 0.0f && !a_player->IsGodMode()) {
		if (auto* avo = a_player->AsActorValueOwner()) {
			const float curStam = avo->GetActorValue(RE::ActorValue::kStamina);
			if (curStam < cost) {
				RE::HUDMenu::FlashMeter(RE::ActorValue::kStamina);
				return false;
			}
			DamageAV(avo, RE::ActorValue::kStamina, cost);
			Stamina::GetSingleton().SetPlayerRegenCooldown(Settings::fStaminaRegenDelay, a_player);
		}
	}

	// Cancel sprint / attack / block / stagger / recoil cleanly before starting the dodge
	if (st->actorState2.staggered != 0 || st->actorState2.recoil != 0) {
		st->actorState2.staggered = 0;
		st->actorState2.recoil = 0;
		a_player->SetGraphVariableBool("IsStaggering", false);
		a_player->SetGraphVariableBool("bIsStaggering", false);
		a_player->SetGraphVariableFloat("StaggerMagnitude", 0.0f);
		a_player->SetGraphVariableBool("bInRecoil", false);
		a_player->SetGraphVariableBool("bIsRecoiling", false);
		a_player->SetGraphVariableBool("IsRecoiling", false);
		a_player->NotifyAnimationGraph("staggerStop");
		a_player->NotifyAnimationGraph("recoilStop");
	}
	if (st->IsSprinting()) {
		st->actorState1.sprinting = 0;
		a_player->NotifyAnimationGraph("SprintStop");
	}
	g_isPlayerBashing = false;
	g_lastPlayerBashTimeMs = 0;

	const bool wasAttacking = (st->GetAttackState() != RE::ATTACK_STATE_ENUM::kNone) || IsPlayerMidAttackAnim(a_player, 0);
	if (wasAttacking) {
		a_player->NotifyAnimationGraph("attackStop");
		a_player->NotifyAnimationGraph("bashStop");
		a_player->NotifyAnimationGraph("Collision_Cancel");
		a_player->NotifyAnimationGraph("AttackWinEnd");
		a_player->NotifyAnimationGraph("BFCO_DIY_EndLoop");
		a_player->NotifyAnimationGraph("MCO_Recovery");
		a_player->SetGraphVariableBool("bIsAttacking", false);
		a_player->SetGraphVariableBool("bIsPowerAttacking", false);
		a_player->SetGraphVariableBool("IsAttacking", false);
		DodgePoseEngine::NotifyAttackCancelledByDodge();
	}
	if (a_player->IsBlocking() || st->actorState2.wantBlocking != 0) {
		st->actorState2.wantBlocking = 0;
		a_player->SetGraphVariableBool("IsBlocking", false);
		a_player->SetGraphVariableBool("bIsBlocking", false);
		a_player->NotifyAnimationGraph("blockStop");
	}

	// Compute dodge direction (camera-relative)
	float ix = 0.0f;
	float iy = 0.0f;
	const bool hasInput = GetRawMoveInput(a_player, ix, iy);
	const float aYaw = a_player->GetAngleZ();
	const float camYaw = GetTrueCameraYaw(a_player);

	std::uint8_t dir8 = 4;
	float wx = -std::sin(aYaw);
	float wy = -std::cos(aYaw);

	if (hasInput) {
		const float mag = (std::max)(0.01f, std::hypot(ix, iy));
		wx = (std::cos(camYaw) * ix + std::sin(camYaw) * iy) / mag;
		wy = (std::cos(camYaw) * iy - std::sin(camYaw) * ix) / mag;
		const float localX = wx * std::cos(aYaw) - wy * std::sin(aYaw);
		const float localY = wx * std::sin(aYaw) + wy * std::cos(aYaw);
		dir8 = AngleToDir8(localX, localY);
	}

	_isDodgeActive = true;
	_activeAnimStyle = style;
	_activeDir8 = dir8;
	_worldDirX = wx;
	_worldDirY = wy;
	_lockedYaw = (style == 4 && hasInput) ? std::atan2(wx, wy) : aYaw;
	if (style == 4 && hasInput) {
		dir8 = 0;
		_activeDir8 = 0;
	}
	if (auto* tdm = GetTDMAPI()) {
		const auto res = tdm->RequestYawControl(SKSE::GetPluginHandle(), 0.0f);
		if (res == TDM_API::APIResult::OK || res == TDM_API::APIResult::AlreadyGiven) {
			_ownsTDMYawControl = true;
			tdm->SetPlayerYaw(SKSE::GetPluginHandle(), _lockedYaw);
		}
	}
	_startPos = a_player->GetPosition();
	_elapsed = 0.0f;
	_duration = std::clamp(useSheathed ? Settings::sheathedDodgeDuration : Settings::dodgeDuration, 0.15f, 1.50f);
	_iFrameEnd = std::clamp(useSheathed ? Settings::sheathedDodgeIFrameDuration : Settings::dodgeIFrameDuration, 0.0f, _duration);
	_impulseSpeed = std::clamp(useSheathed ? Settings::sheathedDodgeImpulseSpeed : Settings::dodgeImpulseSpeed, 50.0f, 2000.0f);
	_cooldownRemaining = (std::max)(0.0f, useSheathed ? Settings::sheathedDodgeCooldown : Settings::dodgeCooldown);
	_blendOutStart = -1.0f;
	_blendOutDur = std::clamp(_duration * 0.28f, 0.08f, 0.18f);
	_ghostActive = false;
	_perfectDodgeTriggered = false;

	if (_activeAnimStyle == 5) {
		a_player->SetAlpha(0.35f);
		_ghostActive = true;
	}

	DodgePoseEngine::RequestGraphCrossFade(a_player->GetFormID(), 0.06f);
	DodgePoseEngine::DodgePoseRequest req{};
	req.formID = a_player->GetFormID();
	req.dodgeActive = true;
	req.animStyle = _activeAnimStyle;
	req.dir8 = _activeDir8;
	req.elapsed = 0.0f;
	req.duration = _duration;
	req.blendOutStart = _blendOutStart;
	req.blendOutDur = _blendOutDur;
	DodgePoseEngine::UpdatePlayerSnapshot(req);

	if (Settings::enableLogging) {
		logger::info("[Dodge] Started style={} dir8={} dur={:.2f}s speed={:.0f} iFrames={:.2f}s cost={:.1f}",
			_activeAnimStyle, _activeDir8, _duration, _impulseSpeed, _iFrameEnd, cost);
	}
	return true;
}

void DodgeManager::ReleaseAllTDMControls()
{
	if (_ownsTDMYawControl) {
		if (auto* tdm = GetTDMAPI()) {
			tdm->ReleaseYawControl(SKSE::GetPluginHandle());
		}
		_ownsTDMYawControl = false;
	}
}

bool DodgeManager::TryTriggerPerfectDodge()
{
	if (!Settings::enablePerfectDodge || !IsInIFrame() || _perfectDodgeTriggered) {
		return false;
	}
	const float elapsedMs = _elapsed * 1000.0f;
	if (elapsedMs > Settings::perfectDodgeWindowMs) {
		return false;
	}
	_perfectDodgeTriggered = true;
	TriggerDodgeSlowTime();
	PlayFeedbackSound(SOUND_PERFECT_BLOCK);
	if (Settings::enableLogging) {
		logger::info("[PerfectDodge] Triggered at {:.0f}ms (window={:.0f}ms)", elapsedMs, Settings::perfectDodgeWindowMs);
	}
	return true;
}

void DodgeManager::Update(float a_delta)
{
	std::lock_guard lk(_stateMutex);
	if (_cooldownRemaining > 0.0f && !_isDodgeActive) {
		_cooldownRemaining = (std::max)(0.0f, _cooldownRemaining - a_delta);
	}

	if (!_isDodgeActive) {
		return;
	}

	auto* player = RE::PlayerCharacter::GetSingleton();
	if (!player || !IsActorBodyFree(player) || !player->GetCharController()) {
		if (Settings::enableLogging) {
			logger::info("[Dodge] Cancelling in Update: player={} bodyFree={} ctrl={}",
				player != nullptr, player ? IsActorBodyFree(player) : false, player && player->GetCharController() != nullptr);
		}
		EndDodge(player, true);
		return;
	}

	_elapsed += a_delta;
	if (_elapsed >= _duration) {
		EndDodge(player, false);
		return;
	}
	if (_ownsTDMYawControl) {
		if (auto* tdm = GetTDMAPI()) {
			tdm->SetPlayerYaw(SKSE::GetPluginHandle(), _lockedYaw);
		}
	}

	// Smooth velocity curve: burst early, taper smoothly into blend-out
	const float u = std::clamp(_elapsed / _duration, 0.0f, 1.0f);
	float speedMult = 1.0f;
	if (u < 0.20f) {
		const float t = u / 0.20f;
		speedMult = std::lerp(0.85f, 1.25f, t * t * (3.0f - 2.0f * t));
	} else {
		const float t = (u - 0.20f) / 0.80f;
		speedMult = std::lerp(1.25f, 0.35f, t * t * (3.0f - 2.0f * t));
	}

	float ix = 0.0f;
	float iy = 0.0f;
	const bool hasMoveInput = GetRawMoveInput(player, ix, iy);
	const float exitTriggerU = hasMoveInput ? 0.68f : 0.75f;
	if (_blendOutStart < 0.0f && u >= exitTriggerU) {
		_blendOutStart = _elapsed;
		_blendOutDur = (std::max)(0.06f, _duration - _elapsed);
		ReleaseAllTDMControls();
	}

	float gameBlend = -1.0f;
	if (_blendOutStart >= 0.0f) {
		const float bu = std::clamp((_elapsed - _blendOutStart) / (std::max)(0.04f, _blendOutDur), 0.0f, 1.0f);
		// Delay handing velocity back to Skyrim slightly after releasing TDM yaw so TDM aligns facing with held input first
		const float delayed = std::clamp((bu - 0.25f) / 0.75f, 0.0f, 1.0f);
		gameBlend = delayed * delayed * (3.0f - 2.0f * delayed);
	}

	const float havokSpeed = (_impulseSpeed * speedMult) * RE::bhkWorld::GetWorldScale();
	SetPhysicsVelocity(player->GetCharController(), _worldDirX * havokSpeed, _worldDirY * havokSpeed, gameBlend);

	DodgePoseEngine::DodgePoseRequest req{};
	req.formID = player->GetFormID();
	req.dodgeActive = true;
	req.animStyle = _activeAnimStyle;
	req.dir8 = _activeDir8;
	req.elapsed = _elapsed;
	req.duration = _duration;
	req.blendOutStart = _blendOutStart;
	req.blendOutDur = _blendOutDur;
	DodgePoseEngine::UpdatePlayerSnapshot(req);
}

void DodgeManager::EndDodge(RE::PlayerCharacter* a_player, bool a_cancelled)
{
	std::lock_guard lk(_stateMutex);
	if (!_isDodgeActive) {
		return;
	}
	_isDodgeActive = false;
	ClearPhysicsVelocity();
	ReleaseAllTDMControls();

	if (a_player) {
		if (_ghostActive) {
			a_player->SetAlpha(1.0f);
			_ghostActive = false;
		}
		DodgePoseEngine::ClearPlayerSnapshot(a_player->GetFormID());
		DodgePoseEngine::RequestGraphCrossFade(a_player->GetFormID(), a_cancelled ? 0.12f : 0.18f);
	} else {
		DodgePoseEngine::ClearPlayerSnapshot(0);
	}

	if (Settings::enableLogging) {
		float dist = 0.0f;
		if (a_player) {
			const auto pos = a_player->GetPosition();
			dist = std::hypot(pos.x - _startPos.x, pos.y - _startPos.y);
		}
		logger::info("[Dodge] Ended (cancelled={}, dist={:.1f})", a_cancelled, dist);
	}
}

void DodgeManager::ForceCancelDodge(RE::PlayerCharacter* a_player)
{
	std::lock_guard lk(_stateMutex);
	EndDodge(a_player, true);
	_cooldownRemaining = 0.0f;
}
