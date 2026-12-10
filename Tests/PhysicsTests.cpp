#include "Aster/Physics/FixedStepClock.h"
#include "Aster/Physics/PhysicsWorld.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scripting/ScriptWorld.h"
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
		for (auto shape : {Aster::ColliderShape::Box, Aster::ColliderShape::Sphere, Aster::ColliderShape::Capsule})
		{
			Aster::Scene scene;
			auto source = Body(scene, Aster::BodyMotion::Dynamic, shape, {0, 0, 0});
			scene.GetComponent<Aster::RigidBodyComponent>(source).GravityScale = 0;
			auto sensor = Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {0.4f, 0, 0});
			scene.GetComponent<Aster::RigidBodyComponent>(sensor).Sensor = true;
			auto other = Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Sphere, {-0.4f, 0, 0});
			Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {4, 0, 0});
			Aster::PhysicsWorld world(scene);
			const auto baseline = Aster::SceneSerializer::Serialize(scene);
			Check(world.OverlapBody(source) == std::vector<Aster::Entity>({sensor, other}));
			Check(world.OverlapBody(sensor) == std::vector<Aster::Entity>({source, other}));
			Check(Aster::SceneSerializer::Serialize(scene) == baseline);
			scene.AddComponent<Aster::ScriptComponent>(source, "Overlap.lua");
			Aster::ScriptWorld scripts(
				scene,
				[](std::string_view)
				{
					return R"(return {OnUpdate = function(self)
local hits = self:OverlapBody()
assert(#hits == 2 and hits[1] ~= self and hits[2] ~= self)
local saved = hits[1]
saved:Destroy()
assert(not saved:IsAlive())
assert(#self:OverlapBody() == 1)
end})";
				},
				&world);
			scripts.Step();
			scripts.Stop();
			Check(world.OverlapBody(source) == std::vector<Aster::Entity>{other});
			Aster::Scene foreign;
			auto wrong = foreign.CreateEntityWithUUID(scene.GetUUID(source));
			Reject([&] { world.OverlapBody(wrong); });
			Reject([&] { world.OverlapBody(scene.CreateEntity()); });
			scene.DestroyEntity(other);
			Check(world.OverlapBody(source).empty());
			scene.GetComponent<Aster::ColliderComponent>(source).Shape = Aster::ColliderShape::Box;
			scene.GetComponent<Aster::TransformComponent>(source).Scale = {-4, 0.2f, 1};
			scene.GetComponent<Aster::TransformComponent>(source).Rotation =
				glm::angleAxis(0.78539816f, glm::vec3(0, 0, 1));
			auto hit = Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Sphere, {1, 1, 0});
			Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Sphere, {1, -1, 0});
			Check(world.OverlapBody(source) == std::vector<Aster::Entity>{hit});
			scene.GetComponent<Aster::ColliderComponent>(source).HalfExtents.x = -1;
			Reject([&] { world.OverlapBody(source); });
			scene.GetComponent<Aster::ColliderComponent>(source).HalfExtents.x = 0.5f;
			Check(world.OverlapBody(source) == std::vector<Aster::Entity>{hit});
			const auto id = scene.GetUUID(source);
			scene.DestroyEntity(source);
			Reject([&] { world.OverlapBody(source); });
			auto replacement = scene.CreateEntityWithUUID(id);
			scene.AddComponent<Aster::TransformComponent>(replacement).Position = {1, 1, 0};
			scene.AddComponent<Aster::RigidBodyComponent>(replacement);
			scene.AddComponent<Aster::ColliderComponent>(replacement);
			Check(world.OverlapBody(replacement) == std::vector<Aster::Entity>{hit});
		}
		{
			Aster::Scene scene;
			auto floor = Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {0, -0.5f, 0});
			scene.GetComponent<Aster::ColliderComponent>(floor).HalfExtents = {5, 0.5f, 5};
			auto sphere = Body(scene, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Sphere, {0, 2, 0});
			Aster::PhysicsWorld world(scene);
			for (int tick = 0; tick < 600; ++tick)
				world.Step();
			const auto baseline = Aster::SceneSerializer::Serialize(scene);
			Check(world.GetLinearVelocity(sphere) == glm::vec3(0));
			Check(world.OverlapBody(sphere) == std::vector<Aster::Entity>{floor});
			Check(world.OverlapBody(floor) == std::vector<Aster::Entity>{sphere});
			Check(Aster::SceneSerializer::Serialize(scene) == baseline);
		}
		{
			Aster::Scene scene;
			auto sphere = Body(scene, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Sphere, {0, 0, 0});
			scene.GetComponent<Aster::RigidBodyComponent>(sphere).Mass = 2;
			scene.GetComponent<Aster::RigidBodyComponent>(sphere).GravityScale = 0;
			auto fixed = Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {10, 0, 0});
			auto moving = Body(scene, Aster::BodyMotion::Kinematic, Aster::ColliderShape::Box, {20, 0, 0});
			Aster::PhysicsWorld world(scene);
			auto box = Body(scene, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Box, {30, 0, 0});
			scene.GetComponent<Aster::RigidBodyComponent>(box).Mass = 2;
			scene.GetComponent<Aster::RigidBodyComponent>(box).GravityScale = 0;
			scene.GetComponent<Aster::ColliderComponent>(box).HalfExtents = {1, 2, 3};
			scene.GetComponent<Aster::TransformComponent>(box).Rotation =
				glm::angleAxis(1.57079632679f, glm::vec3(0, 0, 1));
			world.Synchronize();
			world.AddAngularImpulse(box, {20.0f / 3.0f, 0, 0});
			Check(glm::length(world.GetAngularVelocity(box) - glm::vec3(1, 0, 0)) < 1e-5f);
			world.SetAngularVelocity(box, {0, 0, 0});
			Check(world.GetAngularVelocity(sphere) == glm::vec3(0));
			Check(world.GetAngularVelocity(fixed) == glm::vec3(0));
			world.AddAngularImpulse(sphere, {0, 0, 0.2f});
			// Solid sphere I = 2/5*m*r^2 = 0.2 kg*m^2.
			Check(glm::length(world.GetAngularVelocity(sphere) - glm::vec3(0, 0, 1)) < 1e-5f);
			world.SetAngularVelocity(sphere, {0, 0, 2});
			world.Step();
			Check(scene.GetComponent<Aster::TransformComponent>(sphere).Rotation.z > 0.01f);
			Check(scene.GetComponent<Aster::TransformComponent>(sphere).Position == glm::vec3(0));
			world.SetAngularVelocity(moving, {0, 1, 0});
			world.Step();
			Check(scene.GetComponent<Aster::TransformComponent>(moving).Rotation.y > 0.005f);
			world.Step();
			Check(world.GetAngularVelocity(moving) == glm::vec3(0, 1, 0));
			world.MoveKinematic(moving, {20, 0, 0}, {1, 0, 0, 0});
			world.Step();
			Check(world.GetAngularVelocity(moving) == glm::vec3(0));
			world.MoveKinematic(moving, {20, 0, 0}, glm::angleAxis(0.1f, glm::vec3(0, 1, 0)));
			world.SetAngularVelocity(moving, {0, 1, 0});
			world.Step();
			Check(world.GetAngularVelocity(moving) == glm::vec3(0, 1, 0));
			Reject([&] { world.SetAngularVelocity(fixed, {0, 1, 0}); });
			Reject([&] { world.AddAngularImpulse(fixed, {0, 1, 0}); });
			Reject([&] { world.AddAngularImpulse(moving, {0, 1, 0}); });
			const auto velocity = world.GetAngularVelocity(sphere);
			world.SetAngularVelocity(box, {0, 0, 1000});
			Check(world.GetAngularVelocity(box) == glm::vec3(0, 0, 1000));
			world.SetAngularVelocity(box, {0, 0, 0});
			for (auto invalid : {glm::vec3(1001, 0, 0), glm::vec3(800, 800, 0),
								 glm::vec3(std::numeric_limits<float>::infinity(), 0, 0),
								 glm::vec3(std::numeric_limits<float>::quiet_NaN(), 0, 0)})
				Reject([&] { world.SetAngularVelocity(sphere, invalid); });
			Reject([&] { world.AddAngularImpulse(sphere, {1000001, 0, 0}); });
			Reject([&] { world.AddAngularImpulse(sphere, {0, std::numeric_limits<float>::quiet_NaN(), 0}); });
			Check(world.GetAngularVelocity(sphere) == velocity);
			Aster::Scene foreign;
			auto other = foreign.CreateEntityWithUUID(scene.GetUUID(sphere));
			Reject([&] { world.GetAngularVelocity(other); });
			Reject([&] { world.SetAngularVelocity(other, {0, 0, 0}); });
			Reject([&] { world.AddAngularImpulse(other, {0, 0, 0}); });
			scene.AddComponent<Aster::ScriptComponent>(sphere, "Angular.lua");
			Aster::ScriptWorld scripts(
				scene,
				[](std::string_view)
				{
					return R"(return {OnUpdate = function(self)
self:SetAngularVelocity(0,0,1)
self:AddAngularImpulse(0,0,0.2)
local x,y,z = self:GetAngularVelocity()
assert(x == 0 and y == 0 and math.abs(z-2) < 0.00001)
end})";
				},
				&world);
			scripts.Step();
			scripts.Stop();
			const auto id = scene.GetUUID(sphere);
			scene.DestroyEntity(sphere);
			Reject([&] { world.GetAngularVelocity(sphere); });
			Reject([&] { world.SetAngularVelocity(sphere, {0, 0, 0}); });
			Reject([&] { world.AddAngularImpulse(sphere, {0, 0, 0}); });
			auto replacement = scene.CreateEntityWithUUID(id);
			scene.AddComponent<Aster::TransformComponent>(replacement);
			scene.AddComponent<Aster::RigidBodyComponent>(replacement);
			scene.AddComponent<Aster::ColliderComponent>(replacement);
			Reject([&] { world.GetAngularVelocity(replacement); });
			world.Synchronize();
			Check(world.GetAngularVelocity(replacement) == glm::vec3(0));
		}
		{
			Aster::Scene scene;
			std::vector<Aster::Entity> expected;
			for (size_t index = 0; index < 4096; ++index)
				expected.push_back(Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Sphere, {0, 0, 0}));
			Aster::PhysicsWorld world(scene);
			Check(world.OverlapSphere({0, 0, 0}, 1) == expected);
			const auto source = expected.front();
			expected.erase(expected.begin());
			Check(world.OverlapBody(source) == expected);
		}
		{
			Aster::Scene scene;
			Aster::PhysicsWorld world(scene);
			Check(world.OverlapSphere({0, 0, 0}, 1).empty());
			auto box = Body(scene, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {0, 0, 0});
			auto sphere = Body(scene, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Sphere, {2, 0, 0});
			auto capsule = Body(scene, Aster::BodyMotion::Kinematic, Aster::ColliderShape::Capsule, {4, 0, 0});
			scene.GetComponent<Aster::RigidBodyComponent>(sphere).Sensor = true;
			const auto authored = Aster::SceneSerializer::Serialize(scene);
			Check(world.OverlapSphere({2, 0, 0}, 5) == std::vector<Aster::Entity>({box, sphere, capsule}));
			for (auto entity : {box, sphere, capsule})
			{
				const auto center = scene.GetComponent<Aster::TransformComponent>(entity).Position;
				Check(world.OverlapSphere(center, 0.001f) == std::vector<Aster::Entity>{entity});
			}
			Check(world.OverlapSphere({0, 0, 0}, 10000).size() == 3);
			Check(Aster::SceneSerializer::Serialize(scene) == authored);
			// Both AABBs overlap here, but the actual spheres do not.
			Check(world.OverlapSphere({2.4f, 0.4f, 0}, 0.01f).empty());
			auto& pose = scene.GetComponent<Aster::TransformComponent>(box);
			pose.Scale = {-4, 0.2f, 1};
			pose.Rotation = glm::angleAxis(0.78539816f, glm::vec3(0, 0, 1));
			Check(world.OverlapSphere({1, 1, 0}, 0.1f) == std::vector<Aster::Entity>{box});
			Check(world.OverlapSphere({1, -1, 0}, 0.1f).empty());
			const auto id = scene.GetUUID(sphere);
			scene.DestroyEntity(sphere);
			Check(world.OverlapSphere({2, 0, 0}, 0.1f).empty());
			auto replacement = scene.CreateEntityWithUUID(id);
			scene.AddComponent<Aster::TransformComponent>(replacement).Position = {2, 0, 0};
			scene.AddComponent<Aster::RigidBodyComponent>(replacement);
			scene.AddComponent<Aster::ColliderComponent>(replacement);
			Check(world.OverlapSphere({2, 0, 0}, 5) == std::vector<Aster::Entity>({box, capsule, replacement}));
			scene.RemoveComponent<Aster::RigidBodyComponent>(replacement);
			scene.RemoveComponent<Aster::ColliderComponent>(replacement);
			Check(world.OverlapSphere({2, 0, 0}, 0.1f).empty());
			const auto snapshot = Aster::SceneSerializer::Serialize(scene);
			for (float radius : {0.0f, -1.0f, 0.0001f, 10001.0f, std::numeric_limits<float>::infinity(),
								 std::numeric_limits<float>::quiet_NaN()})
				Reject([&] { world.OverlapSphere({0, 0, 0}, radius); });
			Reject([&] { world.OverlapSphere({1000000, 0, 0}, 1); });
			Reject([&] { world.OverlapSphere({-1000000, 0, 0}, 0.001f); });
			Reject([&] { world.OverlapSphere({std::numeric_limits<float>::quiet_NaN(), 0, 0}, 1); });
			Check(Aster::SceneSerializer::Serialize(scene) == snapshot);
			scene.GetComponent<Aster::ColliderComponent>(box).HalfExtents.x = -1;
			Reject([&] { world.OverlapSphere({0, 0, 0}, 1); });
			scene.GetComponent<Aster::ColliderComponent>(box).HalfExtents.x = 0.5f;
			Check(world.OverlapSphere({0, 0, 0}, 0.1f) == std::vector<Aster::Entity>{box});
		}
		{
			Aster::Scene queryScene;
			auto near = Body(queryScene, Aster::BodyMotion::Static, Aster::ColliderShape::Box, {0, 0, 0});
			auto far = Body(queryScene, Aster::BodyMotion::Dynamic, Aster::ColliderShape::Sphere, {0, -3, 0});
			Aster::PhysicsWorld query(queryScene);
			auto hit = query.RayCast({0, 3, 0}, {0, -10, 0});
			Check(hit && hit->Handle == near && std::abs(hit->Fraction - 0.25f) < 1e-5f);
			Check(glm::length(hit->Position - glm::vec3(0, 0.5f, 0)) < 1e-5f && hit->Normal == glm::vec3(0, 1, 0));
			Check(!query.RayCast({3, 3, 0}, {0, -10, 0}));
			Check(!query.RayCast({0, 3, 0}, {0, -1, 0}));
			hit = query.RayCast({0, 0, 0}, {1, 0, 0});
			Check(hit && hit->Fraction == 0 && hit->Normal == glm::vec3(-1, 0, 0));
			queryScene.GetComponent<Aster::RigidBodyComponent>(near).Sensor = true;
			Check(query.RayCast({0, 3, 0}, {0, -10, 0})->Handle == near);
			queryScene.GetComponent<Aster::TransformComponent>(near).Position.x = 5;
			hit = query.RayCast({0, 3, 0}, {0, -10, 0});
			Check(hit && hit->Handle == far && std::abs(hit->Fraction - 0.55f) < 1e-5f);
			queryScene.DestroyEntity(far);
			Check(!query.RayCast({0, 3, 0}, {0, -10, 0}));
			Reject([&] { query.RayCast({0, 0, 0}, {0, 0, 0}); });
			Reject([&] { query.RayCast({0, 0, 0}, {std::numeric_limits<float>::quiet_NaN(), 0, 0}); });
			Reject([&] { query.RayCast({1000000, 0, 0}, {1, 0, 0}); });
			Reject([&] { query.RayCast({0, 0, 0}, {1000000, 1000000, 0}); });
			queryScene.AddComponent<Aster::ScriptComponent>(near, "Query.lua");
			Aster::ScriptWorld scripts(
				queryScene,
				[](std::string_view)
				{
					return R"(return {OnUpdate = function(self)
local e,f,x,y,z,nx,ny,nz = Aster.RayCast(5,3,0,0,-10,0)
assert(e == self and math.abs(f-0.25) < 0.00001)
assert(x == 5 and math.abs(y-0.5) < 0.00001 and z == 0)
assert(nx == 0 and ny == 1 and nz == 0)
assert(Aster.RayCast(0,3,0,0,-10,0) == nil)
local hits = Aster.OverlapSphere(5,0,0,0.1)
assert(#hits == 1 and hits[1] == self)
assert(#Aster.OverlapSphere(10,0,0,0.1) == 0)
end})";
				},
				&query);
			scripts.Step();
			scripts.Stop();
			queryScene.GetComponent<Aster::ColliderComponent>(near).Radius = -1;
			queryScene.GetComponent<Aster::ColliderComponent>(near).Shape = Aster::ColliderShape::Sphere;
			Reject([&] { query.RayCast({5, 3, 0}, {0, -10, 0}); });
			queryScene.GetComponent<Aster::ColliderComponent>(near).Radius = 0.5f;
			Check(query.RayCast({5, 3, 0}, {0, -10, 0})->Handle == near);
			for (auto shape : {Aster::ColliderShape::Sphere, Aster::ColliderShape::Capsule})
			{
				queryScene.GetComponent<Aster::ColliderComponent>(near).Shape = shape;
				hit = query.RayCast({5, 3, 0}, {0, -10, 0});
				Check(hit && hit->Handle == near && glm::length(hit->Normal - glm::vec3(0, 1, 0)) < 1e-5f);
			}
			queryScene.GetComponent<Aster::ColliderComponent>(near).Shape = Aster::ColliderShape::Box;
			auto& pose = queryScene.GetComponent<Aster::TransformComponent>(near);
			pose.Scale = {-2, 1, 1};
			pose.Rotation = glm::angleAxis(0.78539816f, glm::vec3(0, 0, 1));
			hit = query.RayCast({5, 3, 0}, {0, -10, 0});
			Check(hit && glm::length(hit->Normal - glm::vec3(-0.70710678f, 0.70710678f, 0)) < 1e-5f);
		}
		for (const auto* source : {"return {OnUpdate = function(self) Aster.RayCast(0,0,0,0,0,0) end}",
								   "return {OnUpdate = function(self) Aster.OverlapSphere(0,0,0,0) end}",
								   "return {OnUpdate = function(self) Aster.OverlapSphere(0,0,0,'radius') end}",
								   "return {OnUpdate = function(self) self:GetAngularVelocity() end}",
								   "return {OnUpdate = function(self) self:SetAngularVelocity(0,0,1) end}",
								   "return {OnUpdate = function(self) self:AddAngularImpulse(0,0,1) end}",
								   "return {OnUpdate = function(self) self:OverlapBody() end}"})
			for (bool providePhysics : {false, true})
			{
				Aster::Scene invalidScene;
				invalidScene.AddComponent<Aster::ScriptComponent>(invalidScene.CreateEntity(), "InvalidQuery.lua");
				Aster::PhysicsWorld empty(invalidScene);
				Aster::ScriptWorld invalid(
					invalidScene, [source](std::string_view) { return source; }, providePhysics ? &empty : nullptr);
				bool rejected = false;
				try
				{
					invalid.Step();
				}
				catch (const std::runtime_error&)
				{
					rejected = true;
				}
				Check(rejected);
			}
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
