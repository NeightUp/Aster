#include "Aster/Assets/TangentGenerator.h"

#include <mikktspace.h>

#include <algorithm>
#include <array>
#include <bit>
#include <map>

namespace Aster
{

	namespace
	{
		struct InputVertex
		{
			glm::vec3 Position, Normal;
			glm::vec2 UV;
		};
		struct Context
		{
			const MeshPrimitive& Source;
			std::vector<InputVertex> Vertices;
			std::vector<glm::vec4> Tangents;
		};
		Context& Data(const SMikkTSpaceContext* context)
		{
			return *static_cast<Context*>(context->m_pUserData);
		}
		size_t Corner(int face, int vertex)
		{
			return static_cast<size_t>(face) * 3 + static_cast<size_t>(vertex);
		}
		const InputVertex& Vertex(const SMikkTSpaceContext* context, int face, int vertex)
		{
			auto& data = Data(context);
			return data.Vertices[data.Source.Indices[Corner(face, vertex)]];
		}
	}

	MeshPrimitive GenerateTangents(const MeshPrimitive& source, int texCoord, size_t maxVertices)
	{
		if (texCoord < 0 || texCoord > 1 || source.Vertices.empty() || source.Vertices.size() > 1000000 ||
			source.Indices.empty() || source.Indices.size() % 3 || source.Indices.size() > 3000000 ||
			maxVertices == 0 || maxVertices > 1000000)
			throw std::invalid_argument("Invalid tangent generation input or budget");
		Context data{source, {}, {}};
		data.Vertices.reserve(source.Vertices.size());
		data.Tangents.resize(source.Indices.size());
		double positionScale = 0, uvScale = 0;
		for (const auto& vertex : source.Vertices)
		{
			for (int channel = 0; channel < 3; ++channel)
			{
				if (!std::isfinite(vertex.Position[channel]) || !std::isfinite(vertex.Normal[channel]))
					throw std::invalid_argument("Tangent positions and normals must be finite");
				positionScale = std::max(positionScale, std::abs(static_cast<double>(vertex.Position[channel])));
			}
			for (int channel = 0; channel < 2; ++channel)
			{
				float uv = vertex.TexCoords[static_cast<size_t>(texCoord)][channel];
				if (!std::isfinite(uv))
					throw std::invalid_argument("Tangent UVs must be finite");
				uvScale = std::max(uvScale, std::abs(static_cast<double>(uv)));
			}
			auto normal = glm::dvec3(vertex.Normal);
			double length = glm::length(normal);
			if (length == 0)
				throw std::invalid_argument("Tangent normals must be nonzero");
			data.Vertices.push_back({{}, glm::vec3(normal / length), {}});
		}
		// Uniform positive scaling preserves tangent directions and handedness,
		// while bounding upstream float products for arbitrary finite glTF inputs.
		positionScale = positionScale == 0 ? 1 : positionScale;
		uvScale = uvScale == 0 ? 1 : uvScale;
		for (size_t index = 0; index < source.Vertices.size(); ++index)
		{
			data.Vertices[index].Position = glm::vec3(glm::dvec3(source.Vertices[index].Position) / positionScale);
			data.Vertices[index].UV =
				glm::vec2(glm::dvec2(source.Vertices[index].TexCoords[static_cast<size_t>(texCoord)]) / uvScale);
		}
		for (auto index : source.Indices)
			if (index >= source.Vertices.size())
				throw std::invalid_argument("Tangent index is out of range");
		SMikkTSpaceInterface interface{};
		interface.m_getNumFaces = [](const SMikkTSpaceContext* context)
		{ return static_cast<int>(Data(context).Source.Indices.size() / 3); };
		interface.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };
		interface.m_getPosition = [](const SMikkTSpaceContext* context, float* output, int face, int vertex)
		{
			auto value = Vertex(context, face, vertex).Position;
			for (int channel = 0; channel < 3; ++channel)
				output[channel] = value[channel];
		};
		interface.m_getNormal = [](const SMikkTSpaceContext* context, float* output, int face, int vertex)
		{
			auto value = Vertex(context, face, vertex).Normal;
			for (int channel = 0; channel < 3; ++channel)
				output[channel] = value[channel];
		};
		interface.m_getTexCoord = [](const SMikkTSpaceContext* context, float* output, int face, int vertex)
		{
			auto value = Vertex(context, face, vertex).UV;
			output[0] = value.x;
			output[1] = value.y;
		};
		interface.m_setTSpaceBasic =
			[](const SMikkTSpaceContext* context, const float* tangent, float sign, int face, int vertex)
		{ Data(context).Tangents[Corner(face, vertex)] = {tangent[0], tangent[1], tangent[2], sign}; };
		SMikkTSpaceContext context{&interface, &data};
		if (!genTangSpaceDefault(&context))
			throw std::runtime_error("MikkTSpace tangent generation failed");

		MeshPrimitive result;
		result.Material = source.Material;
		result.HasTangents = true;
		result.Indices.reserve(source.Indices.size());
		std::map<std::array<uint32_t, 5>, uint32_t> unique;
		for (size_t corner = 0; corner < source.Indices.size(); ++corner)
		{
			auto index = source.Indices[corner];
			auto tangent = data.Tangents[corner];
			for (int channel = 0; channel < 4; ++channel)
				if (!std::isfinite(tangent[channel]))
					throw std::invalid_argument("Generated tangent is not finite");
			auto normal = glm::dvec3(data.Vertices[index].Normal);
			auto direction = glm::dvec3(tangent);
			direction -= normal * glm::dot(normal, direction);
			if (glm::length(direction) < 1e-8)
			{
				auto axis = std::abs(normal.x) < 0.9 ? glm::dvec3(1, 0, 0) : glm::dvec3(0, 1, 0);
				direction = glm::cross(normal, axis);
			}
			tangent = glm::vec4(glm::normalize(direction), tangent.w < 0 ? -1.0 : 1.0);
			std::array<uint32_t, 5> key{index};
			for (int channel = 0; channel < 4; ++channel)
				key[static_cast<size_t>(channel) + 1] =
					std::bit_cast<uint32_t>(tangent[channel] == 0 ? 0.0f : tangent[channel]);
			auto found = unique.find(key);
			if (found == unique.end())
			{
				if (result.Vertices.size() >= maxVertices)
					throw std::invalid_argument("Generated tangent vertex limit exceeded");
				auto outputIndex = static_cast<uint32_t>(result.Vertices.size());
				auto vertex = source.Vertices[index];
				vertex.Tangent = tangent;
				result.Vertices.push_back(vertex);
				found = unique.emplace(key, outputIndex).first;
			}
			result.Indices.push_back(found->second);
		}
		return result;
	}

}
