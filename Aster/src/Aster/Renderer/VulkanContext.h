#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string>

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
		bool Present(const std::array<float, 4>& color);
		void VerifyReadback();
		void SetPreviewModel(const ModelAsset& model);

	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
	};

}
