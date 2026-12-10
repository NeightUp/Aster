#include "Aster/Renderer/DrawOrder.h"
#include "Aster/Scene/CameraComponent.h"
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Draw depth check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected invalid draw depth rejection");
	}
}
int main()
{
	try
	{
		const auto projection = Aster::CameraComponent{}.GetProjection(1);
		const auto camera = projection * glm::lookAtRH(glm::vec3(0, 0, 5), glm::vec3(0), glm::vec3(0, 1, 0));
		auto depth = [&](glm::vec3 position)
		{
			return Aster::GetPrimitiveDrawDepth(glm::vec3(-1), glm::vec3(1), glm::translate(glm::mat4(1), position),
												camera);
		};
		Check(depth({0, 0, -2}) > depth({0, 0, 2}));
		Check(depth({50, 0, 2}) == depth({0, 0, 2})); // View depth, not distance from the eye.
		Check(depth({0, 0, 2}) > depth({0, 0, 6}));	  // Center behind the eye remains finite.
		const auto ortho = glm::orthoRH_ZO(-2.0f, 2.0f, -2.0f, 2.0f, 0.1f, 100.0f);
		Check(Aster::GetPrimitiveDrawDepth({0, 0, -5}, {0, 0, -5}, glm::mat4(1), ortho) >
			  Aster::GetPrimitiveDrawDepth({0, 0, -1}, {0, 0, -1}, glm::mat4(1), ortho));
		const auto huge = std::numeric_limits<float>::max();
		Check(std::isfinite(
			Aster::GetPrimitiveDrawDepth(glm::vec3(huge), glm::vec3(huge), glm::mat4(huge), glm::mat4(huge))));
		Reject([&] { Aster::GetPrimitiveDrawDepth(glm::vec3(1), glm::vec3(0), glm::mat4(1), camera); });
		Reject(
			[&]
			{
				Aster::GetPrimitiveDrawDepth(glm::vec3(std::numeric_limits<float>::infinity()), glm::vec3(1),
											 glm::mat4(1), camera);
			});
		Reject(
			[&]
			{
				Aster::GetPrimitiveDrawDepth(glm::vec3(0), glm::vec3(1),
											 glm::mat4(std::numeric_limits<float>::quiet_NaN()), camera);
			});
		std::cout << "Primitive center depth, projections, large values and validation passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
