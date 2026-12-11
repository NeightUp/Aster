#include "Aster/Assets/ImageDecoder.h"
#include "Aster/Assets/ImageMipChain.h"
#include "Aster/Assets/ModelAsset.h"
#include "Aster/Core/Path.h"
#include "Aster/Core/UUID.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{

	using Json = nlohmann::json;

	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Asset check failed at line " + std::to_string(location.line()));
	}

	template <typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const std::exception&)
		{
			return;
		}
		throw std::runtime_error("Expected invalid glTF to be rejected");
	}

	void Verify(const Aster::ModelAsset& model)
	{
		Check(model.Meshes.size() == 1 && model.Materials.size() == 1 && model.Textures.size() == 1 &&
			  model.Images.size() == 1);
		const auto& primitive = model.Meshes[0].Primitives.at(0);
		Check(primitive.Vertices.size() == 3 && primitive.Indices == std::vector<uint32_t>{0, 1, 2});
		Check(primitive.Vertices[1].Position == glm::vec3(1, 0, 0));
		Check(primitive.Vertices[2].Position == glm::vec3(0, 1, 0));
		Check(primitive.Vertices[1].Normal == glm::vec3(0, 0, 1));
		Check(primitive.Vertices[2].TexCoords[0] == glm::vec2(0, 1));
		Check(!primitive.HasTangents && primitive.Material == 0);
		const auto& material = model.Materials[0];
		Check(std::abs(material.BaseColor.r - 0.8f) < 1e-6f);
		Check(std::abs(material.Metallic - 0.7f) < 1e-6f && std::abs(material.Roughness - 0.3f) < 1e-6f);
		Check(material.BaseColorTexture && material.BaseColorTexture->Texture == 0);
		Check(model.Textures[0].Image == 0 && model.Images[0].EncodedData.size() > 8);
		Check(model.Images[0].EncodedData[0] == 0x89 && model.Images[0].EncodedData[1] == 'P');
		auto decoded = Aster::ImageDecoder::Decode(model.Images[0].EncodedData);
		Check(decoded.Width == 1 && decoded.Height == 1 && decoded.RGBA == std::vector<uint8_t>{255, 255, 255, 255});
		Check(model.Images[0].Pixels.RGBA == decoded.RGBA);
		Check(model.Nodes.size() == 2 && model.SceneRoots == std::vector<size_t>{0});
		Check(model.Nodes[1].Mesh == 0 && model.Nodes[1].Parent == 0);
		Check(model.Nodes[1].WorldTransform[3] == glm::vec4(2, 3, 0, 1));
	}

}

