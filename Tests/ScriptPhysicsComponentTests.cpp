#include "Aster/Physics/PhysicsWorld.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <iostream>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Physics authoring check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected rejected body edit");
	}
	void Run(Aster::Scene& scene, std::string source, Aster::PhysicsWorld* physics = nullptr)
	{
		Aster::ScriptWorld scripts(scene, [&](std::string_view) { return source; }, physics);
		scripts.Step();
		scripts.Stop();
	}
}

int main()
{
	try
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity("Lua body");
		scene.AddComponent<Aster::ScriptComponent>(entity, "Body.lua");
		Aster::PhysicsWorld physics(scene);
		Run(scene, R"(return {OnUpdate=function(self)
 assert(self:GetRigidBody() == nil and self:GetCollider() == nil and not self:RemovePhysicsBody())
 self:SetBoxBody(0.5,1,2)
 local s,x,y,z=self:GetCollider(); assert(s=='box' and x==0.5 and y==1 and z==2)
 local m,mass=self:GetRigidBody(); assert(m=='dynamic' and mass==1)
 self:SetRigidBody('dynamic',2,0.25,0.5,0,false,true,1,0,0)
 local m,mass,f,r,g,s,c,x,y,z=self:GetRigidBody()
 assert(m=='dynamic' and mass==2 and f==0.25 and r==0.5 and g==0 and not s and c and x==1 and y==0 and z==0)
 assert(Aster.RayCast(0,3,0,0,-6,0) == self)
end})",
			&physics);
		Check(physics.GetBodyCount() == 1);
		physics.Step();
		Check(scene.GetComponent<Aster::TransformComponent>(entity).Position.x > 0);
		Run(scene, R"(return {OnUpdate=function(self)
 self:SetSphereBody(0.25)
 local s,r=self:GetCollider(); assert(s=='sphere' and r==0.25)
 local m,mass=self:GetRigidBody(); assert(m=='dynamic' and mass==2)
 self:SetCapsuleBody(0.5,1)
 local s,r,h=self:GetCollider(); assert(s=='capsule' and r==0.5 and h==1)
 self:SetRigidBody('kinematic',3,0,0,1,true,false,0,0,0)
end})");
		physics.Synchronize();
		Check(scene.GetComponent<Aster::RigidBodyComponent>(entity).Motion == Aster::BodyMotion::Kinematic);
		for (const char* call : {"self:SetSphereBody(0)", "self:SetBoxBody(1,-1,1)", "self:SetCapsuleBody(1,0)",
								 "self:SetRigidBody('bad',1,0,0,1,false,true,0,0,0)",
								 "self:SetRigidBody('dynamic',0,0,0,1,false,true,0,0,0)",
								 "self:SetRigidBody('static',1,0,0,1,false,true,1,0,0)",
								 "self:SetRigidBody('dynamic',1,0,0,1,1,true,0,0,0)", "self:SetSphereBody(0/0)"})
		{
			const auto before = Aster::SceneSerializer::Serialize(scene);
			Reject([&] { Run(scene, "return {OnUpdate=function(self) " + std::string(call) + " end}"); });
			Check(Aster::SceneSerializer::Serialize(scene) == before && scene.IsAlive(entity));
		}
		Run(scene, "return {OnUpdate=function(self) self:SetBoxBody(1,1,1); self:SetScale(-1,2,1) end}");
		const auto before = Aster::SceneSerializer::Serialize(scene);
		Reject([&] { Run(scene, "return {OnUpdate=function(self) self:SetSphereBody(1) end}"); });
		Check(Aster::SceneSerializer::Serialize(scene) == before);
		Run(scene, R"(return {OnUpdate=function(self)
 assert(self:RemovePhysicsBody() and not self:RemovePhysicsBody())
 assert(self:GetRigidBody() == nil and self:GetCollider() == nil)
 local x,y,z=self:GetScale(); assert(x==-1 and y==2 and z==1)
end})");
		physics.Synchronize();
		Check(physics.GetBodyCount() == 0 && scene.HasComponent<Aster::TransformComponent>(entity));
		Reject(
			[&]
			{
				Run(scene,
					"return {OnUpdate=function(self) self:SetRigidBody('dynamic',1,0,0,1,false,true,0,0,0) end}");
			});
		Check(!scene.HasComponent<Aster::RigidBodyComponent>(entity));
		// A failed global preflight must undo all three tentative components.
		Aster::Scene invalid;
		auto target = invalid.CreateEntity();
		auto broken = invalid.CreateEntity();
		invalid.AddComponent<Aster::RigidBodyComponent>(broken);
		Reject([&] { Aster::SetPhysicsBody(invalid, target, {}, {}); });
		Check(!invalid.HasComponent<Aster::RigidBodyComponent>(target) &&
			  !invalid.HasComponent<Aster::ColliderComponent>(target) &&
			  !invalid.HasComponent<Aster::TransformComponent>(target));
		Aster::Scene foreign;
		auto other = foreign.CreateEntity();
		Reject([&] { Aster::SetPhysicsBody(scene, other, {}, {}); });
		Reject([&] { Aster::RemovePhysicsBody(scene, other); });
		// Native callers share exactly the same count validation and rollback.
		Aster::Scene full;
		for (size_t index = 0; index < Aster::MaxPhysicsBodies; ++index)
		{
			auto handle = full.CreateEntity();
			full.AddComponent<Aster::RigidBodyComponent>(handle);
			full.AddComponent<Aster::ColliderComponent>(handle);
			full.AddComponent<Aster::TransformComponent>(handle);
		}
		auto overflow = full.CreateEntity();
		Reject([&] { Aster::SetPhysicsBody(full, overflow, {}, {}); });
		Check(!full.HasComponent<Aster::RigidBodyComponent>(overflow) &&
			  !full.HasComponent<Aster::ColliderComponent>(overflow) &&
			  !full.HasComponent<Aster::TransformComponent>(overflow));
		Check(Aster::PreparePhysicsBodies(full).size() == Aster::MaxPhysicsBodies);
		std::cout
			<< "Atomic native/Lua body edits, solver synchronization, all shapes, bounds, limits and rollback passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
