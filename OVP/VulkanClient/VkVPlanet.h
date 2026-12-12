// ==============================================================
// VkVPlanet.h
// Visual representation of a planetary body in Vulkan 1.3
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#ifndef __VKCLIENT_VKVPLANET_H
#define __VKCLIENT_VKVPLANET_H

#include "VkVObject.h"
#include "VkPlanetRenderer.h"
#include "VkTileMgr2.h"
#include "VkSpherePatch.h"
#include <memory>

class VkSurfManager2;
class VkCloudManager2;
class VkSurfNative;

/**
 * \brief Visual representation of a planet or moon with v2 surface/cloud quadtree engines
 * and distant albedo billboard dot fallback.
 */
class VkVPlanet : public VkVObject {
public:
	VkVPlanet(OBJHANDLE _hObj, const VkScene *scene);
	~VkVPlanet() override;

	static void GlobalInit(oapi::VulkanClient *gc);
	static void GlobalExit(oapi::VulkanClient *gc);

	void Activate(bool isactive) override;
	bool Update(bool bMainScene) override;
	void CheckResolution() override;
	bool GetMinMaxDistance(float *zmin, float *zmax, float *dmin) override;
	void PrepareRender(VkCommandBuffer cmd, uint32_t frameIdx, bool internalPass) override;
	bool Render(VkCommandBuffer cmd) override;
	void RenderDot(VkCommandBuffer cmd) override;

	bool GetElevation(double lng, double lat, double *outElev) const;

	VkSurfManager2 *SurfMgr2() const { return surfmgr2.get(); }
	VkCloudManager2 *CloudMgr2() const { return cloudmgr2.get(); }

	const VkPlanetDrawUBO &FrameUBO() const { return frameUBO; }
	bool HasTextures() const { return bHasTextures; }
	bool IsUseZBuf() const { return bUseZBuf; }
	bool IsSpherical() const { return bSpherical; }
	bool ShouldRenderDot() const { return renderpix; }
	double GetTileBBExcess() const { return rprm.horizon_minrad > 0.0 ? tilebbExcess : 0.0; }

private:
	void ParsePlanetConfig(const char *fname);
	void LoadAtmoConfig();

	static VkSurfNative *dotTex;
	static VkGpuBuffer dotVb;
	static VkGpuBuffer dotIb;

	std::unique_ptr<VkSurfManager2> surfmgr2;
	std::unique_ptr<VkCloudManager2> cloudmgr2;

	VkPlanetRenderPrm rprm{};
	VkPlanetDrawUBO frameUBO{};

	double minelev = 0.0;
	double maxelev = 0.0;
	double tilebbExcess = 0.0;
	double threshold = 1e16;
	double atmoVisualAlt = 90e3;
	oapi::FVECTOR3 atmoTint{ 0.45f, 0.70f, 1.0f };
	oapi::FVECTOR3 horizonTint{ 0.85f, 0.48f, 0.25f };
	float trGamma = 1.0f;
	float trExpo = 1.0f;
	int tilever = 2;
	int patchres = 0;
	DWORD physicsPatchRes = 8;
	DWORD maxPatchRes = 12;

	bool bAtm = false;
	bool bHasTextures = true;
	bool renderpix = false;
	bool bUseZBuf = true;
	bool bSpherical = false;
};

#endif // !__VKCLIENT_VKVPLANET_H
