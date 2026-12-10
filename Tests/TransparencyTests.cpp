#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Core/UUID.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Renderer/SceneRenderer.h"
#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/packing.hpp>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>
#include <stdexcept>
#include <string>
#include <tuple>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Transparency check failed at line " + std::to_string(location.line()));
	}
	bool Near(glm::vec4 actual, glm::vec4 expected)
	{
		return glm::length(actual - expected) < 0.005f;
	}
}
int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		Check(arguments.size() == 3 || (arguments.size() == 4 && arguments[3] == "--require-validation"));
		const auto root =
			std::filesystem::absolute(Aster::PathFromUTF8(arguments[2])) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		std::ifstream source(Aster::PathFromUTF8(arguments[1]) / "Triangle.gltf");
		const auto fixture = nlohmann::json::parse(source);
		auto writeModel = [&](const char* name, glm::vec4 color, const char* mode)
		{
			auto model = fixture;
			auto& material = model["materials"][0];
			material["pbrMetallicRoughness"]["baseColorFactor"] = {color.r, color.g, color.b, color.a};
			material["alphaMode"] = mode;
			material["doubleSided"] = true;
			material["extensions"]["KHR_materials_unlit"] = nlohmann::json::object();
			model["extensionsUsed"] = {"KHR_materials_unlit"};
			std::ofstream output(root / name);
			output << model.dump();
			output.close();
			Check(static_cast<bool>(output));
		};
		writeModel("Red.gltf", {1, 0, 0, 0.5f}, "BLEND");
		writeModel("Blue.gltf", {0, 0, 1, 0.5f}, "BLEND");
		writeModel("Green.gltf", {0, 1, 0, 0}, "OPAQUE");
		Aster::VulkanContext context(nullptr, {arguments.size() == 4});
		auto* device = context.GetRHIDevice();
		nvrhi::TextureDesc desc;
		desc.setWidth(32)
			.setHeight(32)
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
		auto depthOnly = device->createFramebuffer(nvrhi::FramebufferDesc().setDepthAttachment(depth));
		auto commands = device->createCommandList();
		Check(framebuffer && depthOnly && commands);
		const auto camera = Aster::CameraComponent{}.GetProjection(1) *
							glm::lookAtRH(glm::vec3(0, 0, 3), glm::vec3(0), glm::vec3(0, 1, 0));
		auto render = [&](auto&& draw)
		{
			Aster::CommandRecording recording(device, commands);
			commands->clearTextureFloat(color, nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 1));
			commands->clearDepthStencilTexture(depth, nvrhi::AllSubresources, true, 1, false, 0);
			draw();
			commands->copyTexture(staging, {}, color, {});
			commands->copyTexture(depthStaging, {}, depth, {});
			recording.Submit();
			Check(device->waitForIdle());
			size_t pitch = 0;
			auto* pixels =
				static_cast<const uint8_t*>(device->mapStagingTexture(staging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			Check(pixels && pitch >= 32 * 8);
			const auto* center = reinterpret_cast<const uint16_t*>(pixels + 16 * pitch) + 16 * 4;
			glm::vec4 result;
			for (int channel = 0; channel < 4; ++channel)
				result[channel] = glm::unpackHalf1x16(center[channel]);
			device->unmapStagingTexture(staging);
			pixels = static_cast<const uint8_t*>(
				device->mapStagingTexture(depthStaging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			Check(pixels && pitch >= 32 * sizeof(float));
			const float z = reinterpret_cast<const float*>(pixels + 16 * pitch)[16];
			device->unmapStagingTexture(depthStaging);
			device->runGarbageCollection();
			return std::pair{result, z};
		};
		for (bool reverseCreation : {false, true})
			for (bool redNear : {false, true})
			{
				Aster::Scene scene;
				Aster::SceneRenderer renderer(device);
				auto add = [&](bool red)
				{
					const auto entity = scene.CreateEntity(red ? "Red" : "Blue");
					scene.AddComponent<Aster::TransformComponent>(entity).Position = {-0.3f, -0.3f,
																					  red == redNear ? 0.5f : 0};
					scene.AddComponent<Aster::MeshRendererComponent>(entity).AssetPath = red ? "Red.gltf" : "Blue.gltf";
				};
				add(reverseCreation);
				add(!reverseCreation);
				renderer.Update(scene, root);
				auto [pixel, z] = render([&] { renderer.Draw(commands, framebuffer, camera, {0, 0, 3}); });
				Check(Near(pixel, redNear ? glm::vec4(0.5f, 0, 0.25f, 1) : glm::vec4(0.25f, 0, 0.5f, 1)) && z == 1);
				const auto opaque = scene.CreateEntity("Opaque background");
				auto& transform = scene.AddComponent<Aster::TransformComponent>(opaque);
				transform.Position = {-0.3f, -0.3f, -0.5f};
				scene.AddComponent<Aster::MeshRendererComponent>(opaque).AssetPath = "Green.gltf";
				renderer.Update(scene, root);
				std::tie(pixel, z) = render([&] { renderer.Draw(commands, framebuffer, camera, {0, 0, 3}); });
				Check(Near(pixel, redNear ? glm::vec4(0.5f, 0.25f, 0.25f, 1) : glm::vec4(0.25f, 0.25f, 0.5f, 1)) &&
					  z > 0 && z < 1);
				transform.Position.z = 1;
				renderer.Update(scene, root);
				std::tie(pixel, z) = render([&] { renderer.Draw(commands, framebuffer, camera, {0, 0, 3}); });
				Check(Near(pixel, {0, 1, 0, 1}) && z > 0 && z < 1);
			}
		auto model = Aster::GltfImporter::Import(root / "Red.gltf");
		auto& material = model.Materials[0];
		const std::array instances{
			Aster::MeshPreview::MeshInstance{0, glm::translate(glm::mat4(1), glm::vec3(-0.3f, -0.3f, 0))}};
		for (auto mode :
			 {Aster::MaterialAlphaMode::Opaque, Aster::MaterialAlphaMode::Mask, Aster::MaterialAlphaMode::Blend})
			for (float alpha : {0.0f, 1.0f})
			{
				material.AlphaMode = mode;
				material.BaseColor.a = alpha;
				Aster::MeshPreview preview(device, model, false);
				auto [pixel, z] =
					render([&] { preview.DrawMeshes(commands, framebuffer, instances, camera, {0, 0, 3}); });
				const bool visible = mode == Aster::MaterialAlphaMode::Opaque || alpha == 1;
				Check(Near(pixel, visible ? glm::vec4(1, 0, 0, 1) : glm::vec4(0, 0, 0, 1)));
				Check((z < 1) == (visible && mode != Aster::MaterialAlphaMode::Blend));
				for (bool shadow : {false, true})
				{
					std::tie(pixel, z) = render(
						[&]
						{
							if (shadow)
								preview.DrawShadowMeshes(commands, depthOnly, instances, camera);
							else
								preview.DrawDepthMeshes(commands, depthOnly, instances, camera);
						});
					Check((z < 1) == (visible && mode != Aster::MaterialAlphaMode::Blend));
				}
			}
		material.AlphaMode = Aster::MaterialAlphaMode::Blend;
		material.BaseColor.a = 0.5f;
		model.Images[0].Pixels.RGBA[3] = 128;
		for (auto& vertex : model.Meshes[0].Primitives[0].Vertices)
			vertex.Color.a = 0.5f;
		Aster::MeshPreview preview(device, model, false);
		auto [pixel, z] = render([&] { preview.DrawMeshes(commands, framebuffer, instances, camera, {0, 0, 3}); });
		Check(Near(pixel, {128.0f / 255 * 0.25f, 0, 0, 1}) && z == 1);
		// Mixed primitives in one model must obey the same ordering as the scene
		// path, even when the opaque primitive appears last in asset storage.
		for (bool reverse : {false, true})
		{
			auto layered = Aster::GltfImporter::Import(root / "Red.gltf");
			for (auto& vertex : layered.Meshes[0].Primitives[0].Vertices)
				vertex.Position -= glm::vec3(0.3f, 0.3f, 0);
			auto blue = layered.Materials[0];
			blue.BaseColor = {0, 0, 1, 0.5f};
			layered.Materials.push_back(blue);
			auto green = blue;
			green.BaseColor = {0, 1, 0, 0};
			green.AlphaMode = Aster::MaterialAlphaMode::Opaque;
			layered.Materials.push_back(green);
			for (size_t materialIndex = 1; materialIndex <= 2; ++materialIndex)
			{
				auto primitive = layered.Meshes[0].Primitives[0];
				primitive.Material = materialIndex;
				for (auto& vertex : primitive.Vertices)
					vertex.Position.z -= static_cast<float>(materialIndex) * 0.5f;
				layered.Meshes[0].Primitives.push_back(std::move(primitive));
			}
			if (reverse)
				std::reverse(layered.Meshes[0].Primitives.begin(), layered.Meshes[0].Primitives.end());
			Aster::MeshPreview batch(device, layered, false);
			for (bool hierarchy : {false, true})
			{
				std::tie(pixel, z) = render(
					[&]
					{
						if (hierarchy)
							batch.Draw(commands, framebuffer, camera, {0, 0, 3});
						else
							batch.DrawMesh(commands, framebuffer, 0, glm::mat4(1), camera, {0, 0, 3});
					});
				Check(Near(pixel, {0.5f, 0.25f, 0.25f, 1}) && z > 0 && z < 1);
			}
		}
		Check(context.GetErrorCount() == 0);
		std::cout << "Global transparent ordering, opaque occlusion, alpha factors and depth exclusion passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
