#include "Aster/Renderer/SkyRenderer.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Scene/CameraComponent.h"

#include <AsterSkyFragmentShader.h>
#include <AsterSkyVertexShader.h>
#include <cmath>
#include <cstring>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/packing.hpp>
#include <limits>
#include <stdexcept>

namespace Aster
{

	namespace
	{
		struct SkyConstants
		{
			glm::mat4 InverseViewProjection{1};
			glm::vec4 Eye{0};
			glm::vec4 Environment{1, 0, 1, 0};
		};
		static_assert(sizeof(SkyConstants) == 96);
	}

	SkyRenderer::SkyRenderer(nvrhi::IDevice* device) : m_Device(device)
	{
		if (!device)
			throw std::invalid_argument("Sky renderer requires a device");
		m_VertexShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Vertex).setDebugName("Aster sky fullscreen triangle"),
			AsterSkyVertexShader, sizeof(AsterSkyVertexShader));
		m_PixelShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Pixel).setDebugName("Aster HDR sky"),
			AsterSkyFragmentShader, sizeof(AsterSkyFragmentShader));
		m_Layout = device->createBindingLayout(
			nvrhi::BindingLayoutDesc()
				.setVisibility(nvrhi::ShaderType::Pixel)
				.setBindingOffsets(nvrhi::VulkanBindingOffsets().setShaderResourceOffset(0).setSamplerOffset(1))
				.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(SkyConstants)))
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
				.addItem(nvrhi::BindingLayoutItem::Sampler(0)));
		m_Sampler = device->createSampler(nvrhi::SamplerDesc()
											  .setAddressU(nvrhi::SamplerAddressMode::Wrap)
											  .setAddressV(nvrhi::SamplerAddressMode::Clamp));
		if (!m_VertexShader || !m_PixelShader || !m_Layout || !m_Sampler)
			throw std::runtime_error("Sky shader/layout creation failed");
	}

	void SkyRenderer::Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, nvrhi::ITexture* radiance,
						   const glm::mat4& viewProjection, glm::vec3 eye, float intensity, float rotation)
	{
		if (!commands || !framebuffer || !radiance || !std::isfinite(intensity) || intensity < 0 || intensity > 10000 ||
			!std::isfinite(rotation))
			throw std::invalid_argument("Invalid sky resources, intensity or rotation");
		const auto& info = framebuffer->getFramebufferInfo();
		const auto& desc = framebuffer->getDesc();
		const auto& source = radiance->getDesc();
		if (desc.colorAttachments.size() != 1 || info.colorFormats[0] != nvrhi::Format::RGBA16_FLOAT ||
			info.sampleCount != 1 || desc.colorAttachments[0].texture == radiance ||
			source.format != nvrhi::Format::RGBA16_FLOAT || source.dimension != nvrhi::TextureDimension::Texture2D ||
			source.arraySize != 1 || source.sampleCount != 1 || !source.isShaderResource)
			throw std::invalid_argument("Sky rendering requires distinct linear HDR source and scene images");
		SkyConstants constants;
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(viewProjection[column][row]))
					throw std::invalid_argument("Sky camera matrix must be finite");
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(eye[channel]))
				throw std::invalid_argument("Sky camera position must be finite");
		auto matrix = glm::dmat4(viewProjection);
		double determinant = glm::determinant(matrix);
		if (!std::isfinite(determinant) || determinant == 0)
			throw std::invalid_argument("Sky camera matrix must be invertible");
		auto inverse = glm::inverse(matrix);
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
			{
				double value = inverse[column][row];
				if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
					throw std::invalid_argument("Sky inverse camera matrix exceeds float range");
				constants.InverseViewProjection[column][row] = static_cast<float>(value);
			}
		constants.Eye = {eye, 0};
		double angle = std::remainder(static_cast<double>(rotation), 6.283185307179586);
		constants.Environment = {intensity, static_cast<float>(std::sin(angle)), static_cast<float>(std::cos(angle)),
								 0};
		auto& pipeline = m_Pipelines[info.depthFormat];
		if (!pipeline)
		{
			nvrhi::GraphicsPipelineDesc pipelineDesc;
			pipelineDesc.setVertexShader(m_VertexShader).setPixelShader(m_PixelShader).addBindingLayout(m_Layout);
			pipelineDesc.renderState.rasterState.setCullMode(nvrhi::RasterCullMode::None);
			pipelineDesc.renderState.depthStencilState.setDepthTestEnable(false).setDepthWriteEnable(false);
			pipeline = m_Device->createGraphicsPipeline(pipelineDesc, info);
			if (!pipeline)
				throw std::runtime_error("Sky pipeline creation failed");
		}
		auto bindings =
			m_Device->createBindingSet(nvrhi::BindingSetDesc()
										   .addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(SkyConstants)))
										   .addItem(nvrhi::BindingSetItem::Texture_SRV(0, radiance))
										   .addItem(nvrhi::BindingSetItem::Sampler(0, m_Sampler)),
									   m_Layout);
		if (!bindings)
			throw std::runtime_error("Sky bindings creation failed");
		nvrhi::GraphicsState state;
		state.setPipeline(pipeline)
			.setFramebuffer(framebuffer)
			.addBindingSet(bindings)
			.setViewport(nvrhi::ViewportState().addViewportAndScissorRect(
				nvrhi::Viewport(static_cast<float>(info.width), static_cast<float>(info.height))));
		commands->setGraphicsState(state);
		commands->setPushConstants(&constants, sizeof(constants));
		commands->draw(nvrhi::DrawArguments().setVertexCount(3));
	}

	void SkyRenderer::VerifyReadback()
	{
		nvrhi::TextureDesc desc;
		desc.setWidth(4)
			.setHeight(2)
			.setFormat(nvrhi::Format::RGBA16_FLOAT)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto source = m_Device->createTexture(desc);
		desc.setWidth(64).setHeight(64).setIsRenderTarget(true);
		auto color = m_Device->createTexture(desc);
		auto colorStaging = m_Device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
		desc.setFormat(nvrhi::Format::D32).enableAutomaticStateTracking(nvrhi::ResourceStates::DepthWrite);
		auto depth = m_Device->createTexture(desc);
		auto depthStaging = m_Device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
		if (!source || !color || !depth || !colorStaging || !depthStaging)
			throw std::runtime_error("Cannot allocate sky verification textures");
		auto framebuffer =
			m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(color).setDepthAttachment(depth));
		auto commands = m_Device->createCommandList();
		if (!framebuffer || !commands)
			throw std::runtime_error("Cannot allocate sky verification commands");
		CameraComponent camera;
		camera.VerticalFovRadians = 1.57079632679f;
		for (int mode = 0; mode < 7; ++mode)
		{
			uint16_t image[32]{};
			for (size_t pixel = 0; pixel < 8; ++pixel)
			{
				bool red = mode < 2 || mode >= 5 ? pixel < 4 : pixel % 4 < 2;
				image[pixel * 4] = red ? 0x4400 : 0;
				image[pixel * 4 + 2] = red ? 0 : 0x4000;
				image[pixel * 4 + 3] = 0x3c00;
			}
			float intensity = mode == 5 ? 0 : (mode == 1 ? 0.5f : 1.0f);
			auto projection = camera.GetProjection(1);
			glm::vec3 eye(0);
			if (mode == 6)
			{
				eye = {100, 10, 25};
				projection *= glm::lookAtRH(eye, eye + glm::vec3(0, 0, -1), glm::vec3(0, 1, 0));
			}
			if (mode == 4)
				projection *= glm::lookAtRH(glm::vec3(0), glm::vec3(0, 0, 1), glm::vec3(0, 1, 0));
			CommandRecording recording(m_Device, commands);
			commands->writeTexture(source, 0, 0, image, sizeof(uint16_t) * 16);
			commands->clearTextureFloat(color, nvrhi::AllSubresources, nvrhi::Color(0.123f, 0.4f, 0.7f, 0.5f));
			commands->clearDepthStencilTexture(depth, nvrhi::AllSubresources, true, 0.75f, false, 0);
			Draw(commands, framebuffer, source, projection, eye, intensity, mode == 3 ? 3.14159265359f : 0);
			commands->copyTexture(colorStaging, {}, color, {});
			commands->copyTexture(depthStaging, {}, depth, {});
			recording.Submit();
			if (!m_Device->waitForIdle())
				throw std::runtime_error("Sky verification wait failed");
			size_t pitch = 0;
			auto* pixels = static_cast<const uint8_t*>(
				m_Device->mapStagingTexture(colorStaging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			if (!pixels)
				throw std::runtime_error("Sky color readback failed");
			bool correct = pitch >= 64 * 8;
			if (correct)
			{
				auto sample = [&](size_t x, size_t y)
				{
					uint16_t channels[4]{};
					std::memcpy(channels, pixels + y * pitch + x * 8, sizeof(channels));
					return glm::vec4(glm::unpackHalf1x16(channels[0]), glm::unpackHalf1x16(channels[1]),
									 glm::unpackHalf1x16(channels[2]), glm::unpackHalf1x16(channels[3]));
				};
				auto center = sample(32, 32), top = sample(32, 4), bottom = sample(32, 59);
				correct = center.a == 1 && top.a == 1 && bottom.a == 1 && center.g == 0;
				if (mode < 2 || mode == 6)
				{
					center /= intensity;
					top /= intensity;
					bottom /= intensity;
					correct = correct && top.r > 3.5f && top.b < 0.3f && bottom.b > 1.75f && bottom.r < 0.6f &&
							  center.r > 1.9f && center.r < 2.1f && center.b > 0.9f && center.b < 1.1f;
				}
				else if (mode == 5)
					correct = correct && glm::vec3(center) == glm::vec3(0) && glm::vec3(top) == glm::vec3(0) &&
							  glm::vec3(bottom) == glm::vec3(0);
				else if (mode == 2)
					correct = correct && center.r > 3.99f && center.b < 0.01f;
				else
					correct = correct && center.b > 1.99f && center.r < 0.01f;
			}
			m_Device->unmapStagingTexture(colorStaging);
			pixels = static_cast<const uint8_t*>(
				m_Device->mapStagingTexture(depthStaging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			if (!pixels)
				throw std::runtime_error("Sky depth readback failed");
			float depthValue = 0;
			if (pitch >= 64 * 4)
				std::memcpy(&depthValue, pixels + 32 * pitch + 32 * 4, sizeof(depthValue));
			m_Device->unmapStagingTexture(depthStaging);
			if (!correct || depthValue != 0.75f)
				throw std::runtime_error("HDR sky orientation/intensity/depth verification failed");
		}
		bool rejected = false;
		try
		{
			Draw(commands, framebuffer, source, glm::mat4(0), {});
		}
		catch (const std::invalid_argument&)
		{
			rejected = true;
		}
		if (!rejected)
			throw std::runtime_error("Singular sky camera was accepted");
		rejected = false;
		try
		{
			Draw(commands, framebuffer, color, camera.GetProjection(1), {});
		}
		catch (const std::invalid_argument&)
		{
			rejected = true;
		}
		if (!rejected)
			throw std::runtime_error("Sky feedback loop was accepted");
		m_Device->runGarbageCollection();
	}

}
