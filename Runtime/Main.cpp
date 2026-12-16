#include "Aster/Assets/ModelAsset.h"
#include "Aster/Audio/AudioWorld.h"
#include "Aster/Core/CommandLine.h"
#include "Aster/Core/ExecutablePath.h"
#include "Aster/Core/Path.h"
#include "Aster/Physics/FixedStepClock.h"
#include "Aster/Physics/PhysicsWorld.h"
#include "Aster/Platform/Window.h"
#include "Aster/Renderer/SceneRenderer.h"
#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Renderer/VulkanLibrary.h"
#include "Aster/Runtime/GamePackage.h"
#include "Aster/Runtime/RuntimeLayout.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/Prefab.h"
#include "Aster/Scene/SceneCamera.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/GameStorage.h"
#include "Aster/Scripting/ScriptWorld.h"
#include "FrameBenchmark.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <iomanip>
#include <iostream>
#include <locale>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{
	void PrintBenchmark(const Aster::FrameBenchmarkSummary& summary, size_t steps, size_t deferred, bool validation)
	{
		std::ostringstream report;
		report.imbue(std::locale::classic());
		report << std::setprecision(10)
			   << "{\"format\":\"aster.benchmark\",\"version\":1,\"timing\":\"cpu-wall\","
				  "\"simulation\":\"fixed-step-per-attempt\",\"audio\":\"offline\",\"samples\":"
			   << summary.Samples << ",\"warmupFrames\":" << Aster::FrameBenchmark::s_WarmupFrames
			   << ",\"width\":" << summary.Width << ",\"height\":" << summary.Height << ",\"simulationSteps\":" << steps
			   << ",\"deferredFrames\":" << deferred
			   << ",\"validation\":{\"nvrhi\":true,\"khronos\":" << (validation ? "true" : "false") << '}';
		auto metric = [&](const char* name, const Aster::TimingStatistics& statistics)
		{
			report << ",\"" << name << "\":{\"minMs\":" << statistics.MinMilliseconds
				   << ",\"meanMs\":" << statistics.MeanMilliseconds << ",\"p50Ms\":" << statistics.P50Milliseconds
				   << ",\"p95Ms\":" << statistics.P95Milliseconds << ",\"maxMs\":" << statistics.MaxMilliseconds << '}';
		};
		metric("frame", summary.Frame);
		metric("poll", summary.Poll);
		metric("update", summary.Update);
		metric("present", summary.Present);
		report << '}';
		std::cout << "Benchmark: " << report.str() << '\n';
	}
}

