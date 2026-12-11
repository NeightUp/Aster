#include "Aster/Assets/GltfJSON.h"
#include "Aster/Assets/ModelAsset.h"
#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Core/UUID.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace
{
	using Json = nlohmann::json;
	void Check(bool value, std::source_location where = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("glTF JSON check failed at line " + std::to_string(where.line()));
	}
	template <typename T>
	void Reject(T&& function)
	{
		try
		{
			function();
		}
		catch (const std::invalid_argument&)
		{
			return;
		}
		throw std::runtime_error("Expected invalid glTF JSON/source rejection");
	}
	std::string Read(const std::filesystem::path& path)
	{
		std::ifstream input(path, std::ios::binary);
		if (!input)
			throw std::runtime_error("Cannot read glTF test source");
		return {std::istreambuf_iterator<char>(input), {}};
	}
	void Write(const std::filesystem::path& path, std::string_view bytes)
	{
		std::ofstream output(path, std::ios::binary);
		output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
		output.close();
		Check(static_cast<bool>(output));
	}
	void Replace(std::string& text, std::string_view before, std::string_view after)
	{
		size_t offset = 0, count = 0;
		while ((offset = text.find(before, offset)) != std::string::npos)
		{
			text.replace(offset, before.size(), after);
			offset += after.size();
			++count;
		}
		Check(count > 0);
	}
	void SetLE(std::string& bytes, size_t offset, uint32_t value)
	{
		for (size_t index = 0; index < 4; ++index)
			bytes.at(offset + index) = static_cast<char>((value >> (index * 8)) & 255);
	}
	uint32_t GetLE(std::string_view bytes, size_t offset)
	{
		uint32_t value = 0;
		for (size_t index = 0; index < 4; ++index)
			value |= static_cast<uint32_t>(static_cast<unsigned char>(bytes.at(offset + index))) << (index * 8);
		return value;
	}
	std::string GLB(std::string json, std::string_view tail)
	{
		while (json.size() % 4)
			json.push_back(' ');
		std::string bytes(20, '\0');
		bytes.replace(0, 4, "glTF");
		bytes += json;
		bytes += tail;
		SetLE(bytes, 4, 2);
		SetLE(bytes, 8, static_cast<uint32_t>(bytes.size()));
		SetLE(bytes, 12, static_cast<uint32_t>(json.size()));
		SetLE(bytes, 16, 0x4e4f534a);
		return bytes;
	}
}

