#pragma once

#include <RE/Skyrim.h>
#include <array>
#include <string>
#include <string_view>

namespace DodgeClipLoader
{
	struct ScannedDodgePack
	{
		std::string id;
		std::string displayName;
		std::array<std::string, 8> clips;
		bool is8Way{ false };
		bool isRoll{ false };
	};

	void Install();
	void ScheduleCustomClipPreload(RE::BShkbAnimationGraph& a_graph);
	void PollPendingLoads();
	void ResetState();

	const RE::hkaAnimationBinding* FindLoadedAnimation(const RE::hkbContext& a_ctx, std::string_view a_relHkxPath);

	int GetScannedPackCount();
	const ScannedDodgePack* GetScannedPack(int a_index);
	int FindScannedPackIndex(std::string_view a_id);
	const char* GetClipForStyle(int a_style, std::size_t a_dir8);

	inline constexpr const char* kVanillaRollClip = "animations\\sneakrun_forwardroll.hkx";

	inline constexpr const char* kStepClips8[8] = {
		"Animations\\OpenAnimationReplacer\\Mebedodging-Step\\2500010_Forward\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Step\\2500014_Forward_Right\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Step\\2500013_Right\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Step\\2500015_Backward_Right\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Step\\2500011_Backward\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Step\\2500016_Backward_Left\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Step\\2500012_Left\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Step\\2500017_Forward_Left\\sneakrun_forwardroll.hkx",
	};

	inline constexpr const char* kRollClips8[8] = {
		"Animations\\OpenAnimationReplacer\\Mebedodging-Roll\\2600010_Forward\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Roll\\2600014_Forward_Right\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Roll\\2600013_Right\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Roll\\2600015_Backward_Right\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Roll\\2600011_Backward\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Roll\\2600016_Backward_Left\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Roll\\2600012_Left\\sneakrun_forwardroll.hkx",
		"Animations\\OpenAnimationReplacer\\Mebedodging-Roll\\2600017_Forward_Left\\sneakrun_forwardroll.hkx",
	};
}
