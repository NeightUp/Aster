#include "Aster/Renderer/EnvironmentTextures.h"
#include "Aster/Assets/EnvironmentPrefilter.h"
#include "Aster/Renderer/CommandRecording.h"

#include <algorithm>
#include <glm/gtc/packing.hpp>
#include <stdexcept>

namespace Aster
{

	namespace
	{
		void Upload(nvrhi::ICommandList* commands, nvrhi::ITexture* texture, const HDRPixels& image, uint32_t face = 0,
					uint32_t level = 0)
		{
			std::vector<uint16_t> packed;
			packed.reserve(image.RGBA.size());
			for (float channel : image.RGBA)
				packed.push_back(glm::packHalf1x16(std::clamp(channel, 0.0f, 65504.0f)));
			commands->writeTexture(texture, face, level, packed.data(), static_cast<size_t>(image.Width) * 8);
		}
		void Finish(nvrhi::IDevice* device, CommandRecording& recording)
		{
			recording.Submit();
			if (!device->waitForIdle())
				throw std::runtime_error("Environment upload did not complete");
			device->runGarbageCollection();
		}
	}

	nvrhi::TextureHandle EnvironmentTextures::CreateBRDF(nvrhi::IDevice* device)
	{
		if (!device)
			throw std::invalid_argument("Environment BRDF requires a device");
		auto image = BuildEnvironmentBRDF();
		auto texture = device->createTexture(nvrhi::TextureDesc()
												 .setWidth(image.Width)
												 .setHeight(image.Height)
												 .setFormat(nvrhi::Format::RGBA16_FLOAT)
												 .setDebugName("Aster GGX BRDF integral")
												 .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
		auto commands = device->createCommandList();
		if (!texture || !commands)
			throw std::runtime_error("Environment BRDF allocation failed");
		CommandRecording recording(device, commands);
		Upload(commands, texture, image);
		Finish(device, recording);
		return texture;
	}

	EnvironmentTextures::EnvironmentTextures(nvrhi::IDevice* device, const EnvironmentMap& source,
											 nvrhi::ITexture* brdf)
		: m_BRDF(brdf)
	{
		if (!device || !brdf || brdf->getDesc().format != nvrhi::Format::RGBA16_FLOAT ||
			brdf->getDesc().dimension != nvrhi::TextureDimension::Texture2D || brdf->getDesc().sampleCount != 1 ||
			brdf->getDesc().arraySize != 1 || brdf->getDesc().mipLevels != 1 || !brdf->getDesc().isShaderResource)
			throw std::invalid_argument("Environment textures require a device and linear BRDF table");
		auto levels = PrefilterEnvironment(source);
		m_Specular = device->createTexture(nvrhi::TextureDesc()
											   .setWidth(levels[0][0].Width)
											   .setHeight(levels[0][0].Height)
											   .setDimension(nvrhi::TextureDimension::TextureCube)
											   .setArraySize(6)
											   .setMipLevels(static_cast<uint32_t>(levels.size()))
											   .setFormat(nvrhi::Format::RGBA16_FLOAT)
											   .setDebugName("Aster GGX environment cube")
											   .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
		auto commands = device->createCommandList();
		m_Radiance = device->createTexture(nvrhi::TextureDesc()
											   .setWidth(source.GetRadiance().Width)
											   .setHeight(source.GetRadiance().Height)
											   .setFormat(nvrhi::Format::RGBA16_FLOAT)
											   .setDebugName("Aster HDR sky radiance")
											   .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
		if (!m_Specular || !m_Radiance || !commands)
			throw std::runtime_error("Environment cube allocation failed");
		CommandRecording recording(device, commands);
		Upload(commands, m_Radiance, source.GetRadiance());
		for (size_t level = 0; level < levels.size(); ++level)
			for (uint32_t face = 0; face < 6; ++face)
				Upload(commands, m_Specular, levels[level][face], face, static_cast<uint32_t>(level));
		Finish(device, recording);
	}

}
