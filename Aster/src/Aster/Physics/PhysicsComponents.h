#pragma once
#include <cmath>
#include <glm/glm.hpp>
#include <stdexcept>

namespace Aster
{
	enum class BodyMotion
	{
		Static,
		Kinematic,
		Dynamic
	};
	enum class ColliderShape
	{
		Box,
		Sphere,
		Capsule
	};
	struct RigidBodyComponent
	{
		BodyMotion Motion = BodyMotion::Dynamic;
		float Mass = 1, Friction = 0.5f, Restitution = 0, GravityScale = 1;
		bool Sensor = false, Continuous = true;
		glm::vec3 InitialLinearVelocity{0};
		bool operator==(const RigidBodyComponent&) const = default;
		void Validate() const
		{
			if (Motion != BodyMotion::Static && Motion != BodyMotion::Kinematic && Motion != BodyMotion::Dynamic)
				throw std::invalid_argument("Invalid rigid body motion");
			if (!std::isfinite(Mass) || Mass < 0.001f || Mass > 1000000 || !std::isfinite(Friction) || Friction < 0 ||
				Friction > 1 || !std::isfinite(Restitution) || Restitution < 0 || Restitution > 1 ||
				!std::isfinite(GravityScale) || std::abs(GravityScale) > 10)
				throw std::invalid_argument("Invalid rigid body mass, friction, restitution or gravity scale");
			for (int channel = 0; channel < 3; ++channel)
				if (!std::isfinite(InitialLinearVelocity[channel]) ||
					std::abs(InitialLinearVelocity[channel]) > 10000 ||
					(Motion == BodyMotion::Static && InitialLinearVelocity[channel] != 0))
					throw std::invalid_argument("Invalid initial linear velocity");
		}
	};
	struct ColliderComponent
	{
		ColliderShape Shape = ColliderShape::Box;
		glm::vec3 HalfExtents{0.5f};
		float Radius = 0.5f, HalfHeight = 0.5f;
		bool operator==(const ColliderComponent&) const = default;
		void Validate() const
		{
			if (Shape != ColliderShape::Box && Shape != ColliderShape::Sphere && Shape != ColliderShape::Capsule)
				throw std::invalid_argument("Invalid collider shape");
			auto dimension = [](float value)
			{
				if (!std::isfinite(value) || value < 0.001f || value > 10000)
					throw std::invalid_argument("Collider dimensions must be in [0.001,10000]");
			};
			if (Shape == ColliderShape::Box)
				for (int channel = 0; channel < 3; ++channel)
					dimension(HalfExtents[channel]);
			else
			{
				dimension(Radius);
				if (Shape == ColliderShape::Capsule)
					dimension(HalfHeight);
			}
		}
	};
}
