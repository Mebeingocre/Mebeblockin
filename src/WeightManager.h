#pragma once

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include "Mebeblockin.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <unordered_map>
#include <vector>

class WeightManager
{
public:
	static constexpr std::uint32_t kSerializationRecord = 'WGHT';
	static constexpr std::uint32_t kSerializationVersion = 1;

	static WeightManager& GetSingleton()
	{
		static WeightManager singleton;
		return singleton;
	}

	void CacheOriginalWeights()
	{
		std::lock_guard lk(_mutex);
		if (_cached) {
			return;
		}
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (!dh) {
			return;
		}

		static constexpr RE::FormType kCategories[] = {
			RE::FormType::Weapon,
			RE::FormType::Armor,
			RE::FormType::Ammo,
			RE::FormType::AlchemyItem,
			RE::FormType::Ingredient,
			RE::FormType::Book,
			RE::FormType::Scroll,
			RE::FormType::SoulGem,
			RE::FormType::Misc,
			RE::FormType::KeyMaster,
			RE::FormType::Light,
			RE::FormType::Apparatus
		};

		_baseWeights.clear();
		for (const auto ft : kCategories) {
			const auto& arr = dh->GetFormArray(ft);
			for (auto* form : arr) {
				if (!form) {
					continue;
				}
				if (auto* wf = form->As<RE::TESWeightForm>()) {
					_baseWeights.push_back({ form->GetFormID(), ft, wf->weight });
				}
			}
		}
		_cached = true;
		SKSE::log::info("WeightManager: cached base weights for {} items across 12 categories.", _baseWeights.size());
	}

	void ApplyAllItemWeights()
	{
		std::lock_guard lk(_mutex);
		if (!_cached) {
			return;
		}
		const bool active = Settings::enableMod && Settings::enableWeightModule;

		auto getMult = [active](RE::FormType ft) -> float {
			if (!active) {
				return 1.0f;
			}
			switch (ft) {
			case RE::FormType::Weapon:      return Settings::weightMultWeapon;
			case RE::FormType::Armor:       return Settings::weightMultArmor;
			case RE::FormType::Ammo:        return Settings::weightMultAmmo;
			case RE::FormType::AlchemyItem: return Settings::weightMultAlchemy;
			case RE::FormType::Ingredient:  return Settings::weightMultIngredient;
			case RE::FormType::Book:        return Settings::weightMultBook;
			case RE::FormType::Scroll:      return Settings::weightMultScroll;
			case RE::FormType::SoulGem:     return Settings::weightMultSoulGem;
			case RE::FormType::Misc:        return Settings::weightMultMisc;
			case RE::FormType::KeyMaster:   return Settings::weightMultKey;
			case RE::FormType::Light:       return Settings::weightMultLight;
			case RE::FormType::Apparatus:   return Settings::weightMultApparatus;
			default:                        return 1.0f;
			}
		};

		for (const auto& entry : _baseWeights) {
			if (auto* form = RE::TESForm::LookupByID(entry.formID)) {
				if (auto* wf = form->As<RE::TESWeightForm>()) {
					wf->weight = entry.baseWeight * getMult(entry.formType);
				}
			}
		}
	}

	void UpdatePlayerCarryWeight(RE::PlayerCharacter* a_player)
	{
		if (!a_player) {
			return;
		}
		std::lock_guard lk(_mutex);
		const bool active = Settings::enableMod && Settings::enableWeightModule;
		const float level = static_cast<float>((std::max)(0, static_cast<int>(a_player->GetLevel())));
		const float desired = active ? (level * Settings::carryWeightPerLevel) : 0.0f;
		const float delta = desired - _appliedCarryBonus;
		if (std::abs(delta) > 0.001f) {
			if (auto* avo = a_player->AsActorValueOwner()) {
				avo->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kCarryWeight, delta);
				_appliedCarryBonus = desired;
				if (Settings::enableLogging) {
					SKSE::log::info("[Weight] Updated carry weight bonus: level={} perLevel={:.1f} -> bonus={:.1f} (delta={:+.1f})",
						static_cast<int>(level), Settings::carryWeightPerLevel, _appliedCarryBonus, delta);
				}
			}
		}
	}

	void ResetState()
	{
		std::lock_guard lk(_mutex);
		_appliedCarryBonus = 0.0f;
	}

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		if (!a_intfc) {
			return;
		}
		std::lock_guard lk(_mutex);
		if (a_intfc->OpenRecord(kSerializationRecord, kSerializationVersion)) {
			a_intfc->WriteRecordData(&_appliedCarryBonus, sizeof(_appliedCarryBonus));
		}
	}

	void Load(SKSE::SerializationInterface* a_intfc)
	{
		if (!a_intfc) {
			return;
		}
		std::lock_guard lk(_mutex);
		_appliedCarryBonus = 0.0f;
		std::uint32_t type = 0;
		std::uint32_t version = 0;
		std::uint32_t length = 0;
		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (type == kSerializationRecord && version == kSerializationVersion && length >= sizeof(float)) {
				float loaded = 0.0f;
				if (a_intfc->ReadRecordData(&loaded, sizeof(loaded))) {
					_appliedCarryBonus = loaded;
				}
			}
		}
	}

	float GetAppliedCarryBonus() const
	{
		std::lock_guard lk(_mutex);
		return _appliedCarryBonus;
	}

private:
	WeightManager() = default;

	struct CachedItemWeight
	{
		RE::FormID   formID{ 0 };
		RE::FormType formType{ RE::FormType::None };
		float        baseWeight{ 0.0f };
	};

	mutable std::mutex          _mutex;
	bool                        _cached{ false };
	std::vector<CachedItemWeight> _baseWeights;
	float                       _appliedCarryBonus{ 0.0f };
};
