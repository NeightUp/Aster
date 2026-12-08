#include "Aster/Assets/TangentGenerator.h"

#include <iostream>
#include <limits>
#include <source_location>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Tangent check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected tangent input rejection");
	}
	Aster::MeshPrimitive Quad()
	{
		Aster::MeshPrimitive mesh;
		mesh.Vertices.resize(4);
		mesh.Indices = {0, 1, 2, 1, 3, 2};
		mesh.Material = 7;
		for (size_t index = 0; index < 4; ++index)
		{
			auto& vertex = mesh.Vertices[index];
			vertex.Position = {static_cast<float>(index % 2), static_cast<float>(index / 2), 0};
			vertex.Normal = {0, 0, 2};
			vertex.TexCoords[0] = glm::vec2(vertex.Position);
			vertex.TexCoords[1] = {vertex.Position.y, vertex.Position.x};
			vertex.Color = {0.2f, 0.3f, 0.4f, 0.5f};
		}
		return mesh;
	}
	void VerifyBasis(const Aster::MeshPrimitive& mesh)
	{
		Check(mesh.HasTangents);
		for (const auto& vertex : mesh.Vertices)
		{
			auto tangent = glm::vec3(vertex.Tangent);
			Check(std::abs(glm::length(tangent) - 1) < 1e-5f);
			Check(std::abs(glm::dot(glm::normalize(vertex.Normal), tangent)) < 1e-5f);
			Check(std::abs(vertex.Tangent.w) == 1);
		}
	}
}

int main()
{
	try
	{
		auto source = Quad();
		auto mesh = Aster::GenerateTangents(source);
		VerifyBasis(mesh);
		Check(mesh.Vertices.size() == 4 && mesh.Indices == source.Indices && mesh.Material == 7);
		for (const auto& vertex : mesh.Vertices)
		{
			Check(glm::length(vertex.Tangent - glm::vec4(1, 0, 0, 1)) < 1e-5f);
			Check(vertex.Color == source.Vertices[0].Color);
		}
		auto uv1 = Aster::GenerateTangents(source, 1);
		VerifyBasis(uv1);
		Check(glm::length(uv1.Vertices[0].Tangent - glm::vec4(0, 1, 0, -1)) < 1e-5f);
		// The second triangle folds onto the first UV triangle. Shared vertices
		// require two bases; overwriting the original index list loses one side.
		source.Vertices[3].TexCoords[0] = {0, 0};
		auto mirrored = Aster::GenerateTangents(source);
		VerifyBasis(mirrored);
		Check(mirrored.Vertices.size() == 6);
		Check(mirrored.Vertices[mirrored.Indices[0]].Tangent.w == 1);
		Check(mirrored.Vertices[mirrored.Indices[3]].Tangent.w == -1);
		Reject([&] { Aster::GenerateTangents(source, 0, 5); });
		Check(source.Vertices.size() == 4 && !source.HasTangents && source.Indices[3] == 1);
		for (auto& vertex : source.Vertices)
			vertex.TexCoords[0] = {0, 0};
		VerifyBasis(Aster::GenerateTangents(source));
		source.Vertices[0].Normal = {1, 0, 0};
		VerifyBasis(Aster::GenerateTangents(source));
		Reject([&] { Aster::GenerateTangents(source, 2); });
		source.Indices.back() = 99;
		Reject([&] { Aster::GenerateTangents(source); });
		source = Quad();
		source.Vertices[0].Normal = {};
		Reject([&] { Aster::GenerateTangents(source); });
		source = Quad();
		source.Vertices[0].TexCoords[0].x = std::numeric_limits<float>::infinity();
		Reject([&] { Aster::GenerateTangents(source); });
		source = Quad();
		for (auto& vertex : source.Vertices)
		{
			vertex.Position *= 1e30f;
			vertex.TexCoords[0] *= 1e30f;
		}
		auto large = Aster::GenerateTangents(source);
		VerifyBasis(large);
		Check(glm::length(large.Vertices[0].Tangent - mesh.Vertices[0].Tangent) < 1e-5f);
		std::cout << "Tangent generation checks passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
