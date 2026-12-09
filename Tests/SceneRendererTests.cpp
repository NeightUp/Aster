#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Renderer/SceneRenderer.h"
#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/packing.hpp>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Scene renderer check failed at line " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const std::invalid_argument&)
		{
			return;
		}
		throw std::runtime_error("Expected scene renderer rejection");
	}
}

int main(int argc, char** argv)
{
	try
	{
		if (argc < 2 || argc > 3 || (argc == 3 && std::string(argv[2]) != "--require-validation"))
			throw std::invalid_argument("Usage: AsterSceneRendererTests <example-root> [--require-validation]");
		Aster::VulkanContext context(nullptr, {argc == 3});
		auto* device = context.GetRHIDevice();
		Aster::SceneRenderer renderer(device);
		nvrhi::TextureDesc desc;
		desc.setWidth(64)
			.setHeight(64)
			.setFormat(nvrhi::Format::RGBA16_FLOAT)
			.setIsRenderTarget(true)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto color = device->createTexture(desc);
		auto staging = device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
		desc.setFormat(nvrhi::Format::D32).enableAutomaticStateTracking(nvrhi::ResourceStates::DepthWrite);
		auto depth = device->createTexture(desc);
		auto depthStaging = device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
		Check(color && staging && depth && depthStaging);
		auto framebuffer =
			device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(color).setDepthAttachment(depth));
		auto commands = device->createCommandList();
		Check(framebuffer && commands);
		Aster::CameraComponent camera;
		auto matrix = camera.GetProjection(1) * glm::lookAtRH(glm::vec3(0, 0, 3), glm::vec3(0), glm::vec3(0, 1, 0));
		auto render = [&]
		{
			Aster::CommandRecording recording(device, commands);
			commands->clearTextureFloat(color, nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 1));
			commands->clearDepthStencilTexture(depth, nvrhi::AllSubresources, true, 1, false, 0);
			renderer.Draw(commands, framebuffer, matrix, {0, 0, 3});
			commands->copyTexture(staging, {}, color, {});
			commands->copyTexture(depthStaging, {}, depth, {});
			recording.Submit();
			Check(device->waitForIdle());
			device->runGarbageCollection();
			size_t pitch = 0;
			auto* pixels = static_cast<const uint16_t*>(
				device->mapStagingTexture(staging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			Check(pixels && pitch >= 64 * 8);
			glm::vec3 result;
			auto* center =
				reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(pixels) + 32 * pitch) + 32 * 4;
			for (int channel = 0; channel < 3; ++channel)
				result[channel] = glm::unpackHalf1x16(center[channel]);
			device->unmapStagingTexture(staging);
			auto* depthPixels = static_cast<const uint8_t*>(
				device->mapStagingTexture(depthStaging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			Check(depthPixels && pitch >= 64 * sizeof(float));
			float centerDepth = reinterpret_cast<const float*>(depthPixels + 32 * pitch)[32];
			device->unmapStagingTexture(depthStaging);
			return std::pair{result, centerDepth};
		};
		Reject([&] { renderer.Draw(nullptr, framebuffer, matrix, {}); });
		Reject([&] { renderer.Draw(commands, framebuffer, glm::mat4(0), {}); });
		Aster::Scene scene;
		auto scriptEdit = [&](Aster::Entity entity, std::string_view code)
		{
			scene.AddComponent<Aster::ScriptComponent>(entity, "RenderCheck.lua");
			Aster::ScriptWorld scripts(scene, [&](std::string_view) { return std::string(code); });
			scripts.Step();
			scripts.Stop();
			scene.RemoveComponent<Aster::ScriptComponent>(entity);
		};
		auto environment = scene.CreateEntity("Studio");
		auto& settings = scene.AddComponent<Aster::EnvironmentComponent>(environment);
		settings.AssetPath = "Assets/Studio.hdr";
		renderer.Update(scene, argv[1]);
		auto [sky, skyDepth] = render();
		Check(glm::length(sky) > 0.1f && skyDepth == 1);
		scriptEdit(environment, "return {OnUpdate=function(self) local p,i,r=self:GetEnvironment(); "
								"self:SetEnvironment(p,0.5,r) end}");
		renderer.Update(scene, argv[1]);
		auto [dim, dimDepth] = render();
		Check(glm::length(dim - sky * 0.5f) < 0.005f && dimDepth == 1);
		auto mesh = scene.CreateEntity("Triangle");
		scene.AddComponent<Aster::TransformComponent>(mesh).Position = {-0.3f, -0.3f, 0};
		scene.AddComponent<Aster::MeshRendererComponent>(mesh).AssetPath = "Assets/Triangle.glb";
		Check(renderer.Update(scene, argv[1]));
		Check(!renderer.Update(scene, argv[1]));
		Check(renderer.GetMeshes().size() == 1);
		auto [lit, meshDepth] = render();
		Check(glm::length(lit) > 0.01f && meshDepth < 1 && meshDepth > 0);
		renderer.ClearScene();
		Check(renderer.GetMeshes().empty());
		auto [cleared, clearDepth] = render();
		Check(cleared == glm::vec3(0) && clearDepth == 1);
		renderer.ReloadAssets();
		renderer.Update(scene, argv[1]);
		auto [reloaded, reloadedDepth] = render();
		Check(glm::length(reloaded - lit) < 0.005f && reloadedDepth == meshDepth);
		// Switching a populated renderer to a new root must request framing
		// and release the prior root's assets, even with identical geometry.
		settings.AssetPath = "Studio.hdr";
		scene.GetComponent<Aster::MeshRendererComponent>(mesh).AssetPath = "Triangle.glb";
		auto fixtureRoot = std::filesystem::path(argv[1]).parent_path() / "Tests" / "Fixtures";
		Check(renderer.Update(scene, fixtureRoot));
		auto [switched, switchedDepth] = render();
		Check(glm::length(switched - lit) < 0.005f && switchedDepth == meshDepth);
		settings.Intensity = 0;
		auto key = scene.CreateEntity("Red key");
		auto& keyLight = scene.AddComponent<Aster::DirectionalLightComponent>(key, glm::vec3(1, 0, 0), 2.0f);
		auto& keyTransform = scene.AddComponent<Aster::TransformComponent>(key);
		renderer.Update(scene, fixtureRoot);
		auto [red, redDepth] = render();
		Check(red.r > 0.01f && red.g == 0 && red.b == 0 && redDepth == meshDepth);
		scriptEdit(key, "return {OnUpdate=function(self) local r,g,b,i=self:GetDirectionalLight(); "
						"self:SetDirectionalLight(r,g,b,4) end}");
		renderer.Update(scene, fixtureRoot);
		auto [brighter, brighterDepth] = render();
		Check(glm::length(brighter - red * 2.0f) < 0.005f && brighterDepth == meshDepth);
		keyTransform.Rotation = glm::angleAxis(glm::radians(180.0f), glm::vec3(0, 1, 0));
		renderer.Update(scene, fixtureRoot);
		auto [back, backDepth] = render();
		Check(back == glm::vec3(0) && backDepth == meshDepth);
		keyTransform.Rotation = {1, 0, 0, 0};
		keyLight.Intensity = 2;
		auto fill = scene.CreateEntity("Blue fill");
		scene.AddComponent<Aster::DirectionalLightComponent>(fill, glm::vec3(0, 0, 1), 3.0f);
		renderer.Update(scene, fixtureRoot);
		auto [combined, combinedDepth] = render();
		Check(std::abs(combined.r - red.r) < 0.005f && combined.g == 0 && combined.b > 0.01f &&
			  combinedDepth == meshDepth);
		scene.DestroyEntity(fill);
		keyTransform.Rotation = glm::angleAxis(glm::radians(45.0f), glm::vec3(0, 1, 0));
		renderer.Update(scene, fixtureRoot);
		auto [unblocked, unblockedDepth] = render();
		auto blocker = scene.CreateEntity("Off-camera shadow caster");
		scene.AddComponent<Aster::TransformComponent>(blocker).Position = {0.2f, -0.3f, 0.5f};
		scene.AddComponent<Aster::MeshRendererComponent>(blocker).AssetPath = "Triangle.glb";
		renderer.Update(scene, fixtureRoot);
		auto [blocked, blockedDepth] = render();
		Check(unblocked.r > 0.01f && blocked.r < unblocked.r * 0.1f && blockedDepth == unblockedDepth);
		auto renderEntity = scene.CreateEntity("Rendering controls");
		auto& renderSettings = scene.AddComponent<Aster::RenderSettingsComponent>(renderEntity);
		renderSettings.ShadowsEnabled = false;
		renderer.Update(scene, fixtureRoot);
		auto [noShadow, noShadowDepth] = render();
		Check(glm::length(noShadow - unblocked) < 0.005f && noShadowDepth == unblockedDepth);
		renderSettings.ShadowsEnabled = true;
		renderer.Update(scene, fixtureRoot);
		auto [shadowAgain, shadowAgainDepth] = render();
		Check(shadowAgain.r < unblocked.r * 0.1f && shadowAgainDepth == unblockedDepth);
		scene.DestroyEntity(blocker);
		renderer.Update(scene, fixtureRoot);
		auto [restored, restoredDepth] = render();
		Check(glm::length(restored - unblocked) < 0.005f && restoredDepth == unblockedDepth);
		blocker = scene.CreateEntity("Filtered shadow edge");
		auto& edgeTransform = scene.AddComponent<Aster::TransformComponent>(blocker);
		scene.AddComponent<Aster::MeshRendererComponent>(blocker).AssetPath = "Triangle.glb";
		bool filteredEdge = false;
		for (int step = 0; step <= 20; ++step)
		{
			edgeTransform.Position = {0.51f + static_cast<float>(step) * 0.002f, -0.3f, 0.5f};
			renderer.Update(scene, fixtureRoot);
			auto [edge, edgeDepth] = render();
			Check(edgeDepth == unblockedDepth);
			filteredEdge = filteredEdge || (edge.r > unblocked.r * 0.05f && edge.r < unblocked.r * 0.95f);
		}
		Check(filteredEdge);
		scene.DestroyEntity(blocker);
		// Alpha-masked geometry must also discard coverage in the depth pass.
		auto depthOnly = device->createFramebuffer(nvrhi::FramebufferDesc().setDepthAttachment(depth));
		Check(depthOnly);
		auto maskModel = *renderer.GetMeshes().front().Model;
		auto& maskMaterial = maskModel.Materials.at(*maskModel.Meshes[0].Primitives[0].Material);
		maskMaterial.AlphaMode = Aster::MaterialAlphaMode::Mask;
		maskMaterial.AlphaCutoff = 0.5f;
		for (float alpha : {0.0f, 1.0f})
		{
			maskMaterial.BaseColor.a = alpha;
			Aster::MeshPreview preview(device, maskModel, false);
			const std::array instances{
				Aster::MeshPreview::MeshInstance{0, glm::translate(glm::mat4(1), glm::vec3(-0.3f, -0.3f, 0))}};
			Aster::CommandRecording recording(device, commands);
			commands->clearDepthStencilTexture(depth, nvrhi::AllSubresources, true, 1, false, 0);
			preview.DrawShadowMeshes(commands, depthOnly, instances, matrix);
			commands->copyTexture(depthStaging, {}, depth, {});
			recording.Submit();
			Check(device->waitForIdle());
			size_t pitch = 0;
			auto* pixels = static_cast<const uint8_t*>(
				device->mapStagingTexture(depthStaging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			Check(pixels && pitch >= 64 * sizeof(float));
			float value = reinterpret_cast<const float*>(pixels + 32 * pitch)[32];
			device->unmapStagingTexture(depthStaging);
			Check(alpha == 0 ? value == 1 : value > 0 && value < 1);
			device->runGarbageCollection();
		}
		Check(context.GetErrorCount() == 0);
		std::cout << "Shared scene HDR, mesh/depth, environment edits, clear and reload checks passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
