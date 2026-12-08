#include "Aster/Editor/ScenePicking.h"
#include <algorithm>
#include <cmath>

namespace Aster
{
	std::optional<UUID> PickSceneMesh(std::span<const SceneMesh> meshes, const glm::mat4& viewProjection,
									  glm::vec2 coordinates)
	{
		if (meshes.size() > 100000)
			throw std::invalid_argument("Picking instance budget exceeded");
		for (int axis = 0; axis < 2; ++axis)
			if (!std::isfinite(coordinates[axis]) || coordinates[axis] < 0 || coordinates[axis] > 1)
				throw std::invalid_argument("Picking coordinates must be in [0,1]");
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(viewProjection[column][row]))
					throw std::invalid_argument("Picking camera must be finite");
		const glm::dmat4 camera(viewProjection);
		if (glm::determinant(camera) == 0)
			throw std::invalid_argument("Picking camera must be invertible");
		const auto inverse = glm::inverse(camera);
		auto unproject = [&](double depth)
		{
			const auto point = inverse * glm::dvec4(2.0 * coordinates.x - 1, 2.0 * coordinates.y - 1, depth, 1);
			if (point.w == 0)
				throw std::invalid_argument("Picking camera has an infinite clip boundary");
			const auto result = glm::dvec3(point) / point.w;
			for (int axis = 0; axis < 3; ++axis)
				if (!std::isfinite(result[axis]))
					throw std::invalid_argument("Picking ray must be finite");
			return result;
		};
		const auto origin = unproject(0), end = unproject(1);
		double closest = glm::length(end - origin);
		if (!std::isfinite(closest) || closest <= 0)
			throw std::invalid_argument("Picking camera has an invalid clip range");
		const auto direction = (end - origin) / closest;
		struct Candidate
		{
			const SceneMesh* Mesh;
			double Near;
		};
		std::vector<Candidate> candidates;
		for (const auto& mesh : meshes)
		{
			if (!mesh.Model || mesh.EntityID.IsNil() || mesh.MeshIndex >= mesh.Model->Meshes.size())
				throw std::invalid_argument("Invalid picking mesh reference");
			for (int column = 0; column < 4; ++column)
				for (int row = 0; row < 4; ++row)
					if (!std::isfinite(mesh.World[column][row]))
						throw std::invalid_argument("Picking transform must be finite");
			if (mesh.World[0][3] != 0 || mesh.World[1][3] != 0 || mesh.World[2][3] != 0 || mesh.World[3][3] != 1)
				throw std::invalid_argument("Picking transform must be affine");
			double near = 0, far = closest;
			for (int axis = 0; axis < 3; ++axis)
			{
				if (!std::isfinite(mesh.Minimum[axis]) || !std::isfinite(mesh.Maximum[axis]) ||
					mesh.Minimum[axis] > mesh.Maximum[axis])
					throw std::invalid_argument("Invalid picking bounds");
				if (direction[axis] == 0)
				{
					if (origin[axis] < mesh.Minimum[axis] || origin[axis] > mesh.Maximum[axis])
						far = -1;
					continue;
				}
				double first = (mesh.Minimum[axis] - origin[axis]) / direction[axis],
					   last = (mesh.Maximum[axis] - origin[axis]) / direction[axis];
				if (first > last)
					std::swap(first, last);
				near = std::max(near, first);
				far = std::min(far, last);
			}
			if (near <= far)
				candidates.push_back({&mesh, near});
		}
		std::stable_sort(candidates.begin(), candidates.end(),
						 [](const Candidate& first, const Candidate& second) { return first.Near < second.Near; });
		std::optional<UUID> selected;
		size_t triangles = 0;
		for (const auto& candidate : candidates)
		{
			if (candidate.Near > closest)
				break;
			const auto& mesh = *candidate.Mesh;
			const glm::dmat4 world(mesh.World);
			const double parity = glm::determinant(glm::dmat3(world)) < 0 ? -1 : 1;
			for (const auto& primitive : mesh.Model->Meshes[mesh.MeshIndex].Primitives)
			{
				if (primitive.Indices.size() % 3)
					throw std::invalid_argument("Picking requires triangle indices");
				bool doubleSided = false;
				if (primitive.Material)
				{
					if (*primitive.Material >= mesh.Model->Materials.size())
						throw std::invalid_argument("Invalid picking material");
					doubleSided = mesh.Model->Materials[*primitive.Material].DoubleSided;
				}
				auto vertex = [&](uint32_t index)
				{
					if (index >= primitive.Vertices.size())
						throw std::invalid_argument("Invalid picking vertex index");
					const auto point = glm::dvec3(world * glm::dvec4(primitive.Vertices[index].Position, 1));
					for (int axis = 0; axis < 3; ++axis)
						if (!std::isfinite(point[axis]))
							throw std::invalid_argument("Picking vertex must be finite");
					return point;
				};
				for (size_t index = 0; index < primitive.Indices.size(); index += 3)
				{
					if (++triangles > 3000000)
						throw std::invalid_argument("Picking triangle budget exceeded");
					const auto first = vertex(primitive.Indices[index]);
					const auto edge1 = vertex(primitive.Indices[index + 1]) - first,
							   edge2 = vertex(primitive.Indices[index + 2]) - first;
					const auto cross = glm::cross(direction, edge2);
					const double determinant = glm::dot(edge1, cross);
					const double epsilon = std::sqrt(glm::dot(edge1, edge1) * glm::dot(edge2, edge2)) * 1e-12;
					if ((doubleSided ? std::abs(determinant) : determinant * parity) <= epsilon)
						continue;
					const auto offset = origin - first;
					const double u = glm::dot(offset, cross) / determinant;
					if (u < 0 || u > 1)
						continue;
					const auto secondCross = glm::cross(offset, edge1);
					const double v = glm::dot(direction, secondCross) / determinant;
					if (v < 0 || u + v > 1)
						continue;
					const double distance = glm::dot(edge2, secondCross) / determinant;
					if (distance >= 0 && distance < closest)
					{
						closest = distance;
						selected = mesh.EntityID;
					}
				}
			}
		}
		return selected;
	}
}
