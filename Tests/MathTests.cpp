#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/Scene.h"
#include "Aster/Scene/SceneCamera.h"
#include "Aster/Scene/TransformComponent.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{

	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Math check failed at line " + std::to_string(location.line()));
	}

	bool Near(float first, float second)
	{
		return std::abs(first - second) < 1e-4f;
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
		throw std::runtime_error("Expected invalid math input to be rejected");
	}

	void MatrixNear(const glm::mat4& actual, const glm::mat4& expected)
	{
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				Check(Near(actual[column][row], expected[column][row]));
	}

	void CameraSelection()
	{
		Aster::Scene scene;
		Check(!Aster::GetSceneCamera(scene));
		auto first = scene.CreateEntity("First camera");
		auto second = scene.CreateEntity("Second camera");
		scene.AddComponent<Aster::CameraComponent>(second).NearClip = 0.25f;
		Check(Aster::GetSceneCamera(scene)->Owner == second);
		scene.AddComponent<Aster::CameraComponent>(first).NearClip = 0.5f;
		scene.AddComponent<Aster::TransformComponent>(first).Position = {3, 4, 5};
		auto snapshot = *Aster::GetSceneCamera(scene);
		Check(snapshot.Owner == first && Near(snapshot.Camera.NearClip, 0.5f));
		Check(snapshot.Transform.Position == glm::vec3(3, 4, 5));
		scene.RemoveComponent<Aster::TransformComponent>(first);
		Check(Aster::GetSceneCamera(scene)->Transform.Position == glm::vec3(0));
		scene.RemoveComponent<Aster::CameraComponent>(first);
		auto fallback = *Aster::GetSceneCamera(scene);
		Check(fallback.Owner == second && Near(fallback.Camera.NearClip, 0.25f));
		MatrixNear(fallback.Transform.GetMatrix(), glm::mat4(1));
		scene.DestroyEntity(second);
		Check(!Aster::GetSceneCamera(scene));
		scene.AddComponent<Aster::CameraComponent>(first);
		Check(Aster::GetSceneCamera(scene)->Owner == first);
		scene.DestroyEntity(first);
		Check(!Aster::GetSceneCamera(scene));
		// Previously returned values survive component removal and owner destruction.
		Check(Near(snapshot.Camera.NearClip, 0.5f));
		Check(snapshot.Transform.Position == glm::vec3(3, 4, 5));
		Aster::Scene other;
		Check(!Aster::GetSceneCamera(other) && !other.IsAlive(snapshot.Owner));
	}

}

int main()
{
	try
	{
		CameraSelection();
		Aster::TransformComponent transform;
		MatrixNear(transform.GetMatrix(), glm::mat4(1.0f));
		MatrixNear(transform.GetViewMatrix(), glm::mat4(1.0f));
		transform.Position = {3.0f, 4.0f, 5.0f};
		transform.Rotation = glm::angleAxis(glm::radians(90.0f), glm::vec3(0, 1, 0));
		transform.Scale = {2.0f, 3.0f, 4.0f};
		auto transformed = transform.GetMatrix() * glm::vec4(1, 0, 0, 1);
		Check(Near(transformed.x, 3) && Near(transformed.y, 4) && Near(transformed.z, 3));
		MatrixNear(transform.GetViewMatrix() * transform.GetMatrix(), glm::mat4(1.0f));
		auto normalizedMatrix = transform.GetMatrix();
		transform.Rotation *= 7.0f;
		MatrixNear(transform.GetMatrix(), normalizedMatrix);
		transform.Scale.x = 0;
		transform.GetMatrix(); // Singular object transforms are valid; camera inverses are not.
		Reject([&] { transform.GetViewMatrix(); });
		transform = {};
		transform.Rotation = glm::quat(0, 0, 0, 0);
		Reject([&] { transform.GetMatrix(); });
		transform = {};
		transform.Position.x = std::numeric_limits<float>::quiet_NaN();
		Reject([&] { transform.GetMatrix(); });
		transform = {};
		transform.Scale.y = std::numeric_limits<float>::infinity();
		Reject([&] { transform.GetMatrix(); });
		transform = {};
		transform.Rotation.w = std::numeric_limits<float>::infinity();
		Reject([&] { transform.GetMatrix(); });

		Aster::CameraComponent camera;
		auto projection = camera.GetProjection(16.0f / 9.0f);
		auto nearPoint = projection * glm::vec4(0, 0, -camera.NearClip, 1);
		auto farPoint = projection * glm::vec4(0, 0, -camera.FarClip, 1);
		Check(Near(nearPoint.z / nearPoint.w, 0));
		Check(Near(farPoint.z / farPoint.w, 1));
		Check(projection[1][1] < 0);
		Check(Near(projection[0][0] * (16.0f / 9.0f), -projection[1][1]));
		for (float aspect :
			 {0.0f, -1.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
			Reject([&] { camera.GetProjection(aspect); });
		for (float fov : {0.0f, -1.0f, glm::radians(180.0f), std::numeric_limits<float>::quiet_NaN()})
		{
			camera.VerticalFovRadians = fov;
			Reject([&] { camera.GetProjection(1); });
		}
		camera = {};
		camera.NearClip = 0;
		Reject([&] { camera.GetProjection(1); });
		camera = {};
		camera.FarClip = camera.NearClip;
		Reject([&] { camera.GetProjection(1); });
		camera.FarClip = std::numeric_limits<float>::infinity();
		Reject([&] { camera.GetProjection(1); });
		std::cout << "Transform composition, inverse, camera clip-space, and invalid input checks passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
