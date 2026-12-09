#pragma once
#include "Aster/Editor/GuiRenderer.h"
#include "Aster/Renderer/SceneRenderer.h"
#include "Aster/Renderer/ToneMapper.h"

namespace Aster
{
	// Context and GUI renderer outlive the viewport. Update/Resize run between
	// serialized frames; Draw only records into the current frame's command list.
	class SceneViewport
	{
	public:
		SceneViewport(nvrhi::IDevice* device, GuiRenderer& gui)
			: m_Device(device), m_Gui(gui), m_ToneMapper(device), m_Renderer(device)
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
			m_Renderer.ClearScene();
		}
		void ReloadAssets()
		{
			m_Renderer.ReloadAssets();
		}
		void Navigate(glm::vec2 orbit, glm::vec2 pan, float zoom);
		ImTextureRef GetImage() const
		{
			return m_Image;
		}
		size_t GetMeshCount() const
		{
			return m_Renderer.GetMeshes().size();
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
		SceneRenderer m_Renderer;
		nvrhi::TextureHandle m_Color, m_HDR, m_Depth;
		nvrhi::FramebufferHandle m_Framebuffer, m_DisplayFramebuffer;
		ImTextureRef m_Image;
		glm::vec3 m_Center{0};
		float m_Distance = 5, m_Yaw = 0, m_Pitch = 0;
	};
}
