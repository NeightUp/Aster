#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Platform/Window.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Renderer/EnvironmentTextures.h"
#include "Aster/Renderer/MeshPreview.h"
#include "Aster/Renderer/SkyRenderer.h"
#include "Aster/Renderer/ToneMapper.h"
#include "Aster/Renderer/VulkanLibrary.h"

#include <GLFW/glfw3.h>
#include <nvrhi/validation.h>
#include <nvrhi/vulkan.h>
#include <vulkan/vulkan.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

namespace Aster
{

	namespace
	{
		std::atomic<bool> s_ContextActive{false};
		enum class MeshVerification
		{
			Textured,
			Minified,
			Lit,
			Masked,
			Mirrored,
			SceneInstance,
			RoughnessMap,
			MetallicMap,
			NormalY,
			NormalNegativeY,
			NormalX,
			NormalMirroredX,
			NormalMirroredY,
			NormalScaleZero,
			OcclusionMap,
			OcclusionDirect,
			EmissiveMap,
			SharedColorData,
			HDREmission,
			DiffuseConstant,
			DiffuseZero,
			DiffuseRotatedBright,
			DiffuseRotatedDark,
			DiffuseOccluded,
			DiffuseUnlit,
			SpecularSmooth,
			SpecularRough,
			SpecularRotatedBright,
			SpecularRotatedDark,
			SpecularOccluded,
			SpecularReset,
			SpecularUnlit,
			SpecularNorth,
			SpecularSouth,
			SpecularPositiveZ,
			SpecularNegativeZ,
			SpecularRoughDirectional
		};

		struct ContextLease
		{
			ContextLease()
			{
				if (s_ContextActive.exchange(true))
					throw std::logic_error("Only one Vulkan context may be active per process");
			}
			~ContextLease()
			{
				s_ContextActive.store(false);
			}
		};

		bool HasExtension(const std::vector<vk::ExtensionProperties>& extensions, const char* name)
		{
			return std::any_of(extensions.begin(), extensions.end(), [name](const auto& extension)
							   { return std::strcmp(extension.extensionName, name) == 0; });
		}
	}

	class VulkanContext::Impl : public nvrhi::IMessageCallback
	{
	public:
		Impl(Window* window, const GraphicsSettings& settings) : m_Loader(GetVulkanLibraryPath()), m_Window(window)
		{
			try
			{
				Initialize(settings);
			}
			catch (...)
			{
				Shutdown();
				throw;
			}
		}

		~Impl() override
		{
			Shutdown();
		}

		void message(nvrhi::MessageSeverity severity, const char* text) override
		{
			if (severity == nvrhi::MessageSeverity::Error || severity == nvrhi::MessageSeverity::Fatal)
				++Errors;
			std::cerr << "NVRHI: " << text << '\n';
		}

