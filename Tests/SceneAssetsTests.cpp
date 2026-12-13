#include "Aster/Assets/SceneAssets.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include <fstream>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Scene assets check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected scene asset rejection");
	}
}

int main(int argc, char** argv)
{
	try
	{
		if (argc != 3)
			throw std::invalid_argument("Expected fixture and scratch directories");
		const std::filesystem::path fixtures = argv[1];
		const auto root = std::filesystem::absolute(argv[2]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		std::filesystem::copy_file(fixtures / "Triangle.glb", root / "Model.glb");
		Aster::Scene scene;
		Aster::SceneAssets assets(root);
		Check(assets.Prepare(scene).empty() && assets.GetAssetCount() == 0);
		auto entity = scene.CreateEntity("Instance");
		scene.AddComponent<Aster::MeshRendererComponent>(entity, "Model.glb", 0);
		auto& transform = scene.AddComponent<Aster::TransformComponent>(entity);
		transform.Position = {2, 3, 4};
		transform.Scale = {-2, 1, 1};
		auto meshes = assets.Prepare(scene);
		Check(meshes.size() == 1 && assets.GetAssetCount() == 1 && assets.GetPayloadBytes() > 0);
		Check(meshes[0].EntityID == scene.GetUUID(entity));
		Check(meshes[0].Minimum == glm::vec3(0, 3, 4) && meshes[0].Maximum == glm::vec3(2, 4, 4));
		Check(meshes[0].World == transform.GetMatrix());
		Check(meshes[0].Model == assets.GetModel("Model.glb"));
		auto other = scene.CreateEntity("Shared");
		scene.AddComponent<Aster::MeshRendererComponent>(other, "Model.glb", 0);
		meshes = assets.Prepare(scene);
		Check(meshes.size() == 2 && meshes[0].Model == meshes[1].Model && assets.GetAssetCount() == 1);
		Check(meshes[1].Minimum == glm::vec3(0) && meshes[1].Maximum == glm::vec3(1, 1, 0));
		const auto id = meshes[0].EntityID;
		scene.DestroyEntity(entity);
		Check(meshes[0].EntityID == id && meshes[0].Model->Meshes.size() == 1);
		Check(assets.Prepare(scene).size() == 1);
		auto& reference = scene.GetComponent<Aster::MeshRendererComponent>(other);
		reference.MeshIndex = 1;
		Reject([&] { assets.Prepare(scene); });
		reference.MeshIndex = 0;
		reference.AssetPath = "../Model.glb";
		Reject([&] { assets.Prepare(scene); });
		reference.AssetPath = "Missing.glb";
		Reject([&] { assets.Prepare(scene); });
		Check(assets.GetAssetCount() == 1);
		reference.AssetPath = "Model.glb";
		Check(assets.Prepare(scene).size() == 1);
		{
			Aster::Scene sharedScene;
			Aster::SceneAssets sharedAssets(root);
			std::filesystem::copy_file(fixtures / "Triangle.glb", root / "Second.glb");
			for (int index = 0; index < 64; ++index)
			{
				auto instance = sharedScene.CreateEntity();
				sharedScene.AddComponent<Aster::MeshRendererComponent>(instance, index % 2 ? "Model.glb" : "Second.glb",
																	   0);
				sharedScene.AddComponent<Aster::TransformComponent>(instance).Position.x = static_cast<float>(index);
			}
			const auto shared = sharedAssets.Prepare(sharedScene);
			Check(shared.size() == 64 && sharedAssets.GetAssetCount() == 2);
			for (size_t index = 0; index < shared.size(); ++index)
			{
				Check(shared[index].Minimum.x == static_cast<float>(index));
				Check(shared[index].Maximum.x == static_cast<float>(index) + 1);
				Check(shared[index].Model == shared[index % 2].Model);
			}
			const auto last = sharedScene.GetEntities().back();
			auto& lastReference = sharedScene.GetComponent<Aster::MeshRendererComponent>(last);
			lastReference.MeshIndex = 1;
			Reject([&] { sharedAssets.Prepare(sharedScene); }); // Validate every instance, including shared assets.
			lastReference.MeshIndex = 0;
			std::filesystem::rename(root / "Model.glb", root / "Moved.glb");
			Reject([&] { sharedAssets.Prepare(sharedScene); }); // Resolution is refreshed between calls.
			Reject([&] { sharedAssets.GetModel("Model.glb"); });
			std::filesystem::rename(root / "Moved.glb", root / "Model.glb");
			Check(sharedAssets.Prepare(sharedScene).back().Model == shared.back().Model);
			sharedScene.GetComponent<Aster::TransformComponent>(last).Position.x = 100;
			Check(sharedAssets.Prepare(sharedScene).back().Minimum.x == 100);
#ifndef _WIN32
			std::filesystem::create_symlink(root / "Model.glb", root / "Linked.glb");
			lastReference.AssetPath = "Linked.glb";
			Check(sharedAssets.Prepare(sharedScene).back().Model == shared.back().Model);
			std::filesystem::remove(root / "Linked.glb");
			std::filesystem::create_symlink(std::filesystem::absolute(fixtures / "Triangle.glb"), root / "Linked.glb");
			Reject([&] { sharedAssets.Prepare(sharedScene); }); // A cached alias cannot escape on a later call.
			std::filesystem::remove(root / "Linked.glb");
			lastReference.AssetPath = "Model.glb";
			Check(sharedAssets.Prepare(sharedScene).back().Model == shared.back().Model);
#endif
		}
		for (size_t index = 1; index < 16; ++index)
		{
			const auto path = "Model" + std::to_string(index) + ".glb";
			std::filesystem::copy_file(fixtures / "Triangle.glb", root / path);
			assets.GetModel(path);
		}
		std::filesystem::copy_file(fixtures / "Triangle.glb", root / "Overflow.glb");
		Reject([&] { assets.GetModel("Overflow.glb"); });
		Check(assets.GetAssetCount() == 16 && assets.GetModel("Model.glb") == meshes[0].Model);
		const std::string hdrHeader = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 1\n";
		{
			std::ofstream output(root / "Studio.hdr", std::ios::binary);
			output << hdrHeader;
			const char rgbe[4]{static_cast<char>(128), 64, 32, static_cast<char>(131)};
			output.write(rgbe, 4);
		}
		Aster::SceneAssets lighting(root);
		Check(!lighting.PrepareEnvironment(scene));
		auto& environment = scene.AddComponent<Aster::EnvironmentComponent>(other, "Studio.hdr", 2.0f, 0.5f);
		auto prepared = lighting.PrepareEnvironment(scene);
		Check(prepared && prepared->Map == lighting.GetEnvironment("Studio.hdr"));
		Check(prepared->Intensity == 2 && prepared->RotationRadians == 0.5f && lighting.GetAssetCount() == 1);
		Check(glm::length(prepared->Map->SampleDiffuse({1, 0, 0}) - glm::vec3(4, 2, 1)) < 0.05f);
		Check(lighting.GetPayloadBytes() >= 16);
		Reject([&] { assets.GetEnvironment("Studio.hdr"); });
		environment.AssetPath = "../Studio.hdr";
		Reject([&] { lighting.PrepareEnvironment(scene); });
		environment.AssetPath = "Missing.hdr";
		Reject([&] { lighting.PrepareEnvironment(scene); });
		environment.AssetPath = "Model.glb";
		Reject([&] { lighting.PrepareEnvironment(scene); });
		Check(lighting.GetAssetCount() == 1);
		environment.AssetPath = "Studio.hdr";
		auto duplicate = scene.CreateEntity();
		scene.AddComponent<Aster::EnvironmentComponent>(duplicate, "Studio.hdr", 1.0f, 0.0f);
		Reject([&] { lighting.PrepareEnvironment(scene); });
		scene.DestroyEntity(duplicate);
		Check(lighting.PrepareEnvironment(scene)->Map == prepared->Map);
		scene.RemoveComponent<Aster::EnvironmentComponent>(other);
		Check(!lighting.PrepareEnvironment(scene));
		std::cout << "Scene assets checks passed; scratch: " << root << '\n';
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
