#include "Aster/Assets/ModelAsset.h"
#include "Aster/Platform/Window.h"
#include "Aster/Renderer/VulkanContext.h"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

int main(int argc, char** argv)
{
	try
	{
		bool gpuTest = false, smoke = false, requireValidation = false;
		std::string modelPath;
		for (int index = 1; index < argc; ++index)
		{
			std::string option = argv[index];
			if (option == "--gpu-test")
				gpuTest = true;
			else if (option == "--smoke")
				smoke = true;
			else if (option == "--require-validation")
				requireValidation = true;
			else if (option == "--model" && index + 1 < argc)
				modelPath = argv[++index];
			else
				throw std::invalid_argument("Unknown option: " + option);
		}
		if (gpuTest && smoke)
			throw std::invalid_argument("Choose --gpu-test or --smoke");
		if (gpuTest && !modelPath.empty())
			throw std::invalid_argument("--model is for windowed preview; omit it for --gpu-test");
		Aster::GraphicsSettings settings{requireValidation};
		if (gpuTest)
		{
			// Exercise reinitialization as well as resource creation/submission/readback.
			for (int iteration = 0; iteration < 2; ++iteration)
			{
				Aster::VulkanContext context(nullptr, settings);
				bool duplicateRejected = false;
				try
				{
					Aster::VulkanContext duplicate(nullptr, settings);
				}
				catch (const std::logic_error&)
				{
					duplicateRejected = true;
				}
				if (!duplicateRejected)
					throw std::runtime_error("Concurrent Vulkan context was not rejected");
				std::cout << "Vulkan device: " << context.GetDeviceName()
						  << "\nKhronos validation: " << (context.IsValidationEnabled() ? "enabled" : "unavailable")
						  << '\n';
				context.VerifyReadback();
			}
			std::cout << "GPU clear, indexed mesh/depth readback and context recreation passed\n";
			return 0;
		}
		Aster::Window window;
		Aster::VulkanContext context(&window, settings);
		if (!modelPath.empty())
			context.SetPreviewModel(Aster::GltfImporter::Import(modelPath));
		std::cout << "Vulkan device: " << context.GetDeviceName() << '\n';
		int frames = 0;
		auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
		while (!window.ShouldClose())
		{
			window.PollEvents();
			if (context.Present({0.035f, 0.06f, 0.10f, 1.0f}))
				++frames;
			else
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
			if (smoke && frames == 3)
				window.Resize(960, 540);
			if (smoke && frames >= 8)
				break;
			if (smoke && std::chrono::steady_clock::now() > deadline)
				throw std::runtime_error("Presentation smoke test timed out");
		}
		if (context.GetErrorCount() != 0)
			throw std::runtime_error("Vulkan/NVRHI validation errors occurred");
		if (smoke && frames < 8)
			throw std::runtime_error("Window closed before smoke test completed");
		std::cout << "Presented " << frames << " frames\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "Aster: " << error.what() << '\n';
		return 1;
	}
}
