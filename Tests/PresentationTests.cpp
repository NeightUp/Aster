#include "Aster/Core/CommandLine.h"
#include "Aster/Platform/Window.h"
#include "Aster/Renderer/VulkanContext.h"
#include <array>
#include <iostream>
#include <limits>
#include <nvrhi/nvrhi.h>
#include <source_location>
#include <stdexcept>
#include <string_view>

namespace
{
	void Check(bool value, std::source_location where = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Presentation check failed at line " + std::to_string(where.line()));
	}
	template <typename T>
	void Invalid(T&& operation)
	{
		try
		{
			operation();
		}
		catch (const std::invalid_argument&)
		{
			return;
		}
		throw std::runtime_error("Expected presentation input rejection");
	}
	class FrameFailure final : public std::runtime_error
	{
	public:
		FrameFailure() : std::runtime_error("Intentional presentation callback failure")
		{
		}
	};
}

int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		Check(arguments.size() == 1 || (arguments.size() == 2 && arguments[1] == "--require-validation"));
		Aster::Window window({128, 96, "Aster presentation failure check", false});
		window.PollEvents();
		const Aster::GraphicsSettings settings{arguments.size() == 2};
		const std::array<float, 4> clear{0.1f, 0.2f, 0.3f, 1};
		for (bool sceneFailure : {false, true})
		{
			Aster::VulkanContext context(&window, settings);
			size_t callbacks = 0;
			Aster::VulkanContext::FrameOverlay ordinary = [&](auto*, auto*) { ++callbacks; };
			auto invalidColor = clear;
			invalidColor[0] = std::numeric_limits<float>::quiet_NaN();
			Invalid([&] { context.Present(invalidColor, ordinary); });
			Invalid([&] { context.Present(clear, ordinary, {}, 17); });
			Invalid([&] { context.Present(clear, ordinary, {}, std::numeric_limits<float>::infinity()); });
			bool nestedRejected = false;
			Aster::VulkanContext::FrameOverlay nested = [&](auto*, auto*)
			{
				try
				{
					context.Present(clear);
				}
				catch (const std::logic_error&)
				{
					nestedRejected = true;
				}
			};
			Check(sceneFailure ? context.Present(clear, {}, nested) : context.Present(clear, nested));
			Check(nestedRejected);
			Check(callbacks == 0 && context.Present(clear, ordinary) && callbacks == 1);
			Aster::VulkanContext::FrameOverlay failing = [&](auto*, auto*)
			{
				++callbacks;
				if (sceneFailure)
					throw 73;
				throw FrameFailure();
			};
			bool propagated = false;
			try
			{
				if (sceneFailure)
					context.Present(clear, {}, failing);
				else
					context.Present(clear, failing);
			}
			catch (const FrameFailure&)
			{
				Check(!sceneFailure);
				propagated = true;
			}
			catch (int code)
			{
				Check(sceneFailure && code == 73);
				propagated = true;
			}
			Check(propagated && callbacks == 2);
			for (size_t retry = 0; retry < 3; ++retry)
			{
				bool rejected = false;
				try
				{
					context.Present(clear, ordinary);
				}
				catch (const std::logic_error& error)
				{
					rejected = std::string_view(error.what()).find("recreate") != std::string_view::npos;
				}
				Check(rejected && callbacks == 2);
			}
			Check(context.GetErrorCount() == 0);
		}
		// Faulted contexts have released the process lease, surface and acquired
		// images. The same window can host a new context and a resized swapchain.
		{
			Aster::VulkanContext context(&window, settings);
			auto* device = context.GetRHIDevice();
			auto completed = device->createEventQuery();
			Check(completed != nullptr);
			// Enough frames to reuse every swapchain image and its semaphore many
			// times. Polling must succeed immediately, without a second GPU wait.
			for (size_t frame = 0; frame < 96; ++frame)
			{
				window.PollEvents();
				Check(context.Present(clear));
				device->setEventQuery(completed, nvrhi::CommandQueue::Graphics);
				Check(device->pollEventQuery(completed));
				device->resetEventQuery(completed);
			}
			window.Resize(160, 112);
			window.PollEvents();
			Check(context.Present(clear) && context.GetErrorCount() == 0);
		}
		std::cout << "Presentation input recovery, callback failure, bounded retries and context recreation passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
