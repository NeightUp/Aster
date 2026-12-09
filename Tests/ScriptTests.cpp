#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <iostream>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Script check failed at line " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function&& function, std::string_view message)
	{
		try
		{
			function();
		}
		catch (const std::exception& error)
		{
			Check(std::string_view(error.what()).find(message) != std::string_view::npos);
			return;
		}
		throw std::runtime_error("Expected script error");
	}
	Aster::Entity Script(Aster::Scene& scene, std::string asset)
	{
		auto entity = scene.CreateEntity(asset);
		scene.AddComponent<Aster::ScriptComponent>(entity, std::move(asset));
		return entity;
	}
}
int main(int argc, char** argv)
{
	try
	{
		Check(argc == 2);
		Check(Aster::LoadScriptSource(argv[1], "Scripts/Bounce.lua").find("OnUpdate") != std::string::npos);
		Reject([&] { Aster::LoadScriptSource(argv[1], "../GameEngineDoc.md"); }, "path");
		{
			Aster::Scene excessive;
			for (size_t index = 0; index <= Aster::MaxScriptInstances; ++index)
				Script(excessive, "Count.lua");
			Reject([&] { Aster::SceneSerializer::Serialize(excessive); }, "256");
			Aster::ScriptWorld scripts(excessive, [](std::string_view) -> std::string
									   { throw std::runtime_error("must preflight"); });
			Reject([&] { scripts.Step(); }, "256");
		}
		{
			Aster::Scene oversized;
			Script(oversized, "Large.lua");
			Aster::ScriptWorld scripts(oversized, [](std::string_view) { return std::string(1024 * 1024 + 1, ' '); });
			Reject([&] { scripts.Step(); }, "1 MiB");
		}
		Aster::Scene scene;
		auto first = Script(scene, "Mover.lua");
		auto second = Script(scene, "Mover.lua");
		auto observer = scene.CreateEntity("Observer");
		auto observerID = scene.GetUUID(observer).ToString();
		std::string source = R"(
assert(io == nil and os == nil and package == nil and debug == nil and coroutine == nil)
assert(load == nil and dofile == nil and pcall == nil)
local updates = 0
return {
 OnCreate = function(self)
  assert(self:IsAlive())
  assert(Aster.FindEntity(self:GetUUID()):GetName() == self:GetName())
  assert(Aster.FindEntity(self:GetUUID()) == self)
  self:SetPosition(0, 2, 3)
  self:SetScale(2, -3, 4)
  self:SetRotation(1, 0, 0, 0)
  local w,x,y,z = self:GetRotation(); assert(w == 1 and x == 0 and y == 0 and z == 0)
  local sx,sy,sz = self:GetScale(); assert(sx == 2 and sy == -3 and sz == 4)
  local child = Aster.CreateEntity("Temporary")
  child:Destroy(); assert(not child:IsAlive())
 end,
 OnUpdate = function(self, dt)
  assert(dt > 0.016 and dt < 0.017)
  updates = updates + 1
  local x,y,z = self:GetPosition()
  self:SetPosition(x + 1, y, z)
  self:SetName(tostring(updates))
  assert(#Aster.GetEntities() >= 2 and #Aster.GetEntities() <= 3)
 end,
 OnDestroy = function(self)
  Aster.FindEntity(")" + observerID +
							 R"("):SetName("Destroyed")
 end
})";
		Aster::ScriptWorld world(scene,
								 [&](std::string_view asset)
								 {
									 Check(asset == "Mover.lua");
									 return source;
								 });
		world.Step();
		world.Step();
		Check(world.GetInstanceCount() == 2);
		Check(scene.GetComponent<Aster::TransformComponent>(first).Position == glm::vec3(2, 2, 3));
		Check(scene.GetComponent<Aster::TagComponent>(second).Tag == "2"); // independent module state
		auto encoded = Aster::SceneSerializer::Serialize(scene);
		Check(Aster::SceneSerializer::Serialize(*Aster::SceneSerializer::Deserialize(encoded)) == encoded);
		scene.DestroyEntity(first);
		world.Step();
		Check(world.GetInstanceCount() == 1 && scene.GetComponent<Aster::TagComponent>(observer).Tag == "Destroyed");
		world.Stop();
		world.Stop();
		Check(world.GetInstanceCount() == 0);
		Reject([&] { world.Step(); }, "stopped");
		for (auto [code, error] :
			 {std::pair{"return { OnUpdate = function(self) while true do end end }", "budget"},
			  {"return { OnUpdate = function(self) local s = string.rep('x', 16777216) end }", "memory"},
			  {"return { OnUpdate = function(self) self:SetPosition(0/0, 0, 0) end }", "finite"},
			  {"return { OnUpdate = function(self) self:Destroy(); self:GetName() end }", "stale"},
			  {"return { OnCreate = 3 }", "functions"},
			  {"return 3", "table"},
			  {"this is not Lua", "load"},
			  {"Aster.CreateEntity('outside'); return {}", "lifecycle"},
			  {"return {OnUpdate = function(self) error('deliberate') end}", "deliberate"}})
		{
			Aster::Scene invalid;
			Script(invalid, "Failure.lua");
			Aster::ScriptWorld failing(invalid, [&](std::string_view) { return std::string(code); });
			Reject([&] { failing.Step(); }, error);
			Reject([&] { failing.Step(); }, "faulted");
		}
		{
			Aster::Scene physicsScene;
			auto body = Script(physicsScene, "Physics.lua");
			physicsScene.AddComponent<Aster::TransformComponent>(body);
			physicsScene.AddComponent<Aster::RigidBodyComponent>(body).GravityScale = 0;
			physicsScene.AddComponent<Aster::ColliderComponent>(body);
			auto moving = Script(physicsScene, "Kinematic.lua");
			physicsScene.AddComponent<Aster::TransformComponent>(moving).Position = {3, 2, 0};
			physicsScene.AddComponent<Aster::RigidBodyComponent>(moving).Motion = Aster::BodyMotion::Kinematic;
			physicsScene.AddComponent<Aster::ColliderComponent>(moving);
			Aster::PhysicsWorld physics(physicsScene);
			Aster::ScriptWorld scripts(
				physicsScene,
				[](std::string_view asset) -> std::string
				{
					if (asset == "Kinematic.lua")
						return "return {OnCreate = function(self) self:MoveKinematic(3,2.1,0,1,0,0,0) end}";
					return R"(
return {OnCreate = function(self)
 self:SetLinearVelocity(1, 0, 0)
 self:AddImpulse(1, 0, 0)
 local x,y,z = self:GetLinearVelocity(); assert(x == 2 and y == 0 and z == 0)
end})";
				},
				&physics);
			scripts.Step();
			physics.Step();
			Check(physicsScene.GetComponent<Aster::TransformComponent>(body).Position.x > 0.03f);
			Check(std::abs(physicsScene.GetComponent<Aster::TransformComponent>(moving).Position.y - 2.1f) < 0.001f);
			scripts.Stop();
		}
		{
			Aster::Scene ordered;
			auto killer = Script(ordered, "Killer.lua");
			auto victim = Script(ordered, "Victim.lua");
			auto target = ordered.GetUUID(victim).ToString();
			Aster::ScriptWorld scripts(ordered,
									   [&](std::string_view asset)
									   {
										   if (asset == "Killer.lua")
											   return "return {OnUpdate = function(self) Aster.FindEntity('" + target +
													  "'):Destroy() end}";
										   throw std::runtime_error("Deleted later entity must never load");
									   });
			scripts.Step();
			Check(!ordered.IsAlive(victim) && ordered.IsAlive(killer) && scripts.GetInstanceCount() == 1);
			scripts.Stop();
		}
		{
			Aster::Scene stopping;
			auto firstBody = Script(stopping, "Stop.lua");
			auto secondBody = Script(stopping, "Stop.lua");
			Aster::ScriptWorld scripts(stopping,
									   [](std::string_view)
									   {
										   return R"(
return {OnDestroy = function(self) self:SetName('Stopped'); error('stop failure') end})";
									   });
			scripts.Step();
			Reject([&] { scripts.Stop(); }, "stop failure");
			Check(stopping.GetComponent<Aster::TagComponent>(firstBody).Tag == "Stopped");
			Check(stopping.GetComponent<Aster::TagComponent>(secondBody).Tag == "Stopped");
			Check(scripts.GetInstanceCount() == 0);
			scripts.Stop();
		}
		{
			Aster::Scene spawning, prefab;
			Script(spawning, "Spawner.lua");
			auto child = Script(prefab, "Child.lua");
			prefab.AddComponent<Aster::TransformComponent>(child).Position = {1, 2, 3};
			std::string encodedPrefab = Aster::SceneSerializer::Serialize(prefab);
			Aster::ScriptWorld scripts(
				spawning,
				[](std::string_view asset) -> std::string
				{
					if (asset == "Child.lua")
						return "return {OnCreate = function(self) self:SetName('Ready') end}";
					return R"(return {OnCreate = function(self)
 local first = Aster.SpawnPrefab('Prefabs/Test.json', 10, 0, 0)
 local second = Aster.SpawnPrefab('Prefabs/Test.json')
 assert(#first == 1 and #second == 1 and first[1] ~= second[1])
 local x,y,z = first[1]:GetPosition(); assert(x == 11 and y == 2 and z == 3)
 assert(first[1]:GetName() == 'Child.lua')
end})";
				},
				nullptr,
				[&](std::string_view asset)
				{
					Check(asset == "Prefabs/Test.json");
					return Aster::SceneSerializer::Deserialize(encodedPrefab);
				});
			scripts.Step();
			Check(spawning.GetEntityCount() == 3 && scripts.GetInstanceCount() == 1);
			scripts.Step();
			Check(scripts.GetInstanceCount() == 3);
			for (auto entity : spawning.GetEntities())
				if (spawning.GetComponent<Aster::ScriptComponent>(entity).Asset == "Child.lua")
					Check(spawning.GetComponent<Aster::TagComponent>(entity).Tag == "Ready");
			scripts.Stop();
		}
		std::cout
			<< "Lua lifecycle, isolated state, ownership, transforms, physics, memory and instruction bounds passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
