#version 450

layout(set = 0, binding = 0) uniform PlanetDrawUBO {
	mat4 mViewProj;
	mat4 mWorld;
	vec4 vTexOff;      // xy = uv offset, zw = uv scale
	vec4 camPos;       // xyz = geocentric camera pos [m], w = planetRad [m]
	vec4 toSun;        // xyz = unit sun direction (world space), w = camAlt [m]
	vec4 sunColor;     // rgb = sun color/intensity, w = ambientLevel
	vec4 atmoColor;    // rgb = Rayleigh/sky scatter tint, w = atmoVisualAlt [m]
	vec4 horizonColor; // rgb = horizon/sunset tint, w = trGamma
	vec4 flags0;       // x = passMode (0=surf, 1=cloudAbove, 2=cloudBelow), y = hasTex, z = hasMask, w = bSpherical
	vec4 flags1;       // x = hasAtmo, y = nightLightScale, z = cloudAlpha, w = trExpo
} ubo;

layout(set = 1, binding = 0) uniform sampler2D tDiff;
layout(set = 1, binding = 1) uniform sampler2D tMask;

layout(location = 0) in vec2 inTexUV;
layout(location = 1) in vec3 inPosW;
layout(location = 2) in vec3 inNrmW;
layout(location = 3) in vec3 inPlGeo;

layout(location = 0) out vec4 outColor;

void main()
{
	vec2 uvSrf = inTexUV * ubo.vTexOff.zw + ubo.vTexOff.xy;
	vec3 vPlN = normalize(inPlGeo);
	vec3 nrmW = normalize(inNrmW);
	vec3 vRay = normalize(-inPosW);
	vec3 toSun = normalize(ubo.toSun.xyz);

	float fDPS = dot(vPlN, toSun);
	float fDNS = dot(nrmW, toSun);
	float fDCN = clamp(dot(vPlN, vRay), 0.0, 1.0);
	float fDRS = dot(-vRay, toSun);

	if (ubo.flags0.x >= 0.5) {
		vec4 cCloud = (ubo.flags0.y > 0.5) ? texture(tDiff, uvSrf) : vec4(1.0);
		float term = smoothstep(-0.14, 0.24, fDPS);
		float sunset = smoothstep(0.28, -0.06, fDPS) * smoothstep(-0.18, 0.04, fDPS);
		vec3 sunTint = mix(ubo.sunColor.rgb, ubo.horizonColor.rgb * 1.15, sunset * 0.60);
		float mie = pow(max(0.0, fDRS), 6.0) * 0.22 * term;

		vec3 cLit = cCloud.rgb * (sunTint * (term * 0.92 + mie) + ubo.atmoColor.rgb * (0.10 * term) + vec3(ubo.sunColor.w));
		if (ubo.flags0.x < 1.5 && ubo.flags1.x > 0.5) {
			float limb = pow(1.0 - fDCN, 3.0) * term;
			cLit = mix(cLit, ubo.atmoColor.rgb * sunTint, clamp(limb * 0.45, 0.0, 0.65));
		}
		outColor = vec4(clamp(cLit, 0.0, 1.0), clamp(cCloud.a * ubo.flags1.z, 0.0, 1.0));
		return;
	}

	vec4 cTex = (ubo.flags0.y > 0.5) ? texture(tDiff, uvSrf) : vec4(0.55, 0.55, 0.55, 1.0);

	float fWater = 0.0;
	vec3 cityLights = vec3(0.0);
	if (ubo.flags0.z > 0.5) {
		vec4 cMsk = texture(tMask, uvSrf);
		fWater = 1.0 - cMsk.a;
		float nightTerm = smoothstep(0.05, -0.14, fDPS);
		cityLights = (cMsk.rgb * cMsk.rgb) * (ubo.flags1.y * nightTerm * 1.6);
	}

	if (ubo.flags1.x > 0.5) {
		float sunVis = smoothstep(-0.10, 0.16, fDPS);
		float slopeLit = max(0.0, fDNS) * smoothstep(-0.08, 0.08, fDPS);
		float landDiff = 0.25 * sunVis + 0.85 * slopeLit;
		float fDiff = mix(landDiff, max(0.0, fDPS), fWater);

		float sunset = smoothstep(0.25, -0.05, fDPS) * smoothstep(-0.15, 0.04, fDPS);
		vec3 sunTint = mix(ubo.sunColor.rgb, ubo.horizonColor.rgb, sunset * 0.55);

		vec3 vH = normalize(vRay + toSun);
		float ndh = max(0.0, dot(nrmW, vH));
		float fresnel = 0.04 + 0.96 * pow(1.0 - max(0.0, dot(nrmW, vRay)), 4.0);
		float spec = fWater * smoothstep(-0.02, 0.10, fDPS) *
			(0.28 * pow(ndh, 36.0) + 0.72 * pow(ndh, 128.0)) * fresnel;

		vec3 cLit = cTex.rgb * (sunTint * fDiff + ubo.atmoColor.rgb * (0.07 * sunVis) + vec3(ubo.sunColor.w));
		cLit += sunTint * spec * 1.15;

		float camAlt = max(0.0, ubo.toSun.w);
		float visAlt = max(ubo.atmoColor.w, 1000.0);
		float spaceBlend = clamp(camAlt / visAlt, 0.0, 1.0);
		float dist = length(inPosW);
		float airMass = pow(1.0 - fDCN, 2.4);
		float dstFog = 1.0 - exp(-dist * 3.5e-6 * (1.0 - 0.75 * spaceBlend));
		float hazeMix = mix(dstFog, airMass * 0.78, spaceBlend);
		vec3 cHaze = mix(ubo.atmoColor.rgb, ubo.horizonColor.rgb, sunset * 0.5) * sunVis;
		cLit = mix(cLit, cHaze, clamp(hazeMix, 0.0, 0.82));
		cLit += cityLights;

		outColor = vec4(clamp(cLit, 0.0, 1.0), 1.0);
	} else {
		float term = smoothstep(-0.04, 0.04, fDPS);
		float ndl = max(0.0, fDNS);
		float lommel = (2.0 * ndl) / max(ndl + fDCN + 0.35, 0.001);
		float opposition = 1.0 + 0.12 * pow(clamp(-fDRS, 0.0, 1.0), 4.0);
		vec3 cLit = cTex.rgb * (ubo.sunColor.rgb * clamp(lommel, 0.0, 1.25) * term * opposition + vec3(ubo.sunColor.w));
		outColor = vec4(clamp(cLit, 0.0, 1.0), 1.0);
	}
}
