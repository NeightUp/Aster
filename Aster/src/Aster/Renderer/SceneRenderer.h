#pragma once

#include "Aster/Assets/SceneAssets.h"
#include "Aster/Renderer/AmbientOcclusion.h"
#include "Aster/Renderer/EnvironmentTextures.h"
#include "Aster/Renderer/MeshPreview.h"
#include "Aster/Renderer/SkyRenderer.h"

namespace Aster
{
	// Main-thread scene preparation and HDR rendering, independent of editor UI.
	// The device/context outlives this object. Update/Clear/Reload run between
	// serialized frames. Draw records into an open command list and does not clear
	// attachments or apply the display transform.
	class SceneRenderer
	{
	public:
		explicit SceneRenderer(nvrhi::IDevice* device)
			: m_Device(device), m_SkyRenderer(device), m_AmbientOcclusion(device)
		{
		}
		SceneRenderer(const SceneRenderer&) = delete;
		SceneRenderer& operator=(const SceneRenderer&) = delete;
		// Returns true when the first drawable meshes arrive for this asset root.
		bool Update(const Scene& scene, const std::filesystem::path& root);
		void ClearScene();
		void ReloadAssets();
		void Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, const glm::mat4& viewProjection,
				  glm::vec3 eye);
		const std::vector<SceneMesh>& GetMeshes() const
		{
			return m_Meshes;
		}
		const RenderSettingsComponent& GetSettings() const
		{
			return m_Settings;
		}

	private:
		nvrhi::IDevice* m_Device;
		SkyRenderer m_SkyRenderer;
		AmbientOcclusion m_AmbientOcclusion;
		RenderSettingsComponent m_Settings;
		std::filesystem::path m_Root;
		std::unique_ptr<SceneAssets> m_Assets;
		std::vector<SceneMesh> m_Meshes;
		std::map<const ModelAsset*, std::unique_ptr<MeshPreview>> m_Models;
		std::map<std::shared_ptr<const EnvironmentMap>, std::shared_ptr<EnvironmentTextures>> m_Environments;
		nvrhi::TextureHandle m_EnvironmentBRDF;
		std::shared_ptr<EnvironmentTextures> m_CurrentEnvironment;
		float m_EnvironmentIntensity = 1, m_EnvironmentRotation = 0;
		nvrhi::TextureHandle m_Shadows;
		std::array<nvrhi::FramebufferHandle, MaxDirectionalLights> m_ShadowFramebuffers;
		std::vector<glm::mat4> m_ShadowMatrices;
	};
}
