#include "Aster/Editor/SceneViewport.h"
#include "Aster/Editor/ScenePicking.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/SceneCamera.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace Aster
{
	std::optional<UUID> SceneViewport::Pick(glm::vec2 coordinates) const
	{
		return PickSceneMesh(m_Renderer.GetMeshes(), GetViewProjection(), coordinates);
	}
	SceneViewport::~SceneViewport()
	{
		if (m_Color)
			m_Gui.UnregisterTexture(m_Image);
	}

	void SceneViewport::Update(const Scene& scene, const std::filesystem::path& root)
	{
		const auto camera = GetSceneCamera(scene);
		if (camera)
		{
			(void)camera->Camera.GetProjection(1);
			(void)camera->Transform.GetViewMatrix();
		}
		m_HasFrame = false;
		if (m_Renderer.Update(scene, root))
			FrameAll();
		if (camera)
			m_SceneCamera = CameraData{camera->Camera, camera->Transform};
		else
			m_SceneCamera.reset();
	}

	void SceneViewport::Resize(uint32_t width, uint32_t height)
	{
		if (!width || !height || width > 4096 || height > 4096)
			throw std::invalid_argument("Viewport dimensions must be in [1,4096]");
		if (m_Color && m_Color->getDesc().width == width && m_Color->getDesc().height == height)
			return;
		nvrhi::TextureDesc desc;
		desc.setWidth(width)
			.setHeight(height)
			.setFormat(nvrhi::Format::RGBA8_UNORM)
			.setIsRenderTarget(true)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto color = m_Device->createTexture(desc);
		desc.setFormat(nvrhi::Format::RGBA16_FLOAT);
		auto hdr = m_Device->createTexture(desc);
		desc.setFormat(nvrhi::Format::D32).enableAutomaticStateTracking(nvrhi::ResourceStates::DepthWrite);
		auto depth = m_Device->createTexture(desc);
		if (!color || !hdr || !depth)
			throw std::runtime_error("Viewport image allocation failed");
		auto framebuffer =
			m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(hdr).setDepthAttachment(depth));
		auto displayFramebuffer = m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(color));
		if (!framebuffer || !displayFramebuffer)
			throw std::runtime_error("Viewport framebuffer allocation failed");
		auto image = m_Gui.RegisterTexture(color);
		if (m_Color)
			m_Gui.UnregisterTexture(m_Image);
		m_Color = std::move(color);
		m_HDR = std::move(hdr);
		m_Depth = std::move(depth);
		m_Framebuffer = std::move(framebuffer);
		m_DisplayFramebuffer = std::move(displayFramebuffer);
		m_Image = image;
		m_HasFrame = false;
	}

	ImagePixels SceneViewport::Capture(uint32_t maxEdge) const
	{
		if (!maxEdge || maxEdge > 1024)
			throw std::invalid_argument("Viewport capture maxEdge must be in [1,1024]");
		if (!m_Color || !m_HasFrame)
			throw std::runtime_error("No rendered viewport frame is available");
		const auto& desc = m_Color->getDesc();
		const auto scale = std::max({desc.width, desc.height, maxEdge});
		ImagePixels image;
		image.Width = std::max(1u, desc.width * maxEdge / scale);
		image.Height = std::max(1u, desc.height * maxEdge / scale);
		image.RGBA.resize(static_cast<size_t>(image.Width) * image.Height * 4);
		auto staging = m_Device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
		auto commands = m_Device->createCommandList();
		if (!staging || !commands)
			throw std::runtime_error("Viewport readback allocation failed");
		CommandRecording recording(m_Device, commands);
		commands->copyTexture(staging, {}, m_Color, {});
		recording.Submit();
		if (!m_Device->waitForIdle())
			throw std::runtime_error("Viewport readback did not complete");
		size_t pitch = 0;
		const auto* pixels =
			static_cast<const uint8_t*>(m_Device->mapStagingTexture(staging, {}, nvrhi::CpuAccessMode::Read, &pitch));
		if (!pixels)
			throw std::runtime_error("Viewport readback mapping failed");
		const auto unmap = [&](const uint8_t*) { m_Device->unmapStagingTexture(staging); };
		std::unique_ptr<const uint8_t, decltype(unmap)> mapping(pixels, unmap);
		if (pitch < static_cast<size_t>(desc.width) * 4)
			throw std::runtime_error("Viewport readback row pitch is invalid");
		for (uint32_t y = 0; y < image.Height; ++y)
			for (uint32_t x = 0; x < image.Width; ++x)
			{
				const auto sourceY = static_cast<size_t>(y) * desc.height / image.Height;
				const auto sourceX = static_cast<size_t>(x) * desc.width / image.Width;
				const auto* source = pixels + sourceY * pitch + sourceX * 4;
				auto* destination = image.RGBA.data() + (static_cast<size_t>(y) * image.Width + x) * 4;
				std::copy_n(source, 4, destination);
			}
		return image;
	}

	glm::vec3 SceneViewport::GetEye() const
	{
		if (IsUsingSceneCamera())
			return m_SceneCamera->Transform.Position;
		return m_Center + m_Distance * glm::vec3(std::sin(m_Yaw) * std::cos(m_Pitch), std::sin(m_Pitch),
												 std::cos(m_Yaw) * std::cos(m_Pitch));
	}

	glm::mat4 SceneViewport::GetViewProjection() const
	{
		return GetProjection() * GetView();
	}

	glm::mat4 SceneViewport::GetView() const
	{
		if (IsUsingSceneCamera())
			return m_SceneCamera->Transform.GetViewMatrix();
		return glm::lookAtRH(GetEye(), m_Center, glm::vec3(0, 1, 0));
	}

	glm::mat4 SceneViewport::GetProjection() const
	{
		const float aspect =
			m_Color ? static_cast<float>(m_Color->getDesc().width) / static_cast<float>(m_Color->getDesc().height) : 1;
		if (IsUsingSceneCamera())
			return m_SceneCamera->Camera.GetProjection(aspect);
		CameraComponent camera;
		camera.NearClip = std::max(m_Distance * 0.001f, 0.00001f);
		camera.FarClip = std::max(m_Distance * 100, 100.0f);
		return camera.GetProjection(aspect);
	}

	void SceneViewport::FrameAll()
	{
		if (m_Renderer.GetMeshes().empty())
		{
			m_Center = {0, 0, 0};
			m_Distance = 5;
			return;
		}
		auto minimum = m_Renderer.GetMeshes().front().Minimum, maximum = m_Renderer.GetMeshes().front().Maximum;
		for (const auto& mesh : m_Renderer.GetMeshes())
		{
			minimum = glm::min(minimum, mesh.Minimum);
			maximum = glm::max(maximum, mesh.Maximum);
		}
		const auto center = minimum * 0.5f + maximum * 0.5f;
		const float aspect =
			m_Color ? static_cast<float>(m_Color->getDesc().width) / static_cast<float>(m_Color->getDesc().height) : 1;
		const float distance = glm::length(maximum - center) * 3 / std::min(aspect, 1.0f);
		if (!std::isfinite(distance) || distance > 1e8f ||
			glm::any(glm::greaterThan(glm::abs(center), glm::vec3(1e8f))))
			throw std::invalid_argument("Scene bounds exceed editor camera range");
		m_Center = center;
		m_Distance = std::max(
			{distance, 0.1f, std::max({std::abs(center.x), std::abs(center.y), std::abs(center.z)}) * 0.00001f});
	}

	void SceneViewport::SetEditorOrientation(float yaw, float pitch)
	{
		if (!std::isfinite(yaw) || !std::isfinite(pitch) || pitch < -1.5f || pitch > 1.5f)
			throw std::invalid_argument("Editor orientation requires finite yaw and pitch in [-1.5,1.5]");
		m_Yaw = std::remainder(yaw, 6.2831853f);
		m_Pitch = pitch;
		m_SceneCameraRequested = false;
	}

	void SceneViewport::Navigate(glm::vec2 orbit, glm::vec2 pan, float zoom)
	{
		for (float value : {orbit.x, orbit.y, pan.x, pan.y, zoom})
			if (!std::isfinite(value))
				throw std::invalid_argument("Viewport navigation must be finite");
		if (IsUsingSceneCamera())
			return;
		const float yaw = std::remainder(m_Yaw - orbit.x * 0.01f, 6.2831853f);
		const float pitch = std::clamp(m_Pitch + orbit.y * 0.01f, -1.5f, 1.5f);
		float distance = std::clamp(m_Distance * std::exp(-std::clamp(zoom, -10.0f, 10.0f) * 0.15f), 0.01f, 1e8f);
		distance =
			std::max(distance, std::max({std::abs(m_Center.x), std::abs(m_Center.y), std::abs(m_Center.z)}) * 0.00001f);
		const auto forward =
			-glm::vec3(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch));
		const auto right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
		const auto up = glm::cross(right, forward);
		const float scale = distance / static_cast<float>(m_Color ? m_Color->getDesc().height : 800);
		const auto center = m_Center + (-pan.x * right + pan.y * up) * scale;
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(center[channel]))
				throw std::invalid_argument("Viewport pan must remain finite");
		if (glm::any(glm::greaterThan(glm::abs(center), glm::vec3(1e8f))))
			throw std::invalid_argument("Viewport pan exceeds editor range");
		m_Yaw = yaw;
		m_Pitch = pitch;
		m_Center = center;
		m_Distance =
			std::max(distance, std::max({std::abs(m_Center.x), std::abs(m_Center.y), std::abs(m_Center.z)}) * 0.00001f);
	}

	void SceneViewport::Draw(nvrhi::ICommandList* commands)
	{
		if (!m_Framebuffer)
			return;
		commands->clearTextureFloat(m_HDR, nvrhi::AllSubresources, nvrhi::Color(0.035f, 0.04f, 0.055f, 1));
		commands->clearDepthStencilTexture(m_Depth, nvrhi::AllSubresources, true, 1, false, 0);
		m_Renderer.Draw(commands, m_Framebuffer, GetViewProjection(), GetEye());
		m_ToneMapper.Draw(commands, m_HDR, m_DisplayFramebuffer, m_Renderer.GetSettings().ExposureEV);
		m_HasFrame = true;
	}
}
