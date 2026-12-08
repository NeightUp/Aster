#include "Aster/Editor/ScenePicking.h"
#include "Aster/Scene/CameraComponent.h"
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <limits>
#include <source_location>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Picking check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected invalid picking input rejection");
	}
	Aster::SceneMesh Triangle(float z = 0, glm::vec3 scale = glm::vec3(1), bool reversed = false,
							  bool doubleSided = false)
	{
		auto model = std::make_shared<Aster::ModelAsset>();
		auto& primitive = model->Meshes.emplace_back().Primitives.emplace_back();
		primitive.Vertices.resize(3);
		primitive.Vertices[0].Position = {-1, -1, 0};
		primitive.Vertices[1].Position = {1, -1, 0};
		primitive.Vertices[2].Position = {0, 1, 0};
		primitive.Indices = reversed ? std::vector<uint32_t>{0, 2, 1} : std::vector<uint32_t>{0, 1, 2};
		primitive.Material = 0;
		model->Materials.emplace_back().DoubleSided = doubleSided;
		Aster::SceneMesh result;
		result.EntityID = Aster::UUID::Generate();
		result.Model = model;
		result.World = glm::translate(glm::mat4(1), glm::vec3(0, 0, z)) * glm::scale(glm::mat4(1), scale);
		result.Minimum = {std::min(-scale.x, scale.x), std::min(-scale.y, scale.y), z};
		result.Maximum = {std::max(-scale.x, scale.x), std::max(-scale.y, scale.y), z};
		return result;
	}
}

int main()
{
	try
	{
		Aster::CameraComponent camera;
		camera.FarClip = 10;
		const auto viewProjection =
			camera.GetProjection(1) * glm::lookAtRH(glm::vec3(0, 0, 5), glm::vec3(0), glm::vec3(0, 1, 0));
		std::vector<Aster::SceneMesh> meshes{Triangle()};
		auto pick = [&](glm::vec2 coordinates = {0.5f, 0.5f})
		{ return Aster::PickSceneMesh(meshes, viewProjection, coordinates); };
		Check(pick() == meshes[0].EntityID);
		Check(!pick({0, 0}) && !pick({0.65f, 0.35f}));
		Check(!pick({0.6f, 0.4f}) && pick({0.6f, 0.6f}) == meshes[0].EntityID);
		meshes.push_back(Triangle(1));
		Check(pick() == meshes[1].EntityID);
		std::reverse(meshes.begin(), meshes.end());
		Check(pick() == meshes[0].EntityID);
		meshes = {Triangle(6), Triangle(4.95f), Triangle(-5.5f)};
		Check(!pick());
		meshes = {Triangle(0, {-1, 1, 1})};
		Check(pick() == meshes[0].EntityID);
		meshes = {Triangle(0, {2, 0.5f, 0})};
		Check(pick() == meshes[0].EntityID);
		meshes = {Triangle(0, {0, 1, 1})};
		Check(!pick());
		meshes = {Triangle(0, {1, 1, 1}, true)};
		Check(!pick());
		meshes = {Triangle(0, {1, 1, 1}, true, true)};
		Check(pick() == meshes[0].EntityID);
		meshes = {Triangle(), Triangle()};
		Check(pick() == meshes[0].EntityID);
		meshes.clear();
		Check(!pick());
		Reject([&] { pick({-0.01f, 0.5f}); });
		Reject([&] { pick({std::numeric_limits<float>::quiet_NaN(), 0.5f}); });
		Reject([&] { Aster::PickSceneMesh(meshes, glm::mat4(0), {0.5f, 0.5f}); });
		meshes = {Triangle()};
		meshes[0].World[0][3] = 1;
		Reject([&] { pick(); });
		meshes = {Triangle()};
		meshes[0].Minimum.x = 2;
		Reject([&] { pick(); });
		meshes = {Triangle()};
		meshes[0].MeshIndex = 1;
		Reject([&] { pick(); });
		meshes = {Triangle()};
		meshes[0].Model.reset();
		Reject([&] { pick(); });
		meshes = {Triangle()};
		meshes[0].EntityID = {};
		Reject([&] { pick(); });
		auto invalidModel = std::make_shared<Aster::ModelAsset>(*Triangle().Model);
		invalidModel->Meshes[0].Primitives[0].Indices[0] = 99;
		meshes = {Triangle()};
		meshes[0].Model = invalidModel;
		Reject([&] { pick(); });
		std::cout
			<< "Picking geometry, nearest depth, orientation, clipping, mirrored transforms and validation passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
