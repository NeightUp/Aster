#pragma once

#include "Aster/Assets/ImageDecoder.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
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
	};

	struct MaterialTexture
	{
		size_t Texture = 0;
		int TexCoord = 0;
		float Scale = 1;
		glm::vec2 Offset{0};
		glm::vec2 UVScale{1};
		float Rotation = 0;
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
