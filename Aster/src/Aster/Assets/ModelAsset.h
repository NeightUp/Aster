#pragma once

#include "Aster/Assets/ImageDecoder.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace Aster
{

	struct MeshVertex
	{
		glm::vec3 Position{0};
		glm::vec3 Normal{0, 1, 0};
		glm::vec4 Tangent{1, 0, 0, 1};
		glm::vec4 Color{1};
		std::array<glm::vec2, 2> TexCoords{};
	};

	struct MeshPrimitive
	{
		std::vector<MeshVertex> Vertices;
		std::vector<uint32_t> Indices;
		std::optional<size_t> Material;
		bool HasTangents = false;
	};

	struct MeshAsset
	{
		std::string Name;
		std::vector<MeshPrimitive> Primitives;
	};

	struct ImageAsset
	{
		std::string Name;
		std::string MimeType;
		std::vector<uint8_t> EncodedData;
		ImagePixels Pixels;
	};

	struct TextureAsset
	{
		size_t Image = 0;
		int MinFilter = 9987;
		int MagFilter = 9729;
		int WrapS = 10497;
		int WrapT = 10497;

		void Validate() const
		{
			if (MinFilter != 9728 && MinFilter != 9729 && MinFilter != 9984 && MinFilter != 9985 && MinFilter != 9986 &&
				MinFilter != 9987)
				throw std::invalid_argument("Invalid glTF texture minification filter");
			if (MagFilter != 9728 && MagFilter != 9729)
				throw std::invalid_argument("Invalid glTF texture magnification filter");
			for (int wrap : {WrapS, WrapT})
				if (wrap != 10497 && wrap != 33648 && wrap != 33071)
					throw std::invalid_argument("Invalid glTF texture wrap mode");
		}
	};

	struct MaterialTexture
	{
		size_t Texture = 0;
		int TexCoord = 0;
		float Scale = 1;
		glm::vec2 Offset{0};
		glm::vec2 UVScale{1};
		float Rotation = 0;

		void Validate() const
		{
			if (TexCoord < 0 || TexCoord > 1 || !std::isfinite(Scale) || !std::isfinite(Rotation))
				throw std::invalid_argument("Invalid material texture coordinates or scale");
			for (int channel = 0; channel < 2; ++channel)
				if (!std::isfinite(Offset[channel]) || !std::isfinite(UVScale[channel]))
					throw std::invalid_argument("Material UV transform must be finite");
		}
	};

	enum class MaterialAlphaMode
	{
		Opaque,
		Mask,
		Blend
	};

	struct MaterialAsset
	{
		std::string Name;
		glm::vec4 BaseColor{1};
		float Metallic = 1;
		float Roughness = 1;
		glm::vec3 Emissive{0};
		float AlphaCutoff = 0.5f;
		MaterialAlphaMode AlphaMode = MaterialAlphaMode::Opaque;
		bool DoubleSided = false;
		bool Unlit = false;
		std::optional<MaterialTexture> BaseColorTexture, MetallicRoughnessTexture, NormalTexture, OcclusionTexture,
			EmissiveTexture;

		void Validate() const
		{
			for (int channel = 0; channel < 4; ++channel)
				if (!std::isfinite(BaseColor[channel]) || BaseColor[channel] < 0 || BaseColor[channel] > 1)
					throw std::invalid_argument("Material base color must be in [0,1]");
			if (!std::isfinite(Metallic) || Metallic < 0 || Metallic > 1 || !std::isfinite(Roughness) ||
				Roughness < 0 || Roughness > 1 || !std::isfinite(AlphaCutoff) || AlphaCutoff < 0)
				throw std::invalid_argument("Invalid metallic/roughness material parameters");
			for (int channel = 0; channel < 3; ++channel)
				if (!std::isfinite(Emissive[channel]) || Emissive[channel] < 0)
					throw std::invalid_argument("Material emission must be finite and nonnegative");
			if (AlphaMode != MaterialAlphaMode::Opaque && AlphaMode != MaterialAlphaMode::Mask &&
				AlphaMode != MaterialAlphaMode::Blend)
				throw std::invalid_argument("Invalid material alpha mode");
			for (const auto* texture :
				 {&BaseColorTexture, &MetallicRoughnessTexture, &NormalTexture, &OcclusionTexture, &EmissiveTexture})
				if (*texture)
					(*texture)->Validate();
		}
	};

	struct ModelNode
	{
		std::string Name;
		std::optional<size_t> Mesh;
		std::optional<size_t> Parent;
		glm::mat4 LocalTransform{1};
		glm::mat4 WorldTransform{1};
	};

	struct ModelAsset
	{
		std::vector<MeshAsset> Meshes;
		std::vector<ImageAsset> Images;
		std::vector<TextureAsset> Textures;
		std::vector<MaterialAsset> Materials;
		std::vector<ModelNode> Nodes;
		std::vector<size_t> SceneRoots;
	};

	class GltfImporter
	{
	public:
		// Supports static triangle meshes; unsupported required extensions fail explicitly.
		static ModelAsset Import(const std::filesystem::path& path);
	};

}
