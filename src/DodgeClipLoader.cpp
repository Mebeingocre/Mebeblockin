#include "pch.h"
#include "DodgeClipLoader.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cstring>
#include <deque>
#include <filesystem>
#include <limits>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace RE
{
	class BSSynchronizedClipGenerator;
}

namespace DodgeClipLoader
{
	namespace
	{
		using FnLoadClips = void (*)(
			RE::hkbCharacterStringData*,
			RE::hkbAnimationBindingSet*,
			void*,
			RE::hkbBehaviorGraph*,
			const char*,
			void*,
			std::uintptr_t);

		FnLoadClips g_origLoadClips{ nullptr };

		struct AnimationNames
		{
			RE::hkStringPtr* data{ nullptr };
			std::int32_t     size{ 0 };
			std::uint32_t    capacityAndFlags{ 0 };
		};
		static_assert(sizeof(AnimationNames) == sizeof(RE::hkArray<RE::hkStringPtr>));

		struct ProjectClipRegistry
		{
			std::unordered_map<std::string, std::uint16_t> allByRelPath;
			RE::hkStringPtr* namesData{ nullptr };
			std::int32_t     namesSize{ 0 };
			std::string      projectName;
			std::string      firstName;
			std::string      lastName;
			bool             characterProject{ false };
		};

		struct PersistentClipLoader
		{
			alignas(16) std::array<std::byte, 0x160> clipBuf{};
			RE::BSTSmartPointer<RE::BShkbAnimationGraph> graph;
			const RE::hkbBehaviorGraph* root{ nullptr };
			const RE::hkbCharacterStringData* sd{ nullptr };
			RE::hkbAnimationBindingSet* set{ nullptr };
			std::uint16_t index{ 0xFFFF };
			bool loaded{ false };
			bool polled{ false };
			bool loadedLogged{ false };
			bool stuckLogged{ false };
			std::uint8_t stage{ 0 };
			std::uint64_t lastUserData{ 0 };
			std::uint32_t loadCalls{ 0 };
			std::chrono::steady_clock::time_point firstPoll{};
		};

		std::shared_mutex g_bindMutex;
		std::unordered_map<const RE::hkbCharacterStringData*, ProjectClipRegistry> g_projectRegistries;
		std::unordered_set<const RE::hkbBehaviorGraph*> g_preloadedGraphs;
		std::unordered_map<RE::hkbAnimationBindingSet*, std::unordered_map<std::uint16_t, RE::hkRefPtr<RE::hkaAnimationBinding>>> g_pinnedBindings;
		std::unordered_map<RE::hkbAnimationBindingSet*, std::unordered_set<std::uint16_t>> g_queuedMissingBindings;

		std::mutex g_loaderMutex;
		std::vector<std::unique_ptr<PersistentClipLoader>> g_persistentLoaders;
		std::unordered_set<const RE::hkbBehaviorGraph*> g_loggedLoadedGraphs;

		std::deque<std::string> g_arenaStrings;
		std::vector<std::string> g_customClips;
		std::vector<ScannedDodgePack> g_scannedPacks;

		std::string ToLowerBackslash(std::string_view a_sv);

