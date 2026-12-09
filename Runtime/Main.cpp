#include "Aster/Assets/ModelAsset.h"
#include "Aster/Audio/AudioWorld.h"
#include "Aster/Core/ExecutablePath.h"
#include "Aster/Physics/FixedStepClock.h"
#include "Aster/Physics/PhysicsWorld.h"
#include "Aster/Platform/Window.h"
#include "Aster/Renderer/SceneRenderer.h"
#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Renderer/VulkanLibrary.h"
#include "Aster/Runtime/GamePackage.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/Prefab.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptWorld.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>

int main(int argc, char** argv)
{
	try
	{
		bool gpuTest = false, smoke = false, requireValidation = false, silentAudio = false, loaderTest = false;
		std::string modelPath, scenePath;
		for (int index = 1; index < argc; ++index)
		{
			std::string option = argv[index];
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
			else if (option == "--model" && index + 1 < argc)
				modelPath = argv[++index];
			else if (option == "--scene" && index + 1 < argc)
				scenePath = argv[++index];
			else
				throw std::invalid_argument("Unknown option: " + option);
		}
		if (loaderTest)
		{
			if (argc != 2)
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
			const auto packageRoot = Aster::GetExecutablePath().parent_path();
			if (std::filesystem::exists(packageRoot / "AsterGame.json") ||
				std::filesystem::exists(packageRoot / "AsterManifest.json") ||
				std::filesystem::exists(packageRoot / "Content"))
				game = Aster::LoadGamePackage(packageRoot);
		}
		if (!scenePath.empty() || game)
		{
			auto path = game ? game->SceneFile : std::filesystem::canonical(scenePath);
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
		Aster::Window window(windowSettings);
		if (smoke)
			std::cout << "Smoke: window ready\n";
		Aster::VulkanContext context(&window, settings);
		if (smoke)
			std::cout << "Smoke: Vulkan context ready\n";
		std::unique_ptr<Aster::SceneRenderer> renderer;
		std::unique_ptr<Aster::PhysicsWorld> physics;
		std::unique_ptr<Aster::AudioWorld> audio;
		std::unique_ptr<Aster::ScriptWorld> scripts;
		Aster::CameraComponent camera;
		Aster::Entity activeCamera;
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
					audio.get(), &window.GetInput());
			renderer = std::make_unique<Aster::SceneRenderer>(context.GetRHIDevice());
			renderer->Update(*scene, sceneRoot);
			if (smoke)
				std::cout << "Smoke: scene assets ready\n";
			// Use the first authored camera in creation order. Without one, fit
			// an inspection camera to the mesh bounds, like the editor's Frame All.
			bool foundCamera = false;
			for (auto entity : scene->GetEntities())
				if (scene->HasComponent<Aster::CameraComponent>(entity))
				{
					camera = scene->GetComponent<Aster::CameraComponent>(entity);
					activeCamera = entity;
					cameraTransform = scene->HasComponent<Aster::TransformComponent>(entity)
										  ? scene->GetComponent<Aster::TransformComponent>(entity)
										  : Aster::TransformComponent{};
					foundCamera = true;
					break;
				}
			if (!foundCamera && !renderer->GetMeshes().empty())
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
			context.SetPreviewModel(Aster::GltfImporter::Import(modelPath));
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
		float audioPeak = 0;
		std::array<float, 1600> audioFrames{}; // 800 stereo frames per 60-Hz tick
		auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
		while (!window.ShouldClose())
		{
			window.PollEvents();
			auto now = std::chrono::steady_clock::now();
			double elapsed = std::chrono::duration<double>(now - previousTime).count();
			previousTime = now;
			if (physics || audio)
			{
				auto result =
					clock.Advance(smoke ? Aster::FixedStepClock::Delta : elapsed,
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
											  if (scene->IsAlive(activeCamera))
												  transform =
													  scene->HasComponent<Aster::TransformComponent>(activeCamera)
														  ? scene->GetComponent<Aster::TransformComponent>(activeCamera)
														  : Aster::TransformComponent{};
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
									  if (smoke && simulationSteps == 0)
										  std::cout << "Smoke: first gameplay tick ready\n";
								  });
				simulationSteps += result.Steps;
				if (result.Steps)
					renderer->Update(*scene, sceneRoot);
			}
			if (scene && scene->IsAlive(activeCamera))
			{
				camera = scene->GetComponent<Aster::CameraComponent>(activeCamera);
				cameraTransform = scene->HasComponent<Aster::TransformComponent>(activeCamera)
									  ? scene->GetComponent<Aster::TransformComponent>(activeCamera)
									  : Aster::TransformComponent{};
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
			if (context.Present({0.035f, 0.06f, 0.10f, 1.0f}, {}, drawScene,
								renderer ? renderer->GetSettings().ExposureEV : 0))
			{
				++frames;
				if (smoke)
					std::cout << "Smoke: presented frame " << frames << '\n';
			}
			else
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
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
		std::cout << "Presented " << frames << " frames\n";
		if (physics)
			std::cout << "Simulated " << simulationSteps << " fixed physics steps\n";
		if (scripts)
			std::cout << "Updated " << finalScriptCount << " script instances\n";
		if (audio && silentAudio)
			std::cout << "Mixed audio peak " << audioPeak << '\n';
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "Aster: " << error.what() << '\n';
		return 1;
	}
}
