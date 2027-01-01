#include "pch.h"
#include "DodgePoseEngine.h"
#include "DodgeClipLoader.h"
#include "Mebeblockin.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace DodgePoseEngine
{
	namespace
	{
		using namespace std::chrono_literals;

		namespace HavokLayout
		{
			struct TrackHeader
			{
				std::int16_t  capacity;
				std::int16_t  numData;
				std::int16_t  dataOffset;
				std::int16_t  elementSize;
				float         weight;
				std::uint8_t  flags;
				std::uint8_t  type;
				std::uint16_t pad0E;
			};
			static_assert(sizeof(TrackHeader) == 0x10);

			struct GeneratorOutputTracks
			{
				std::int32_t  numBytes;
				std::int32_t  numTracks;
				std::uint64_t pad08;
				TrackHeader   tracks[3];
			};

			struct hkbGeneratorOutput
			{
				GeneratorOutputTracks* tracks;
				bool                   deleteTracks;
			};
		}

		struct BoneMaskCache
		{
			std::vector<std::uint8_t> nonCamera1P;
			std::vector<std::uint8_t> validBoneMask;
			RE::NiNode*               tagNode{ nullptr };
			std::int16_t              comIdx{ -1 };
			std::int16_t              pelvisIdx{ -1 };
			std::int16_t              spine0Idx{ -1 };
			bool                      isFirstPerson{ false };
			bool                      initialized{ false };
		};

		struct CrossFadeRequest
		{
			std::uint64_t token{ 0 };
			float         duration{ 0.18f };
		};

		struct GraphTransitionState
		{
			using Clock = std::chrono::steady_clock;
			std::vector<RE::hkQsTransform> lastPose;
			std::vector<RE::hkQsTransform> sourcePose;
			Clock::time_point              lastSeen{};
			Clock::time_point              startTime{};
			float                          duration{ 0.18f };
			std::uint64_t                  appliedToken{ 0 };
			std::uint32_t                  lastStateSig{ 0 };
			bool                           hasStateSig{ false };
		};

		std::shared_mutex g_reqMutex;
		DodgePoseRequest  g_playerReq{};

		std::atomic<bool> g_hasExternalBlendMod{ false };
		std::string       g_externalBlendModName{ "None" };
		std::mutex        g_detectMutex;
		std::vector<std::string> g_detectedModReports;
		std::atomic<std::int64_t> g_lastBashTriggerMs{ 0 };
		std::atomic<bool>         g_dodgeFromAttack{ false };
		std::atomic<bool>         g_wasDodgeActive{ false };
		std::atomic<std::int64_t> g_postDodgeSuppressUntilMs{ 0 };

		std::shared_mutex g_maskMutex;
		std::unordered_map<const RE::BShkbAnimationGraph*, std::shared_ptr<BoneMaskCache>> g_masks;

		std::mutex g_fadeMutex;
		std::unordered_map<RE::FormID, CrossFadeRequest> g_fadeRequests;
		std::atomic<std::uint64_t> g_fadeToken{ 1 };

		std::mutex g_transMutex;
		std::unordered_map<const RE::hkbBehaviorGraph*, GraphTransitionState> g_transitions;

		using FnGraphGenerate = void (*)(
			RE::hkbBehaviorGraph*,
			const RE::hkbContext&,
			const HavokLayout::hkbGeneratorOutput**,
			HavokLayout::hkbGeneratorOutput&,
			float);
		FnGraphGenerate g_origGraphGenerate{ nullptr };

		using FnProcessPose = void (*)(RE::BShkbAnimationGraph*, HavokLayout::hkbGeneratorOutput&);
		FnProcessPose g_origProcessPoseA{ nullptr };
		FnProcessPose g_origProcessPoseB{ nullptr };
		FnProcessPose g_vanillaProcessPose{ nullptr };

		RE::BShkbAnimationGraph* GetAnimGraph(const RE::hkbContext& a_ctx)
		{
			if (!a_ctx.character) {
				return nullptr;
			}
			auto* graph = reinterpret_cast<RE::BShkbAnimationGraph*>(
				reinterpret_cast<std::uintptr_t>(a_ctx.character) - offsetof(RE::BShkbAnimationGraph, characterInstance));
			static const auto graphVtable = RE::VTABLE_BShkbAnimationGraph[0].address();
			std::uintptr_t vtable{};
			std::memcpy(&vtable, graph, sizeof(vtable));
			return vtable == graphVtable ? graph : nullptr;
		}

		RE::Actor* HolderActor(const RE::BShkbAnimationGraph* a_ag)
		{
			auto* h = a_ag ? a_ag->holder : nullptr;
			return (h && h->Is(RE::FormType::ActorCharacter)) ? h : nullptr;
		}

		bool IsValidPoseTransform(const RE::hkQsTransform& a_xf)
		{
			for (int i = 0; i < 4; ++i) {
				if (!std::isfinite(a_xf.translation.quad.m128_f32[i]) ||
					!std::isfinite(a_xf.rotation.vec.quad.m128_f32[i]) ||
					!std::isfinite(a_xf.scale.quad.m128_f32[i])) {
					return false;
				}
			}
			const auto& q = a_xf.rotation.vec.quad.m128_f32;
			const float qLenSq = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
			return qLenSq > 0.25f && qLenSq < 4.0f;
		}

		RE::hkQuaternion SlerpQuat(const RE::hkQuaternion& a_q0, const RE::hkQuaternion& a_q1, float a_t)
		{
			const float ax = a_q0.vec.quad.m128_f32[0], ay = a_q0.vec.quad.m128_f32[1],
						az = a_q0.vec.quad.m128_f32[2], aw = a_q0.vec.quad.m128_f32[3];
			float bx = a_q1.vec.quad.m128_f32[0], by = a_q1.vec.quad.m128_f32[1],
				  bz = a_q1.vec.quad.m128_f32[2], bw = a_q1.vec.quad.m128_f32[3];

			float dot = ax * bx + ay * by + az * bz + aw * bw;
			if (dot < 0.0f) {
				bx = -bx; by = -by; bz = -bz; bw = -bw;
				dot = -dot;
			}

			float rx, ry, rz, rw;
			if (dot > 0.9995f) {
				rx = ax + (bx - ax) * a_t;
				ry = ay + (by - ay) * a_t;
				rz = az + (bz - az) * a_t;
				rw = aw + (bw - aw) * a_t;
			} else {
				const float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
				const float theta = theta0 * a_t;
				const float sin0 = std::sin(theta0);
				const float w0 = std::sin(theta0 - theta) / sin0;
				const float w1 = std::sin(theta) / sin0;
				rx = ax * w0 + bx * w1;
				ry = ay * w0 + by * w1;
				rz = az * w0 + bz * w1;
				rw = aw * w0 + bw * w1;
			}
			const float lenSq = rx * rx + ry * ry + rz * rz + rw * rw;
			const float inv = lenSq > 1e-12f ? (1.0f / std::sqrt(lenSq)) : 1.0f;
			RE::hkQuaternion q{};
			q.vec.quad.m128_f32[0] = rx * inv;
			q.vec.quad.m128_f32[1] = ry * inv;
			q.vec.quad.m128_f32[2] = rz * inv;
			q.vec.quad.m128_f32[3] = rw * inv;
			return q;
		}

		RE::hkQuaternion MulQuat(const RE::hkQuaternion& a, const RE::hkQuaternion& b)
		{
			const float ax = a.vec.quad.m128_f32[0], ay = a.vec.quad.m128_f32[1], az = a.vec.quad.m128_f32[2], aw = a.vec.quad.m128_f32[3];
			const float bx = b.vec.quad.m128_f32[0], by = b.vec.quad.m128_f32[1], bz = b.vec.quad.m128_f32[2], bw = b.vec.quad.m128_f32[3];
			RE::hkQuaternion q{};
			q.vec.quad.m128_f32[0] = aw * bx + ax * bw + ay * bz - az * by;
			q.vec.quad.m128_f32[1] = aw * by - ax * bz + ay * bw + az * bx;
			q.vec.quad.m128_f32[2] = aw * bz + ax * by - ay * bx + az * bw;
			q.vec.quad.m128_f32[3] = aw * bw - ax * bx - ay * by - az * bz;
			return q;
		}

		RE::hkQuaternion QuatFromAxisAngle(float ax, float ay, float az, float angleRad)
		{
			const float s = std::sin(angleRad * 0.5f);
			RE::hkQuaternion q{};
			q.vec.quad.m128_f32[0] = ax * s;
			q.vec.quad.m128_f32[1] = ay * s;
			q.vec.quad.m128_f32[2] = az * s;
			q.vec.quad.m128_f32[3] = std::cos(angleRad * 0.5f);
			return q;
		}

		std::shared_ptr<const BoneMaskCache> GetOrBuildMasks(RE::BShkbAnimationGraph* a_ag)
		{
			if (!a_ag) {
				return nullptr;
			}
			const auto n = a_ag->boneNodes.size();
			if (n == 0) {
				return nullptr;
			}
			{
				std::shared_lock lk(g_maskMutex);
				auto it = g_masks.find(a_ag);
				if (it != g_masks.end() && it->second->nonCamera1P.size() == n && it->second->tagNode == a_ag->boneNodes[0].node) {
					return it->second;
				}
			}

			auto cache = std::make_shared<BoneMaskCache>();
			cache->nonCamera1P.assign(n, 0);
			cache->validBoneMask.assign(n, 0);
			cache->tagNode = a_ag->boneNodes[0].node;

			if (a_ag->projectName.c_str()) {
				std::string proj(a_ag->projectName.c_str());
				for (char& c : proj) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
				if (proj.find("firstperson") != std::string::npos) {
					cache->isFirstPerson = true;
				}
			}

			std::vector<std::uint8_t> cameraMask(n, 0);
			cameraMask[0] = 1;

			for (std::uint32_t i = 0; i < n; ++i) {
				auto* node = a_ag->boneNodes[i].node;
				if (!node || !node->name.c_str()) {
					continue;
				}
				std::string_view nm = node->name.c_str();
				if (nm == "NPC COM [COM ]") {
					cache->comIdx = static_cast<std::int16_t>(i);
				} else if (nm == "NPC Pelvis [Pelv]") {
					cache->pelvisIdx = static_cast<std::int16_t>(i);
				} else if (nm == "NPC Spine [Spn0]") {
					cache->spine0Idx = static_cast<std::int16_t>(i);
				} else if (nm == "Camera1st [Cam1]") {
					cameraMask[i] = 1;
					cache->isFirstPerson = true;
				} else if (nm.find("Camera") != std::string_view::npos || nm == "NPC Root [Root]") {
					cameraMask[i] = 1;
				}
			}

			for (std::uint32_t i = 1; i < n; ++i) {
				if (!cameraMask[i]) {
					cache->nonCamera1P[i] = 1;
					cache->validBoneMask[i] = 1;
				}
			}
			cache->initialized = true;

			std::unique_lock lk(g_maskMutex);
			g_masks[a_ag] = cache;
			return cache;
		}

		bool GetTrack2Pose(HavokLayout::hkbGeneratorOutput& a_output, RE::hkQsTransform*& outPose, std::int32_t& outCount)
		{
			const auto* tracks = a_output.tracks;
			constexpr auto poseHeaderEnd = static_cast<std::int32_t>(sizeof(HavokLayout::GeneratorOutputTracks));
			if (!tracks || tracks->numTracks <= 2 || tracks->numBytes < poseHeaderEnd) {
				return false;
			}
			const auto& pose = tracks->tracks[2];
			constexpr auto transformSize = static_cast<std::int32_t>(sizeof(RE::hkQsTransform));
			constexpr std::uint8_t indexedTrackFlags = 0x02 | 0x04;
			if (!(pose.weight > 0.0f) || pose.numData <= 0 || pose.numData > pose.capacity ||
				pose.type != 1 || pose.elementSize != transformSize ||
				(pose.flags & indexedTrackFlags) != 0 || pose.dataOffset < poseHeaderEnd ||
				pose.dataOffset + pose.numData * transformSize > tracks->numBytes) {
				return false;
			}
			const auto address = reinterpret_cast<std::uintptr_t>(tracks) + pose.dataOffset;
			if (address % alignof(RE::hkQsTransform) != 0) {
				return false;
			}
			outPose = reinterpret_cast<RE::hkQsTransform*>(address);
			outCount = pose.numData;
			return true;
		}

		bool SampleBindingIntoPose(
			const RE::hkaAnimationBinding* a_binding,
			float a_sampleTime,
			float a_blendWeight,
			const std::vector<std::uint8_t>* a_mask,
			RE::hkQsTransform* a_dstPose,
			std::int32_t a_numDst,
			float a_normalizedProgress = -1.0f)
		{
			if (a_blendWeight <= 0.001f || !a_dstPose || a_numDst <= 0) {
				return false;
			}
			if (!a_binding || !a_binding->animation) {
				return false;
			}

			auto* anim = a_binding->animation.get();
			const std::int32_t nTrans = anim->numberOfTransformTracks;
			const std::int32_t nFloat = anim->numberOfFloatTracks;
			RE::hkQsTransform tmpTracks[512];
			float tmpFloats[64]{};
			if (nTrans <= 0 || nTrans > static_cast<std::int32_t>(std::size(tmpTracks)) ||
				nFloat < 0 || nFloat > static_cast<std::int32_t>(std::size(tmpFloats))) {
				return false;
			}

			const float rawTime = (a_normalizedProgress >= 0.0f)
				? a_normalizedProgress * (std::max)(0.0f, anim->duration)
				: a_sampleTime;
			const float t = std::clamp(rawTime, 0.0f, (std::max)(0.0f, anim->duration));
			anim->SampleTracks(t, tmpTracks, nFloat > 0 ? tmpFloats : nullptr, nullptr);

			const auto nMap = static_cast<std::int32_t>(a_binding->transformTrackToBoneIndices.size());
			const std::int32_t limit = nMap > 0 ? (std::min)(nTrans, nMap) : nTrans;
			for (std::int32_t tr = 0; tr < limit; ++tr) {
				const auto boneIdx = nMap > 0 ? a_binding->transformTrackToBoneIndices[tr] : tr;
				if (boneIdx <= 0 || boneIdx >= a_numDst) {
					continue;
				}
				if (a_mask && (boneIdx >= static_cast<std::int32_t>(a_mask->size()) || (*a_mask)[boneIdx] == 0)) {
					continue;
				}
				if (!IsValidPoseTransform(tmpTracks[tr])) {
					continue;
				}

				if (a_blendWeight >= 0.999f) {
					a_dstPose[boneIdx] = tmpTracks[tr];
				} else {
					for (int k = 0; k < 4; ++k) {
						a_dstPose[boneIdx].translation.quad.m128_f32[k] +=
							(tmpTracks[tr].translation.quad.m128_f32[k] - a_dstPose[boneIdx].translation.quad.m128_f32[k]) * a_blendWeight;
						a_dstPose[boneIdx].scale.quad.m128_f32[k] +=
							(tmpTracks[tr].scale.quad.m128_f32[k] - a_dstPose[boneIdx].scale.quad.m128_f32[k]) * a_blendWeight;
					}
					a_dstPose[boneIdx].rotation = SlerpQuat(a_dstPose[boneIdx].rotation, tmpTracks[tr].rotation, a_blendWeight);
				}
			}
			return true;
		}

		void ApplyRootCrossFade(
			const RE::hkbBehaviorGraph* a_graph,
			RE::Actor* a_actor,
			const BoneMaskCache& a_masks,
			RE::hkQsTransform* a_pose,
			int a_count,
			bool a_dodgeActive)
		{
			const RE::FormID formID = a_actor->GetFormID();
			CrossFadeRequest fadeReq{};
			{
				std::lock_guard lk(g_fadeMutex);
				if (auto it = g_fadeRequests.find(formID); it != g_fadeRequests.end()) {
					fadeReq = it->second;
				}
			}

			std::uint32_t stateSig = 0;
			if (auto* st = a_actor->AsActorState()) {
				stateSig = (static_cast<std::uint32_t>(st->GetAttackState()) & 0xFu) |
				           (a_actor->IsBlocking() ? 0x10u : 0u) |
				           (st->IsSprinting() ? 0x20u : 0u) |
				           (st->IsSneaking() ? 0x40u : 0u) |
				           (st->IsWeaponDrawn() ? 0x80u : 0u);
			}

			const auto now = GraphTransitionState::Clock::now();
			std::lock_guard lock(g_transMutex);
			if (g_transitions.size() > 256) {
				for (auto it = g_transitions.begin(); it != g_transitions.end();) {
					if (now - it->second.lastSeen > 10s) {
						it = g_transitions.erase(it);
					} else {
						++it;
					}
				}
			}

			auto& state = g_transitions[a_graph];
			const bool sameCount = (a_count == static_cast<int>(state.lastPose.size()));
			const bool freshLast = sameCount && (now - state.lastSeen <= 250ms);

			const bool allowGlobalBlend = Settings::enableMod && Settings::enableAnimBlending &&
			                              !g_hasExternalBlendMod.load(std::memory_order_relaxed);

			if (!freshLast) {
				state.sourcePose.clear();
				state.appliedToken = fadeReq.token;
			} else if (fadeReq.token != state.appliedToken && fadeReq.token != 0) {
				const float rem = !state.sourcePose.empty()
					? (std::max)(0.0f, state.duration - std::chrono::duration<float>(now - state.startTime).count())
					: 0.0f;
				state.sourcePose = state.lastPose;
				state.startTime = now;
				state.duration = std::clamp((std::max)(fadeReq.duration, rem), 0.04f, 0.45f);
				state.appliedToken = fadeReq.token;
			} else if (allowGlobalBlend && !a_dodgeActive &&
			           (now - state.startTime >= 50ms)) {
				const bool stateChanged = state.hasStateSig && (state.lastStateSig != stateSig);
				bool poseSnapped = false;
				if (!stateChanged) {
					for (int i = 1; i < a_count; ++i) {
						if (i >= static_cast<int>(a_masks.validBoneMask.size()) || !a_masks.validBoneMask[i]) {
							continue;
						}
						const auto& q1 = state.lastPose[i].rotation.vec.quad.m128_f32;
						const auto& q2 = a_pose[i].rotation.vec.quad.m128_f32;
						const float dot = std::abs(q1[0] * q2[0] + q1[1] * q2[1] + q1[2] * q2[2] + q1[3] * q2[3]);
						if (dot < 0.992f) {
							poseSnapped = true;
							break;
						}
					}
				}
				if (stateChanged || poseSnapped) {
					state.sourcePose = state.lastPose;
					state.startTime = now;
					state.duration = std::clamp(0.18f * Settings::animBlendMult, 0.04f, 0.65f);
				}
			}
			state.lastStateSig = stateSig;
			state.hasStateSig = true;
			state.lastSeen = now;

			if (!state.sourcePose.empty() && static_cast<int>(state.sourcePose.size()) == a_count) {
				const float t = std::clamp(
					std::chrono::duration<float>(now - state.startTime).count() / (std::max)(0.04f, state.duration),
					0.0f, 1.0f);
				if (t >= 1.0f) {
					state.sourcePose.clear();
				} else {
					const float w = t * t * (3.0f - 2.0f * t);
					for (int i = 1; i < a_count; ++i) {
						if (i >= static_cast<int>(a_masks.validBoneMask.size()) || !a_masks.validBoneMask[i]) {
							continue;
						}
						const auto& from = state.sourcePose[i];
						if (!IsValidPoseTransform(from) || !IsValidPoseTransform(a_pose[i])) {
							continue;
						}
						a_pose[i].rotation = SlerpQuat(from.rotation, a_pose[i].rotation, w);
						for (int axis = 0; axis < 3; ++axis) {
							auto& pos = a_pose[i].translation.quad.m128_f32[axis];
							pos = std::lerp(from.translation.quad.m128_f32[axis], pos, w);
						}
					}
				}
			}
			state.lastPose.assign(a_pose, a_pose + a_count);
		}

		void ApplyDodgePose(
			const RE::hkbContext& a_ctx,
			const DodgePoseRequest& a_req,
			const BoneMaskCache& a_masks,
			RE::hkQsTransform* a_pose,
			std::int32_t a_numBones)
		{
			if (!a_req.dodgeActive || a_req.animStyle == 0 || a_req.animStyle == 5) {
				return;
			}
			// Do not overwrite 1st-person camera/arms with 3rd-person skeleton clips
			if (a_masks.isFirstPerson) {
				return;
			}

			const float dur = (std::max)(0.12f, a_req.duration);
			const float el = std::clamp(a_req.elapsed, 0.0f, dur);
			const std::uint8_t d = a_req.dir8 % 8;

			// Styles 1, 2, 3: Procedural Knee-Dip / Combat Duck (no clip needed)
			if (a_req.animStyle >= 1 && a_req.animStyle <= 3) {
				const float wIn = std::clamp(el / 0.07f, 0.0f, 1.0f);
				const float wOut = 1.0f - std::clamp((el - (dur - 0.12f)) / 0.12f, 0.0f, 1.0f);
				float w = std::clamp(wIn * wOut, 0.0f, 1.0f);
				w = w * w * (3.0f - 2.0f * w);
				if (w <= 0.001f) {
					return;
				}
				const float dipZ = (a_req.animStyle == 3) ? -22.0f : -14.0f;
				const float pitch = (a_req.animStyle == 3) ? 0.35f : 0.18f;
				if (a_masks.comIdx > 0 && a_masks.comIdx < a_numBones) {
					a_pose[a_masks.comIdx].translation.quad.m128_f32[2] += dipZ * w;
				}
				if (a_masks.spine0Idx > 0 && a_masks.spine0Idx < a_numBones) {
					const auto qTilt = QuatFromAxisAngle(1.0f, 0.0f, 0.0f, pitch * w);
					a_pose[a_masks.spine0Idx].rotation = MulQuat(a_pose[a_masks.spine0Idx].rotation, qTilt);
				}
				return;
			}

			const char* relClip = nullptr;
			float sampleTime = el;
			float normProg = -1.0f;
			float wIn = 1.0f;
			float wOut = 1.0f;

			if (a_req.animStyle == 4) {
				// Vanilla Sneak Roll: skip the 0.0-0.14s crouch windup and 0.87-1.0s crouch settle
				relClip = DodgeClipLoader::kVanillaRollClip;
				const float u = std::clamp(el / dur, 0.0f, 1.0f);
				sampleTime = 0.14f + u * (0.866667f - 0.14f);
				wIn = std::clamp(el / 0.05f, 0.0f, 1.0f);
				const float exitStart = (a_req.blendOutStart >= 0.0f) ? a_req.blendOutStart : (std::max)(0.05f, dur - 0.10f);
				const float exitLen = (a_req.blendOutStart >= 0.0f) ? (std::max)(0.04f, a_req.blendOutDur) : 0.10f;
				wOut = (el >= exitStart) ? (1.0f - std::clamp((el - exitStart) / exitLen, 0.0f, 1.0f)) : 1.0f;
			} else if (a_req.animStyle >= 6) {
				// Smooth Step (6), Smooth Roll (7), or Scanned External Dodge Pack (>= 8)
				relClip = DodgeClipLoader::GetClipForStyle(a_req.animStyle, d);
				normProg = std::clamp(el / dur, 0.0f, 1.0f);
				wIn = std::clamp(el / 0.05f, 0.0f, 1.0f);
				const float exitStart = (a_req.blendOutStart >= 0.0f) ? a_req.blendOutStart : (std::max)(0.05f, dur - 0.10f);
				const float exitLen = (a_req.blendOutStart >= 0.0f) ? (std::max)(0.04f, a_req.blendOutDur) : 0.10f;
				wOut = (el >= exitStart) ? (1.0f - std::clamp((el - exitStart) / exitLen, 0.0f, 1.0f)) : 1.0f;
			}

			if (!relClip) {
				return;
			}

			float wFull = std::clamp(wIn * wOut, 0.0f, 1.0f);
			wFull = wFull * wFull * (3.0f - 2.0f * wFull);
			if (wFull <= 0.001f) {
				return;
			}

			const auto* binding = DodgeClipLoader::FindLoadedAnimation(a_ctx, relClip);
			if (binding) {
				SampleBindingIntoPose(binding, sampleTime, wFull, &a_masks.nonCamera1P, a_pose, a_numBones, normProg);
			} else {
				static std::mutex s_missLogMutex;
				static std::string s_lastMiss;
				std::lock_guard lk(s_missLogMutex);
				if (s_lastMiss != relClip) {
					s_lastMiss = relClip;
					logger::warn("DodgePoseEngine: clip binding not loaded yet for '{}'", relClip);
				}
			}
		}

		void HookedGraphGenerate(
			RE::hkbBehaviorGraph* a_graph,
			const RE::hkbContext& a_ctx,
			const HavokLayout::hkbGeneratorOutput** a_activeChildren,
			HavokLayout::hkbGeneratorOutput& a_output,
			float a_timeOffset)
		{
			g_origGraphGenerate(a_graph, a_ctx, a_activeChildren, a_output, a_timeOffset);

			auto* ag = GetAnimGraph(a_ctx);
			auto* actor = HolderActor(ag);
			const bool isPlayer = actor && actor->IsPlayerRef();
			const bool blendNPC = Settings::enableMod && Settings::enableAnimBlending && Settings::animBlendingNPCs;
			if (!actor || (!isPlayer && !blendNPC)) {
				return;
			}

			if (isPlayer) {
				DodgeClipLoader::ScheduleCustomClipPreload(*ag);
			}

			RE::hkQsTransform* pose = nullptr;
			std::int32_t numBones = 0;
			if (!GetTrack2Pose(a_output, pose, numBones)) {
				return;
			}

			const auto masks = GetOrBuildMasks(ag);
			if (!masks || !masks->initialized) {
				return;
			}

			bool dodgeActiveForActor = false;
			if (isPlayer) {
				DodgePoseRequest req{};
				{
					std::shared_lock lk(g_reqMutex);
					req = g_playerReq;
				}
				if (req.dodgeActive && req.formID == actor->GetFormID()) {
					dodgeActiveForActor = true;
					ApplyDodgePose(a_ctx, req, *masks, pose, numBones);
				}
			}

			if (a_graph == a_ctx.character->behaviorGraph.get() && !actor->IsInKillMove()) {
				ApplyRootCrossFade(a_graph, actor, *masks, pose, numBones, dodgeActiveForActor);
			}
		}

		bool IsPlayerBashOverrideActive(RE::Actor* a_actor)
		{
			if (!a_actor) return false;
			if (auto* st = a_actor->AsActorState()) {
				if (st->GetAttackState() == RE::ATTACK_STATE_ENUM::kBash) {
					return true;
				}
			}
			const auto lastMs = g_lastBashTriggerMs.load(std::memory_order_relaxed);
			if (lastMs <= 0) return false;
			const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();
			return (nowMs - lastMs) < 480;
		}

		void HandleProcessPose(RE::BShkbAnimationGraph* a_graph, HavokLayout::hkbGeneratorOutput& a_output, FnProcessPose a_orig)
		{
			if (!a_orig) return;
			if (!g_hasExternalBlendMod.load(std::memory_order_relaxed) ||
			    !a_graph || !a_graph->holder || !a_graph->holder->IsPlayerRef()) {
				a_orig(a_graph, a_output);
				return;
			}

			auto* actor = a_graph->holder;
			if (actor->IsInKillMove() ||
			    (a_graph->rootNode && static_cast<const void*>(a_graph->rootNode) == static_cast<const void*>(actor->Get3D1(true)))) {
				a_orig(a_graph, a_output);
				return;
			}

			DodgePoseRequest req{};
			{
				std::shared_lock lk(g_reqMutex);
				req = g_playerReq;
			}
			const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();
			const bool isDodging = req.dodgeActive && req.formID == actor->GetFormID();
			const bool prevDodging = g_wasDodgeActive.exchange(isDodging, std::memory_order_relaxed);
			if (prevDodging && !isDodging) {
				g_dodgeFromAttack.store(false, std::memory_order_relaxed);
				g_postDodgeSuppressUntilMs.store(nowMs + 600, std::memory_order_relaxed);
			}
			const bool postDodgeTailOverride = (!isDodging && Settings::animBlendingPriority == 0 &&
			                                    nowMs < g_postDodgeSuppressUntilMs.load(std::memory_order_relaxed));
			const bool dodgeOverride = (Settings::animBlendingPriority == 0 && isDodging) || postDodgeTailOverride;
			const bool bashOverride = (Settings::bashPriority == 0 && IsPlayerBashOverrideActive(actor));
			if (!dodgeOverride && !bashOverride) {
				a_orig(a_graph, a_output);
				return;
			}

			RE::hkQsTransform* pose = nullptr;
			std::int32_t numBones = 0;
			std::vector<RE::hkQsTransform> savedPose;
			if (g_vanillaProcessPose && GetTrack2Pose(a_output, pose, numBones) && pose && numBones > 1) {
				savedPose.assign(pose, pose + numBones);
			}

			// Let FreeflowCombat::OnProcessPose tick its clip clock to completion during the dodge
			// instead of freezing it and resuming the attack tail after the dodge ends.
			a_orig(a_graph, a_output);

			if (!savedPose.empty() && g_vanillaProcessPose) {
				RE::hkQsTransform* postPose = nullptr;
				std::int32_t postNumBones = 0;
				if (GetTrack2Pose(a_output, postPose, postNumBones) && postPose &&
				    postNumBones == static_cast<std::int32_t>(savedPose.size())) {
					std::memcpy(postPose, savedPose.data(), static_cast<std::size_t>(postNumBones) * sizeof(RE::hkQsTransform));
					g_vanillaProcessPose(a_graph, a_output);
				}
			}
		}

		void HookedProcessPoseA(RE::BShkbAnimationGraph* a_graph, HavokLayout::hkbGeneratorOutput& a_output)
		{
			HandleProcessPose(a_graph, a_output, g_origProcessPoseA);
		}

		void HookedProcessPoseB(RE::BShkbAnimationGraph* a_graph, HavokLayout::hkbGeneratorOutput& a_output)
		{
			HandleProcessPose(a_graph, a_output, g_origProcessPoseB);
		}
	}

	void Install()
	{
		REL::Relocation<std::uintptr_t> graphVtbl{ RE::VTABLE_hkbBehaviorGraph[0] };
		g_origGraphGenerate = reinterpret_cast<FnGraphGenerate>(graphVtbl.write_vfunc(0x17, &HookedGraphGenerate));
		logger::info("DodgePoseEngine: hkbBehaviorGraph::Generate hook installed.");

		const std::uintptr_t siteA = REL::Module::IsAE()
			? (REL::ID(63566).address() + 0x26)
			: (REL::Module::IsSE() ? (REL::ID(62625).address() + 0x26) : 0);
		if (siteA && *reinterpret_cast<const std::uint8_t*>(siteA) == 0xE8) {
			const auto rel32 = *reinterpret_cast<const std::int32_t*>(siteA + 1);
			g_vanillaProcessPose = reinterpret_cast<FnProcessPose>(siteA + 5 + rel32);
			logger::info("DodgePoseEngine: resolved vanilla BShkbAnimationGraph::ProcessPose at 0x{:X}",
				reinterpret_cast<std::uintptr_t>(g_vanillaProcessPose));
		}
	}

	void InstallProcessPoseHooks()
	{
		static bool s_installed = false;
		if (s_installed || !g_hasExternalBlendMod.load(std::memory_order_acquire)) {
			return;
		}
		s_installed = true;

		auto& trampoline = SKSE::GetTrampoline();
		if (REL::Module::IsAE()) {
			const std::uintptr_t siteA = REL::ID(63566).address() + 0x26;
			const std::uintptr_t siteB = REL::ID(63568).address() + 0x33C;
			g_origProcessPoseA = reinterpret_cast<FnProcessPose>(trampoline.write_call<5>(siteA, &HookedProcessPoseA));
			g_origProcessPoseB = reinterpret_cast<FnProcessPose>(trampoline.write_call<5>(siteB, &HookedProcessPoseB));
			logger::info("DodgePoseEngine: BShkbAnimationGraph::ProcessPose AE hooks installed (kDataLoaded, after external blend mod).");
		} else if (REL::Module::IsSE()) {
			const std::uintptr_t siteA = REL::ID(62625).address() + 0x26;
			g_origProcessPoseA = reinterpret_cast<FnProcessPose>(trampoline.write_call<5>(siteA, &HookedProcessPoseA));
			logger::info("DodgePoseEngine: BShkbAnimationGraph::ProcessPose SE hook installed (kDataLoaded, after external blend mod).");
		}
	}

	void UpdatePlayerSnapshot(const DodgePoseRequest& a_req)
	{
		std::unique_lock lk(g_reqMutex);
		g_playerReq = a_req;
	}

	void NotifyPlayerBash(std::int64_t /*a_nowMs*/)
	{
		const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
		g_lastBashTriggerMs.store(nowMs, std::memory_order_relaxed);
	}

	void NotifyAttackCancelledByDodge()
	{
		g_dodgeFromAttack.store(true, std::memory_order_relaxed);
	}

	void ClearPostDodgeSuppress()
	{
		g_postDodgeSuppressUntilMs.store(0, std::memory_order_relaxed);
	}

	void ClearPlayerSnapshot(RE::FormID a_formID)
	{
		std::unique_lock lk(g_reqMutex);
		if (g_playerReq.formID == a_formID || a_formID == 0) {
			g_playerReq = DodgePoseRequest{};
		}
	}

	void RequestGraphCrossFade(RE::FormID a_formID, float a_durationSec)
	{
		std::lock_guard lk(g_fadeMutex);
		auto& req = g_fadeRequests[a_formID];
		req.token = g_fadeToken.fetch_add(1, std::memory_order_relaxed);
		req.duration = std::clamp(a_durationSec, 0.04f, 0.45f);
	}

	namespace
	{
		std::string ResolveExternalDllFromAddress(std::uintptr_t a_addr)
		{
			if (!a_addr) return {};
			HMODULE hMod = nullptr;
			if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			                        reinterpret_cast<LPCSTR>(a_addr), &hMod) || !hMod) {
				return {};
			}
			char pathBuf[MAX_PATH]{};
			if (GetModuleFileNameA(hMod, pathBuf, MAX_PATH) == 0) {
				return {};
			}
			std::string_view fullPath(pathBuf);
			const size_t slash = fullPath.find_last_of("\\/");
			std::string dllName = (slash != std::string_view::npos) ? std::string(fullPath.substr(slash + 1)) : std::string(fullPath);
			if (_stricmp(dllName.c_str(), "SkyrimSE.exe") == 0 ||
			    _stricmp(dllName.c_str(), "SkyrimVR.exe") == 0 ||
			    _stricmp(dllName.c_str(), "Mebeblockin.dll") == 0 ||
			    _stricmp(dllName.c_str(), "OpenAnimationReplacer.dll") == 0 ||
			    _stricmp(dllName.c_str(), "DynamicAnimationReplacer.dll") == 0 ||
			    _strnicmp(dllName.c_str(), "skse64_", 7) == 0) {
				return {};
			}
			return dllName;
		}

		std::uintptr_t ResolveDirectCallTarget(std::uintptr_t a_site)
		{
			if (!a_site) return 0;
			if (*reinterpret_cast<const std::uint8_t*>(a_site) == 0xE8) {
				const auto rel32 = *reinterpret_cast<const std::int32_t*>(a_site + 1);
				return a_site + 5 + rel32;
			}
			return 0;
		}
	}

	void DetectExternalBlendingMods()
	{
		struct KnownMod {
			const char* dll;
			const char* role;
			bool        triggersPriorityUI;
		};
		static constexpr KnownMod kKnownMods[] = {
			{ "FreeflowCombat.dll",          "Pose / Combat / Stamina / SlowMo", true },
			{ "SimpleAnimationBlending.dll", "Animation Blending",               true },
			{ "AnimationBlending.dll",       "Animation Blending",               true },
			{ "ValhallaCombat.dll",          "Stamina / Block / Parry / Stun",   true },
			{ "BladeAndBlunt.dll",           "Stamina / Block / Combat",         true },
			{ "EldenParry.dll",              "Parry / Block",                    true },
			{ "TK_Dodge_RE.dll",             "Dodge",                            true },
			{ "TKDodge.dll",                 "Dodge",                            true },
			{ "DMCO.dll",                    "Dodge",                            true },
			{ "DodgeFramework.dll",          "Dodge",                            true },
			{ "ChocolatePoise.dll",          "Poise / Stagger",                  true },
			{ "ModernStaggerLock.dll",       "Stagger",                          true },
			{ "MaxsuBlockSpark.dll",         "Block Sparks / Sound",             false },
			{ "Precision.dll",               "Hit Detection / Trails",           false },
			{ "TrueDirectionalMovement.dll", "Directional Movement",             false },
		};

		std::vector<std::pair<std::string, std::string>> found; // dll -> reasons
		auto addFinding = [&](const std::string& a_dll, const std::string& a_reason) {
			if (a_dll.empty()) return;
			for (auto& [dll, reason] : found) {
				if (_stricmp(dll.c_str(), a_dll.c_str()) == 0) {
					if (reason.find(a_reason) == std::string::npos) {
						reason += ", ";
						reason += a_reason;
					}
					return;
				}
			}
			found.emplace_back(a_dll, a_reason);
		};

		std::string primaryMod;
		for (const auto& m : kKnownMods) {
			if (GetModuleHandleA(m.dll) != nullptr) {
				addFinding(m.dll, m.role);
				if (m.triggersPriorityUI && primaryMod.empty()) {
					primaryMod = m.dll;
				}
			}
		}

		// Inspect actual shared hook / vtable targets to catch unknown interfering mods
		if (g_origGraphGenerate) {
			auto dll = ResolveExternalDllFromAddress(reinterpret_cast<std::uintptr_t>(g_origGraphGenerate));
			if (!dll.empty()) {
				addFinding(dll, "Hook: hkbBehaviorGraph::Generate");
				if (primaryMod.empty()) primaryMod = dll;
			}
		}

		if (REL::Module::IsAE()) {
			const auto siteA = REL::ID(63566).address() + 0x26;
			const auto siteB = REL::ID(63568).address() + 0x33C;
			if (auto dllA = ResolveExternalDllFromAddress(ResolveDirectCallTarget(siteA)); !dllA.empty()) {
				addFinding(dllA, "Hook: ProcessPose(A)");
				if (primaryMod.empty()) primaryMod = dllA;
			}
			if (auto dllB = ResolveExternalDllFromAddress(ResolveDirectCallTarget(siteB)); !dllB.empty()) {
				addFinding(dllB, "Hook: ProcessPose(B)");
				if (primaryMod.empty()) primaryMod = dllB;
			}
		} else if (REL::Module::IsSE()) {
			const auto siteA = REL::ID(62625).address() + 0x26;
			if (auto dllA = ResolveExternalDllFromAddress(ResolveDirectCallTarget(siteA)); !dllA.empty()) {
				addFinding(dllA, "Hook: ProcessPose(SE)");
				if (primaryMod.empty()) primaryMod = dllA;
			}
		}

		auto checkVfuncOwner = [&](const REL::VariantID& a_vtblId, std::size_t a_slot, const char* a_hookName) {
			REL::Relocation<std::uintptr_t*> vtbl{ a_vtblId };
			if (auto dll = ResolveExternalDllFromAddress(vtbl.get()[a_slot]); !dll.empty()) {
				addFinding(dll, a_hookName);
			}
		};
		checkVfuncOwner(RE::VTABLE_AttackBlockHandler[0], 0x04, "Hook: AttackBlockHandler::ProcessButton");
		checkVfuncOwner(RE::VTABLE_PlayerCharacter[0], 0xAD, "Hook: PlayerCharacter::Update");
		checkVfuncOwner(RE::VTABLE_bhkCharRigidBodyController[0], 0x07, "Hook: bhkCharRigidBodyController::SetLinearVelocity");

		std::vector<std::string> reports;
		reports.reserve(found.size());
		for (const auto& [dll, reason] : found) {
			std::string line = dll + " (" + reason + ")";
			logger::info("[CompatScan] Detected '{}' -> {}", dll, reason);
			reports.push_back(std::move(line));
		}

		{
			std::lock_guard lk(g_detectMutex);
			g_detectedModReports = std::move(reports);
		}

		if (!primaryMod.empty()) {
			g_externalBlendModName = std::move(primaryMod);
			g_hasExternalBlendMod.store(true, std::memory_order_release);
			logger::info("[CompatScan] Primary interfering mod for priority controls: {}", g_externalBlendModName);
		} else {
			g_externalBlendModName = "None";
			g_hasExternalBlendMod.store(false, std::memory_order_release);
			logger::info("[CompatScan] No interfering combat/pose/stamina/dodge mods detected.");
		}
	}

	bool HasExternalBlendingMod()
	{
		return g_hasExternalBlendMod.load(std::memory_order_acquire);
	}

	const char* GetExternalBlendingModName()
	{
		return g_externalBlendModName.c_str();
	}

	std::vector<std::string> GetDetectedExternalModReports()
	{
		std::lock_guard lk(g_detectMutex);
		return g_detectedModReports;
	}

	void ResetState()
	{
		{
			std::unique_lock lk(g_reqMutex);
			g_playerReq = DodgePoseRequest{};
		}
		{
			std::lock_guard lk(g_fadeMutex);
			g_fadeRequests.clear();
		}
		{
			std::lock_guard lk(g_transMutex);
			g_transitions.clear();
		}
		{
			std::unique_lock lk(g_maskMutex);
			g_masks.clear();
		}
	}
}
