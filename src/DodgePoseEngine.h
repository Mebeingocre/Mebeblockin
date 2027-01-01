#pragma once

#include <RE/Skyrim.h>
#include <cstdint>
#include <string>
#include <vector>

namespace DodgePoseEngine
{
	struct DodgePoseRequest
	{
		RE::FormID   formID{ 0 };
		bool         dodgeActive{ false };
		int          animStyle{ 4 };      // 1..3 = procedural dip, 4 = vanilla roll, 5 = ghost fade, 6 = smooth step, 7 = smooth roll
		std::uint8_t dir8{ 0 };           // 0=F, 1=FR, 2=R, 3=BR, 4=B, 5=BL, 6=L, 7=FL
		float        elapsed{ 0.0f };
		float        duration{ 0.40f };
		float        blendOutStart{ -1.0f };
		float        blendOutDur{ 0.12f };
	};

	void Install();
	void InstallProcessPoseHooks();
	void UpdatePlayerSnapshot(const DodgePoseRequest& a_req);
	void NotifyPlayerBash(std::int64_t a_nowMs);
	void NotifyAttackCancelledByDodge();
	void ClearPostDodgeSuppress();
	void ClearPlayerSnapshot(RE::FormID a_formID);
	void RequestGraphCrossFade(RE::FormID a_formID, float a_durationSec = 0.18f);
	void DetectExternalBlendingMods();
	bool HasExternalBlendingMod();
	const char* GetExternalBlendingModName();
	std::vector<std::string> GetDetectedExternalModReports();
	void ResetState();
}
