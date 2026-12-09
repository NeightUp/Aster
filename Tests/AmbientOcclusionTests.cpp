#include "Aster/Renderer/AmbientOcclusion.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Renderer/MeshPreview.h"
#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Scene/CameraComponent.h"
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/packing.hpp>
#include <iostream>
#include <source_location>
#include <string>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Ambient occlusion check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected ambient occlusion rejection");
	}
}
int main(int argc, char** argv)
{
	try
	{
		if (argc > 2 || (argc == 2 && std::string(argv[1]) != "--require-validation"))
			throw std::invalid_argument("Usage: AsterAmbientOcclusionTests [--require-validation]");
		Aster::VulkanContext context(nullptr, {argc == 2});
		auto* device = context.GetRHIDevice();
		Aster::AmbientOcclusion ambient(device);
		Aster::ModelAsset model;
		Aster::MeshPrimitive quad;
		for (auto point : {glm::vec3(-1.5f, -1.5f, 0), glm::vec3(1.5f, -1.5f, 0), glm::vec3(1.5f, 1.5f, 0),
						   glm::vec3(-1.5f, 1.5f, 0)})
		{
			Aster::MeshVertex vertex;
			vertex.Position = point;
			vertex.Normal = {0, 0, 1};
			quad.Vertices.push_back(vertex);
		}
		quad.Indices = {0, 1, 2, 0, 2, 3};
		model.Meshes.push_back({"Quad", {quad}});
		Aster::MeshPreview preview(device, model, false);
		auto commands = device->createCommandList();
		Check(commands);
		Reject([&] { ambient.Resize(0, 64); });
		Reject([&] { ambient.Resize(4097, 64); });
		for (auto size : {glm::uvec2(64), glm::uvec2(96, 80)})
		{
			ambient.Resize(size.x, size.y);
			const auto* retained = ambient.GetTexture();
			ambient.Resize(size.x, size.y);
			Check(ambient.GetTexture() == retained);
			auto desc = ambient.GetTexture()->getDesc();
			auto staging = device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
			Check(staging);
			Aster::CameraComponent camera;
			auto matrix = camera.GetProjection(static_cast<float>(size.x) / static_cast<float>(size.y)) *
						  glm::lookAtRH(glm::vec3(0, 0, 3), glm::vec3(0), glm::vec3(0, 1, 0));
			auto draw = [&](int mode)
			{
				std::vector<Aster::MeshPreview::MeshInstance> meshes{{0, glm::mat4(1)}};
				if (mode)
					meshes.push_back({0, glm::translate(glm::mat4(1), glm::vec3(0, 0.5f, 0.25f)) *
											 glm::scale(glm::mat4(1), glm::vec3(0.2f))});
				Aster::CommandRecording recording(device, commands);
				commands->clearDepthStencilTexture(ambient.GetDepth(), nvrhi::AllSubresources, true, 1, false, 0);
				preview.DrawDepthMeshes(commands, ambient.GetDepthFramebuffer(), meshes, matrix);
				ambient.Draw(commands, matrix, {0, 0, 3}, 0.5f, 0.02f, mode == 2 ? 0.0f : 1.0f);
				commands->copyTexture(staging, {}, ambient.GetTexture(), {});
				recording.Submit();
				Check(device->waitForIdle());
				size_t pitch = 0;
				auto* pixels = static_cast<const uint8_t*>(
					device->mapStagingTexture(staging, {}, nvrhi::CpuAccessMode::Read, &pitch));
				Check(pixels && pitch >= size.x);
				uint8_t minimum = 255, lowerMinimum = 255;
				for (uint32_t y = 0; y < size.y; ++y)
					for (uint32_t x = 0; x < size.x; ++x)
					{
						minimum = std::min(minimum, pixels[y * pitch + x]);
						if (y >= size.y * 3 / 4)
							lowerMinimum = std::min(lowerMinimum, pixels[y * pitch + x]);
					}
				bool clearBackground = pixels[0] == 255;
				device->unmapStagingTexture(staging);
				device->runGarbageCollection();
				Check(clearBackground);
				Check(lowerMinimum >= 250);
				return minimum;
			};
			Check(draw(0) >= 250);
			Check(draw(1) < 235);
			Check(draw(2) == 255);
			Reject([&] { ambient.Draw(commands, glm::mat4(0), {}); });
			Reject([&] { ambient.Draw(commands, matrix, {}, -1); });
			Reject([&] { ambient.Draw(commands, matrix, {}, 0.5f, 1); });
		}
		// A synthetic fully occluded image must affect only ambient lighting.
		nvrhi::TextureDesc desc;
		desc.setWidth(64)
			.setHeight(64)
			.setFormat(nvrhi::Format::RGBA16_FLOAT)
			.setIsRenderTarget(true)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto color = device->createTexture(desc);
		auto colorStaging = device->createStagingTexture(desc, nvrhi::CpuAccessMode::Read);
		desc.setFormat(nvrhi::Format::D32);
		auto depth = device->createTexture(desc);
		auto framebuffer =
			device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(color).setDepthAttachment(depth));
		Check(color && colorStaging && depth && framebuffer);
		desc.setWidth(1).setHeight(1).setFormat(nvrhi::Format::R8_UNORM).setIsRenderTarget(false);
		auto black = device->createTexture(desc);
		Check(black);
		{
			uint8_t zero = 0;
			Aster::CommandRecording recording(device, commands);
			commands->writeTexture(black, 0, 0, &zero, 1);
			recording.Submit();
			Check(device->waitForIdle());
		}
		Aster::CameraComponent camera;
		auto matrix = camera.GetProjection(1) * glm::lookAtRH(glm::vec3(0, 0, 3), glm::vec3(0), glm::vec3(0, 1, 0));
		auto readColor = [&](Aster::MeshPreview& mesh)
		{
			const std::array instances{Aster::MeshPreview::MeshInstance{0, glm::mat4(1)}};
			Aster::CommandRecording recording(device, commands);
			commands->clearTextureFloat(color, nvrhi::AllSubresources, nvrhi::Color(0, 0, 0, 1));
			commands->clearDepthStencilTexture(depth, nvrhi::AllSubresources, true, 1, false, 0);
			mesh.DrawMeshes(commands, framebuffer, instances, matrix, {0, 0, 3});
			commands->copyTexture(colorStaging, {}, color, {});
			recording.Submit();
			Check(device->waitForIdle());
			size_t pitch = 0;
			auto* pixels = static_cast<const uint8_t*>(
				device->mapStagingTexture(colorStaging, {}, nvrhi::CpuAccessMode::Read, &pitch));
			Check(pixels && pitch >= 64 * 8);
			auto* center = reinterpret_cast<const uint16_t*>(pixels + 32 * pitch) + 32 * 4;
			glm::vec3 result;
			for (int channel = 0; channel < 3; ++channel)
				result[channel] = glm::unpackHalf1x16(center[channel]);
			device->unmapStagingTexture(colorStaging);
			device->runGarbageCollection();
			return result;
		};
		model.Materials.push_back({});
		model.Materials[0].BaseColor = {0.5f, 0.25f, 0.125f, 1};
		model.Materials[0].Metallic = 0;
		model.Meshes[0].Primitives[0].Material = 0;
		Aster::MeshPreview material(device, model, false);
		material.SetDirectionalLights({});
		Aster::EnvironmentMap environment({1, 1, {1, 1, 1, 1}});
		material.SetEnvironment(&environment);
		Check(glm::length(readColor(material)) > 0.1f);
		material.SetAmbientOcclusion(black);
		Check(readColor(material) == glm::vec3(0));
		const std::array lights{Aster::DirectionalLight{{0, 0, 1}, {3, 3, 3}}};
		material.SetDirectionalLights(lights);
		auto direct = readColor(material);
		Check(glm::length(direct) > 0.1f);
		material.SetEnvironment(nullptr);
		Check(glm::length(readColor(material) - direct) < 0.001f);
		model.Materials[0].Emissive = {0.2f, 0.4f, 0.8f};
		Aster::MeshPreview emissive(device, model, false);
		emissive.SetDirectionalLights({});
		emissive.SetAmbientOcclusion(black);
		Check(glm::length(readColor(emissive) - glm::vec3(0.2f, 0.4f, 0.8f)) < 0.001f);
		model.Materials[0].Unlit = true;
		Aster::MeshPreview unlit(device, model, false);
		unlit.SetAmbientOcclusion(black);
		Check(glm::length(readColor(unlit) - glm::vec3(0.5f, 0.25f, 0.125f)) < 0.001f);
		Check(context.GetErrorCount() == 0);
		std::cout << "SSAO flat surface, local occluder, background, strength and resize checks passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
