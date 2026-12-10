#include "Aster/Editor/ExportPlan.h"
#include "Aster/Assets/AssetPath.h"
#include "Aster/Assets/SceneAssets.h"
#include "Aster/Audio/AudioClip.h"
#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Core/JsonDocument.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <fstream>
#include <map>
#include <set>

namespace Aster
{
	namespace
	{
		std::string ReadScene(const std::filesystem::path& path)
		{
			const auto size = std::filesystem::file_size(path);
			if (size > SceneSerializer::MaxDocumentBytes)
				throw std::invalid_argument("Export scene exceeds document size limit");
			std::ifstream input(path, std::ios::binary);
			std::string result(static_cast<size_t>(size), '\0');
			if (!input || !input.read(result.data(), static_cast<std::streamsize>(size)) ||
				input.peek() != std::char_traits<char>::eof())
				throw std::runtime_error("Export scene changed or could not be read");
			return result;
		}
	}
	ExportPlan BuildExportPlanFromFile(const ProjectDocument& project, const std::filesystem::path& recipe)
	{
		if (!project.IsOpen() || recipe.empty() ||
			recipe.native().find('\0') != std::filesystem::path::string_type::npos)
			throw std::invalid_argument("Export preview requires an open project and recipe path");
		const auto path = recipe.is_absolute() ? recipe : project.GetRoot() / recipe;
		const auto size = std::filesystem::file_size(path);
		if (size > 1024 * 1024)
			throw std::invalid_argument("Export recipe exceeds 1 MiB");
		std::ifstream input(path, std::ios::binary);
		std::string text(static_cast<size_t>(size), '\0');
		if (!input || !input.read(text.data(), static_cast<std::streamsize>(size)) ||
			input.peek() != std::char_traits<char>::eof())
			throw std::runtime_error("Export recipe changed or could not be read");
		return BuildExportPlan(project, text);
	}
	ExportPlan BuildExportPlan(const ProjectDocument& project, std::string_view recipe)
	{
		if (!project.IsOpen() || project.IsModified() || project.GetDocument().IsTransactionActive())
			throw std::logic_error("Export requires a saved open project without an active gesture");
		const auto packet = Detail::ParseJsonDocument(recipe, 1024 * 1024);
		if (!packet.is_object() || packet.size() != 4 || packet.value("format", "") != "aster.export" ||
			!packet.contains("version") || !packet["version"].is_number_integer() || packet["version"] != 1 ||
			!packet.contains("assets") || !packet["assets"].is_array() || packet["assets"].size() > 8192 ||
			!packet.contains("scenes") || !packet["scenes"].is_array() || packet["scenes"].size() > 63)
			throw std::invalid_argument("Expected a version-1 aster.export recipe with assets and scenes arrays");
		ExportPlan plan;
		plan.Name = project.GetName();
		plan.StartScene = project.GetScenePath();
		std::set<std::string> files, scenes;
		std::map<std::string, std::string> portableNames;
		auto add = [&](const std::string& path)
		{
			ValidateAssetPath(path);
			std::string folded = path;
			for (char& character : folded)
				if (character >= 'A' && character <= 'Z')
					character = static_cast<char>(character - 'A' + 'a');
			if (auto found = portableNames.find(folded); found != portableNames.end() && found->second != path)
				throw std::invalid_argument("Export file paths collide ignoring ASCII case");
			portableNames.emplace(folded, path);
			if (!files.insert(path).second)
				return;
			if (files.size() > 8192)
				throw std::invalid_argument("Export exceeds 8192 files");
			const auto size = std::filesystem::file_size(ResolveAssetPath(project.GetRoot(), path));
			if (size > 256ULL * 1024 * 1024 || size > 512ULL * 1024 * 1024 - plan.PayloadBytes)
				throw std::invalid_argument("Export exceeds file/payload size limit");
			plan.PayloadBytes += size;
		};
		add(plan.StartScene);
		scenes.insert(plan.StartScene);
		for (const auto& value : packet["scenes"])
		{
			if (!value.is_string())
				throw std::invalid_argument("Export scene paths must be strings");
			const auto path = value.get<std::string>();
			add(path);
			scenes.insert(path);
		}
		for (const auto& value : packet["assets"])
		{
			if (!value.is_string())
				throw std::invalid_argument("Export asset paths must be strings");
			add(value.get<std::string>());
		}
		for (const auto& path : scenes)
		{
			SceneDocument document;
			document.Load(ReadScene(ResolveAssetPath(project.GetRoot(), path)));
			if (path == plan.StartScene && document.Save() != project.GetDocument().Save())
				throw std::runtime_error("Start scene changed externally before export");
			const auto& scene = document.GetScene();
			SceneAssets assets(project.GetRoot());
			(void)assets.Prepare(scene);
			(void)assets.PrepareEnvironment(scene);
			for (auto entity : scene.GetEntities())
			{
				if (scene.HasComponent<ScriptComponent>(entity))
					(void)LoadScriptSource(project.GetRoot(), scene.GetComponent<ScriptComponent>(entity).Asset);
				if (scene.HasComponent<AudioSourceComponent>(entity))
					(void)LoadAudioClip(project.GetRoot(), scene.GetComponent<AudioSourceComponent>(entity).Asset);
			}
			const auto serialized = Detail::ParseJsonDocument(document.Save(), SceneSerializer::MaxDocumentBytes);
			for (const auto& entity : serialized["entities"])
				for (const char* component : {"MeshRenderer", "Environment", "Script", "AudioSource"})
					if (entity["components"].contains(component) &&
						!files.contains(entity["components"][component]["asset"].get<std::string>()))
						throw std::invalid_argument("Scene asset is absent from the export recipe");
		}
		plan.Files.assign(files.begin(), files.end());
		plan.Scenes.assign(scenes.begin(), scenes.end());
		return plan;
	}
}