int main(int argc, char** argv)
{
	try
	{
		if (argc != 3)
			throw std::invalid_argument("Expected fixture and scratch directories");
		std::filesystem::path fixtures = argv[1];
		auto scratch = std::filesystem::path(argv[2]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(scratch);
		for (const auto* resource : {"Triangle.bin", "White.png"})
			std::filesystem::copy_file(fixtures / resource, scratch / resource);
		std::filesystem::copy_file(fixtures / "Triangle.bin", scratch.parent_path() / "Outside.bin",
								   std::filesystem::copy_options::overwrite_existing);
		for (const auto* file : {"Triangle.gltf", "External.gltf", "Triangle.glb"})
			Verify(Aster::GltfImporter::Import(fixtures / file));
		std::ifstream input(fixtures / "Triangle.gltf");
		auto valid = Json::parse(input);
		auto rejectChange = [&](auto&& mutate)
		{
			auto invalid = valid;
			mutate(invalid);
			auto path = scratch / "Invalid.gltf";
			{
				std::ofstream output(path);
				output << invalid.dump();
			}
			Reject([&] { Aster::GltfImporter::Import(path); });
		};
		rejectChange([](Json& value) { value["accessors"][0]["count"] = 1000000000; });
		rejectChange([](Json& value) { value["bufferViews"][0]["byteOffset"] = 10000; });
		rejectChange([](Json& value) { value["meshes"][0]["primitives"][0]["mode"] = 1; });
		rejectChange([](Json& value) { value["meshes"][0]["primitives"][0]["attributes"].erase("POSITION"); });
		rejectChange([](Json& value) { value["accessors"][2]["count"] = 2; });
		rejectChange([](Json& value) { value["materials"][0]["pbrMetallicRoughness"]["metallicFactor"] = 2; });
		rejectChange([](Json& value) { value["extensionsRequired"] = Json::array({"KHR_draco_mesh_compression"}); });
		rejectChange(
			[](Json& value)
			{
				value["samplers"] = Json::array({{{"magFilter", 1}}});
				value["textures"][0]["sampler"] = 0;
			});
		rejectChange([](Json& value) { value["nodes"][1]["children"] = Json::array({0}); });
		rejectChange([](Json& value) { value["images"][0]["uri"] = "https://example.com/image.png"; });
		rejectChange([](Json& value) { value["images"][0]["uri"] = "data:image/png;base64,invalid"; });
		rejectChange([](Json& value) { value["images"][0]["uri"] = "data:image/png;base64,AAAA"; });
		rejectChange([](Json& value) { value["buffers"][0]["uri"] = "../Outside.bin"; });
		rejectChange([](Json& value) { value["buffers"][0]["uri"] = "missing.bin"; });
		rejectChange([](Json& value) { value["buffers"][0]["uri"] = "Triangle.bin%00ignored"; });
		rejectChange([](Json& value) { value["images"][0]["uri"] = "White.png%00ignored"; });
		for (const auto* suffix : {"%", "%0", "%GG"})
		{
			const auto buffer = std::string("Triangle.bin") + suffix;
			const auto image = std::string("White.png") + suffix;
			std::filesystem::copy_file(fixtures / "Triangle.bin", scratch / buffer);
			std::filesystem::copy_file(fixtures / "White.png", scratch / image);
			rejectChange([&](Json& value) { value["buffers"][0]["uri"] = buffer; });
			rejectChange([&](Json& value) { value["images"][0]["uri"] = image; });
		}
		auto noIndices = valid;
		noIndices["meshes"][0]["primitives"][0].erase("indices");
		auto path = scratch / "Unindexed.gltf";
		{
			std::ofstream output(path);
			output << noIndices.dump();
		}
		Verify(Aster::GltfImporter::Import(path));
		auto normalMapped = valid;
		normalMapped["materials"][0]["normalTexture"] = {{"index", 0}};
		auto importChanged = [&](const Json& document)
		{
			auto changedPath = scratch / "NormalMapped.gltf";
			{
				std::ofstream output(changedPath);
				output << document.dump();
			}
			return Aster::GltfImporter::Import(changedPath);
		};
		std::filesystem::copy_file(fixtures / "Triangle.bin", scratch / "Triangle %00.bin");
		std::filesystem::copy_file(fixtures / "White.png", scratch / Aster::PathFromUTF8("White \xc3\xa9%.png"));
		auto encodedResources = valid;
		encodedResources["buffers"][0]["uri"] = "Triangle%20%2500.bin";
		encodedResources["images"][0]["uri"] = "White%20%c3%A9%25.png";
		Verify(importChanged(encodedResources));
		auto generated = importChanged(normalMapped);
		const auto& generatedMesh = generated.Meshes[0].Primitives[0];
		Check(generatedMesh.HasTangents);
		Check(glm::length(generatedMesh.Vertices[0].Tangent - glm::vec4(1, 0, 0, 1)) < 1e-5f);
		// Authored tangents differ from the UV-derived direction, so preserving
		// versus discarding them is observable when NORMAL is present/absent.
		const std::array<float, 21> attributes{0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1};
		{
			std::ofstream output(scratch / "Attributes.bin", std::ios::binary);
			output.write(reinterpret_cast<const char*>(attributes.data()), sizeof(attributes));
		}
		normalMapped["buffers"].push_back({{"byteLength", sizeof(attributes)}, {"uri", "Attributes.bin"}});
		normalMapped["bufferViews"].push_back({{"buffer", 1}, {"byteLength", 36}});
		normalMapped["bufferViews"].push_back({{"buffer", 1}, {"byteOffset", 36}, {"byteLength", 48}});
		normalMapped["accessors"].push_back(
			{{"bufferView", 3}, {"componentType", 5126}, {"count", 3}, {"type", "VEC3"}});
		normalMapped["accessors"].push_back(
			{{"bufferView", 4}, {"componentType", 5126}, {"count", 3}, {"type", "VEC4"}});
		auto& authored = normalMapped["meshes"][0]["primitives"][0]["attributes"];
		authored["NORMAL"] = 3;
		authored["TANGENT"] = 4;
		auto preserved = importChanged(normalMapped);
		Check(preserved.Meshes[0].Primitives[0].Vertices[0].Tangent == glm::vec4(0, 1, 0, 1));
		authored.erase("NORMAL");
		auto regenerated = importChanged(normalMapped);
		Check(glm::length(regenerated.Meshes[0].Primitives[0].Vertices[0].Tangent - glm::vec4(1, 0, 0, 1)) < 1e-5f);
		normalMapped["materials"][0].erase("normalTexture");
		Check(!importChanged(normalMapped).Meshes[0].Primitives[0].HasTangents);
		normalMapped["materials"][0]["normalTexture"] = {{"index", 0}, {"texCoord", 1}};
		normalMapped["materials"][0]["extensions"]["KHR_materials_unlit"] = Json::object();
		normalMapped["extensionsUsed"] = Json::array({"KHR_materials_unlit"});
		Check(!importChanged(normalMapped).Meshes[0].Primitives[0].HasTangents);
		rejectChange([](Json& value) { value["materials"][0]["normalTexture"] = {{"index", 0}, {"texCoord", 1}}; });
		std::ifstream binaryInput(fixtures / "Triangle.bin", std::ios::binary);
		std::vector<char> invalidIndices((std::istreambuf_iterator<char>(binaryInput)), {});
		invalidIndices[60] = 100;
		{
			std::ofstream output(scratch / "BadIndex.bin", std::ios::binary);
			output.write(invalidIndices.data(), static_cast<std::streamsize>(invalidIndices.size()));
		}
		rejectChange([](Json& value) { value["buffers"][0]["uri"] = "BadIndex.bin"; });
		Reject([] { Aster::ImageDecoder::Decode({}); });
		Reject(
			[]
			{
				const std::vector<uint8_t> invalid{1, 2, 3};
				Aster::ImageDecoder::Decode(invalid);
			});
		std::string hdrHeader = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 1\n";
		std::vector<uint8_t> hdr(hdrHeader.begin(), hdrHeader.end());
		hdr.insert(hdr.end(), {128, 64, 32, 129});
		auto decodedHDR = Aster::ImageDecoder::DecodeHDR(hdr);
		Check(decodedHDR.Width == 1 && decodedHDR.Height == 1);
		// RGBE stores quantized intervals; accept one quantization step per channel.
		Check(std::abs(decodedHDR.RGBA[0] - 1.0f) < 1.0f / 128 && std::abs(decodedHDR.RGBA[1] - 0.5f) < 1.0f / 128 &&
			  std::abs(decodedHDR.RGBA[2] - 0.25f) < 1.0f / 128 && decodedHDR.RGBA[3] == 1.0f);
		Reject([&] { Aster::ImageDecoder::Decode(hdr); });
		Aster::ImagePixels blackWhite{2, 1, {0, 0, 0, 255, 255, 255, 255, 255}};
		auto srgbMips = Aster::BuildImageMipChain(blackWhite, Aster::ImageColorSpace::SRGB);
		auto linearMips = Aster::BuildImageMipChain(blackWhite, Aster::ImageColorSpace::Linear);
		Check(srgbMips.size() == 2 && srgbMips[1].Width == 1 && srgbMips[1].RGBA[0] >= 187 &&
			  srgbMips[1].RGBA[0] <= 188);
		Check(linearMips[1].RGBA[0] >= 127 && linearMips[1].RGBA[0] <= 128 && linearMips[1].RGBA[3] == 255);
		Aster::ImagePixels odd{3, 1, {0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 255}};
		auto oddMips = Aster::BuildImageMipChain(odd, Aster::ImageColorSpace::Linear);
		Check(oddMips.back().RGBA[0] == 85);
		Aster::ImagePixels constant{7, 5, std::vector<uint8_t>(7 * 5 * 4, 255)};
		auto constantMips = Aster::BuildImageMipChain(constant, Aster::ImageColorSpace::SRGB);
		Check(constantMips.size() == 3 && constantMips[1].Width == 3 && constantMips[1].Height == 2 &&
			  constantMips.back().Width == 1);
		for (const auto& mip : constantMips)
			for (auto channel : mip.RGBA)
				Check(channel == 255);
		Reject([]
			   { Aster::BuildImageMipChain(Aster::ImagePixels{2, 1, {0, 0, 0, 255}}, Aster::ImageColorSpace::SRGB); });
		std::string oversizedHeader = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 20000 +X 1\n";
		Reject(
			[&]
			{ Aster::ImageDecoder::DecodeHDR(std::vector<uint8_t>(oversizedHeader.begin(), oversizedHeader.end())); });
		std::cout << "glTF/GLB geometry, materials, image sources, hierarchy and malformed-input checks passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
