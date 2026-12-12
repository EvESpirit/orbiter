// ==============================================================
// VkPlanetRenderer.h
// Planetary tile pipeline, dynamic UBO ring & texture descriptor cache
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#ifndef __VKCLIENT_VKPLANETRENDERER_H
#define __VKCLIENT_VKPLANETRENDERER_H

#include "VkAPI.h"
#include "VkContext.h"
#include "VkSwapchain.h"
#include "VkSpherePatch.h"
#include "VkVertex.h"
#include "VkMath.h"
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace oapi {
class VulkanClient;
}

/**
 * \brief Pipeline state preset for NewPlanetBasic planetary tile rendering.
 */
enum class VkPlanetPass : uint8_t {
	SurfaceZ = 0,       ///< Depth test on, depth write on, cull back, opaque
	SurfaceNoZ = 1,     ///< Depth test off, depth write off, cull back, opaque
	CloudsAboveZ = 2,   ///< Depth test on, depth write off, cull back, alpha blend
	CloudsAboveNoZ = 3, ///< Depth test off, depth write off, cull back, alpha blend
	CloudsBelow = 4     ///< Depth test off, depth write off, cull none, alpha blend
};

/**
 * \brief Per-tile std140 uniform block matching NewPlanetBasic.vert / NewPlanetBasic.frag.
 */
struct VkPlanetDrawUBO {
	oapi::FMATRIX4 mViewProj;
	oapi::FMATRIX4 mWorld;
	oapi::FVECTOR4 vTexOff;      ///< xy = uv offset, zw = uv scale
	oapi::FVECTOR4 camPos;       ///< xyz = camera pos rel planet [m], w = planetRad [m]
	oapi::FVECTOR4 toSun;        ///< xyz = unit sun dir (world), w = camAlt [m]
	oapi::FVECTOR4 sunColor;     ///< rgb = sun color, w = ambientLevel
	oapi::FVECTOR4 atmoColor;    ///< rgb = sky scatter tint, w = atmoVisualAlt [m]
	oapi::FVECTOR4 horizonColor; ///< rgb = horizon scatter tint, w = trGamma
	oapi::FVECTOR4 flags0;       ///< x = passMode, y = hasTex, z = hasMask, w = bSpherical
	oapi::FVECTOR4 flags1;       ///< x = hasAtmo, y = nightLightScale, z = cloudAlpha, w = trExpo
};
static_assert(sizeof(VkPlanetDrawUBO) == 256, "VkPlanetDrawUBO must match std140 layout");

/**
 * \brief Manages NewPlanetBasic pipelines, dynamic UBO ring buffers, and per-frame
 * (tDiff, tMask) descriptor caches for planetary tiles and cloud layers.
 */
class VkPlanetRenderer {
public:
	VkPlanetRenderer() = default;
	~VkPlanetRenderer();

	VkPlanetRenderer(const VkPlanetRenderer &) = delete;
	VkPlanetRenderer &operator=(const VkPlanetRenderer &) = delete;

	bool Init(oapi::VulkanClient &gc, VkSwapchain &swap);
	void Destroy();

	bool IsInitialized() const { return ctx != nullptr && pipeLayout != VK_NULL_HANDLE; }
	void BeginFrame(uint32_t frameIdx);

	bool DrawTile(
		VkCommandBuffer cmd,
		uint32_t frameIdx,
		VkPlanetPass pass,
		const VkPlanetDrawUBO &ubo,
		VkImageView diffView,
		VkImageView maskView,
		const VkTileMesh &tileMesh);

private:
	struct TexPairKey {
		uint64_t diffHandle = 0;
		uint64_t maskHandle = 0;
		bool operator==(const TexPairKey &o) const
		{
			return diffHandle == o.diffHandle && maskHandle == o.maskHandle;
		}
	};

	struct TexPairKeyHash {
		size_t operator()(const TexPairKey &k) const noexcept
		{
			const size_t h1 = std::hash<uint64_t>{}(k.diffHandle);
			const size_t h2 = std::hash<uint64_t>{}(k.maskHandle);
			return h1 ^ (h2 + 0x9e3779b9u + (h1 << 6) + (h1 >> 2));
		}
	};

	struct UboChunk {
		VkGpuBuffer buf{};
		VkDescriptorSet uboSet = VK_NULL_HANDLE;
		uint32_t capacity = 0;
		uint32_t used = 0;
	};

	struct FrameResources {
		std::vector<UboChunk> uboChunks;
		uint32_t activeChunk = 0;
		std::vector<VkDescriptorPool> texPools;
		uint32_t activeTexPool = 0;
		std::unordered_map<TexPairKey, VkDescriptorSet, TexPairKeyHash> texCache;
	};

	bool CreateSamplersAndLayouts();
	bool EnsurePipelines();
	void DestroyPipelines();
	bool AllocateUboSlot(
		uint32_t frameIdx,
		const VkPlanetDrawUBO &ubo,
		VkDescriptorSet &outUboSet,
		uint32_t &outDynamicOffset);
	bool AddUboChunk(uint32_t frameIdx, uint32_t slotCapacity);
	VkDescriptorSet GetOrCreateTexDescriptorSet(uint32_t frameIdx, VkImageView diffView, VkImageView maskView);
	VkDescriptorPool CreateTexDescriptorPool(uint32_t maxSets) const;
	VkPipeline PipelineForPass(VkPlanetPass pass) const;

	static constexpr uint32_t kInitialUboSlotsPerChunk = 2048;
	static constexpr uint32_t kTexSetsPerPool = 1024;

	oapi::VulkanClient *client = nullptr;
	VkContext *ctx = nullptr;
	VkSwapchain *swapchain = nullptr;

	VkDeviceSize uboStride = 256;
	VkSampler samplerClamp = VK_NULL_HANDLE;

	VkDescriptorSetLayout uboSetLayout = VK_NULL_HANDLE;
	VkDescriptorSetLayout texSetLayout = VK_NULL_HANDLE;
	VkDescriptorPool uboDescPool = VK_NULL_HANDLE;
	VkPipelineLayout pipeLayout = VK_NULL_HANDLE;

	VkPipeline pipeSurfaceZ = VK_NULL_HANDLE;
	VkPipeline pipeSurfaceNoZ = VK_NULL_HANDLE;
	VkPipeline pipeCloudsAboveZ = VK_NULL_HANDLE;
	VkPipeline pipeCloudsAboveNoZ = VK_NULL_HANDLE;
	VkPipeline pipeCloudsBelow = VK_NULL_HANDLE;

	VkFormat cachedColorFmt = VK_FORMAT_UNDEFINED;
	VkFormat cachedDepthFmt = VK_FORMAT_UNDEFINED;
	VkFormat cachedStencilFmt = VK_FORMAT_UNDEFINED;

	std::array<FrameResources, VkSwapchain::kMaxFramesInFlight> frames{};
};

#endif // !__VKCLIENT_VKPLANETRENDERER_H
