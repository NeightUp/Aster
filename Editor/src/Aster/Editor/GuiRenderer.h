#pragma once

#include <imgui.h>
#include <map>
#include <memory>
#include <nvrhi/nvrhi.h>

namespace Aster
{
	// Owns QA geometry; its texture references borrow the current ImGui context.
	struct GuiReadbackTest
	{
		std::unique_ptr<ImDrawList> Commands;
		bool UnicodeFont = false;
	};

	// Main-thread renderer; the caller serializes graphics frames. The graphics
	// device and the ImGui context current at construction must outlive this object.
	// Draw/readback require that ImGui context to be current. Destruction selects
	// the owning context temporarily and restores the caller's previous context.
	// Only one renderer may be attached to each ImGui context.
	class GuiRenderer
	{
	public:
		explicit GuiRenderer(nvrhi::IDevice* device);
		~GuiRenderer();
		GuiRenderer(const GuiRenderer&) = delete;
		GuiRenderer& operator=(const GuiRenderer&) = delete;
		void Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, ImDrawData& data);
		// Prepare during an active frame. Verify after Render() and normal texture
		// upload, before the owning ImGui context is destroyed. Both use the main thread.
		GuiReadbackTest PrepareReadback(bool verifyUnicodeFont = false);
		void VerifyReadback(const GuiReadbackTest& test);
		ImTextureRef RegisterTexture(nvrhi::ITexture* texture);
		void UnregisterTexture(ImTextureRef texture);

	private:
		void CheckContext() const;
		struct Texture
		{
			nvrhi::TextureHandle Image;
			nvrhi::BindingSetHandle Bindings;
		};
		nvrhi::IDevice* m_Device;
		ImGuiContext* m_Context;
		nvrhi::ShaderHandle m_VertexShader, m_PixelShader;
		nvrhi::InputLayoutHandle m_InputLayout;
		nvrhi::BindingLayoutHandle m_BindingLayout;
		nvrhi::SamplerHandle m_Sampler;
		nvrhi::BufferHandle m_Vertices, m_Indices;
		std::map<ImTextureID, Texture> m_Textures;
		std::map<std::pair<nvrhi::Format, nvrhi::Format>, nvrhi::GraphicsPipelineHandle> m_Pipelines;
		ImTextureID m_NextTexture = 1;
	};
}
