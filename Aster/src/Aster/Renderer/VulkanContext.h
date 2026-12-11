#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace nvrhi
{
	class IDevice;
	class ICommandList;
	class IFramebuffer;
}

namespace Aster
{

	class Window;
	struct ModelAsset;

	struct GraphicsSettings
	{
		bool RequireValidation = false;
	};

	// One active context per process (NVRHI's global Vulkan dispatcher).
	// A supplied window must outlive this object. Use on its owning thread.
	class VulkanContext
	{
	public:
		explicit VulkanContext(Window* window = nullptr, const GraphicsSettings& settings = {});
		~VulkanContext();
		VulkanContext(const VulkanContext&) = delete;
		VulkanContext& operator=(const VulkanContext&) = delete;
		const std::string& GetDeviceName() const;
		bool IsValidationEnabled() const;
		size_t GetErrorCount() const;
		using FrameOverlay = std::function<void(nvrhi::ICommandList*, nvrhi::IFramebuffer*)>;
		// Optional scene callback draws into cleared linear HDR + D32 attachments
		// before tone mapping and the display overlay. Mutually exclusive with a model preview.
		using FrameScene = FrameOverlay;
		// Overlay resources must outlive submission; Present waits for its graphics
		// submission to complete, without waiting for the display to consume the image.
		// Parameter-only validation errors are recoverable. A failure during GPU
		// work or a frame callback faults presentation: later calls throw without
		// acquiring images or invoking callbacks. Destroy/recreate the context.
		// Recursive Present calls are rejected before GPU work; a callback may
		// catch that logic_error and finish its original frame normally.
		bool Present(const std::array<float, 4>& color, const FrameOverlay& overlay = {}, const FrameScene& scene = {},
					 float exposure = 0);
		nvrhi::IDevice* GetRHIDevice() const;
		void VerifyReadback();
		void SetPreviewModel(const ModelAsset& model);

	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
	};

}
