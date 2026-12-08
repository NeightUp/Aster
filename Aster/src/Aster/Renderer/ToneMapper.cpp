#include "Aster/Renderer/ToneMapper.h"
#include "Aster/Renderer/CommandRecording.h"

#include <AsterToneMapFragmentShader.h>
#include <AsterToneMapVertexShader.h>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace Aster
{

	ToneMapper::ToneMapper(nvrhi::IDevice* device) : m_Device(device)
	{
		if (!device)
			throw std::invalid_argument("Tone mapper requires a device");
		m_VertexShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Vertex).setDebugName("Aster fullscreen triangle"),
			AsterToneMapVertexShader, sizeof(AsterToneMapVertexShader));
		m_PixelShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Pixel).setDebugName("Aster tone mapping"),
			AsterToneMapFragmentShader, sizeof(AsterToneMapFragmentShader));
		m_Layout = device->createBindingLayout(
			nvrhi::BindingLayoutDesc()
				.setVisibility(nvrhi::ShaderType::Pixel)
				.setBindingOffsets(nvrhi::VulkanBindingOffsets().setShaderResourceOffset(0).setSamplerOffset(1))
				.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(float) * 4))
				.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
				.addItem(nvrhi::BindingLayoutItem::Sampler(0)));
		m_Sampler = device->createSampler(nvrhi::SamplerDesc()
											  .setAddressU(nvrhi::SamplerAddressMode::Clamp)
											  .setAddressV(nvrhi::SamplerAddressMode::Clamp));
		if (!m_VertexShader || !m_PixelShader || !m_Layout || !m_Sampler)
			throw std::runtime_error("Tone mapping shader/layout creation failed");
	}

	void ToneMapper::Draw(nvrhi::ICommandList* commands, nvrhi::ITexture* source, nvrhi::IFramebuffer* destination,
						  float exposure)
	{
		if (!commands || !source || !destination || !std::isfinite(exposure) || exposure < -16 || exposure > 16)
			throw std::invalid_argument("Invalid tone mapping resources or exposure (expected [-16,16])");
		const auto& desc = destination->getDesc();
		const auto& info = destination->getFramebufferInfo();
		if (desc.colorAttachments.size() != 1 || desc.colorAttachments[0].texture == source || info.sampleCount != 1 ||
			source->getDesc().format != nvrhi::Format::RGBA16_FLOAT || source->getDesc().sampleCount != 1 ||
			source->getDesc().dimension != nvrhi::TextureDimension::Texture2D || !source->getDesc().isShaderResource ||
			(info.colorFormats[0] != nvrhi::Format::RGBA8_UNORM && info.colorFormats[0] != nvrhi::Format::BGRA8_UNORM))
			throw std::invalid_argument("Tone mapping requires HDR RGBA16F and a distinct UNORM display target");
		auto& pipeline = m_Pipelines[{info.colorFormats[0], info.depthFormat}];
		if (!pipeline)
		{
			nvrhi::GraphicsPipelineDesc pipelineDesc;
			pipelineDesc.setVertexShader(m_VertexShader).setPixelShader(m_PixelShader).addBindingLayout(m_Layout);
			pipelineDesc.renderState.rasterState.setCullMode(nvrhi::RasterCullMode::None);
			pipelineDesc.renderState.depthStencilState.setDepthTestEnable(false).setDepthWriteEnable(false);
			pipeline = m_Device->createGraphicsPipeline(pipelineDesc, info);
			if (!pipeline)
				throw std::runtime_error("Tone mapping pipeline creation failed");
		}
		auto bindings =
			m_Device->createBindingSet(nvrhi::BindingSetDesc()
										   .addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(float) * 4))
										   .addItem(nvrhi::BindingSetItem::Texture_SRV(0, source))
										   .addItem(nvrhi::BindingSetItem::Sampler(0, m_Sampler)),
									   m_Layout);
		if (!bindings)
			throw std::runtime_error("Tone mapping bindings creation failed");
		nvrhi::GraphicsState state;
		state.setPipeline(pipeline)
			.setFramebuffer(destination)
			.addBindingSet(bindings)
			.setViewport(nvrhi::ViewportState().addViewportAndScissorRect(
				nvrhi::Viewport(static_cast<float>(info.width), static_cast<float>(info.height))));
		const float constants[4]{std::exp2(exposure), 0, 0, 0};
		commands->setGraphicsState(state);
		commands->setPushConstants(constants, sizeof(constants));
		commands->draw(nvrhi::DrawArguments().setVertexCount(3));
	}

	void ToneMapper::VerifyReadback()
	{
		nvrhi::TextureDesc sourceDesc;
		sourceDesc.setWidth(2)
			.setHeight(2)
			.setFormat(nvrhi::Format::RGBA16_FLOAT)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto source = m_Device->createTexture(sourceDesc);
		auto displayDesc = sourceDesc;
		displayDesc.setFormat(nvrhi::Format::RGBA8_UNORM).setIsRenderTarget(true);
		auto display = m_Device->createTexture(displayDesc);
		auto staging = m_Device->createStagingTexture(displayDesc, nvrhi::CpuAccessMode::Read);
		if (!source || !display || !staging)
			throw std::runtime_error("Cannot allocate HDR display verification textures");
		auto framebuffer = m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(display));
		auto commands = m_Device->createCommandList();
		if (!framebuffer || !commands)
			throw std::runtime_error("Cannot allocate HDR display verification commands");
		// Exact binary16 inputs: red 4, green 1, blue 0.5, then red 65504 /
		// green -1. Distinct quadrants expose UV flips and channel swizzles.
		const uint16_t values[16]{0x4400, 0, 0,		 0x3c00, 0,		 0x3c00, 0, 0x3c00,
								  0,	  0, 0x3800, 0x3c00, 0x7bff, 0xbc00, 0, 0x3c00};
		const std::array<std::array<int, 3>, 3> expected{{{245, 206, 165}, {252, 232, 206}, {255, 245, 232}}};
		for (size_t test = 0; test < expected.size(); ++test)
		{
			CommandRecording recording(m_Device, commands);
			commands->writeTexture(source, 0, 0, values, sizeof(uint16_t) * 8);
			Draw(commands, source, framebuffer, static_cast<float>(test) - 1);
			commands->copyTexture(staging, {}, display, {});
			recording.Submit();
			if (!m_Device->waitForIdle())
				throw std::runtime_error("HDR display verification wait failed");
			size_t pitch = 0;
			auto* pixels = static_cast<const uint8_t*>(
				m_Device->mapStagingTexture(staging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			if (!pixels)
				throw std::runtime_error("HDR display verification mapping failed");
			bool correct = pitch >= 8;
			for (size_t y = 0; correct && y < 2; ++y)
				for (size_t x = 0; correct && x < 2; ++x)
				{
					size_t quadrant = y * 2 + x;
					const auto* pixel = pixels + y * pitch + x * 4;
					for (size_t channel = 0; channel < 3; ++channel)
					{
						int value = quadrant == 3 ? (channel == 0 ? 255 : 0)
												  : (quadrant == channel ? expected[test][channel] : 0);
						correct = correct && std::abs(static_cast<int>(pixel[channel]) - value) <= 2;
					}
					correct = correct && pixel[3] == 255;
				}
			m_Device->unmapStagingTexture(staging);
			if (!correct)
				throw std::runtime_error("HDR display exposure/orientation/color verification failed");
		}
		for (float exposure : {17.0f, -17.0f, std::numeric_limits<float>::quiet_NaN()})
		{
			bool rejected = false;
			try
			{
				Draw(commands, source, framebuffer, exposure);
			}
			catch (const std::invalid_argument&)
			{
				rejected = true;
			}
			if (!rejected)
				throw std::runtime_error("Invalid HDR exposure was accepted");
		}
		m_Device->runGarbageCollection();
	}

}