int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		if (arguments.size() != 3)
			throw std::invalid_argument("Expected fixtures and scratch directories");
		using Aster::Detail::CanonicalizeGltfSource;
		const std::string sample =
			R"({"a\u0073set":{"version":"2.0"},"values":[null,true,false,-9223372036854775808,18446744073709551615,1.25e+30],"text":"\ud83d\ude80 \u4e2d \"quote\" \\ \b\f\n\r\t\u0001"})";
		const auto canonical = CanonicalizeGltfSource(sample);
		Check(Json::parse(canonical) == Json::parse(sample));
		Check(canonical.find("\"asset\"") != std::string::npos && canonical.find("\\ud83d") == std::string::npos);
		for (const auto* invalid : {"", "{", "{} trailing", R"({"x":"\ud800"})", R"({"x":"\udc00"})",
									R"({"x":"\u0000"})", R"({"\u0000":1})", R"({"x":"\q"})", "[1e9999]"})
			Reject([&] { CanonicalizeGltfSource(invalid); });
		Reject([&] { CanonicalizeGltfSource(std::string("\"x") + static_cast<char>(0xff) + '"'); });
		Reject([&] { CanonicalizeGltfSource(std::string("\"bad\0name\"", 10)); });
		const auto nested = std::string(256, '[') + '0' + std::string(256, ']');
		Check(CanonicalizeGltfSource(nested) == nested);
		Reject([&] { CanonicalizeGltfSource('[' + nested + ']'); });
		{
			std::string maximum(64 * 1024 * 1024, 'x');
			maximum.front() = maximum.back() = '"';
			Check(CanonicalizeGltfSource(maximum) == maximum);
			maximum.push_back(' ');
			Reject([&] { CanonicalizeGltfSource(maximum); });
		}
		const std::string tail("\x04\0\0\0"
							   "BIN\0"
							   "\0\xff\0x",
							   12);
		const auto binary = GLB(sample, tail);
		const auto normalizedBinary = CanonicalizeGltfSource(binary);
		Check(GetLE(normalizedBinary, 8) == normalizedBinary.size());
		const auto jsonBytes = GetLE(normalizedBinary, 12);
		Check(jsonBytes % 4 == 0 && normalizedBinary.substr(20 + jsonBytes) == tail);
		Check(Json::parse(normalizedBinary.substr(20, jsonBytes)) == Json::parse(sample));
		for (const auto& [offset, value] :
			 {std::pair<size_t, uint32_t>{4, 1}, {8, 20}, {12, 0xffffffff}, {12, 1}, {16, 0}})
		{
			auto bad = binary;
			SetLE(bad, offset, value);
			Reject([&] { CanonicalizeGltfSource(bad); });
		}
		Reject([&] { CanonicalizeGltfSource("glTF"); });

		const auto fixtures = Aster::PathFromUTF8(arguments[1]);
		const auto root = Aster::PathFromUTF8(arguments[2]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root / "Sub");
		const std::string name = "Quoted \"name\" \\ literal \\u0000\n\xe4\xb8\xad\xf0\x9f\x9a\x80";
		const std::string bufferName = "Triangle-\xe4\xb8\xad\xf0\x9f\x9a\x80.bin";
		const std::string imageName = "Sub/White-\xe4\xb8\xad\xf0\x9f\x9a\x80.png";
		std::filesystem::copy_file(fixtures / "Triangle.bin", root / Aster::PathFromUTF8(bufferName));
		std::filesystem::copy_file(fixtures / "White.png", root / Aster::PathFromUTF8(imageName));
		auto document = Json::parse(Read(fixtures / "External.gltf"));
		document["buffers"][0]["uri"] = bufferName;
		document["images"][0]["uri"] = imageName;
		document["images"][0]["name"] = name;
		document["materials"][0]["name"] = name;
		document["meshes"][0]["name"] = name;
		document["nodes"][0]["name"] = name;
		document["extensionsRequired"] = Json::array({"KHR_materials_unlit"});
		document["extensionsUsed"] = document["extensionsRequired"];
		document["materials"][0]["extensions"]["KHR_materials_unlit"] = Json::object();
		auto escaped = document.dump(-1, ' ', true);
		Replace(escaped, "\"asset\"", "\"a\\u0073set\"");
		Replace(escaped, "\"buffers\"", "\"bu\\u0066fers\"");
		Replace(escaped, "Sub/", "Sub\\/");
		Replace(escaped, "KHR_materials_unlit", "KHR_materials_\\u0075nlit");
		const auto file = root / "Escaped.gltf";
		Write(file, escaped);
		const auto model = Aster::GltfImporter::Import(file);
		Check(model.Images.at(0).Name == name && model.Materials.at(0).Name == name);
		Check(model.Meshes.at(0).Name == name && model.Nodes.at(0).Name == name);
		Check(model.Materials.at(0).Unlit && model.Images.at(0).Pixels.Width == 1);
		Check(model.Meshes.at(0).Primitives.at(0).Vertices.at(1).Position.x == 1);
		Check(Read(file) == escaped);

		auto embedded = Json::parse(Read(fixtures / "Triangle.gltf")).dump();
		Replace(embedded, "/", "\\/");
		Write(root / "Embedded.gltf", embedded);
		Check(Aster::GltfImporter::Import(root / "Embedded.gltf").Images.at(0).Pixels.Width == 1);
		const auto glb = Read(fixtures / "Triangle.glb");
		const auto originalJsonBytes = GetLE(glb, 12);
		auto glbDocument = Json::parse(glb.substr(20, originalJsonBytes));
		glbDocument["nodes"][0]["name"] = name;
		const auto changed = GLB(glbDocument.dump(-1, ' ', true), std::string_view(glb).substr(20 + originalJsonBytes));
		Write(root / "Escaped.glb", changed);
		Check(Aster::GltfImporter::Import(root / "Escaped.glb").Nodes.at(0).Name == name);
		Check(Read(root / "Escaped.glb") == changed && model.Nodes.at(0).Name == name);
		auto nulResource = document;
		nulResource["buffers"][0]["uri"] = bufferName + "%00ignored";
		auto encodedNUL = nulResource.dump(-1, ' ', true);
		Replace(encodedNUL, "%00ignored", "\\u002500ignored");
		Write(root / "EncodedNUL.gltf", encodedNUL);
		Reject([&] { Aster::GltfImporter::Import(root / "EncodedNUL.gltf"); });
		document["nodes"][0]["name"] = std::string("bad\0name", 8);
		Write(root / "NUL.gltf", document.dump());
		Reject([&] { Aster::GltfImporter::Import(root / "NUL.gltf"); });
		Check(Aster::GltfImporter::Import(file).Nodes.at(0).Name == name);
		std::cout << "glTF JSON syntax, Unicode, escapes, bounds, binary preservation and owned imports passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
