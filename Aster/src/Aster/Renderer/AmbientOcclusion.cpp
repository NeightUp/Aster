#include "Aster/Renderer/AmbientOcclusion.h"
#include <AsterAmbientFilterFragmentShader.h>
#include <AsterAmbientFragmentShader.h>
#include <AsterToneMapVertexShader.h>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace Aster
{
	namespace
	{
		struct AmbientConstants
		{
			glm::mat4 ViewProjection{1}, InverseViewProjection{1};
			glm::vec4 Eye{0}, Parameters{0}, Forward{0};
		};
		static_assert(sizeof(AmbientConstants) == 176);
	}
	AmbientOcclusion::AmbientOcclusion(nvrhi::IDevice* device) : m_Device(device)
	{
		if (!device)
			throw std::invalid_argument("Ambient occlusion requires a device");
		m_Vertex = device->createShader(nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Vertex),
										AsterToneMapVertexShader, sizeof(AsterToneMapVertexShader));
		m_OcclusionShader = device->createShader(nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Pixel),
												 AsterAmbientFragmentShader, sizeof(AsterAmbientFragmentShader));
		m_FilterShader =
			device->createShader(nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Pixel),
								 AsterAmbientFilterFragmentShader, sizeof(AsterAmbientFilterFragmentShader));
		m_Layout = device->createBindingLayout(nvrhi::BindingLayoutDesc()
												   .setVisibility(nvrhi::ShaderType::Pixel)
												   .setBindingOffsets(nvrhi::VulkanBindingOffsets()
																		  .setConstantBufferOffset(0)
																		  .setShaderResourceOffset(1)
																		  .setSamplerOffset(3))
												   .addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(0))
												   .addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
												   .addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
												   .addItem(nvrhi::BindingLayoutItem::Sampler(0)));
		m_Constants = device->createBuffer(nvrhi::BufferDesc()
											   .setByteSize(sizeof(AmbientConstants))
											   .setIsConstantBuffer(true)
											   .setIsVolatile(true)
											   .setMaxVersions(16)
											   .setDebugName("Aster ambient occlusion constants"));
		m_Sampler = device->createSampler(nvrhi::SamplerDesc()
											  .setMinFilter(false)
											  .setMagFilter(false)
											  .setMipFilter(false)
											  .setAddressU(nvrhi::SamplerAddressMode::Clamp)
											  .setAddressV(nvrhi::SamplerAddressMode::Clamp));
		if (!m_Vertex || !m_OcclusionShader || !m_FilterShader || !m_Layout || !m_Constants || !m_Sampler)
			throw std::runtime_error("Ambient occlusion shader/layout allocation failed");
	}
	void AmbientOcclusion::Resize(uint32_t width, uint32_t height)
	{
		if (!width || !height || width > 4096 || height > 4096)
			throw std::invalid_argument("Ambient occlusion dimensions must be in [1,4096]");
		if (m_Depth && m_Depth->getDesc().width == width && m_Depth->getDesc().height == height)
			return;
		nvrhi::TextureDesc desc;
		desc.setWidth(width)
			.setHeight(height)
			.setFormat(nvrhi::Format::D32)
			.setIsRenderTarget(true)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto depth = m_Device->createTexture(desc);
		desc.setFormat(nvrhi::Format::R8_UNORM);
		auto raw = m_Device->createTexture(desc), filtered = m_Device->createTexture(desc);
		if (!depth || !raw || !filtered)
			throw std::runtime_error("Ambient occlusion texture allocation failed");
		auto depthFramebuffer = m_Device->createFramebuffer(nvrhi::FramebufferDesc().setDepthAttachment(depth));
		auto rawFramebuffer = m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(raw));
		auto filteredFramebuffer = m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(filtered));
		if (!depthFramebuffer || !rawFramebuffer || !filteredFramebuffer)
			throw std::runtime_error("Ambient occlusion framebuffer allocation failed");
		auto pipeline = [&](nvrhi::IShader* pixel)
		{
			nvrhi::GraphicsPipelineDesc pipelineDesc;
			pipelineDesc.setVertexShader(m_Vertex).setPixelShader(pixel).addBindingLayout(m_Layout);
			pipelineDesc.renderState.rasterState.setCullMode(nvrhi::RasterCullMode::None);
			pipelineDesc.renderState.depthStencilState.setDepthTestEnable(false).setDepthWriteEnable(false);
			return m_Device->createGraphicsPipeline(pipelineDesc, rawFramebuffer->getFramebufferInfo());
		};
		auto occlusionPipeline = pipeline(m_OcclusionShader), filterPipeline = pipeline(m_FilterShader);
		auto binding = [&](nvrhi::ITexture* source)
		{
			return m_Device->createBindingSet(nvrhi::BindingSetDesc()
												  .addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_Constants))
												  .addItem(nvrhi::BindingSetItem::Texture_SRV(0, depth))
												  .addItem(nvrhi::BindingSetItem::Texture_SRV(1, source))
												  .addItem(nvrhi::BindingSetItem::Sampler(0, m_Sampler)),
											  m_Layout);
		};
		// The raw pass does not sample binding 1; bind depth again so the raw
		// output is never simultaneously present as a sampled resource.
		auto occlusionBindings = binding(depth), filterBindings = binding(raw);
		if (!occlusionPipeline || !filterPipeline || !occlusionBindings || !filterBindings)
			throw std::runtime_error("Ambient occlusion pipeline/binding allocation failed");
		m_Depth = std::move(depth);
		m_Raw = std::move(raw);
		m_Filtered = std::move(filtered);
		m_DepthFramebuffer = std::move(depthFramebuffer);
		m_RawFramebuffer = std::move(rawFramebuffer);
		m_FilteredFramebuffer = std::move(filteredFramebuffer);
		m_OcclusionPipeline = std::move(occlusionPipeline);
		m_FilterPipeline = std::move(filterPipeline);
		m_OcclusionBindings = std::move(occlusionBindings);
		m_FilterBindings = std::move(filterBindings);
	}
	void AmbientOcclusion::Draw(nvrhi::ICommandList* commands, const glm::mat4& viewProjection, glm::vec3 eye,
								float radius, float bias, float strength)
	{
		if (!commands || !m_Depth || !std::isfinite(radius) || radius < 0.001f || radius > 10000 ||
			!std::isfinite(bias) || bias < 0 || bias > radius || !std::isfinite(strength) || strength < 0 ||
			strength > 4)
			throw std::invalid_argument("Invalid ambient occlusion resources or radius/bias/strength");
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(eye[channel]))
				throw std::invalid_argument("Ambient eye must be finite");
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(viewProjection[column][row]))
					throw std::invalid_argument("Ambient camera must be finite");
		auto matrix = glm::dmat4(viewProjection);
		double determinant = glm::determinant(matrix);
		if (!std::isfinite(determinant) || determinant == 0)
			throw std::invalid_argument("Ambient camera must be invertible");
		auto inverse = glm::inverse(matrix);
		AmbientConstants constants;
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
			{
				double value = inverse[column][row];
				if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
					throw std::invalid_argument("Ambient inverse camera exceeds float range");
				constants.InverseViewProjection[column][row] = static_cast<float>(value);
			}
		double sign = 0;
		for (int corner = 0; corner < 8; ++corner)
		{
			auto point = inverse * glm::dvec4(corner & 1 ? 1 : -1, corner & 2 ? 1 : -1, corner & 4 ? 1 : 0, 1);
			if (std::abs(point.w) < 1e-20 || (sign != 0 && sign * point.w < 0))
				throw std::invalid_argument("Ambient camera must have a finite unprojection volume");
			sign = point.w;
		}
		auto far = inverse * glm::dvec4(0, 0, 1, 1);
		auto forward = glm::dvec3(far) / far.w - glm::dvec3(eye);
		double length = glm::length(forward);
		if (!std::isfinite(length) || length == 0)
			throw std::invalid_argument("Ambient eye must define a view direction");
		constants.ViewProjection = viewProjection;
		constants.Eye = {eye, 0};
		constants.Parameters = {radius, bias, strength, 0};
		constants.Forward = {glm::vec3(forward / length), 0};
		commands->writeBuffer(m_Constants, &constants, sizeof(constants));
		auto draw =
			[&](nvrhi::IFramebuffer* framebuffer, nvrhi::IGraphicsPipeline* pipeline, nvrhi::IBindingSet* bindings)
		{
			const auto& info = framebuffer->getFramebufferInfo();
			nvrhi::GraphicsState state;
			state.setPipeline(pipeline)
				.setFramebuffer(framebuffer)
				.addBindingSet(bindings)
				.setViewport(nvrhi::ViewportState().addViewportAndScissorRect(
					nvrhi::Viewport(float(info.width), float(info.height))));
			commands->setGraphicsState(state);
			commands->draw(nvrhi::DrawArguments().setVertexCount(3));
		};
		draw(m_RawFramebuffer, m_OcclusionPipeline, m_OcclusionBindings);
		draw(m_FilteredFramebuffer, m_FilterPipeline, m_FilterBindings);
	}
}
