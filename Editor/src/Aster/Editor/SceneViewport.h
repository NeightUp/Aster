#pragma once
#include "Aster/Assets/ImageDecoder.h"
#include "Aster/Editor/GuiRenderer.h"
#include "Aster/Renderer/SceneRenderer.h"
#include "Aster/Renderer/ToneMapper.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include <optional>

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
		// Between completed serialized frames, read the last viewport display
		// image (no GUI/gizmos). Nearest sampling preserves aspect without upscaling.
		// maxEdge is [1,1024]. Returned pixels own their memory; mapping is scoped.
		ImagePixels Capture(uint32_t maxEdge = 1024) const;
		void FrameAll();
		// Scene-camera values are refreshed by Update and own no scene references.
		// Missing cameras fall back to the preserved editor orbit camera.
		void SetSceneCamera(bool enabled)
		{
			m_SceneCameraRequested = enabled;
		}
		bool IsSceneCameraRequested() const
		{
			return m_SceneCameraRequested;
		}
		bool IsUsingSceneCamera() const
		{
			return (m_Playback || m_SceneCameraRequested) && m_SceneCamera.has_value();
		}
		// Playback uses the authored camera without changing the saved authoring-view choice.
		void SetPlayback(bool enabled)
		{
			m_Playback = enabled;
		}
		void ClearScene()
		{
			m_Renderer.ClearScene();
			m_SceneCamera.reset();
			m_HasFrame = false;
		}
		void ReloadAssets()
		{
			m_Renderer.ReloadAssets();
		}
		// Finite pixel/wheel deltas. Rejected pans preserve the entire orbit camera.
		// Authored camera preview ignores valid navigation, preserving editor view.
		void Navigate(glm::vec2 orbit, glm::vec2 pan, float zoom);
		// Absolute editor yaw/pitch in radians; preserves focus/distance and scene
		// data, selects the editor camera. Pitch is limited to the orbit's safe range.
		void SetEditorOrientation(float yaw, float pitch);
		ImTextureRef GetImage() const
		{
			return m_Image;
		}
		size_t GetMeshCount() const
		{
			return m_Renderer.GetMeshes().size();
		}
		glm::mat4 GetViewProjection() const;
		glm::vec3 GetEditorFocus() const
		{
			return m_Center;
		}
		float GetEditorDistance() const
		{
			return m_Distance;
		}
		glm::mat4 GetView() const;
		glm::mat4 GetProjection() const;
		std::optional<UUID> Pick(glm::vec2 coordinates) const;

	private:
		struct CameraData
		{
			CameraComponent Camera;
			TransformComponent Transform;
		};
		glm::vec3 GetEye() const;
		std::optional<CameraData> m_SceneCamera;
		bool m_SceneCameraRequested = false;
		bool m_Playback = false;
		bool m_HasFrame = false;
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
