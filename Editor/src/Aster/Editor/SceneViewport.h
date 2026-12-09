#pragma once
#include "Aster/Assets/SceneAssets.h"
#include "Aster/Editor/GuiRenderer.h"
#include "Aster/Renderer/EnvironmentTextures.h"
#include "Aster/Renderer/MeshPreview.h"
#include "Aster/Renderer/SkyRenderer.h"
#include "Aster/Renderer/ToneMapper.h"

namespace Aster
{
	// Context and GUI renderer outlive the viewport. Update/Resize run between
	// serialized frames; Draw only records into the current frame's command list.
	class SceneViewport
	{
	public:
		SceneViewport(nvrhi::IDevice* device, GuiRenderer& gui)
			: m_Device(device), m_Gui(gui), m_ToneMapper(device), m_SkyRenderer(device)
		{
		}
		~SceneViewport();
		SceneViewport(const SceneViewport&) = delete;
		SceneViewport& operator=(const SceneViewport&) = delete;
		void Update(const Scene& scene, const std::filesystem::path& root);
		void Resize(uint32_t width, uint32_t height);
		void Draw(nvrhi::ICommandList* commands);
		void FrameAll();
		void ClearScene()
		{
			m_Meshes.clear();
			m_CurrentEnvironment.reset();
		}
		void ReloadAssets()
		{
			ClearScene();
			m_Models.clear();
			m_Environments.clear();
			m_Assets.reset();
			m_Root.clear();
		}
		void Navigate(glm::vec2 orbit, glm::vec2 pan, float zoom);
		ImTextureRef GetImage() const
		{
			return m_Image;
		}
		size_t GetMeshCount() const
		{
			return m_Meshes.size();
		}
		glm::mat4 GetViewProjection() const;
		glm::mat4 GetView() const;
		glm::mat4 GetProjection() const;
		std::optional<UUID> Pick(glm::vec2 coordinates) const;

	private:
		glm::vec3 GetEye() const;
		nvrhi::IDevice* m_Device;
		GuiRenderer& m_Gui;
		ToneMapper m_ToneMapper;
		SkyRenderer m_SkyRenderer;
		std::filesystem::path m_Root;
		std::unique_ptr<SceneAssets> m_Assets;
		std::vector<SceneMesh> m_Meshes;
		std::map<const ModelAsset*, std::unique_ptr<MeshPreview>> m_Models;
		std::map<std::shared_ptr<const EnvironmentMap>, std::shared_ptr<EnvironmentTextures>> m_Environments;
		nvrhi::TextureHandle m_EnvironmentBRDF;
		std::shared_ptr<EnvironmentTextures> m_CurrentEnvironment;
		float m_EnvironmentIntensity = 1, m_EnvironmentRotation = 0;
		nvrhi::TextureHandle m_Color, m_HDR, m_Depth;
		nvrhi::FramebufferHandle m_Framebuffer, m_DisplayFramebuffer;
		ImTextureRef m_Image;
		glm::vec3 m_Center{0};
		float m_Distance = 5, m_Yaw = 0, m_Pitch = 0;
	};
}