		bool ContainsCI(std::string_view a_hay, std::string_view a_needle)
		{
			if (a_needle.empty()) return true;
			if (a_hay.size() < a_needle.size()) return false;
			for (std::size_t i = 0; i <= a_hay.size() - a_needle.size(); ++i) {
				bool ok = true;
				for (std::size_t j = 0; j < a_needle.size(); ++j) {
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

		// Returns 0..7 (F, FR, R, BR, B, BL, L, FL) or -1 if no direction token found.
		int DetectDirection8(std::string_view a_name)
		{
			std::string lo;
			lo.reserve(a_name.size());
			for (char c : a_name) {
				lo.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
			}
			// Strip .hkx extension if present
			if (lo.size() > 4 && lo.substr(lo.size() - 4) == ".hkx") {
				lo.resize(lo.size() - 4);
			}

			// Diagonals first so "forward_right" isn't matched as "forward"
			if (lo.find("forward_right") != std::string::npos || lo.find("forwardright") != std::string::npos ||
				lo.find("fwd_right") != std::string::npos || lo.find("frontright") != std::string::npos ||
				lo.find("_fr") != std::string::npos || lo.ends_with("fr")) {
				return 1;
			}
			if (lo.find("backward_right") != std::string::npos || lo.find("backwardright") != std::string::npos ||
				lo.find("back_right") != std::string::npos || lo.find("backright") != std::string::npos ||
				lo.find("bwd_right") != std::string::npos || lo.find("_br") != std::string::npos || lo.ends_with("br")) {
				return 3;
			}
			if (lo.find("backward_left") != std::string::npos || lo.find("backwardleft") != std::string::npos ||
				lo.find("back_left") != std::string::npos || lo.find("backleft") != std::string::npos ||
				lo.find("bwd_left") != std::string::npos || lo.find("_bl") != std::string::npos || lo.ends_with("bl")) {
				return 5;
			}
			if (lo.find("forward_left") != std::string::npos || lo.find("forwardleft") != std::string::npos ||
				lo.find("fwd_left") != std::string::npos || lo.find("frontleft") != std::string::npos ||
				lo.find("_fl") != std::string::npos || lo.ends_with("fl")) {
				return 7;
			}

			// Cardinals
			if (lo.find("forward") != std::string::npos || lo.find("front") != std::string::npos ||
				lo.find("fwd") != std::string::npos || lo.find("_f_") != std::string::npos || lo.ends_with("_f")) {
				return 0;
			}
			if (lo.find("backward") != std::string::npos || lo.find("back") != std::string::npos ||
				lo.find("bwd") != std::string::npos || lo.find("_b_") != std::string::npos || lo.ends_with("_b")) {
				return 4;
			}
			if (lo.find("right") != std::string::npos || lo.find("_r_") != std::string::npos || lo.ends_with("_r")) {
				return 2;
			}
			if (lo.find("left") != std::string::npos || lo.find("_l_") != std::string::npos || lo.ends_with("_l")) {
				return 6;
			}
			return -1;
		}

		std::string SafePathString(const std::filesystem::path& a_p)
		{
			try {
				const auto u8 = a_p.u8string();
				std::string out;
				out.reserve(u8.size());
				for (char8_t c : u8) {
					out.push_back(static_cast<char>(c));
				}
				return out;
			} catch (...) {
				return {};
			}
		}

		void ScanCustomDodgePacks()
		{
			g_scannedPacks.clear();
			try {
			const std::filesystem::path charRoot = "Data\\meshes\\actors\\character";
			const std::filesystem::path animRoot = charRoot / "animations";
			std::error_code ec;
			if (!std::filesystem::exists(animRoot, ec) || !std::filesystem::is_directory(animRoot, ec)) {
				return;
			}

			struct PackCandidate {
				std::string id;
				std::string name;
				std::array<std::string, 8> clips;
				bool isRoll{ false };
			};
			std::unordered_map<std::string, PackCandidate> candidates;
			std::vector<std::string> candidateOrder;

			auto ensureCandidate = [&](const std::string& a_id, const std::string& a_name, bool a_isRoll) -> PackCandidate& {
				auto it = candidates.find(a_id);
				if (it == candidates.end()) {
					candidateOrder.push_back(a_id);
					it = candidates.emplace(a_id, PackCandidate{ a_id, a_name, {}, a_isRoll }).first;
				}
				return it->second;
			};

			for (std::filesystem::recursive_directory_iterator it(animRoot, std::filesystem::directory_options::skip_permission_denied, ec), end;
				 it != end && !ec; it.increment(ec)) {
				try {
				if (it.depth() > 4) {
					it.disable_recursion_pending();
					continue;
				}
				if (!it->is_regular_file(ec)) continue;
				const auto& p = it->path();
				const std::string ext = SafePathString(p.extension());
				if (ext.empty() || _stricmp(ext.c_str(), ".hkx") != 0) continue;

				std::string relFromChar = SafePathString(std::filesystem::relative(p, charRoot, ec));
				if (ec || relFromChar.empty()) continue;
				std::string relLo = ToLowerBackslash(relFromChar);

				// Skip built-in Styles 6 & 7 and 1st-person / non-dodge helper clips
				if (relLo.find("mebedodging-step") != std::string::npos ||
					relLo.find("mebedodging-roll") != std::string::npos ||
					relLo.find("1stperson") != std::string::npos ||
					relLo.find("firstperson") != std::string::npos) {
					continue;
				}

				const std::string fileStem = SafePathString(p.stem());
				if (ContainsCI(fileStem, "stop") || ContainsCI(fileStem, "recover") ||
					ContainsCI(fileStem, "idle") || ContainsCI(fileStem, "equip") ||
					ContainsCI(fileStem, "turn")) {
					continue;
				}

				const std::string parentName = SafePathString(p.parent_path().filename());
				const int fileDir = DetectDirection8(fileStem);
				const int dirFromParent = (fileDir < 0) ? DetectDirection8(parentName) : -1;

				if (fileDir >= 0) {
					// Flat TK / DMCO / Dodge file layout: require dodge/step/roll/dash/evade in filename or folder
					const std::string relAnim = SafePathString(std::filesystem::relative(p.parent_path(), animRoot, ec));
					if (!ContainsCI(fileStem, "dodge") && !ContainsCI(fileStem, "step") &&
						!ContainsCI(fileStem, "roll") && !ContainsCI(fileStem, "dash") &&
						!ContainsCI(fileStem, "evade") && !ContainsCI(relAnim, "dodge")) {
						continue;
					}
					const bool isRoll = ContainsCI(fileStem, "roll") || (!ContainsCI(fileStem, "step") && ContainsCI(relAnim, "roll"));
					const bool isStep = ContainsCI(fileStem, "step");
					std::string packKey = relAnim.empty() ? "Animations" : relAnim;
					std::string dispName = parentName;
					if (dispName.empty() || _stricmp(dispName.c_str(), "animations") == 0) dispName = "Custom";
					if (isStep) {
						packKey += "|step";
						dispName += " (Step)";
					} else if (isRoll) {
						packKey += "|roll";
						dispName += " (Roll)";
					}
					auto& cand = ensureCandidate(packKey, dispName, isRoll);
					if (cand.clips[fileDir].empty()) {
						cand.clips[fileDir] = relFromChar;
					}
				} else if (dirFromParent >= 0) {
					// OAR / DAR subfolder-per-direction layout (e.g. PackName\2500010_Forward\*.hkx)
					std::filesystem::path packDir = p.parent_path().parent_path();
					std::string packRel = SafePathString(std::filesystem::relative(packDir, animRoot, ec));
					if (packRel.empty() || packRel == ".") continue;
					std::string dispName = SafePathString(packDir.filename());
					if (!ContainsCI(packRel, "dodge") && !ContainsCI(packRel, "step") &&
						!ContainsCI(packRel, "roll") && !ContainsCI(packRel, "dash") &&
						!ContainsCI(packRel, "evade") && !ContainsCI(packRel, "tk") &&
						!ContainsCI(packRel, "dmco")) {
						continue;
					}
					const bool isRoll = ContainsCI(packRel, "roll");
					auto& cand = ensureCandidate(packRel, dispName, isRoll);
					if (cand.clips[dirFromParent].empty()) {
						cand.clips[dirFromParent] = relFromChar;
					}
				}
				} catch (...) {
					continue;
				}
			}

			for (const auto& key : candidateOrder) {
				auto& c = candidates[key];
				// Require all 4 cardinal directions (F, R, B, L)
				if (c.clips[0].empty() || c.clips[2].empty() || c.clips[4].empty() || c.clips[6].empty()) {
					continue;
				}
				const bool has8 = !c.clips[1].empty() && !c.clips[3].empty() && !c.clips[5].empty() && !c.clips[7].empty();
				if (!has8) {
					if (c.clips[1].empty()) c.clips[1] = c.clips[2];
					if (c.clips[3].empty()) c.clips[3] = c.clips[2];
					if (c.clips[5].empty()) c.clips[5] = c.clips[6];
					if (c.clips[7].empty()) c.clips[7] = c.clips[6];
				}
				const int styleIdx = 8 + static_cast<int>(g_scannedPacks.size());
				ScannedDodgePack pack;
				pack.id = c.id;
				pack.displayName = std::to_string(styleIdx) + ": [Pack] " + c.name + (has8 ? " (8-Way)" : " (4-Way)");
				pack.clips = std::move(c.clips);
				pack.is8Way = has8;
				pack.isRoll = c.isRoll;
				g_scannedPacks.push_back(std::move(pack));
			}

			logger::info("DodgeClipLoader: scanned {} external dodge pack(s).", g_scannedPacks.size());
			} catch (const std::exception& e) {
				logger::error("DodgeClipLoader: ScanCustomDodgePacks exception: {}", e.what());
			} catch (...) {
				logger::error("DodgeClipLoader: ScanCustomDodgePacks unknown exception.");
			}
		}

		std::string ToLowerBackslash(std::string_view a_sv)
		{
			std::string out(a_sv);
			for (char& c : out) {
				if (c == '/') {
					c = '\\';
				} else {
					c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
				}
			}
			return out;
		}

		const char* AllocArenaString(std::string_view a_sv)
		{
			return g_arenaStrings.emplace_back(a_sv).c_str();
		}

		const char* SafeHkCStr(const RE::hkStringPtr& a_s)
		{
			std::uintptr_t raw = 0;
			std::memcpy(&raw, &a_s, sizeof(raw));
			raw &= ~std::uintptr_t{ 1 };
			return reinterpret_cast<const char*>(raw);
		}

		AnimationNames ReadAnimationNames(const RE::hkbCharacterStringData& a_stringData)
		{
			AnimationNames names{};
			std::memcpy(&names, &a_stringData.animationNames, sizeof(names));
			return names;
		}

		bool AppendAnimationPath(RE::hkbCharacterStringData& a_stringData, std::string_view a_path)
		{
			auto* alloc = RE::hkContainerHeapAllocator::GetSingleton();
			if (!alloc) {
				return false;
			}

			auto names = ReadAnimationNames(a_stringData);
			constexpr std::uint32_t capacityMask = 0x3FFFFFFFu;
			constexpr std::uint32_t dontDealloc = 0x80000000u;
			constexpr auto elementSize = static_cast<std::int32_t>(sizeof(RE::hkStringPtr));
			const auto oldCap = static_cast<std::int32_t>(names.capacityAndFlags & capacityMask);

			if (names.size < 0 || names.size >= (std::numeric_limits<std::int16_t>::max)() ||
				names.size > oldCap || (oldCap > 0 && !names.data)) {
				return false;
			}

			const char* str = AllocArenaString(a_path);
			if (names.size == oldCap) {
				const auto newCap = (std::max)(oldCap * 2, names.size + 64);
				std::int32_t bytes = newCap * elementSize;
				auto* newMem = static_cast<RE::hkStringPtr*>(alloc->BufAlloc(bytes));
				if (!newMem) {
					return false;
				}
				if (names.data) {
					std::memcpy(newMem, names.data, static_cast<std::size_t>(names.size) * elementSize);
					if ((names.capacityAndFlags & dontDealloc) == 0) {
						alloc->BufFree(names.data, oldCap * elementSize);
					}
				}
				names.data = newMem;
				names.capacityAndFlags = static_cast<std::uint32_t>(bytes / elementSize);
			}

			std::memcpy(&names.data[names.size++], &str, sizeof(str));
			std::memcpy(&a_stringData.animationNames, &names, sizeof(names));
			return true;
		}

		const ProjectClipRegistry* CurrentRegistry(const RE::hkbCharacterStringData* a_sd)
		{
			if (!a_sd) {
				return nullptr;
			}
			const auto it = g_projectRegistries.find(a_sd);
			if (it == g_projectRegistries.end()) {
				return nullptr;
			}
			const auto& reg = it->second;
			const auto names = ReadAnimationNames(*a_sd);
			if (names.data == reg.namesData && names.size == reg.namesSize) {
				return &reg;
			}
			auto same = [](const char* s, const std::string& want) { return s ? want == s : want.empty(); };
			if (reg.namesSize > 0 && names.data && names.size >= reg.namesSize &&
				same(SafeHkCStr(a_sd->name), reg.projectName) &&
				same(SafeHkCStr(names.data[0]), reg.firstName) &&
				same(SafeHkCStr(names.data[reg.namesSize - 1]), reg.lastName)) {
				return &reg;
			}
			return nullptr;
		}

		RE::hkbAnimationBindingSet* GetBindingSet(const RE::hkbCharacter& a_character)
		{
			if (auto* activeSet = a_character.animationBindingSet.get()) {
				return static_cast<RE::hkbAnimationBindingSet*>(activeSet);
			}
			return a_character.setup ? a_character.setup->animationBindingSet.get() : nullptr;
		}

		RE::hkaAnimationBinding* GetLoadedBinding(const RE::hkbAnimationBindingSet& a_set, std::uint16_t a_index)
		{
			if (a_index >= a_set.bindings.size()) {
				return nullptr;
			}
			auto* entry = reinterpret_cast<const std::uint8_t*>(a_set.bindings[a_index]);
			return entry ? *reinterpret_cast<RE::hkaAnimationBinding* const*>(entry + 0x10) : nullptr;
		}

		RE::AnimationFileManagerSingleton* GetAnimFileManager()
		{
			REL::Relocation<RE::AnimationFileManagerSingleton**> singleton{ RELOCATION_ID(520994, 407512) };
			return *singleton.get();
		}

		void InitClipBuffer(PersistentClipLoader& a_entry)
		{
			a_entry.clipBuf.fill(std::byte{ 0 });
			const float speed = 1.0f;
			const std::uint8_t mode = 1;
			std::memcpy(a_entry.clipBuf.data() + offsetof(RE::hkbClipGenerator, playbackSpeed), &speed, sizeof(speed));
			std::memcpy(a_entry.clipBuf.data() + offsetof(RE::hkbClipGenerator, animationBindingIndex), &a_entry.index, sizeof(a_entry.index));
			std::memcpy(a_entry.clipBuf.data() + offsetof(RE::hkbClipGenerator, mode), &mode, sizeof(mode));

			if (a_entry.graph) {
				auto* bgRef = *reinterpret_cast<RE::hkReferencedObject* const*>(
					reinterpret_cast<const std::uint8_t*>(&a_entry.graph->characterInstance) + 0x58);
				if (bgRef) {
					bgRef->AddReference();
					std::memcpy(a_entry.clipBuf.data() + 0x108, &bgRef, sizeof(bgRef));
				}
			}
		}

		void EnqueueOnMainThread(PersistentClipLoader& a_entry)
		{
			auto* manager = GetAnimFileManager();
			if (!manager || !a_entry.graph) {
				return;
			}
			std::uint64_t userData = 0;
			std::memcpy(&userData, a_entry.clipBuf.data() + 0x30, sizeof(userData));
			if (userData != 0) {
				return;
			}

			using QueueFn = std::int32_t (*)(RE::AnimationFileManagerSingleton*, const RE::hkbContext&,
				RE::hkbClipGenerator*, RE::BSSynchronizedClipGenerator*);
			const auto queue = reinterpret_cast<QueueFn>((*reinterpret_cast<const std::uintptr_t* const*>(manager))[1]);
			alignas(RE::hkbContext) std::array<std::byte, sizeof(RE::hkbContext)> context{};
			auto* characterPtr = &a_entry.graph->characterInstance;
			std::memcpy(context.data(), &characterPtr, sizeof(characterPtr));
			const auto& ctx = *reinterpret_cast<const RE::hkbContext*>(context.data());
			queue(manager, ctx, reinterpret_cast<RE::hkbClipGenerator*>(a_entry.clipBuf.data()), nullptr);
		}

		bool PollEntryOnMainThread(PersistentClipLoader& a_entry)
		{
			if (a_entry.loaded) {
				return true;
			}
			if (!a_entry.polled) {
				a_entry.polled = true;
				a_entry.firstPoll = std::chrono::steady_clock::now();
			}
			if (!a_entry.graph) {
				a_entry.stage = 1;
				return false;
			}
			auto& character = a_entry.graph->characterInstance;
			auto* data = character.setup ? character.setup->data.get() : nullptr;
			if (character.behaviorGraph.get() != a_entry.root || !data || data->stringData.get() != a_entry.sd) {
				a_entry.stage = 2;
				return false;
			}
			auto* set = GetBindingSet(character);
			if (!set || a_entry.index >= set->bindings.size()) {
				a_entry.stage = 3;
				return false;
			}

			if (auto* existing = GetLoadedBinding(*set, a_entry.index)) {
				std::unique_lock lk(g_bindMutex);
				g_pinnedBindings[set][a_entry.index].reset(existing);
				if (auto qIt = g_queuedMissingBindings.find(set); qIt != g_queuedMissingBindings.end()) {
					qIt->second.erase(a_entry.index);
				}
				a_entry.loaded = true;
				return true;
			}

			std::uint64_t userData = 0;
			std::memcpy(&userData, a_entry.clipBuf.data() + 0x30, sizeof(userData));
			if (userData == 0) {
				EnqueueOnMainThread(a_entry);
				std::memcpy(&userData, a_entry.clipBuf.data() + 0x30, sizeof(userData));
			}

			a_entry.lastUserData = userData;
			if (userData != 8) {
				a_entry.stage = 4;
			}
			if (userData == 8) {
				if (auto* manager = GetAnimFileManager()) {
					using LoadFn = bool (*)(RE::AnimationFileManagerSingleton*, const RE::hkbContext&,
						RE::hkbClipGenerator*, RE::BSSynchronizedClipGenerator*);
					const auto load = reinterpret_cast<LoadFn>((*reinterpret_cast<const std::uintptr_t* const*>(manager))[2]);
					alignas(RE::hkbContext) std::array<std::byte, sizeof(RE::hkbContext)> context{};
					auto* characterPtr = &character;
					std::memcpy(context.data(), &characterPtr, sizeof(characterPtr));
					const auto& ctx = *reinterpret_cast<const RE::hkbContext*>(context.data());
					++a_entry.loadCalls;
					a_entry.stage = load(manager, ctx, reinterpret_cast<RE::hkbClipGenerator*>(a_entry.clipBuf.data()), nullptr) ? 6 : 5;
				}
			}

			if (auto* loadedBinding = GetLoadedBinding(*set, a_entry.index)) {
				std::unique_lock lk(g_bindMutex);
				g_pinnedBindings[set][a_entry.index].reset(loadedBinding);
				if (auto qIt = g_queuedMissingBindings.find(set); qIt != g_queuedMissingBindings.end()) {
					qIt->second.erase(a_entry.index);
				}
				a_entry.loaded = true;
				return true;
			}
			return false;
		}

		void CleanupLoader(PersistentClipLoader& a_entry)
		{
			std::uint64_t userData = 0;
			std::memcpy(&userData, a_entry.clipBuf.data() + 0x30, sizeof(userData));
			RE::hkReferencedObject* bgRef = nullptr;
			std::memcpy(&bgRef, a_entry.clipBuf.data() + 0x108, sizeof(bgRef));
			if (userData != 0 && bgRef != nullptr) {
				if (auto* manager = GetAnimFileManager()) {
					using UnloadFn = void (*)(RE::AnimationFileManagerSingleton*, const RE::hkbContext&,
						RE::hkbClipGenerator*, RE::BSSynchronizedClipGenerator*);
					const auto unload = reinterpret_cast<UnloadFn>((*reinterpret_cast<const std::uintptr_t* const*>(manager))[3]);
					alignas(RE::hkbCharacter) std::array<std::byte, sizeof(RE::hkbCharacter)> charStub{};
					std::memcpy(charStub.data() + 0x58, &bgRef, sizeof(bgRef));
					alignas(RE::hkbContext) std::array<std::byte, sizeof(RE::hkbContext)> context{};
					auto* characterPtr = reinterpret_cast<RE::hkbCharacter*>(charStub.data());
					std::memcpy(context.data(), &characterPtr, sizeof(characterPtr));
					const auto& ctx = *reinterpret_cast<const RE::hkbContext*>(context.data());
					unload(manager, ctx, reinterpret_cast<RE::hkbClipGenerator*>(a_entry.clipBuf.data()), nullptr);
				}
			}
			for (const std::size_t off : { std::size_t{ 0x108 }, std::size_t{ 0x88 }, std::size_t{ 0x50 } }) {
				RE::hkReferencedObject* ref = nullptr;
				std::memcpy(&ref, a_entry.clipBuf.data() + off, sizeof(ref));
				if (ref) {
					RE::hkReferencedObject* zero = nullptr;
					std::memcpy(a_entry.clipBuf.data() + off, &zero, sizeof(zero));
					ref->RemoveReference();
				}
			}
		}

		void RegisterCustomClipLoadersOnMainThread(
			const RE::BSTSmartPointer<RE::BShkbAnimationGraph>& a_graph,
			const RE::hkbBehaviorGraph* a_root,
			const RE::hkbCharacterStringData* a_sd,
			const std::vector<std::uint16_t>& a_indices)
		{
			if (!a_graph || !a_root || !a_sd) {
				return;
			}
			auto& current = a_graph->characterInstance;
			auto* data = current.setup ? current.setup->data.get() : nullptr;
			if (current.behaviorGraph.get() != a_root || !data || data->stringData.get() != a_sd) {
				logger::warn("DodgeClipLoader: RegisterCustomClipLoadersOnMainThread graph/sd mismatch");
				return;
			}
			auto* set = GetBindingSet(current);
			if (!set) {
				logger::warn("DodgeClipLoader: RegisterCustomClipLoadersOnMainThread skipped (no binding set)");
				return;
			}

			std::size_t newlyAdded = 0;
			{
				std::lock_guard lk(g_loaderMutex);
				for (const auto index : a_indices) {
					if (index >= set->bindings.size()) {
						logger::warn("DodgeClipLoader: index {} >= bindings.size() {}", index, set->bindings.size());
						continue;
					}
					bool exists = false;
					for (const auto& existing : g_persistentLoaders) {
						if (existing && existing->root == a_root && existing->sd == a_sd && existing->index == index) {
							exists = true;
							break;
						}
					}
					if (exists) {
						continue;
					}
					auto loader = std::make_unique<PersistentClipLoader>();
					loader->graph = a_graph;
					loader->root = a_root;
					loader->sd = a_sd;
					loader->set = set;
					loader->index = index;
					InitClipBuffer(*loader);
					EnqueueOnMainThread(*loader);
					g_persistentLoaders.push_back(std::move(loader));
					++newlyAdded;
				}
			}
			if (newlyAdded > 0) {
				logger::info("DodgeClipLoader: Queued {} dodge animation clips for preload", newlyAdded);
			}
		}

		void HookedLoadClips(
			RE::hkbCharacterStringData* a_stringData,
			RE::hkbAnimationBindingSet* a_bindingSet,
			void* a_arg3,
			RE::hkbBehaviorGraph* a_behaviorGraph,
			const char* a_projectName,
			void* a_scatterTable,
			std::uintptr_t a_arg7)
		{
			std::int32_t vanillaCount = 0;
			if (a_stringData) {
				vanillaCount = ReadAnimationNames(*a_stringData).size;
			}

			bool characterProject = false;
			if (a_stringData && a_projectName) {
				const auto path = ToLowerBackslash(a_projectName);
				const auto* name = SafeHkCStr(a_stringData->name);
				const auto project = name ? ToLowerBackslash(name) : std::string{};
				const bool is1P = path.find("_1stperson") != std::string::npos || project.find("firstperson") != std::string::npos;
				const bool isHuman3P = !is1P && (project.find("defaultmale") != std::string::npos ||
					project.find("defaultfemale") != std::string::npos ||
					path.find("defaultmale") != std::string::npos ||
					path.find("defaultfemale") != std::string::npos);
				characterProject = isHuman3P;

				if (isHuman3P) {
					std::unique_lock lk(g_bindMutex);
					std::unordered_set<std::string> existing;
					const auto names = ReadAnimationNames(*a_stringData);
					for (std::int32_t i = 0; i < names.size; ++i) {
						if (auto* cs = SafeHkCStr(names.data[i])) {
							existing.insert(ToLowerBackslash(cs));
						}
					}
					std::int32_t added = 0;
					for (const auto& p : g_customClips) {
						const std::string lo = ToLowerBackslash(p);
						if (!existing.contains(lo) && AppendAnimationPath(*a_stringData, p)) {
							existing.insert(lo);
							++added;
						}
					}
					if (added > 0) {
						logger::info("DodgeClipLoader ({}): vanilla={} registered {} dodge clips (total={})",
							name ? name : a_projectName, vanillaCount, added, ReadAnimationNames(*a_stringData).size);
					}
				}
			}

			g_origLoadClips(a_stringData, a_bindingSet, a_arg3, a_behaviorGraph, a_projectName, a_scatterTable, a_arg7);

			if (a_stringData) {
				std::unique_lock lk(g_bindMutex);
				if (a_bindingSet) {
					g_pinnedBindings.erase(a_bindingSet);
					g_queuedMissingBindings.erase(a_bindingSet);
				}
				auto& reg = g_projectRegistries[a_stringData];
				reg.allByRelPath.clear();

				const auto names = ReadAnimationNames(*a_stringData);
				auto copyName = [](const RE::hkStringPtr& s) {
					const char* p = SafeHkCStr(s);
					return p ? std::string(p) : std::string{};
				};
				reg.namesData = names.data;
				reg.namesSize = names.size;
				reg.projectName = SafeHkCStr(a_stringData->name) ? SafeHkCStr(a_stringData->name) : "";
				reg.firstName = names.size > 0 && names.data ? copyName(names.data[0]) : std::string{};
				reg.lastName = names.size > 0 && names.data ? copyName(names.data[names.size - 1]) : std::string{};
				reg.characterProject = characterProject;
				for (std::int32_t i = 0; i < names.size && i < (std::numeric_limits<std::int16_t>::max)(); ++i) {
					if (auto* cs = SafeHkCStr(names.data[i])) {
						reg.allByRelPath[ToLowerBackslash(cs)] = static_cast<std::uint16_t>(i);
					}
				}
			}
		}

		FnLoadClips InstallVerifiedCall(std::uintptr_t a_callAddr, std::uintptr_t a_expectedCallee, FnLoadClips a_hook)
		{
			const auto* bytes = reinterpret_cast<const std::uint8_t*>(a_callAddr);
			if (bytes[0] != 0xE8) {
				logger::error("DodgeClipLoader: expected E8 call at {:X}, found {:02X}", a_callAddr, bytes[0]);
				return nullptr;
			}
			std::int32_t rel32 = 0;
			std::memcpy(&rel32, bytes + 1, sizeof(rel32));
			const std::uintptr_t actualCallee = a_callAddr + 5 + static_cast<std::intptr_t>(rel32);
			if (actualCallee != a_expectedCallee) {
				logger::info("DodgeClipLoader: chaining call at {:X} onto existing hook {:X} (vanilla {:X})",
					a_callAddr, actualCallee, a_expectedCallee);
			}
			auto& trampoline = SKSE::GetTrampoline();
			const std::uintptr_t orig = trampoline.write_call<5>(a_callAddr, a_hook);
			return reinterpret_cast<FnLoadClips>(orig);
		}
	}

	void Install()
	{
		g_customClips.clear();
		g_customClips.emplace_back(kVanillaRollClip);
		for (const auto* p : kStepClips8) {
			g_customClips.emplace_back(p);
		}
		for (const auto* p : kRollClips8) {
			g_customClips.emplace_back(p);
		}
		ScanCustomDodgePacks();
		for (const auto& pack : g_scannedPacks) {
			for (const auto& rel : pack.clips) {
				if (!rel.empty()) {
					g_customClips.emplace_back(rel);
				}
			}
		}

		std::size_t missingCount = 0;
		const std::filesystem::path dataRoot = "Data\\meshes\\actors\\character";
		std::error_code ec;
		for (const auto& rel : g_customClips) {
			if (ToLowerBackslash(rel) == kVanillaRollClip) {
				continue;
			}
			if (!std::filesystem::exists(dataRoot / rel, ec)) {
				++missingCount;
				logger::warn("DodgeClipLoader: missing clip on disk: {}", (dataRoot / rel).string());
			}
		}
		if (missingCount == 0) {
			logger::info("DodgeClipLoader: verified all 16 OAR dodge HKX files on disk.");
		}

		REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(63028, 63846) };
		REL::Relocation<std::uintptr_t> callee{ RELOCATION_ID(63032, 63950) };
		const std::uintptr_t callAddr = target.address() + REL::Relocate(0x8D, 0x101);
		g_origLoadClips = InstallVerifiedCall(callAddr, callee.address(), &HookedLoadClips);
		if (g_origLoadClips) {
			logger::info("DodgeClipLoader: LoadClips hook installed successfully.");
		}
	}

	void ScheduleCustomClipPreload(RE::BShkbAnimationGraph& a_graph)
	{
		if (!g_origLoadClips) {
			return;
		}
		auto* tasks = SKSE::GetTaskInterface();
		auto& character = a_graph.characterInstance;
		auto* root = character.behaviorGraph.get();
		auto* data = character.setup ? character.setup->data.get() : nullptr;
		auto* sd = data ? data->stringData.get() : nullptr;
		if (!tasks || !root || !sd) {
			logger::warn("DodgeClipLoader: ScheduleCustomClipPreload missing tasks={} root={} sd={}",
				tasks != nullptr, root != nullptr, sd != nullptr);
			return;
		}

		std::vector<std::uint16_t> toLoad;
		{
			std::shared_lock lk(g_bindMutex);
			if (g_preloadedGraphs.contains(root)) {
				return;
			}
			const auto* reg = CurrentRegistry(sd);
			if (!reg || !reg->characterProject) {
				static std::unordered_set<const RE::hkbBehaviorGraph*> s_skipLogged;
				if (s_skipLogged.insert(root).second) {
					logger::warn("DodgeClipLoader: ScheduleCustomClipPreload skipped (reg={}, charProj={})",
						reg != nullptr, reg ? reg->characterProject : false);
				}
				return;
			}
		}
		{
			std::unique_lock lk(g_bindMutex);
			if (g_preloadedGraphs.contains(root)) {
				return;
			}
			const auto* reg = CurrentRegistry(sd);
			if (!reg || !reg->characterProject) {
				return;
			}
			g_preloadedGraphs.insert(root);
			for (const auto& path : g_customClips) {
				const auto it = reg->allByRelPath.find(ToLowerBackslash(path));
				if (it != reg->allByRelPath.end()) {
					toLoad.push_back(it->second);
				}
			}
		}

		if (toLoad.empty()) {
			logger::warn("DodgeClipLoader: ScheduleCustomClipPreload found 0 matching indices in registry.");
			return;
		}

		logger::info("DodgeClipLoader: scheduling preload of {} clips on main thread (root={:X})",
			toLoad.size(), reinterpret_cast<std::uintptr_t>(root));
		RE::BSTSmartPointer<RE::BShkbAnimationGraph> graphPtr(&a_graph);
		tasks->AddTask([graphPtr, root, sd, indices = std::move(toLoad)]() {
			RegisterCustomClipLoadersOnMainThread(graphPtr, root, sd, indices);
		});
	}

	void PollPendingLoads()
	{
		std::unique_lock lk(g_loaderMutex);
		if (g_persistentLoaders.empty()) {
			return;
		}

		std::unordered_map<const RE::hkbBehaviorGraph*, std::pair<std::size_t, std::size_t>> graphProgress;
		for (const auto& entry : g_persistentLoaders) {
			if (!entry) {
				continue;
			}
			PollEntryOnMainThread(*entry);
			auto& prog = graphProgress[entry->root];
			++prog.first;
			if (entry->loaded) {
				++prog.second;
			}
		}

		for (const auto& [root, prog] : graphProgress) {
			if (prog.first > 0 && prog.second == prog.first && g_loggedLoadedGraphs.insert(root).second) {
				logger::info("DodgeClipLoader: Loaded and pinned {}/{} dodge bindings.", prog.second, prog.first);
			}
		}

		std::vector<std::unique_ptr<PersistentClipLoader>> released;
		std::vector<const RE::hkbBehaviorGraph*> forgottenRoots;
		static std::uint32_t s_pruneTick = 0;
		if ((++s_pruneTick & 31) == 0) {
			std::unordered_map<const RE::BShkbAnimationGraph*, std::uint32_t> ourRefs;
			for (const auto& entry : g_persistentLoaders) {
				if (entry && entry->graph) {
					++ourRefs[entry->graph.get()];
				}
			}
			const auto now = std::chrono::steady_clock::now();
			auto done = [&](const PersistentClipLoader& e) {
				if (!e.graph) {
					return true;
				}
				const RE::BSIntrusiveRefCounted& counted = *e.graph;
				if (*reinterpret_cast<const volatile std::uint32_t*>(&counted) <= ourRefs[e.graph.get()]) {
					return true;
				}
				return !e.loaded && (e.stage == 1 || e.stage == 2) && e.polled && now - e.firstPoll > std::chrono::seconds(2);
			};
			if (std::any_of(g_persistentLoaders.begin(), g_persistentLoaders.end(), [&](const auto& e) { return !e || done(*e); })) {
				std::vector<std::unique_ptr<PersistentClipLoader>> kept;
				kept.reserve(g_persistentLoaders.size());
				for (auto& entry : g_persistentLoaders) {
					if (!entry) {
						continue;
					}
					(done(*entry) ? released : kept).push_back(std::move(entry));
				}
				g_persistentLoaders = std::move(kept);
				for (const auto& e : released) {
					const bool rootInUse = std::any_of(g_persistentLoaders.begin(), g_persistentLoaders.end(),
						[&](const auto& k) { return k->root == e->root; });
					if (!rootInUse && std::find(forgottenRoots.begin(), forgottenRoots.end(), e->root) == forgottenRoots.end()) {
						forgottenRoots.push_back(e->root);
						g_loggedLoadedGraphs.erase(e->root);
					}
				}
			}
		}
		lk.unlock();

		if (released.empty()) {
			return;
		}
		{
			std::unique_lock bindLock(g_bindMutex);
			for (const auto* r : forgottenRoots) {
				g_preloadedGraphs.erase(r);
			}
			for (const auto& e : released) {
				if (e->loaded) {
					continue;
				}
				if (auto q = g_queuedMissingBindings.find(e->set); q != g_queuedMissingBindings.end()) {
					q->second.erase(e->index);
				}
			}
		}
		for (auto& e : released) {
			CleanupLoader(*e);
		}
		released.clear();
	}

	void ResetState()
	{
		std::vector<std::unique_ptr<PersistentClipLoader>> oldLoaders;
		{
			std::lock_guard lk(g_loaderMutex);
			oldLoaders = std::move(g_persistentLoaders);
			g_loggedLoadedGraphs.clear();
		}
		for (auto& entry : oldLoaders) {
			if (entry) {
				CleanupLoader(*entry);
			}
		}
		oldLoaders.clear();
		{
			std::unique_lock lk(g_bindMutex);
			g_preloadedGraphs.clear();
			g_pinnedBindings.clear();
			g_queuedMissingBindings.clear();
		}
	}

	const RE::hkaAnimationBinding* FindLoadedAnimation(const RE::hkbContext& a_ctx, std::string_view a_relHkxPath)
	{
		if (!a_ctx.character || !a_ctx.character->setup) {
			return nullptr;
		}
		auto* data = a_ctx.character->setup->data.get();
		auto* sd = data ? data->stringData.get() : nullptr;
		auto* set = GetBindingSet(*a_ctx.character);
		if (!sd || !set) {
			return nullptr;
		}

		const std::string key = ToLowerBackslash(a_relHkxPath);
		std::uint16_t idx = static_cast<std::uint16_t>(-1);
		{
			std::shared_lock lk(g_bindMutex);
			if (const auto* reg = CurrentRegistry(sd)) {
				if (const auto it = reg->allByRelPath.find(key); it != reg->allByRelPath.end()) {
					idx = it->second;
				}
			}
			if (idx == static_cast<std::uint16_t>(-1)) {
				return nullptr;
			}
			if (const auto pIt = g_pinnedBindings.find(set); pIt != g_pinnedBindings.end()) {
				if (const auto bIt = pIt->second.find(idx); bIt != pIt->second.end()) {
					return bIt->second.get();
				}
			}
		}

		if (auto* loaded = GetLoadedBinding(*set, idx)) {
			std::unique_lock lk(g_bindMutex);
			g_pinnedBindings[set][idx].reset(loaded);
			return loaded;
		}
		return nullptr;
	}

	int GetScannedPackCount()
	{
		return static_cast<int>(g_scannedPacks.size());
	}

	const ScannedDodgePack* GetScannedPack(int a_index)
	{
		if (a_index < 0 || a_index >= static_cast<int>(g_scannedPacks.size())) {
			return nullptr;
		}
		return &g_scannedPacks[a_index];
	}

	int FindScannedPackIndex(std::string_view a_id)
	{
		if (a_id.empty()) return -1;
		for (int i = 0; i < static_cast<int>(g_scannedPacks.size()); ++i) {
			if (g_scannedPacks[i].id == a_id) {
				return i;
			}
		}
		return -1;
	}

	const char* GetClipForStyle(int a_style, std::size_t a_dir8)
	{
		const std::size_t d = a_dir8 % 8;
		if (a_style == 4) return kVanillaRollClip;
		if (a_style == 6) return kStepClips8[d];
		if (a_style == 7) return kRollClips8[d];
		if (a_style >= 8) {
			const int packIdx = a_style - 8;
			if (packIdx >= 0 && packIdx < static_cast<int>(g_scannedPacks.size())) {
				return g_scannedPacks[packIdx].clips[d].c_str();
			}
		}
		return nullptr;
	}
}
