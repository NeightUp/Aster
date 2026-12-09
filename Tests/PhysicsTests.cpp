#include "Aster/Physics/FixedStepClock.h"
#include "Aster/Physics/PhysicsWorld.h"
#include "Aster/Scene/SceneSerializer.h"
#include <iostream>
#include <limits>
#include <source_location>
#include <string>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Physics check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected physics rejection");
	}
	Aster::Entity Body(Aster::Scene& scene, Aster::BodyMotion motion, Aster::ColliderShape shape, glm::vec3 position)
	{
		auto entity = scene.CreateEntity("Physics test body");
		scene.AddComponent<Aster::TransformComponent>(entity).Position = position;
		scene.AddComponent<Aster::RigidBodyComponent>(entity).Motion = motion;
		scene.AddComponent<Aster::ColliderComponent>(entity).Shape = shape;
		return entity;
	}
}
int main()
{
	try
	{
		Aster::FixedStepClock clock;
		size_t ticks = 0;
		for (int frame = 0; frame < 120; ++frame)
			clock.Advance(1.0 / 120, [&] { ++ticks; });
		Check(ticks == 60 && clock.GetInterpolation() < 1e-8);
		auto catchup = clock.Advance(2, [&] { ++ticks; });
		Check(catchup.Steps == 8 && catchup.DroppedSeconds > 1.8);
		Reject([&] { clock.Advance(-1, [] {}); });
		Reject([&] { clock.Advance(std::numeric_limits<double>::infinity(), [] {}); });
		Aster::FixedStepClock retry;
		Reject([&] { retry.Advance(Aster::FixedStepClock::Delta, [] { throw std::invalid_argument("retry"); }); });
		Check(retry.Advance(0, [] {}).Steps == 1);
		for (auto shape : {Aster::ColliderShape::Box, Aster::ColliderShape::Sphere, Aster::ColliderShape::Capsule})
		{
			Aster::Scene authored;
			auto body = Body(authored, Aster::BodyMotion::Dynamic, shape, {1, 2, 3});
			auto text = Aster::SceneSerializer::Serialize(authored);
			auto restored = Aster::SceneSerializer::Deserialize(text);
			Check(Aster::SceneSerializer::Serialize(*restored) == text);
			Check(Aster::PreparePhysicsBodies(*restored).size() == 1);
			for (auto motion : {Aster::BodyMotion::Static, Aster::BodyMotion::Kinematic})
			{
				authored.GetComponent<Aster::RigidBodyComponent>(body).Motion = motion;
				auto encoded = Aster::SceneSerializer::Serialize(authored);
				Check(Aster::SceneSerializer::Serialize(*Aster::SceneSerializer::Deserialize(encoded)) == encoded);
			}
			authored.GetComponent<Aster::RigidBodyComponent>(body).Motion = Aster::BodyMotion::Dynamic;
			authored.GetComponent<Aster::RigidBodyComponent>(body).Mass = 0;
			Reject([&] { Aster::PreparePhysicsBodies(authored); });
			authored.GetComponent<Aster::RigidBodyComponent>(body).Mass = 1;
			authored.GetComponent<Aster::TransformComponent>(body).Scale = {2, -3, 4};
			if (shape == Aster::ColliderShape::Box)
				Check(Aster::PreparePhysicsBodies(authored).front().Collider.HalfExtents == glm::vec3(1, 1.5f, 2));
			else
				Reject([&] { Aster::SceneSerializer::Serialize(authored); });
			authored.GetComponent<Aster::TransformComponent>(body).Scale = {1, 1, 1};
			authored.RemoveComponent<Aster::ColliderComponent>(body);
			Reject([&] { Aster::PhysicsWorld invalid(authored); });
			authored.AddComponent<Aster::ColliderComponent>(body);
			Aster::PhysicsWorld repaired(authored);
			Check(repaired.GetBodyCount() == 1);
		}
		{
			Aster::Scene tiny;
			auto ground = Body(tiny, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {0, -0.5f, 0});
			tiny.GetComponent<Aster::ColliderComponent>(ground).HalfExtents = {5, 0.5f, 5};
			auto ball = Body(tiny, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Sphere, {0, 0.1f, 0});
			tiny.GetComponent<Aster::ColliderComponent>(ball).Radius = 0.001f;
			Aster::PhysicsWorld small(tiny);
			for (int step = 0; step < 120; ++step)
				small.Step();
			Check(std::abs(tiny.GetComponent<Aster::TransformComponent>(ball).Position.y - 0.001f) < 0.0003f);
			tiny.GetComponent<Aster::RigidBodyComponent>(ball).Mass = 2;
			small.Synchronize();
			small.SetLinearVelocity(ball, {0, 0, 0});
			small.AddImpulse(ball, {0, 4, 0});
			Check(std::abs(small.GetLinearVelocity(ball).y - 2) < 0.001f);
		}
		Aster::Scene scene;
		auto floor = Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {0, -0.5f, 0});
		scene.GetComponent<Aster::ColliderComponent>(floor).HalfExtents = {5, 0.5f, 5};
		auto sphere = Body(scene, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Sphere, {0, 3, 0});
		Aster::PhysicsWorld world(scene);
		Check(world.GetBodyCount() == 2);
		for (int step = 0; step < 240; ++step)
			world.Step();
		Check(std::abs(scene.GetComponent<Aster::TransformComponent>(sphere).Position.y - 0.5f) < 0.03f);
		Check(scene.GetComponent<Aster::TransformComponent>(floor).Position.y == -0.5f);
		world.AddImpulse(sphere, {0, 4, 0});
		Check(world.GetLinearVelocity(sphere).y > 3.9f);
		world.Step();
		Check(scene.GetComponent<Aster::TransformComponent>(sphere).Position.y > 0.53f);
		Reject([&] { world.AddImpulse(floor, {0, 1, 0}); });
		Reject([&] { world.SetLinearVelocity(sphere, {std::numeric_limits<float>::quiet_NaN(), 0, 0}); });
		Aster::Scene foreign;
		auto other = foreign.CreateEntityWithUUID(scene.GetUUID(sphere));
		Reject([&] { world.GetLinearVelocity(other); });
		auto previous = scene.GetComponent<Aster::TransformComponent>(sphere).Position;
		scene.GetComponent<Aster::ColliderComponent>(sphere).Radius = -1;
		Reject([&] { world.Step(); });
		Check(scene.GetComponent<Aster::TransformComponent>(sphere).Position == previous);
		scene.GetComponent<Aster::ColliderComponent>(sphere).Radius = 0.5f;
		world.Step();
		auto id = scene.GetUUID(sphere);
		scene.DestroyEntity(sphere);
		Reject([&] { world.GetLinearVelocity(sphere); });
		auto replacement = scene.CreateEntityWithUUID(id);
		scene.AddComponent<Aster::TransformComponent>(replacement).Position = {0, 4, 0};
		scene.AddComponent<Aster::RigidBodyComponent>(replacement).GravityScale = 0;
		scene.AddComponent<Aster::ColliderComponent>(replacement).Shape = Aster::ColliderShape::Sphere;
		Reject([&] { world.GetLinearVelocity(replacement); });
		world.Synchronize();
		Check(world.GetLinearVelocity(replacement) == glm::vec3(0));
		world.Step();
		Check(scene.GetComponent<Aster::TransformComponent>(replacement).Position.y == 4);
		auto kinematic = Body(scene, Aster::BodyMotion::Kinematic, Aster::ColliderShape::Box, {3, 2, 0});
		world.Synchronize();
		world.MoveKinematic(kinematic, {3, 2.1f, 0}, {1, 0, 0, 0});
		world.Step();
		Check(std::abs(scene.GetComponent<Aster::TransformComponent>(kinematic).Position.y - 2.1f) < 0.001f);
		world.Step();
		Check(std::abs(scene.GetComponent<Aster::TransformComponent>(kinematic).Position.y - 2.1f) < 0.001f);
		Check(world.GetLinearVelocity(kinematic) == glm::vec3(0));
		scene.RemoveComponent<Aster::ColliderComponent>(replacement);
		Reject([&] { world.Step(); });
		scene.RemoveComponent<Aster::RigidBodyComponent>(replacement);
		world.Synchronize();
		Check(world.GetBodyCount() == 2);
		for (bool sensor : {false, true})
		{
			Aster::Scene fast;
			auto ground = Body(fast, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {0, -0.01f, 0});
			fast.GetComponent<Aster::ColliderComponent>(ground).HalfExtents = {5, 0.01f, 5};
			fast.GetComponent<Aster::RigidBodyComponent>(ground).Sensor = sensor;
			auto falling = Body(fast, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Sphere, {0, 5, 0});
			fast.GetComponent<Aster::ColliderComponent>(falling).Radius = 0.1f;
			fast.GetComponent<Aster::RigidBodyComponent>(falling).InitialLinearVelocity = {0, -1000, 0};
			Aster::PhysicsWorld second(fast);
			for (int step = 0; step < 4; ++step)
				second.Step();
			float y = fast.GetComponent<Aster::TransformComponent>(falling).Position.y;
			if (!(sensor ? y < -1 : y >= 0.095f && y < 0.115f))
				std::cerr << "CCD sensor=" << sensor << " y=" << y
						  << " velocity=" << second.GetLinearVelocity(falling).y << '\n';
			Check(sensor ? y < -1 : y >= 0.095f && y < 0.115f);
		}
		{
			Aster::Scene capsuleScene;
			auto ground = Body(capsuleScene, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {0, -0.5f, 0});
			capsuleScene.GetComponent<Aster::ColliderComponent>(ground).HalfExtents = {5, 0.5f, 5};
			auto capsule = Body(capsuleScene, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Capsule, {0, 4, 0});
			Aster::PhysicsWorld second(capsuleScene);
			for (int step = 0; step < 240; ++step)
				second.Step();
			Check(std::abs(capsuleScene.GetComponent<Aster::TransformComponent>(capsule).Position.y - 1) < 0.03f);
		}
		std::cout << "Rigid body falling/contact, impulses, CCD, sensors, kinematics and scene ownership passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