		static VKAPI_ATTR vk::Bool32 VKAPI_CALL DebugMessage(vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
															 vk::DebugUtilsMessageTypeFlagsEXT,
															 const vk::DebugUtilsMessengerCallbackDataEXT* data,
															 void* user)
		{
			auto* self = static_cast<Impl*>(user);
			if (severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
				++self->Errors;
			std::cerr << "Vulkan: " << data->pMessage << '\n';
			return VK_FALSE;
		}

		void Initialize(const GraphicsSettings& settings)
		{
			auto getProc = m_Loader.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
			if (!getProc)
				throw std::runtime_error("Vulkan loader unavailable; install a Vulkan-capable graphics driver");
			VULKAN_HPP_DEFAULT_DISPATCHER.init(getProc);
			if (!VULKAN_HPP_DEFAULT_DISPATCHER.vkEnumerateInstanceVersion ||
				vk::enumerateInstanceVersion() < VK_API_VERSION_1_3)
				throw std::runtime_error("Aster requires Vulkan 1.3 or newer");

			auto availableExtensions = vk::enumerateInstanceExtensionProperties();
			std::vector<const char*> extensions;
			if (m_Window)
			{
				uint32_t count = 0;
				const char** required = glfwGetRequiredInstanceExtensions(&count);
				if (!required || count == 0)
					throw std::runtime_error("GLFW cannot provide Vulkan presentation extensions");
				extensions.assign(required, required + count);
			}
			vk::InstanceCreateFlags flags;
			if (HasExtension(availableExtensions, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME))
			{
				extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
				flags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
			}
			std::vector<const char*> layers;
			for (const auto& layer : vk::enumerateInstanceLayerProperties())
			{
				if (std::strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0)
					ValidationEnabled = true;
			}
			ValidationEnabled =
				ValidationEnabled && HasExtension(availableExtensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
			if (settings.RequireValidation && !ValidationEnabled)
				throw std::runtime_error(
					"Khronos Vulkan validation layer and debug-utils extension are required but unavailable");
			if (ValidationEnabled)
			{
				layers.push_back("VK_LAYER_KHRONOS_validation");
				extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
			}
			vk::DebugUtilsMessengerCreateInfoEXT debugInfo;
			debugInfo
				.setMessageSeverity(vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
									vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
				.setMessageType(vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
								vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation |
								vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance)
				.setPfnUserCallback(DebugMessage)
				.setPUserData(this);
			vk::ApplicationInfo app;
			app.setPApplicationName("Aster").setPEngineName("Aster").setApiVersion(VK_API_VERSION_1_3);
			vk::InstanceCreateInfo instanceInfo;
			instanceInfo.setPApplicationInfo(&app)
				.setPEnabledExtensionNames(extensions)
				.setPEnabledLayerNames(layers)
				.setFlags(flags);
			if (ValidationEnabled)
				instanceInfo.setPNext(&debugInfo);
			m_Instance = vk::createInstanceUnique(instanceInfo);
			VULKAN_HPP_DEFAULT_DISPATCHER.init(*m_Instance);
			if (ValidationEnabled)
				m_Debug = m_Instance->createDebugUtilsMessengerEXTUnique(debugInfo);
			if (m_Window)
			{
				VkSurfaceKHR surface{};
				if (glfwCreateWindowSurface(*m_Instance, m_Window->GetNativeHandle(), nullptr, &surface) != VK_SUCCESS)
					throw std::runtime_error("Vulkan window surface creation failed");
				m_Surface = vk::UniqueSurfaceKHR(surface, {*m_Instance});
			}

			for (auto physical : m_Instance->enumeratePhysicalDevices())
			{
				if (physical.getProperties().apiVersion < VK_API_VERSION_1_3)
					continue;
				auto features = physical.getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan12Features,
													  vk::PhysicalDeviceVulkan13Features>();
				if (!features.get<vk::PhysicalDeviceVulkan12Features>().timelineSemaphore ||
					!features.get<vk::PhysicalDeviceVulkan13Features>().synchronization2 ||
					!features.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering)
					continue;
				auto deviceExtensions = physical.enumerateDeviceExtensionProperties();
				if (m_Surface && !HasExtension(deviceExtensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
					continue;
				auto families = physical.getQueueFamilyProperties();
				for (uint32_t index = 0; index < families.size(); ++index)
				{
					if (!(families[index].queueFlags & vk::QueueFlagBits::eGraphics))
						continue;
					if (m_Surface && !physical.getSurfaceSupportKHR(index, *m_Surface))
						continue;
					m_Physical = physical;
					m_QueueFamily = index;
					break;
				}
				if (m_Physical)
					break;
			}
			if (!m_Physical)
				throw std::runtime_error(
					"No Vulkan 1.3 graphics device with timeline semaphores, synchronization2, dynamic rendering and "
					"required presentation support");
			DeviceName = m_Physical.getProperties().deviceName.data();
			std::vector<const char*> deviceExtensions;
			if (m_Surface)
				deviceExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
			if (HasExtension(m_Physical.enumerateDeviceExtensionProperties(), "VK_KHR_portability_subset"))
				deviceExtensions.push_back("VK_KHR_portability_subset");
			float priority = 1.0f;
			vk::DeviceQueueCreateInfo queueInfo;
			queueInfo.setQueueFamilyIndex(m_QueueFamily).setQueuePriorities(priority);
			vk::PhysicalDeviceVulkan12Features features12;
			features12.setTimelineSemaphore(true);
			vk::PhysicalDeviceVulkan13Features features13;
			features13.setSynchronization2(true).setDynamicRendering(true);
			features12.setPNext(&features13);
			vk::DeviceCreateInfo deviceInfo;
			deviceInfo.setQueueCreateInfos(queueInfo).setPEnabledExtensionNames(deviceExtensions).setPNext(&features12);
			m_Device = m_Physical.createDeviceUnique(deviceInfo);
			VULKAN_HPP_DEFAULT_DISPATCHER.init(*m_Device);
			m_Queue = m_Device->getQueue(m_QueueFamily, 0);
			nvrhi::vulkan::DeviceDesc desc{};
			desc.instance = *m_Instance;
			desc.physicalDevice = m_Physical;
			desc.device = *m_Device;
			desc.graphicsQueue = m_Queue;
			desc.graphicsQueueIndex = static_cast<int>(m_QueueFamily);
			desc.errorCB = this;
			desc.instanceExtensions = extensions.data();
			desc.numInstanceExtensions = extensions.size();
			desc.deviceExtensions = deviceExtensions.data();
			desc.numDeviceExtensions = deviceExtensions.size();
			m_Backend = nvrhi::vulkan::createDevice(desc);
			if (!m_Backend)
				throw std::runtime_error("NVRHI Vulkan device creation failed");
			m_RHI = nvrhi::validation::createValidationLayer(m_Backend);
			if (!m_RHI)
				throw std::runtime_error("NVRHI validation device creation failed");
			if (m_Surface)
				RecreateSwapchain();
		}

		void Shutdown() noexcept
		{
			if (m_Device)
			{
				try
				{
					m_Device->waitIdle();
				}
				catch (const std::exception& error)
				{
					std::cerr << "Vulkan shutdown: " << error.what() << '\n';
				}
			}
			m_Preview.reset();
			m_EnvironmentBRDF = nullptr;
			m_ToneMapper.reset();
			m_HDRFramebuffer = nullptr;
			m_HDR = nullptr;
			m_Framebuffers.clear();
			m_Depth = nullptr;
			m_Targets.clear();
			m_Finished.clear();
			m_Acquire.reset();
			m_Swapchain.reset();
			m_RHI = nullptr;
			m_Backend = nullptr;
			m_Device.reset();
			m_Surface.reset();
			m_Debug.reset();
			m_Instance.reset();
		}

		bool RecreateSwapchain()
		{
			auto [width, height] = m_Window->GetFramebufferSize();
			if (width == 0 || height == 0)
				return false;
			m_Device->waitIdle();
			auto caps = m_Physical.getSurfaceCapabilitiesKHR(*m_Surface);
			m_Extent = caps.currentExtent;
			if (m_Extent.width == std::numeric_limits<uint32_t>::max())
			{
				m_Extent.width =
					std::clamp(static_cast<uint32_t>(width), caps.minImageExtent.width, caps.maxImageExtent.width);
				m_Extent.height =
					std::clamp(static_cast<uint32_t>(height), caps.minImageExtent.height, caps.maxImageExtent.height);
			}
			m_WindowSize = {width, height};
			auto formats = m_Physical.getSurfaceFormatsKHR(*m_Surface);
			auto format = std::find_if(formats.begin(), formats.end(),
									   [](const auto& candidate)
									   {
										   return candidate.format == vk::Format::eB8G8R8A8Unorm &&
												  candidate.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear;
									   });
			if (format == formats.end())
				throw std::runtime_error("Surface does not support BGRA8 UNORM presentation");
			auto usage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransferDst;
			if ((caps.supportedUsageFlags & usage) != usage)
				throw std::runtime_error("Surface lacks render/clear usage support");
			uint32_t count = caps.minImageCount + 1;
			if (caps.maxImageCount > 0)
				count = std::min(count, caps.maxImageCount);
			vk::CompositeAlphaFlagBitsKHR alpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
			for (auto candidate :
				 {vk::CompositeAlphaFlagBitsKHR::eOpaque, vk::CompositeAlphaFlagBitsKHR::ePreMultiplied,
				  vk::CompositeAlphaFlagBitsKHR::ePostMultiplied, vk::CompositeAlphaFlagBitsKHR::eInherit})
				if (caps.supportedCompositeAlpha & candidate)
				{
					alpha = candidate;
					break;
				}
			vk::SwapchainCreateInfoKHR info;
			info.setSurface(*m_Surface)
				.setMinImageCount(count)
				.setImageFormat(format->format)
				.setImageColorSpace(format->colorSpace)
				.setImageExtent(m_Extent)
				.setImageArrayLayers(1)
				.setImageUsage(usage)
				.setImageSharingMode(vk::SharingMode::eExclusive)
				.setPreTransform(caps.currentTransform)
				.setCompositeAlpha(alpha)
				.setPresentMode(vk::PresentModeKHR::eFifo)
				.setClipped(true)
				.setOldSwapchain(m_Swapchain ? *m_Swapchain : vk::SwapchainKHR{});
			auto replacement = m_Device->createSwapchainKHRUnique(info);
			m_Framebuffers.clear();
			m_Targets.clear();
			m_Finished.clear();
			m_Swapchain = std::move(replacement);
			m_Acquire = m_Device->createSemaphoreUnique({});
			m_Depth = CreateDepth(m_Extent.width, m_Extent.height);
			m_HDR = CreateHDR(m_Extent.width, m_Extent.height);
			m_HDRFramebuffer = m_RHI->createFramebuffer(
				nvrhi::FramebufferDesc().addColorAttachment(m_HDR).setDepthAttachment(m_Depth));
			if (!m_HDRFramebuffer)
				throw std::runtime_error("Cannot create HDR presentation framebuffer");
			if (!m_ToneMapper)
				m_ToneMapper = std::make_unique<ToneMapper>(m_RHI);
			for (auto image : m_Device->getSwapchainImagesKHR(*m_Swapchain))
			{
				nvrhi::TextureDesc texture;
				texture.setWidth(m_Extent.width)
					.setHeight(m_Extent.height)
					.setFormat(nvrhi::Format::BGRA8_UNORM)
					.setIsRenderTarget(true)
					.setDebugName("Aster swapchain");
				texture.isShaderResource = false;
				m_Targets.push_back(m_RHI->createHandleForNativeTexture(
					nvrhi::ObjectTypes::VK_Image, nvrhi::Object(static_cast<VkImage>(image)), texture));
				if (!m_Targets.back())
					throw std::runtime_error("Cannot wrap swapchain image");
				m_Framebuffers.push_back(m_RHI->createFramebuffer(
					nvrhi::FramebufferDesc().addColorAttachment(m_Targets.back()).setDepthAttachment(m_Depth)));
				if (!m_Framebuffers.back())
					throw std::runtime_error("Cannot create swapchain framebuffer");
				m_Finished.push_back(m_Device->createSemaphoreUnique({}));
			}
			m_Initialized.assign(m_Targets.size(), false);
			return true;
		}

		nvrhi::IDevice* GetRHIDevice() const
		{
			return m_RHI;
		}

		bool Present(const std::array<float, 4>& color, const FrameOverlay& overlay, const FrameScene& scene,
					 float exposure)
		{
			if (!m_Window)
				throw std::logic_error("Cannot present without a window");
			if (m_PresentationFaulted)
				throw std::logic_error("Presentation failed earlier; recreate the Vulkan context");
			if (m_Presenting)
				throw std::logic_error("Cannot present recursively from a frame callback");
			if (scene && m_Preview)
				throw std::invalid_argument("Choose a scene renderer or a model preview");
			if (!std::isfinite(exposure) || exposure < -16 || exposure > 16)
				throw std::invalid_argument("Exposure must be finite stops in [-16,16]");
			for (float channel : color)
				if (!std::isfinite(channel))
					throw std::invalid_argument("Clear color must be finite");
			try
			{
				m_Presenting = true;
				const bool presented = PresentFrame(color, overlay, scene, exposure);
				m_Presenting = false;
				return presented;
			}
			catch (...)
			{
				m_Presenting = false;
				m_PresentationFaulted = true;
				throw;
			}
		}

		bool PresentFrame(const std::array<float, 4>& color, const FrameOverlay& overlay, const FrameScene& scene,
						  float exposure)
		{
			auto size = m_Window->GetFramebufferSize();
			if (size.first == 0 || size.second == 0)
				return false;
			if ((!m_Swapchain || size != m_WindowSize) && !RecreateSwapchain())
				return false;
			uint32_t index = 0;
			auto acquired = m_Device->acquireNextImageKHR(*m_Swapchain, std::numeric_limits<uint64_t>::max(),
														  *m_Acquire, {}, &index);
			if (acquired == vk::Result::eErrorOutOfDateKHR)
			{
				RecreateSwapchain();
				return false;
			}
			if (acquired != vk::Result::eSuccess && acquired != vk::Result::eSuboptimalKHR)
				throw std::runtime_error("Swapchain image acquisition failed: " + vk::to_string(acquired));
			m_Backend->queueWaitForSemaphore(nvrhi::CommandQueue::Graphics, *m_Acquire, 0);
			auto commands = m_RHI->createCommandList();
			if (!commands)
				throw std::runtime_error("Cannot create graphics command list");
			CommandRecording recording(m_RHI, commands);
			commands->beginTrackingTextureState(m_Targets[index], nvrhi::AllSubresources,
												m_Initialized[index] ? nvrhi::ResourceStates::Present
																	 : nvrhi::ResourceStates::Common);
			commands->clearTextureFloat(m_Targets[index], nvrhi::AllSubresources,
										nvrhi::Color(color[0], color[1], color[2], color[3]));
			commands->clearDepthStencilTexture(m_Depth, nvrhi::AllSubresources, true, 1.0f, false, 0);
			if (m_Preview || scene)
			{
				commands->clearTextureFloat(m_HDR, nvrhi::AllSubresources,
											nvrhi::Color(color[0], color[1], color[2], color[3]));
				float aspect = static_cast<float>(m_Extent.width) / static_cast<float>(m_Extent.height);
				if (scene)
					scene(commands, m_HDRFramebuffer);
				else
					m_Preview->Draw(commands, m_HDRFramebuffer, m_Preview->GetPreviewCamera(aspect),
									m_Preview->GetPreviewCameraPosition(aspect));
				m_ToneMapper->Draw(commands, m_HDR, m_Framebuffers[index], exposure);
			}
			if (overlay)
				overlay(commands, m_Framebuffers[index]);
			commands->setTextureState(m_Targets[index], nvrhi::AllSubresources, nvrhi::ResourceStates::Present);
			commands->commitBarriers();
			recording.Close();
			m_Backend->queueSignalSemaphore(nvrhi::CommandQueue::Graphics, *m_Finished[index], 0);
			const uint64_t submission = recording.Submit();
			if (submission == 0)
				throw std::runtime_error("Graphics submission returned no completion value");
			m_Initialized[index] = true;
			vk::PresentInfoKHR present;
			present.setWaitSemaphores(*m_Finished[index]).setSwapchains(*m_Swapchain).setImageIndices(index);
			auto result = m_Queue.presentKHR(&present);
			// NVRHI signals its graphics tracking timeline with the returned submission
			// ID. Finish callback resources and consume the acquire semaphore before
			// returning, without also draining the presentation operation. Presentation
			// semaphores remain per-image; resize and shutdown still drain the device.
			const vk::Semaphore completion = m_Backend->getQueueSemaphore(nvrhi::CommandQueue::Graphics);
			if (!completion)
				throw std::runtime_error("Graphics queue has no completion semaphore");
			vk::SemaphoreWaitInfo wait;
			wait.setSemaphores(completion).setValues(submission);
			const auto waited = m_Device->waitSemaphores(&wait, std::numeric_limits<uint64_t>::max());
			if (waited != vk::Result::eSuccess)
				throw std::runtime_error("Graphics completion wait failed: " + vk::to_string(waited));
			m_RHI->runGarbageCollection();
			if (result == vk::Result::eErrorOutOfDateKHR || result == vk::Result::eSuboptimalKHR ||
				acquired == vk::Result::eSuboptimalKHR)
				RecreateSwapchain();
			else if (result != vk::Result::eSuccess)
				throw std::runtime_error("Presentation failed: " + vk::to_string(result));
			return true;
		}

		void Readback()
		{
			bool rejected = false;
			try
			{
				SetPreview(ModelAsset{});
			}
			catch (const std::invalid_argument&)
			{
				rejected = true;
			}
			if (!rejected)
				throw std::runtime_error("Empty preview model was accepted");
			nvrhi::TextureDesc desc;
			desc.setWidth(17)
				.setHeight(9)
				.setFormat(nvrhi::Format::RGBA8_UNORM)
				.setIsRenderTarget(true)
				.setDebugName("Aster GPU verification")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
			auto texture = m_RHI->createTexture(desc);
			auto staging = m_RHI->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
			auto commands = m_RHI->createCommandList();
			if (!texture || !staging || !commands)
				throw std::runtime_error("GPU verification resource allocation failed");
			CommandRecording recording(m_RHI, commands);
			commands->clearTextureFloat(texture, nvrhi::AllSubresources, nvrhi::Color(0.25f, 0.5f, 0.75f, 1.0f));
			commands->copyTexture(staging, {}, texture, {});
			recording.Close();
			recording.Submit();
			m_Device->waitIdle();
			size_t pitch = 0;
			auto* data = static_cast<const unsigned char*>(
				m_RHI->mapStagingTexture(staging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			if (!data)
				throw std::runtime_error("GPU readback mapping failed");
			bool correct = pitch >= 17 * 4;
			for (size_t row = 0; correct && row < 9; ++row)
				for (size_t column = 0; correct && column < 17; ++column)
				{
					const auto* pixel = data + row * pitch + column * 4;
					correct = std::abs(static_cast<int>(pixel[0]) - 64) <= 1 &&
							  std::abs(static_cast<int>(pixel[1]) - 128) <= 1 &&
							  std::abs(static_cast<int>(pixel[2]) - 191) <= 1 && pixel[3] == 255;
				}
			m_RHI->unmapStagingTexture(staging);
			if (!correct)
				throw std::runtime_error("GPU clear/readback pixels differ from expected color");
			VerifyMesh(MeshVerification::Textured);
			ToneMapper(m_RHI).VerifyReadback();
			SkyRenderer(m_RHI).VerifyReadback();
			VerifyMesh(MeshVerification::Minified);
			VerifyMesh(MeshVerification::Lit);
			VerifyMesh(MeshVerification::Masked);
			VerifyMesh(MeshVerification::Mirrored);
			VerifyMesh(MeshVerification::SceneInstance);
			for (auto mode : {MeshVerification::RoughnessMap,
							  MeshVerification::MetallicMap,
							  MeshVerification::NormalY,
							  MeshVerification::NormalNegativeY,
							  MeshVerification::NormalX,
							  MeshVerification::NormalMirroredX,
							  MeshVerification::NormalMirroredY,
							  MeshVerification::NormalScaleZero,
							  MeshVerification::OcclusionMap,
							  MeshVerification::OcclusionDirect,
							  MeshVerification::EmissiveMap,
							  MeshVerification::SharedColorData,
							  MeshVerification::HDREmission,
							  MeshVerification::DiffuseConstant,
							  MeshVerification::DiffuseZero,
							  MeshVerification::DiffuseRotatedBright,
							  MeshVerification::DiffuseRotatedDark,
							  MeshVerification::DiffuseOccluded,
							  MeshVerification::DiffuseUnlit,
							  MeshVerification::SpecularSmooth,
							  MeshVerification::SpecularRough,
							  MeshVerification::SpecularRotatedBright,
							  MeshVerification::SpecularRotatedDark,
							  MeshVerification::SpecularOccluded,
							  MeshVerification::SpecularReset,
							  MeshVerification::SpecularUnlit,
							  MeshVerification::SpecularNorth,
							  MeshVerification::SpecularSouth,
							  MeshVerification::SpecularPositiveZ,
							  MeshVerification::SpecularNegativeZ,
							  MeshVerification::SpecularRoughDirectional})
				VerifyMesh(mode);
			if (Errors != 0)
				throw std::runtime_error("GPU validation reported errors");
		}

		void SetPreview(const ModelAsset& model)
		{
			m_Device->waitIdle();
			auto replacement = std::make_unique<MeshPreview>(m_RHI, model);
			m_Preview = std::move(replacement);
		}

		void VerifyMesh(MeshVerification mode)
		{
			bool minified = mode == MeshVerification::Minified;
			bool materialMap = mode >= MeshVerification::RoughnessMap;
			bool lit = mode == MeshVerification::Lit || materialMap;
			ModelAsset model;
			MeshPrimitive primitive;
			primitive.Vertices.resize(3);
			primitive.Vertices[0].Position = {-0.75f, -0.75f, 0.5f};
			primitive.Vertices[1].Position = {0.75f, -0.75f, 0.5f};
			primitive.Vertices[2].Position = {0.0f, 0.75f, 0.5f};
			primitive.Vertices[0].TexCoords[0] = {0, 0};
			primitive.Vertices[1].TexCoords[0] = {1, 0};
			primitive.Vertices[2].TexCoords[0] = {0.5f, 1};
			for (auto& vertex : primitive.Vertices)
				vertex.Normal = {0, 0, 1};
			primitive.Indices = {0, 1, 2};
			primitive.Material = 0;
			model.Materials.emplace_back().BaseColor = {1, 1, 1, 1};
			model.Materials.back().Unlit = !lit;
			model.Materials.back().Metallic = 0;
			model.Materials.back().Roughness = 0.7f;
			model.Images.emplace_back().Pixels = ImagePixels{1, 1, {255, 0, 0, 255}};
			model.Textures.emplace_back().Image = 0;
			model.Materials.back().BaseColorTexture = MaterialTexture{0};
			if (mode == MeshVerification::Masked)
			{
				model.Materials.back().AlphaMode = MaterialAlphaMode::Mask;
				model.Images.back().Pixels.RGBA[3] = 0;
			}
			if (minified)
			{
				model.Images.back().Pixels =
					ImagePixels{2, 2, {255, 0, 0, 255, 0, 0, 255, 255, 255, 0, 0, 255, 0, 0, 255, 255}};
				model.Materials.back().BaseColorTexture->UVScale = {64, 64};
			}
			// Quantized reference colors for the center pixel (world position
			// 1/64, -1/64, 0.5), evaluated independently with linear glTF channels,
			// GGX direct light and the documented tone/sRGB curves. A three-code
			// tolerance accommodates shader and texture-conversion precision.
			std::array<int, 3> expectedMap{};
			if (materialMap)
			{
				auto& material = model.Materials[0];
				model.Images.emplace_back().Pixels = ImagePixels{1, 1, {0, 128, 0, 255}};
				model.Textures.emplace_back().Image = 1;
				if (mode == MeshVerification::RoughnessMap || mode == MeshVerification::MetallicMap)
				{
					material.Metallic = 1;
					material.MetallicRoughnessTexture = MaterialTexture{1};
					expectedMap = {222, 9, 9};
					if (mode == MeshVerification::MetallicMap)
					{
						model.Images[1].Pixels.RGBA[2] = 255;
						expectedMap = {151, 0, 0};
					}
				}
				else if (mode >= MeshVerification::NormalY && mode <= MeshVerification::NormalScaleZero)
				{
					primitive.HasTangents = true;
					material.NormalTexture = MaterialTexture{1};
					model.Images[1].Pixels.RGBA = {128, 255, 128, 255};
					expectedMap = {212, 6, 6};
					if (mode == MeshVerification::NormalNegativeY)
					{
						model.Images[1].Pixels.RGBA[1] = 0;
						expectedMap = {38, 0, 0};
					}
					if (mode == MeshVerification::NormalScaleZero)
					{
						material.NormalTexture->Scale = 0;
						expectedMap = {223, 25, 25};
					}
					if (mode == MeshVerification::NormalX || mode == MeshVerification::NormalMirroredX)
					{
						model.Images[1].Pixels.RGBA = {255, 128, 128, 255};
						expectedMap = mode == MeshVerification::NormalX ? std::array{174, 3, 3} : std::array{38, 0, 0};
					}
				}
				else if (mode == MeshVerification::OcclusionMap || mode == MeshVerification::OcclusionDirect)
				{
					if (mode == MeshVerification::OcclusionMap)
						for (auto& vertex : primitive.Vertices)
							vertex.Normal = {0, 0, -1};
					material.OcclusionTexture = MaterialTexture{1};
					material.OcclusionTexture->Scale = 0.5f;
					model.Images[1].Pixels.RGBA = {0, 255, 255, 255};
					expectedMap =
						mode == MeshVerification::OcclusionMap ? std::array{20, 0, 0} : std::array{222, 25, 25};
				}
				else if (mode == MeshVerification::EmissiveMap)
				{
					for (auto& vertex : primitive.Vertices)
					{
						vertex.Normal = {0, 0, -1};
						vertex.TexCoords[1] = {0, 0.25f};
					}
					material.BaseColor = {0, 0, 0, 1};
					material.Emissive = {1, 0.5f, 2};
					material.EmissiveTexture = MaterialTexture{1};
					material.EmissiveTexture->TexCoord = 1;
					material.EmissiveTexture->Offset = {1, 0};
					material.EmissiveTexture->Rotation = 1.57079632679f;
					model.Images[1].Pixels =
						ImagePixels{2, 2, {255, 255, 255, 255, 128, 64, 32, 255, 0, 0, 255, 255, 0, 0, 0, 255}};
					model.Textures[1].MinFilter = model.Textures[1].MagFilter = 9728;
					model.Textures[1].WrapS = model.Textures[1].WrapT = 33071;
					expectedMap = {154, 33, 37};
				}
				else if (mode == MeshVerification::SharedColorData)
				{
					model.Images[0].Pixels.RGBA = {128, 0, 0, 255};
					material.Metallic = 1;
					material.MetallicRoughnessTexture = MaterialTexture{0};
					expectedMap = {132, 0, 0};
				}
				else if (mode == MeshVerification::HDREmission)
				{
					material.BaseColor = {0, 0, 0, 1};
					material.Emissive = {4, 0, 0};
					for (auto& vertex : primitive.Vertices)
						vertex.Normal = {0, 0, -1};
					expectedMap = {252, 0, 0};
				}
				else if (mode >= MeshVerification::DiffuseConstant && mode <= MeshVerification::DiffuseUnlit)
				{
					expectedMap = {236, 25, 25};
					if (mode == MeshVerification::DiffuseZero || mode == MeshVerification::DiffuseRotatedDark)
						expectedMap = {222, 25, 25};
					if (mode == MeshVerification::DiffuseOccluded)
					{
						material.OcclusionTexture = MaterialTexture{1};
						material.OcclusionTexture->Scale = 0.5f;
						model.Images[1].Pixels.RGBA[0] = 0;
						expectedMap = {231, 25, 25};
					}
					if (mode == MeshVerification::DiffuseUnlit)
					{
						material.Unlit = true;
						expectedMap = {232, 0, 0};
					}
				}
				else if (mode >= MeshVerification::SpecularSmooth)
				{
					material.Metallic = 1;
					material.Roughness =
						mode == MeshVerification::SpecularRough || mode == MeshVerification::SpecularRoughDirectional
							? 1.0f
							: 0.04f;
					material.Emissive = {0.03f, 0, 0};
					expectedMap = {232, 0, 0};
					if (mode == MeshVerification::SpecularRough)
						expectedMap = {210, 0, 0};
					if (mode == MeshVerification::SpecularRoughDirectional)
						// The final -X mip is about 0.100305 radiance. Sampling
						// the sharp level instead would produce about code 159.
						expectedMap = {169, 0, 0};
					if (mode == MeshVerification::SpecularRotatedBright || mode == MeshVerification::SpecularNorth ||
						mode == MeshVerification::SpecularNegativeZ)
						expectedMap = {245, 0, 0};
					if (mode == MeshVerification::SpecularRotatedDark || mode == MeshVerification::SpecularOccluded ||
						mode == MeshVerification::SpecularReset || mode == MeshVerification::SpecularSouth ||
						mode == MeshVerification::SpecularPositiveZ)
						expectedMap = {38, 0, 0};
					if (mode == MeshVerification::SpecularOccluded)
					{
						material.OcclusionTexture = MaterialTexture{1};
						model.Images[1].Pixels.RGBA[0] = 0;
					}
					if (mode == MeshVerification::SpecularUnlit)
						material.Unlit = true;
					if (mode == MeshVerification::SpecularNorth || mode == MeshVerification::SpecularSouth)
						for (auto& vertex : primitive.Vertices)
							vertex.Normal =
								glm::normalize(glm::vec3(0, mode == MeshVerification::SpecularNorth ? 1.0f : -1.0f, 1));
					if (mode == MeshVerification::SpecularNegativeZ)
						for (auto& vertex : primitive.Vertices)
							vertex.Normal = {0, 0, -1};
				}
			}
			model.Meshes.emplace_back().Primitives.push_back(primitive);
			// Draw an overlapping blue triangle afterward, farther from the camera.
			for (auto& vertex : primitive.Vertices)
				vertex.Position.z = 0.75f;
			primitive.Material = 1;
			model.Materials.emplace_back().BaseColor = {0, 0, 1, 1};
			model.Materials.back().Unlit = true;
			model.Meshes.back().Primitives.push_back(std::move(primitive));
			if (mode == MeshVerification::Mirrored || mode == MeshVerification::NormalMirroredX ||
				mode == MeshVerification::NormalMirroredY)
			{
				auto& node = model.Nodes.emplace_back();
				node.Mesh = 0;
				node.WorldTransform[0][0] = -1;
				model.SceneRoots = {0};
			}
			MeshPreview preview(m_RHI, model);
			if (mode >= MeshVerification::DiffuseConstant && mode <= MeshVerification::DiffuseUnlit)
			{
				HDRPixels radiance{4, 2, std::vector<float>(32, 0)};
				for (size_t pixel = 0; pixel < 8; ++pixel)
					radiance.RGBA[pixel * 4] = 0.5f;
				float intensity = mode == MeshVerification::DiffuseZero ? 0.0f : 1.0f, rotation = 0;
				if (mode == MeshVerification::DiffuseRotatedBright || mode == MeshVerification::DiffuseRotatedDark)
				{
					for (size_t pixel = 0; pixel < 8; ++pixel)
						radiance.RGBA[pixel * 4] = pixel % 4 == 1 || pixel % 4 == 2 ? 2.0f : 0.0f;
					intensity = 0.25f;
					rotation = mode == MeshVerification::DiffuseRotatedBright ? -1.57079632679f : 1.57079632679f;
				}
				EnvironmentMap environment(std::move(radiance));
				preview.SetEnvironment(&environment, intensity, rotation);
				// The source owner expires here; rendering uses the copied coefficients.
			}
			if (mode >= MeshVerification::SpecularSmooth)
			{
				if (!m_EnvironmentBRDF)
					m_EnvironmentBRDF = EnvironmentTextures::CreateBRDF(m_RHI);
				HDRPixels radiance{1, 1, {1, 1, 1, 1}};
				float rotation = 0;
				if (mode == MeshVerification::SpecularRotatedBright || mode == MeshVerification::SpecularRotatedDark ||
					mode == MeshVerification::SpecularRoughDirectional)
				{
					radiance = {4, 2, std::vector<float>(32, 0)};
					for (size_t pixel = 0; pixel < 8; ++pixel)
						radiance.RGBA[pixel * 4] = pixel % 4 == 1 || pixel % 4 == 2 ? 2.0f : 0.0f;
					rotation = mode == MeshVerification::SpecularRotatedBright ? -1.57079632679f : 1.57079632679f;
				}
				if (mode == MeshVerification::SpecularNorth || mode == MeshVerification::SpecularSouth)
					radiance = {1, 2, {2, 0, 0, 1, 0, 0, 0, 1}};
				if (mode == MeshVerification::SpecularPositiveZ || mode == MeshVerification::SpecularNegativeZ)
					radiance = {4, 1, {2, 0, 0, 1, 2, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1}};
				EnvironmentMap environment(std::move(radiance));
				EnvironmentTextures textures(m_RHI, environment, m_EnvironmentBRDF);
				preview.SetEnvironment(&environment, 1, rotation, &textures);
				if (mode == MeshVerification::SpecularReset)
					preview.SetEnvironment(nullptr);
			}
			nvrhi::TextureDesc desc;
			desc.setWidth(64)
				.setHeight(64)
				.setFormat(nvrhi::Format::RGBA8_UNORM)
				.setIsRenderTarget(true)
				.setDebugName("Aster mesh GPU verification")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
			auto texture = m_RHI->createTexture(desc);
			auto staging = m_RHI->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
			if (!texture || !staging)
				throw std::runtime_error("Cannot allocate mesh verification images");
			auto depth = CreateDepth(64, 64);
			auto framebuffer = m_RHI->createFramebuffer(
				nvrhi::FramebufferDesc().addColorAttachment(texture).setDepthAttachment(depth));
			auto hdr = CreateHDR(64, 64);
			auto hdrStaging = mode == MeshVerification::HDREmission
								  ? m_RHI->createStagingTexture(hdr->getDesc(), nvrhi::CpuAccessMode::Read)
								  : nvrhi::StagingTextureHandle{};
			if (mode == MeshVerification::HDREmission && !hdrStaging)
				throw std::runtime_error("Cannot allocate HDR radiance readback");
			auto sceneFramebuffer =
				m_RHI->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(hdr).setDepthAttachment(depth));
			ToneMapper toneMapper(m_RHI);
			auto commands = m_RHI->createCommandList();
			if (!framebuffer || !sceneFramebuffer || !commands)
				throw std::runtime_error("Cannot create mesh verification commands");
			CommandRecording recording(m_RHI, commands);
			commands->clearTextureFloat(texture, nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 1));
			commands->clearTextureFloat(hdr, nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 1));
			commands->clearDepthStencilTexture(depth, nvrhi::AllSubresources, true, 1.0f, false, 0);
			glm::mat4 projection(1);
			projection[1][1] = -1;
			if (mode == MeshVerification::SceneInstance)
			{
				glm::mat4 world(1);
				world[3][0] = 0.125f;
				// More than 16 instances exercise batched frame constants without
				// exhausting the volatile constant-buffer version count.
				std::vector<MeshPreview::MeshInstance> instances(32, {0, world});
				preview.DrawMeshes(commands, sceneFramebuffer, instances, projection, {0, 0, 5});
			}
			else
				preview.Draw(commands, sceneFramebuffer, projection,
							 mode == MeshVerification::SpecularNegativeZ ? glm::vec3(0, 0, -5) : glm::vec3(0, 0, 5));
			toneMapper.Draw(commands, hdr, framebuffer);
			if (hdrStaging)
				commands->copyTexture(hdrStaging, {}, hdr, {});
			commands->copyTexture(staging, {}, texture, {});
			recording.Close();
			recording.Submit();
			m_Device->waitIdle();
			if (hdrStaging)
			{
				size_t hdrPitch = 0;
				auto* hdrPixels = static_cast<const uint8_t*>(
					m_RHI->mapStagingTexture(hdrStaging, {}, nvrhi::CpuAccessMode::Read, &hdrPitch));
				if (!hdrPixels)
					throw std::runtime_error("HDR radiance mapping failed");
				uint16_t radiance = 0;
				if (hdrPitch >= 64 * 8)
					std::memcpy(&radiance, hdrPixels + 32 * hdrPitch + 32 * 8, sizeof(radiance));
				m_RHI->unmapStagingTexture(hdrStaging);
				if (radiance != 0x4400) // Exactly 4.0 in binary16, before tone mapping.
					throw std::runtime_error("Scene radiance was clipped or display-encoded before the HDR pass");
			}
			size_t pitch = 0;
			auto* pixels =
				static_cast<const uint8_t*>(m_RHI->mapStagingTexture(staging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			if (!pixels)
				throw std::runtime_error("Mesh verification readback failed");
			bool correct = pitch >= 64 * 4;
			auto matchesColor = [mode](const uint8_t* pixel)
			{
				if (mode >= MeshVerification::RoughnessMap)
					return pixel[0] > 8 && pixel[1] < 64 && pixel[2] < 64 && pixel[3] == 255;
				if (mode == MeshVerification::Lit)
					return pixel[0] >= 32 && pixel[0] < 250 && pixel[1] < pixel[0] && pixel[2] < pixel[0];
				std::array<int, 3> expected{232, 0, 0};
				if (mode == MeshVerification::Minified)
					expected = {206, 0, 206};
				if (mode == MeshVerification::Masked)
					expected = {0, 0, 232};
				for (size_t channel = 0; channel < 3; ++channel)
					if (std::abs(static_cast<int>(pixel[channel]) - expected[channel]) > 2)
						return false;
				return pixel[3] == 255;
			};
			size_t covered = 0;
			for (size_t y = 0; correct && y < 64; ++y)
				for (size_t x = 0; x < 64; ++x)
				{
					const auto* pixel = pixels + y * pitch + x * 4;
					if (matchesColor(pixel))
						++covered;
				}
			if (correct)
			{
				const auto* center = pixels + 32 * pitch + 32 * 4;
				correct = matchesColor(center) && pixels[0] == 0 && covered >= 800 && covered <= 1600;
				if (materialMap)
					for (size_t channel = 0; channel < 3; ++channel)
						correct = correct && std::abs(static_cast<int>(center[channel]) - expectedMap[channel]) <= 3;
				if (correct && mode == MeshVerification::SceneInstance)
				{
					correct = matchesColor(pixels + 54 * pitch + 57 * 4) && pixels[54 * pitch + 10 * 4] == 0;
					if (!correct)
						for (size_t row : {size_t(9), size_t(32), size_t(54)})
						{
							std::cerr << "Scene instance row " << row << ':';
							for (size_t x = 0; x < 64; ++x)
								if (matchesColor(pixels + row * pitch + x * 4))
									std::cerr << ' ' << x;
							std::cerr << '\n';
						}
				}
				if (!correct)
					std::cerr << "Triangle readback mode " << static_cast<int>(mode) << ": " << covered
							  << " matching pixels, center " << static_cast<int>(center[0]) << ','
							  << static_cast<int>(center[1]) << ',' << static_cast<int>(center[2]) << '\n';
			}
			m_RHI->unmapStagingTexture(staging);
			if (!correct)
				throw std::runtime_error("GPU triangle coverage/color verification failed");
		}

		nvrhi::TextureHandle CreateHDR(uint32_t width, uint32_t height)
		{
			auto texture =
				m_RHI->createTexture(nvrhi::TextureDesc()
										 .setWidth(width)
										 .setHeight(height)
										 .setFormat(nvrhi::Format::RGBA16_FLOAT)
										 .setIsRenderTarget(true)
										 .setDebugName("Aster HDR scene color")
										 .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
			if (!texture)
				throw std::runtime_error("Cannot allocate HDR scene color");
			return texture;
		}

		nvrhi::TextureHandle CreateDepth(uint32_t width, uint32_t height)
		{
			nvrhi::TextureDesc desc;
			desc.setWidth(width)
				.setHeight(height)
				.setFormat(nvrhi::Format::D32)
				.setIsRenderTarget(true)
				.setDebugName("Aster depth")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::DepthWrite);
			desc.isShaderResource = false;
			auto texture = m_RHI->createTexture(desc);
			if (!texture)
				throw std::runtime_error("Cannot allocate D32 depth target");
			return texture;
		}

		std::string DeviceName;
		bool ValidationEnabled = false;
		std::atomic<size_t> Errors{0};

	private:
		ContextLease m_Lease;
		bool m_PresentationFaulted = false;
		bool m_Presenting = false;
		vk::detail::DynamicLoader m_Loader;
		Window* m_Window;
		vk::UniqueInstance m_Instance;
		vk::UniqueDebugUtilsMessengerEXT m_Debug;
		vk::UniqueSurfaceKHR m_Surface;
		vk::PhysicalDevice m_Physical;
		uint32_t m_QueueFamily = 0;
		vk::UniqueDevice m_Device;
		vk::Queue m_Queue;
		nvrhi::vulkan::DeviceHandle m_Backend;
		nvrhi::DeviceHandle m_RHI;
		vk::UniqueSwapchainKHR m_Swapchain;
		vk::UniqueSemaphore m_Acquire;
		std::vector<vk::UniqueSemaphore> m_Finished;
		std::vector<nvrhi::TextureHandle> m_Targets;
		std::vector<nvrhi::FramebufferHandle> m_Framebuffers;
		nvrhi::TextureHandle m_Depth;
		nvrhi::TextureHandle m_HDR;
		nvrhi::FramebufferHandle m_HDRFramebuffer;
		std::unique_ptr<ToneMapper> m_ToneMapper;
		nvrhi::TextureHandle m_EnvironmentBRDF;
		std::unique_ptr<MeshPreview> m_Preview;
		std::vector<bool> m_Initialized;
		vk::Extent2D m_Extent;
		std::pair<int, int> m_WindowSize{};
	};

	VulkanContext::VulkanContext(Window* window, const GraphicsSettings& settings)
		: m_Impl(std::make_unique<Impl>(window, settings))
	{
	}
	VulkanContext::~VulkanContext() = default;
	const std::string& VulkanContext::GetDeviceName() const
	{
		return m_Impl->DeviceName;
	}
	bool VulkanContext::IsValidationEnabled() const
	{
		return m_Impl->ValidationEnabled;
	}
	size_t VulkanContext::GetErrorCount() const
	{
		return m_Impl->Errors.load();
	}
	nvrhi::IDevice* VulkanContext::GetRHIDevice() const
	{
		return m_Impl->GetRHIDevice();
	}

	bool VulkanContext::Present(const std::array<float, 4>& color, const FrameOverlay& overlay, const FrameScene& scene,
								float exposure)
	{
		return m_Impl->Present(color, overlay, scene, exposure);
	}
	void VulkanContext::VerifyReadback()
	{
		m_Impl->Readback();
	}

	void VulkanContext::SetPreviewModel(const ModelAsset& model)
	{
		m_Impl->SetPreview(model);
	}

}
