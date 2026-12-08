#include "Aster/Scene/Scene.h"

#include <iostream>
#include <stdexcept>

int main()
{
	try
	{
		Aster::Scene scene;
		scene.CreateEntity("Validation/Camera");
		scene.CreateEntity("Validation/Mesh");
		auto temporary = scene.CreateEntity("Validation/Temporary");
		if (!scene.DestroyEntity(temporary) || scene.IsAlive(temporary))
			throw std::runtime_error("Entity destruction failed");

		const auto& readOnly = scene;
		for (auto entity : readOnly.GetEntities())
			std::cout << readOnly.GetComponent<Aster::TagComponent>(entity).Tag << '\n';
		if (readOnly.GetEntityCount() != 2)
			throw std::runtime_error("Unexpected validation scene entity count");
		std::cout << "Aster scene core validation passed (no rendering or scripting yet).\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "Aster validation failed: " << error.what() << '\n';
		return 1;
	}
}
