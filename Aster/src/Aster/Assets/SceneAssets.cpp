#include "Aster/Assets/SceneAssets.h"
#include "Aster/Assets/AssetPath.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include <limits>

namespace Aster
{
	SceneAssets::SceneAssets(const std::filesystem::path& root) : m_Root(std::filesystem::canonical(root))
	{
		if (!std::filesystem::is_directory(m_Root))
			throw std::invalid_argument("Scene asset root must be a directory");
	}

	std::shared_ptr<const ModelAsset> SceneAssets::GetModel(std::string_view path)
	{
		const auto resolved = ResolveAssetPath(m_Root, path);
		if (auto found = m_Models.find(resolved); found != m_Models.end())
			return found->second.Model;
		if (m_Models.size() >= 16)
			throw std::invalid_argument("Scene asset cache entry budget exceeded");
		auto model = std::make_shared<ModelAsset>(GltfImporter::Import(resolved));
		size_t bytes = 0;
		auto addBytes = [&](size_t count)
		{
			if (count > 256 * 1024 * 1024 - m_PayloadBytes - bytes)
				throw std::invalid_argument("Scene asset cache payload budget exceeded");
			bytes += count;
		};
		auto addVector = [&]<typename T>(const std::vector<T>& values) { addBytes(values.capacity() * sizeof(T)); };
		addVector(model->Meshes);
		addVector(model->Images);
		addVector(model->Textures);
		addVector(model->Materials);
		addVector(model->Nodes);
		addVector(model->SceneRoots);
		Entry entry;
		entry.Model = model;
		for (const auto& mesh : model->Meshes)
		{
			addBytes(mesh.Name.capacity());
			addVector(mesh.Primitives);
			glm::vec3 minimum(std::numeric_limits<float>::max()), maximum(std::numeric_limits<float>::lowest());
			bool hasVertices = false;
			for (const auto& primitive : mesh.Primitives)
			{
				addVector(primitive.Vertices);
				addVector(primitive.Indices);
				for (const auto& vertex : primitive.Vertices)
				{
					minimum = glm::min(minimum, vertex.Position);
					maximum = glm::max(maximum, vertex.Position);
					hasVertices = true;
				}
			}
			if (!hasVertices)
				minimum = maximum = glm::vec3(0);
			entry.Bounds.emplace_back(minimum, maximum);
		}
		for (const auto& image : model->Images)
		{
			addBytes(image.Name.capacity());
			addBytes(image.MimeType.capacity());
			addVector(image.EncodedData);
			addVector(image.Pixels.RGBA);
		}
		for (const auto& material : model->Materials)
			addBytes(material.Name.capacity());
		for (const auto& node : model->Nodes)
			addBytes(node.Name.capacity());
		addVector(entry.Bounds);
		m_Models.emplace(resolved, std::move(entry));
		m_PayloadBytes += bytes;
		return model;
	}

	std::vector<SceneMesh> SceneAssets::Prepare(const Scene& scene)
	{
		std::vector<SceneMesh> meshes;
		size_t drawBudget = 0;
		for (auto entity : scene.GetEntities())
		{
			if (!scene.HasComponent<MeshRendererComponent>(entity))
				continue;
			if (meshes.size() >= 100000)
				throw std::invalid_argument("Scene mesh instance budget exceeded");
			const auto& reference = scene.GetComponent<MeshRendererComponent>(entity);
			reference.Validate();
			auto model = GetModel(reference.AssetPath);
			if (reference.MeshIndex >= model->Meshes.size() || model->Meshes[reference.MeshIndex].Primitives.empty())
				throw std::invalid_argument("Scene references an empty or unknown mesh");
			const auto primitiveCount = model->Meshes[reference.MeshIndex].Primitives.size();
			if (primitiveCount > 100000 - drawBudget)
				throw std::invalid_argument("Scene primitive draw budget exceeded");
			drawBudget += primitiveCount;
			SceneMesh draw;
			draw.EntityID = scene.GetUUID(entity);
			draw.Model = std::move(model);
			draw.MeshIndex = reference.MeshIndex;
			if (scene.HasComponent<TransformComponent>(entity))
				draw.World = scene.GetComponent<TransformComponent>(entity).GetMatrix();
			const auto& bounds = m_Models.at(ResolveAssetPath(m_Root, reference.AssetPath)).Bounds[reference.MeshIndex];
			draw.Minimum = glm::vec3(std::numeric_limits<float>::max());
			draw.Maximum = glm::vec3(std::numeric_limits<float>::lowest());
			for (int corner = 0; corner < 8; ++corner)
			{
				const auto point = glm::vec3(draw.World * glm::vec4(corner & 1 ? bounds.second.x : bounds.first.x,
																	corner & 2 ? bounds.second.y : bounds.first.y,
																	corner & 4 ? bounds.second.z : bounds.first.z, 1));
				for (int channel = 0; channel < 3; ++channel)
					if (!std::isfinite(point[channel]))
						throw std::invalid_argument("Scene mesh bounds must be finite");
				draw.Minimum = glm::min(draw.Minimum, point);
				draw.Maximum = glm::max(draw.Maximum, point);
			}
			meshes.push_back(std::move(draw));
		}
		return meshes;
	}
}
