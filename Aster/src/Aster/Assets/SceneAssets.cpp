#include "Aster/Assets/SceneAssets.h"
#include "Aster/Assets/AssetPath.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include <fstream>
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
		return GetModelEntry(path).Model;
	}

	const SceneAssets::Entry& SceneAssets::GetModelEntry(std::string_view path)
	{
		const auto resolved = ResolveAssetPath(m_Root, path);
		if (auto found = m_Models.find(resolved); found != m_Models.end())
			return found->second;
		if (GetAssetCount() >= 16)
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
		const auto inserted = m_Models.emplace(resolved, std::move(entry)).first;
		m_PayloadBytes += bytes;
		return inserted->second;
	}

	std::shared_ptr<const EnvironmentMap> SceneAssets::GetEnvironment(std::string_view path)
	{
		const auto resolved = ResolveAssetPath(m_Root, path);
		if (auto found = m_Environments.find(resolved); found != m_Environments.end())
			return found->second;
		if (GetAssetCount() >= 16)
			throw std::invalid_argument("Scene asset cache entry budget exceeded");
		const auto size = std::filesystem::file_size(resolved);
		if (size > 64 * 1024 * 1024)
			throw std::invalid_argument("Environment file exceeds 64 MiB");
		std::vector<uint8_t> encoded(static_cast<size_t>(size));
		std::ifstream input(resolved, std::ios::binary);
		if (!input.read(reinterpret_cast<char*>(encoded.data()), static_cast<std::streamsize>(encoded.size())) ||
			input.peek() != std::char_traits<char>::eof())
			throw std::invalid_argument("Cannot read stable environment asset");
		auto map = std::make_shared<EnvironmentMap>(ImageDecoder::DecodeHDR(encoded));
		size_t bytes = map->GetPayloadBytes();
		if (bytes > 256 * 1024 * 1024 - m_PayloadBytes)
			throw std::invalid_argument("Scene asset cache payload budget exceeded");
		m_Environments.emplace(resolved, map);
		m_PayloadBytes += bytes;
		return map;
	}

	std::optional<SceneEnvironment> SceneAssets::PrepareEnvironment(const Scene& scene)
	{
		const EnvironmentComponent* reference = nullptr;
		for (auto entity : scene.GetEntities())
			if (scene.HasComponent<EnvironmentComponent>(entity))
			{
				if (reference)
					throw std::invalid_argument("Scene may contain only one environment");
				reference = &scene.GetComponent<EnvironmentComponent>(entity);
			}
		if (!reference)
			return std::nullopt;
		reference->Validate();
		return SceneEnvironment{GetEnvironment(reference->AssetPath), reference->Intensity, reference->RotationRadians};
	}

	std::vector<SceneMesh> SceneAssets::Prepare(const Scene& scene)
	{
		std::vector<SceneMesh> meshes;
		// Resolve each distinct authored path once per preparation, including cache hits.
		// Entries are stable in m_Models; this lookup never survives the call, so the
		// next update still validates changed/deleted paths and symlink confinement.
		std::map<std::string, const Entry*, std::less<>> preparedModels;
		size_t drawBudget = 0;
		for (auto entity : scene.GetEntities())
		{
			if (!scene.HasComponent<MeshRendererComponent>(entity))
				continue;
			if (meshes.size() >= 100000)
				throw std::invalid_argument("Scene mesh instance budget exceeded");
			const auto& reference = scene.GetComponent<MeshRendererComponent>(entity);
			reference.Validate();
			auto prepared = preparedModels.find(reference.AssetPath);
			if (prepared == preparedModels.end())
			{
				const auto& entry = GetModelEntry(reference.AssetPath);
				prepared = preparedModels.emplace(reference.AssetPath, &entry).first;
			}
			const auto& entry = *prepared->second;
			auto model = entry.Model;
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
			const auto& bounds = entry.Bounds[reference.MeshIndex];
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
