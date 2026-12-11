#include "Aster/Editor/GuiRenderer.h"
#include "Aster/Renderer/CommandRecording.h"
#include <AsterGuiFragmentShader.h>
#include <AsterGuiVertexShader.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace Aster
{
	ImTextureRef GuiRenderer::RegisterTexture(nvrhi::ITexture* texture)
	{
		if (!texture)
			throw std::invalid_argument("Cannot register a null GUI texture");
		Texture resource;
		resource.Image = texture;
		resource.Bindings = m_Device->createBindingSet(nvrhi::BindingSetDesc()
														   .addItem(nvrhi::BindingSetItem::PushConstants(0, 16))
														   .addItem(nvrhi::BindingSetItem::Texture_SRV(0, texture))
														   .addItem(nvrhi::BindingSetItem::Sampler(0, m_Sampler)),
													   m_BindingLayout);
		if (!resource.Bindings)
			throw std::runtime_error("GUI image binding failed");
		const auto id = m_NextTexture++;
		m_Textures.emplace(id, std::move(resource));
		return ImTextureRef(id);
	}

	void GuiRenderer::UnregisterTexture(ImTextureRef texture)
	{
		m_Textures.erase(texture.GetTexID());
	}

	GuiReadbackTest GuiRenderer::PrepareReadback(bool verifyUnicodeFont)
	{
		CheckContext();
		if (!ImGui::GetCurrentContext() || !ImGui::GetFont() || !ImGui::GetFontBaked())
			throw std::logic_error("GUI text verification requires an active ImGui font/frame");
		if (verifyUnicodeFont)
			for (ImWchar codePoint : std::array<ImWchar, 2>{0x4E2D, 0x6587})
			{
				if (!ImGui::GetFont()->IsGlyphInFont(codePoint) ||
					!ImGui::GetFontBaked()->FindGlyphNoFallback(codePoint))
					throw std::runtime_error("Editor font is missing required CJK glyphs");
			}
		GuiReadbackTest test{std::make_unique<ImDrawList>(ImGui::GetDrawListSharedData()), verifyUnicodeFont};
		auto& list = *test.Commands;
		list._ResetForNewFrame();
		list.PushTexture(ImGui::GetIO().Fonts->TexRef);
		list.PushClipRect({16, 12}, {48, 20});
		list.AddRectFilled({8, 8}, {56, 24}, IM_COL32(255, 0, 0, 128));
		list.PopClipRect();
		if (verifyUnicodeFont)
		{
			list.PushClipRect({0, 32}, {64, 64});
			list.AddText({2, 34}, IM_COL32_WHITE, "\xE4\xB8\xAD\xE6\x96\x87");
			list.PopClipRect();
		}
		list.PopTexture();
		return test;
	}

	void GuiRenderer::VerifyReadback(const GuiReadbackTest& test)
	{
		CheckContext();
		if (!ImGui::GetCurrentContext() || !test.Commands)
			throw std::invalid_argument("GUI verification requires prepared geometry and its owning context");
		nvrhi::TextureDesc desc;
		desc.setWidth(64)
			.setHeight(64)
			.setFormat(nvrhi::Format::RGBA8_UNORM)
			.setIsRenderTarget(true)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto texture = m_Device->createTexture(desc);
		auto staging = m_Device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
		auto framebuffer = m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(texture));
		auto commands = m_Device->createCommandList();
		if (!texture || !staging || !framebuffer || !commands)
			throw std::runtime_error("GUI verification allocation failed");
		ImDrawData data;
		data.Valid = true;
		data.DisplaySize = {64, 64};
		data.FramebufferScale = {1, 1};
		data.Textures = &ImGui::GetPlatformIO().Textures;
		data.AddDrawList(test.Commands.get());
		CommandRecording recording(m_Device, commands);
		commands->clearTextureFloat(texture, nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 1));
		Draw(commands, framebuffer, data);
		commands->copyTexture(staging, {}, texture, {});
		recording.Submit();
		if (!m_Device->waitForIdle())
			throw std::runtime_error("GUI verification submission failed");
		size_t pitch = 0;
		const auto* pixels = static_cast<const unsigned char*>(
			m_Device->mapStagingTexture(staging, {}, nvrhi::CpuAccessMode::Read, &pitch));
		if (!pixels)
			throw std::runtime_error("GUI verification mapping failed");
		bool correct = pitch >= 64 * 4;
		size_t textPixels = 0;
		for (size_t y = 0; correct && y < 64; ++y)
			for (size_t x = 0; correct && x < 64; ++x)
			{
				const auto* pixel = pixels + y * pitch + x * 4;
				if (test.UnicodeFont && y >= 32)
				{
					correct = pixel[0] == pixel[1] && pixel[1] == pixel[2] && pixel[3] == 255;
					if (pixel[0])
						++textPixels;
					continue;
				}
				const int expected = x >= 16 && x < 48 && y >= 12 && y < 20 ? 128 : 0;
				correct = std::abs(static_cast<int>(pixel[0]) - expected) <= 1 && pixel[1] == 0 && pixel[2] == 0 &&
						  pixel[3] == 255;
			}
		m_Device->unmapStagingTexture(staging);
		if (!correct || (test.UnicodeFont && textPixels < 10))
			throw std::runtime_error("GUI clipping/texture/blending readback failed");
	}

	GuiRenderer::GuiRenderer(nvrhi::IDevice* device) : m_Device(device), m_Context(ImGui::GetCurrentContext())
	{
		if (!device)
			throw std::invalid_argument("GUI requires a graphics device");
		if (!m_Context)
			throw std::logic_error("GUI renderer requires a current ImGui context");
		if (ImGui::GetIO().BackendRendererName || ImGui::GetIO().BackendRendererUserData)
			throw std::logic_error("ImGui context already has a renderer");
		m_VertexShader = device->createShader(nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Vertex),
											  AsterGuiVertexShader, sizeof(AsterGuiVertexShader));
		m_PixelShader = device->createShader(nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Pixel),
											 AsterGuiFragmentShader, sizeof(AsterGuiFragmentShader));
		const std::array attributes{nvrhi::VertexAttributeDesc()
										.setName("POSITION")
										.setFormat(nvrhi::Format::RG32_FLOAT)
										.setOffset(offsetof(ImDrawVert, pos))
										.setElementStride(sizeof(ImDrawVert)),
									nvrhi::VertexAttributeDesc()
										.setName("TEXCOORD")
										.setFormat(nvrhi::Format::RG32_FLOAT)
										.setOffset(offsetof(ImDrawVert, uv))
										.setElementStride(sizeof(ImDrawVert)),
									nvrhi::VertexAttributeDesc()
										.setName("COLOR")
										.setFormat(nvrhi::Format::RGBA8_UNORM)
										.setOffset(offsetof(ImDrawVert, col))
										.setElementStride(sizeof(ImDrawVert))};
		m_InputLayout = device->createInputLayout(attributes.data(), static_cast<uint32_t>(attributes.size()));
		m_BindingLayout = device->createBindingLayout(nvrhi::BindingLayoutDesc()
														  .setVisibility(nvrhi::ShaderType::AllGraphics)
														  .addItem(nvrhi::BindingLayoutItem::PushConstants(0, 16))
														  .addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
														  .addItem(nvrhi::BindingLayoutItem::Sampler(0)));
		m_Sampler =
			device->createSampler(nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::ClampToEdge));
		if (!m_VertexShader || !m_PixelShader || !m_InputLayout || !m_BindingLayout || !m_Sampler)
			throw std::runtime_error("GUI shader/layout creation failed");
		auto& io = ImGui::GetIO();
		io.BackendRendererName = "Aster_NVRHI";
		io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
	}

	GuiRenderer::~GuiRenderer()
	{
		auto* previous = ImGui::GetCurrentContext();
		ImGui::SetCurrentContext(m_Context);
		for (auto* texture : ImGui::GetPlatformIO().Textures)
			if (m_Textures.contains(texture->GetTexID()))
			{
				texture->SetTexID(ImTextureID_Invalid);
				texture->SetStatus(ImTextureStatus_Destroyed);
			}
		auto& io = ImGui::GetIO();
		io.BackendRendererName = nullptr;
		io.BackendFlags &= ~(ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures);
		ImGui::SetCurrentContext(previous);
	}
	void GuiRenderer::CheckContext() const
	{
		if (ImGui::GetCurrentContext() != m_Context)
			throw std::logic_error("GUI renderer requires its owning ImGui context to be current");
	}

	void GuiRenderer::Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, ImDrawData& data)
	{
		CheckContext();
		if (!commands || !framebuffer)
			throw std::invalid_argument("GUI drawing requires a command list and framebuffer");
		if (data.Textures)
			for (auto* texture : *data.Textures)
			{
				if (texture->Status == ImTextureStatus_WantDestroy)
				{
					m_Textures.erase(texture->GetTexID());
					texture->SetTexID(ImTextureID_Invalid);
					texture->SetStatus(ImTextureStatus_Destroyed);
				}
				else if (texture->Status == ImTextureStatus_WantCreate ||
						 texture->Status == ImTextureStatus_WantUpdates)
				{
					if (texture->Format != ImTextureFormat_RGBA32 || texture->Width <= 0 || texture->Height <= 0 ||
						texture->Width > 16384 || texture->Height > 16384)
						throw std::runtime_error("Unsupported GUI texture");
					if (texture->Status == ImTextureStatus_WantCreate)
					{
						Texture resource;
						resource.Image =
							m_Device->createTexture(nvrhi::TextureDesc()
														.setWidth(static_cast<uint32_t>(texture->Width))
														.setHeight(static_cast<uint32_t>(texture->Height))
														.setFormat(nvrhi::Format::RGBA8_UNORM)
														.setInitialState(nvrhi::ResourceStates::ShaderResource)
														.setKeepInitialState(true));
						if (!resource.Image)
							throw std::runtime_error("GUI texture allocation failed");
						resource.Bindings = m_Device->createBindingSet(
							nvrhi::BindingSetDesc()
								.addItem(nvrhi::BindingSetItem::PushConstants(0, 16))
								.addItem(nvrhi::BindingSetItem::Texture_SRV(0, resource.Image))
								.addItem(nvrhi::BindingSetItem::Sampler(0, m_Sampler)),
							m_BindingLayout);
						if (!resource.Bindings)
							throw std::runtime_error("GUI texture binding failed");
						texture->SetTexID(m_NextTexture++);
						m_Textures.emplace(texture->GetTexID(), std::move(resource));
					}
					// Full upload also handles dynamic font-atlas update rectangles correctly.
					commands->writeTexture(m_Textures.at(texture->GetTexID()).Image, 0, 0, texture->GetPixels(),
										   static_cast<size_t>(texture->GetPitch()));
					texture->SetStatus(ImTextureStatus_OK);
				}
			}
		if (data.TotalVtxCount <= 0 || data.TotalIdxCount <= 0 || data.DisplaySize.x <= 0 || data.DisplaySize.y <= 0)
			return;
		if (data.TotalVtxCount > 4000000 || data.TotalIdxCount > 12000000)
			throw std::runtime_error("GUI geometry budget exceeded");
		std::vector<ImDrawVert> vertices;
		std::vector<ImDrawIdx> indices;
		vertices.reserve(static_cast<size_t>(data.TotalVtxCount));
		indices.reserve(static_cast<size_t>(data.TotalIdxCount));
		for (const auto* list : data.CmdLists)
		{
			vertices.insert(vertices.end(), list->VtxBuffer.begin(), list->VtxBuffer.end());
			indices.insert(indices.end(), list->IdxBuffer.begin(), list->IdxBuffer.end());
		}
		auto buffer = [&](nvrhi::BufferHandle& handle, size_t bytes, bool vertex)
		{
			if (!handle || handle->getDesc().byteSize < bytes)
				handle = m_Device->createBuffer(nvrhi::BufferDesc()
													.setByteSize(bytes)
													.setIsVertexBuffer(vertex)
													.setIsIndexBuffer(!vertex)
													.setInitialState(vertex ? nvrhi::ResourceStates::VertexBuffer
																			: nvrhi::ResourceStates::IndexBuffer)
													.setKeepInitialState(true));
			if (!handle)
				throw std::runtime_error("GUI geometry allocation failed");
		};
		buffer(m_Vertices, vertices.size() * sizeof(ImDrawVert), true);
		buffer(m_Indices, indices.size() * sizeof(ImDrawIdx), false);
		commands->writeBuffer(m_Vertices, vertices.data(), vertices.size() * sizeof(ImDrawVert));
		commands->writeBuffer(m_Indices, indices.data(), indices.size() * sizeof(ImDrawIdx));
		const auto& info = framebuffer->getFramebufferInfo();
		auto& pipeline = m_Pipelines[{info.colorFormats[0], info.depthFormat}];
		if (!pipeline)
		{
			nvrhi::GraphicsPipelineDesc desc;
			desc.setVertexShader(m_VertexShader)
				.setPixelShader(m_PixelShader)
				.setInputLayout(m_InputLayout)
				.addBindingLayout(m_BindingLayout);
			desc.renderState.rasterState.setCullMode(nvrhi::RasterCullMode::None);
			desc.renderState.depthStencilState.setDepthTestEnable(false).setDepthWriteEnable(false);
			desc.renderState.blendState.targets[0]
				.setBlendEnable(true)
				.setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
				.setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
				.setSrcBlendAlpha(nvrhi::BlendFactor::One)
				.setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
			pipeline = m_Device->createGraphicsPipeline(desc, info);
			if (!pipeline)
				throw std::runtime_error("GUI pipeline creation failed");
		}
		const std::array<float, 4> constants{2 / data.DisplaySize.x, -2 / data.DisplaySize.y,
											 -1 - data.DisplayPos.x * 2 / data.DisplaySize.x,
											 1 + data.DisplayPos.y * 2 / data.DisplaySize.y};
		uint32_t vertexOffset = 0, indexOffset = 0;
		for (const auto* list : data.CmdLists)
		{
			for (const auto& draw : list->CmdBuffer)
			{
				if (draw.UserCallback)
				{
					if (draw.UserCallback != ImDrawCallback_ResetRenderState)
						draw.UserCallback(list, &draw);
					continue;
				}
				auto clip = [&](float value, float origin, float scale, uint32_t limit)
				{ return static_cast<int>(std::clamp((value - origin) * scale, 0.0f, static_cast<float>(limit))); };
				nvrhi::Rect scissor(clip(draw.ClipRect.x, data.DisplayPos.x, data.FramebufferScale.x, info.width),
									clip(draw.ClipRect.z, data.DisplayPos.x, data.FramebufferScale.x, info.width),
									clip(draw.ClipRect.y, data.DisplayPos.y, data.FramebufferScale.y, info.height),
									clip(draw.ClipRect.w, data.DisplayPos.y, data.FramebufferScale.y, info.height));
				if (scissor.maxX <= scissor.minX || scissor.maxY <= scissor.minY)
					continue;
				nvrhi::GraphicsState state;
				state.setPipeline(pipeline)
					.setFramebuffer(framebuffer)
					.addBindingSet(m_Textures.at(draw.GetTexID()).Bindings)
					.setViewport(nvrhi::ViewportState()
									 .addViewport(nvrhi::Viewport(static_cast<float>(info.width),
																  static_cast<float>(info.height)))
									 .addScissorRect(scissor))
					.addVertexBuffer(nvrhi::VertexBufferBinding{m_Vertices, 0, 0})
					.setIndexBuffer(nvrhi::IndexBufferBinding{
						m_Indices, sizeof(ImDrawIdx) == 2 ? nvrhi::Format::R16_UINT : nvrhi::Format::R32_UINT, 0});
				commands->setGraphicsState(state);
				commands->setPushConstants(constants.data(), sizeof(constants));
				commands->drawIndexed(nvrhi::DrawArguments()
										  .setVertexCount(draw.ElemCount)
										  .setStartIndexLocation(indexOffset + draw.IdxOffset)
										  .setStartVertexLocation(vertexOffset + draw.VtxOffset));
			}
			vertexOffset += static_cast<uint32_t>(list->VtxBuffer.Size);
			indexOffset += static_cast<uint32_t>(list->IdxBuffer.Size);
		}
	}
}