int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		bool gpuTest = false, smoke = false, requireValidation = false, silentAudio = false, loaderTest = false;
		std::optional<Aster::FrameBenchmark> benchmark;
		std::string modelPath, scenePath, saveNamespace;
		for (size_t index = 1; index < arguments.size(); ++index)
		{
			std::string option = arguments[index];
			if (option == "--gpu-test")
				gpuTest = true;
			else if (option == "--loader-test")
				loaderTest = true;
			else if (option == "--smoke")
				smoke = true;
			else if (option == "--require-validation")
				requireValidation = true;
			else if (option == "--silent-audio")
				silentAudio = true;
			else if (option == "--benchmark-frames")
			{
				if (benchmark || index + 1 >= arguments.size())
					throw std::invalid_argument("Supply --benchmark-frames once with a count in [1,3600]");
				const auto& value = arguments[++index];
				uint32_t count = 0;
				const auto parsed = std::from_chars(value.data(), value.data() + value.size(), count);
				if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
					throw std::invalid_argument("Benchmark frame count must be an integer in [1,3600]");
				benchmark.emplace(count);
			}
			else if (option == "--save-namespace" && index + 1 < arguments.size())
				saveNamespace = arguments[++index];
			else if (option == "--model" && index + 1 < arguments.size())
				modelPath = arguments[++index];
			else if (option == "--scene" && index + 1 < arguments.size())
				scenePath = arguments[++index];
			else
				throw std::invalid_argument("Unknown option: " + option);
		}
		if (benchmark)
		{
			if (gpuTest || smoke || loaderTest)
				throw std::invalid_argument("Benchmark cannot be combined with loader, GPU or smoke test modes");
			silentAudio = true;
		}
		if (loaderTest)
		{
			if (arguments.size() != 2)
				throw std::invalid_argument("--loader-test must be used by itself");
			const auto version = Aster::GetVulkanLoaderVersion();
			if (version < ((1u << 22) | (3u << 12)))
				throw std::runtime_error("Aster requires a Vulkan 1.3 or newer loader");
			std::cout << "Vulkan loader version " << (version >> 22) << '.' << ((version >> 12) & 1023) << '\n';
			return 0;
		}
		if (gpuTest && smoke)
			throw std::invalid_argument("Choose --gpu-test or --smoke");
		if (gpuTest && !modelPath.empty())
			throw std::invalid_argument("--model is for windowed preview; omit it for --gpu-test");
		if ((!scenePath.empty() && !modelPath.empty()) || (gpuTest && !scenePath.empty()))
			throw std::invalid_argument("--scene is mutually exclusive with --model and --gpu-test");
		if (smoke)
			std::cout << std::unitbuf << "Smoke: preparing startup\n";
		std::unique_ptr<Aster::Scene> scene;
		std::filesystem::path sceneRoot;
		std::optional<Aster::GamePackage> game;
		if (!gpuTest && modelPath.empty() && scenePath.empty())
		{
			const auto layout = Aster::ResolveRuntimeLayout(Aster::GetExecutablePath());
			const auto& packageRoot = layout.PackageRoot;
			if (layout.ApplicationBundle || std::filesystem::exists(packageRoot / "AsterGame.json") ||
				std::filesystem::exists(packageRoot / "AsterManifest.json") ||
				std::filesystem::exists(packageRoot / "Content"))
				game = Aster::LoadGamePackage(packageRoot);
		}
		if (!scenePath.empty() || game)
		{
			auto path = game ? game->SceneFile : std::filesystem::canonical(Aster::PathFromUTF8(scenePath));
			if (!std::filesystem::is_regular_file(path))
				throw std::invalid_argument("Scene must be a regular file");
			auto size = std::filesystem::file_size(path);
			if (size > Aster::SceneSerializer::MaxDocumentBytes)
				throw std::invalid_argument("Scene exceeds document size limit");
			std::ifstream input(path, std::ios::binary);
			std::string document(static_cast<size_t>(size), '\0');
			if (!input.read(document.data(), static_cast<std::streamsize>(size)) ||
				input.peek() != std::char_traits<char>::eof())
				throw std::invalid_argument("Cannot read stable scene file");
			scene = Aster::SceneSerializer::Deserialize(document);
			sceneRoot = game ? game->AssetRoot : path.parent_path();
		}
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
		Aster::WindowSettings windowSettings;
		if (game)
			windowSettings.Title = game->Name;
		if (benchmark)
			windowSettings.Title += " benchmark";
		Aster::Window window(windowSettings);
		Aster::InputState gameplayInput;
		Aster::InputState benchmarkInput; // Fixed, focused, empty gameplay input for reproducible measurements.
		if (smoke)
			std::cout << "Smoke: window ready\n";
		Aster::VulkanContext context(&window, settings);
		if (smoke)
			std::cout << "Smoke: Vulkan context ready\n";
		std::unique_ptr<Aster::SceneRenderer> renderer;
		std::unique_ptr<Aster::PhysicsWorld> physics;
		std::unique_ptr<Aster::AudioWorld> audio;
		std::optional<Aster::GameStorage> storage;
		if (!smoke && !benchmark && (game || (!scenePath.empty() && !saveNamespace.empty())))
		{
			auto root = Aster::GameStorage::UserDataRoot();
			if (root.is_absolute())
				storage.emplace(std::move(root), game ? "package:" + game->Name : "development:" + saveNamespace);
		}
		std::unique_ptr<Aster::ScriptWorld> scripts;
		Aster::CameraComponent camera;
		Aster::TransformComponent cameraTransform;
		cameraTransform.Position = {0, 0, 5};
		if (scene)
		{
			bool hasScripts = false, hasAudio = false;
			for (auto entity : scene->GetEntities())
			{
				hasScripts = hasScripts || scene->HasComponent<Aster::ScriptComponent>(entity);
				hasAudio = hasAudio || scene->HasComponent<Aster::AudioSourceComponent>(entity);
			}
			if (hasScripts || hasAudio)
				audio = std::make_unique<Aster::AudioWorld>(
					*scene, sceneRoot, silentAudio ? Aster::AudioOutput::Offline : Aster::AudioOutput::Device);
			if (hasScripts || !Aster::PreparePhysicsBodies(*scene).empty())
				physics = std::make_unique<Aster::PhysicsWorld>(*scene);
			if (hasScripts)
				scripts = std::make_unique<Aster::ScriptWorld>(
					*scene, [&](std::string_view asset) { return Aster::LoadScriptSource(sceneRoot, asset); },
					physics.get(), [&](std::string_view asset) { return Aster::LoadPrefab(sceneRoot, asset); },
					audio.get(), benchmark ? &benchmarkInput : &gameplayInput, storage ? &*storage : nullptr);
			renderer = std::make_unique<Aster::SceneRenderer>(context.GetRHIDevice());
			renderer->Update(*scene, sceneRoot);
			if (smoke)
				std::cout << "Smoke: scene assets ready\n";
			// Use the first authored camera in creation order. Without one, fit
			// an inspection camera to the mesh bounds, like the editor's Frame All.
			auto authoredCamera = Aster::GetSceneCamera(*scene);
			if (authoredCamera)
			{
				camera = authoredCamera->Camera;
				cameraTransform = authoredCamera->Transform;
			}
			if (!authoredCamera && !renderer->GetMeshes().empty())
			{
				auto minimum = renderer->GetMeshes().front().Minimum;
				auto maximum = renderer->GetMeshes().front().Maximum;
				for (const auto& mesh : renderer->GetMeshes())
				{
					minimum = glm::min(minimum, mesh.Minimum);
					maximum = glm::max(maximum, mesh.Maximum);
				}
				auto center = minimum * 0.5f + maximum * 0.5f;
				float distance = std::max(glm::length(maximum - center) * 3, 0.1f);
				if (!std::isfinite(distance) || distance > 1e8f ||
					glm::any(glm::greaterThan(glm::abs(center), glm::vec3(1e8f))))
					throw std::invalid_argument("Scene bounds exceed runtime inspection camera range");
				distance = std::max(distance,
									std::max({std::abs(center.x), std::abs(center.y), std::abs(center.z)}) * 0.00001f);
				cameraTransform.Position = center + glm::vec3(0, 0, distance);
				camera.NearClip = std::max(distance * 0.001f, 0.00001f);
				camera.FarClip = std::max(distance * 100, 100.0f);
			}
		}
		if (!modelPath.empty())
			context.SetPreviewModel(Aster::GltfImporter::Import(Aster::PathFromUTF8(modelPath)));
		if (renderer)
		{
			// Validate the camera before acquiring a swapchain image.
			(void)camera.GetProjection(1);
			(void)cameraTransform.GetViewMatrix();
		}
		std::cout << "Vulkan device: " << context.GetDeviceName() << '\n';
		int frames = 0;
		Aster::FixedStepClock clock;
		auto previousTime = std::chrono::steady_clock::now();
		size_t simulationSteps = 0;
		size_t deferredFrames = 0;
		float audioPeak = 0;
		std::array<float, 1600> audioFrames{}; // 800 stereo frames per 60-Hz tick
		auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(benchmark ? 300 : 30);
		while (!window.ShouldClose())
		{
			const auto frameStarted = benchmark ? std::chrono::steady_clock::now() : previousTime;
			window.PollEvents();
			gameplayInput = window.GetInput();
			const auto [logicalWidth, logicalHeight] = window.GetSize();
			const auto [pixelWidth, pixelHeight] = window.GetFramebufferSize();
			if (renderer && logicalWidth > 0 && logicalHeight > 0 && pixelWidth > 0 && pixelHeight > 0)
			{
				const Aster::InputViewport mapping{
					{0, 0},
					{logicalWidth, logicalHeight},
					camera.GetProjection(static_cast<float>(pixelWidth) / static_cast<float>(pixelHeight)) *
						cameraTransform.GetViewMatrix()};
				gameplayInput.SetViewport(mapping);
				benchmarkInput.SetViewport(mapping);
			}
			else
			{
				gameplayInput.ClearViewport();
				benchmarkInput.ClearViewport();
			}
			auto now = std::chrono::steady_clock::now();
			double elapsed = std::chrono::duration<double>(now - previousTime).count();
			previousTime = now;
			if (physics || audio)
			{
				auto result =
					clock.Advance(smoke || benchmark ? Aster::FixedStepClock::Delta : elapsed,
								  [&]
								  {
									  if (smoke && simulationSteps == 0)
										  std::cout << "Smoke: first gameplay tick starting\n";
									  if (scripts)
										  scripts->Step();
									  if (physics)
										  physics->Step();
									  if (audio)
									  {
										  audio->Synchronize();
										  if (audio->GetVoiceCount())
										  {
											  auto transform = cameraTransform;
											  if (auto authoredCamera = Aster::GetSceneCamera(*scene))
												  transform = authoredCamera->Transform;
											  auto rotation = glm::normalize(transform.Rotation);
											  audio->SetListener(transform.Position, rotation * glm::vec3(0, 0, -1),
																 rotation * glm::vec3(0, 1, 0));
										  }
										  if (silentAudio)
										  {
											  audio->Render(audioFrames);
											  for (float sample : audioFrames)
												  audioPeak = std::max(audioPeak, std::abs(sample));
										  }
									  }
									  window.EndInputTick();
									  gameplayInput.EndTick();
									  if (benchmark)
										  benchmarkInput.EndTick();
									  if (smoke && simulationSteps == 0)
										  std::cout << "Smoke: first gameplay tick ready\n";
								  });
				simulationSteps += result.Steps;
				if (result.Steps)
					renderer->Update(*scene, sceneRoot);
			}
			if (scene)
			{
				if (auto authoredCamera = Aster::GetSceneCamera(*scene))
				{
					camera = authoredCamera->Camera;
					cameraTransform = authoredCamera->Transform;
				}
			}
			Aster::VulkanContext::FrameScene drawScene;
			if (renderer)
				drawScene = [&](nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer)
				{
					const auto& info = framebuffer->getFramebufferInfo();
					float aspect = static_cast<float>(info.width) / static_cast<float>(info.height);
					renderer->Draw(commands, framebuffer,
								   camera.GetProjection(aspect) * cameraTransform.GetViewMatrix(),
								   cameraTransform.Position);
				};
			uint32_t frameWidth = 0, frameHeight = 0;
			Aster::VulkanContext::FrameOverlay measureExtent;
			if (benchmark)
				measureExtent = [&](auto*, auto* framebuffer)
				{
					frameWidth = framebuffer->getFramebufferInfo().width;
					frameHeight = framebuffer->getFramebufferInfo().height;
				};
			const auto presentStarted = benchmark ? std::chrono::steady_clock::now() : now;
			const bool presented = context.Present({0.035f, 0.06f, 0.10f, 1.0f}, measureExtent, drawScene,
												   renderer ? renderer->GetSettings().ExposureEV : 0);
			const auto frameCompleted = benchmark ? std::chrono::steady_clock::now() : now;
			if (benchmark && frameCompleted > deadline)
				throw std::runtime_error("Benchmark exceeded its five-minute deadline");
			if (presented)
			{
				++frames;
				if (smoke)
					std::cout << "Smoke: presented frame " << frames << '\n';
				if (benchmark)
				{
					auto milliseconds = [](auto elapsedTime)
					{ return std::chrono::duration<double, std::milli>(elapsedTime).count(); };
					benchmark->Record({milliseconds(now - frameStarted), milliseconds(presentStarted - now),
									   milliseconds(frameCompleted - presentStarted)},
									  frameWidth, frameHeight);
					if (benchmark->IsComplete())
						break;
				}
			}
			else
			{
				++deferredFrames;
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
			}
			if (smoke && frames == 3)
				window.Resize(960, 540);
			if (smoke && frames >= 8)
				break;
			if (smoke && std::chrono::steady_clock::now() > deadline)
				throw std::runtime_error("Presentation smoke test timed out");
		}
		size_t finalScriptCount = scripts ? scripts->GetInstanceCount() : 0;
		if (scripts)
			scripts->Stop();
		if (context.GetErrorCount() != 0)
			throw std::runtime_error("Vulkan/NVRHI validation errors occurred");
		if (smoke && frames < 8)
			throw std::runtime_error("Window closed before smoke test completed");
		if (benchmark && !benchmark->IsComplete())
			throw std::runtime_error("Window closed before benchmark completed");
		std::cout << "Presented " << frames << " frames\n";
		if (physics)
			std::cout << "Simulated " << simulationSteps << " fixed physics steps\n";
		if (scripts)
			std::cout << "Updated " << finalScriptCount << " script instances\n";
		if (audio && silentAudio)
			std::cout << "Mixed audio peak " << audioPeak << '\n';
		if (benchmark)
			PrintBenchmark(benchmark->GetSummary(), simulationSteps, deferredFrames, context.IsValidationEnabled());
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "Aster: " << error.what() << '\n';
		return 1;
	}
}
