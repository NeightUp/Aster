#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/RenderSettingsComponent.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <iostream>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Script render check failed at line " + std::to_string(location.line()));
	}
	Aster::Entity Script(Aster::Scene& scene)
	{
		auto entity = scene.CreateEntity("Render script");
		scene.AddComponent<Aster::ScriptComponent>(entity, "Render.lua");
		return entity;
	}
	void Run(Aster::Scene& scene, const std::string& source)
	{
		Aster::ScriptWorld world(scene, [&](std::string_view) { return source; });
		world.Step();
		world.Stop();
	}
	void Reject(Aster::Scene& scene, const std::string& source, std::string_view message)
	{
		const auto before = Aster::SceneSerializer::Serialize(scene);
		try
		{
			Run(scene, source);
		}
		catch (const std::exception& error)
		{
			Check(std::string_view(error.what()).find(message) != std::string_view::npos);
			Check(Aster::SceneSerializer::Serialize(scene) == before);
			return;
		}
		throw std::runtime_error("Expected rejected render component write");
	}
}

int main()
{
	try
	{
		Aster::Scene scene;
		auto entity = Script(scene);
		Run(scene, R"(
return {OnUpdate = function(self)
 assert(self:GetCamera() == nil and not self:RemoveCamera())
 assert(self:GetMeshRenderer() == nil and not self:RemoveMeshRenderer())
 assert(self:GetEnvironment() == nil and not self:RemoveEnvironment())
 assert(self:GetDirectionalLight() == nil and not self:RemoveDirectionalLight())
 assert(self:GetRenderSettings() == nil and not self:RemoveRenderSettings())
 self:SetCamera(1, 0.25, 100)
 local f,n,z = self:GetCamera(); assert(f == 1 and n == 0.25 and z == 100)
 self:SetMeshRenderer('Models/One.glb', 4294967295)
 local path,index = self:GetMeshRenderer(); assert(path == 'Models/One.glb' and index == 4294967295)
 self:SetEnvironment('Environments/One.hdr', 2, 1)
 local path,intensity,rotation = self:GetEnvironment(); assert(path == 'Environments/One.hdr' and intensity == 2 and rotation == 1)
 self:SetDirectionalLight(1, 0.5, 0.25, 8)
 local r,g,b,i = self:GetDirectionalLight(); assert(r == 1 and g == 0.5 and b == 0.25 and i == 8)
 self:SetRenderSettings(-2, false, true, 2, 0.125, 3)
 local ev,s,a,r,b,v = self:GetRenderSettings(); assert(ev == -2 and s == false and a == true and r == 2 and b == 0.125 and v == 3)
end})");
		Check(scene.GetComponent<Aster::CameraComponent>(entity).NearClip == 0.25f);
		Check(scene.GetComponent<Aster::MeshRendererComponent>(entity).MeshIndex == UINT32_MAX);
		Check(scene.GetComponent<Aster::EnvironmentComponent>(entity).Intensity == 2);
		Check(scene.GetComponent<Aster::DirectionalLightComponent>(entity).Intensity == 8);
		Check(scene.GetComponent<Aster::RenderSettingsComponent>(entity).AmbientStrength == 3);
		for (auto [call, message] : {std::pair{"self:SetCamera(0, 1, 10)", "Camera"},
									 {"self:SetCamera(1, 10, 1)", "Camera"},
									 {"self:SetCamera(1, 0.1, 0/0)", "finite"},
									 {"self:SetMeshRenderer('../Escape.glb', 0)", "path"},
									 {"self:SetMeshRenderer('Valid.glb', -1)", "integer"},
									 {"self:SetMeshRenderer('Valid.glb', 4294967296)", "integer"},
									 {"self:SetMeshRenderer('Valid.glb', 1.5)", "integer"},
									 {"self:SetMeshRenderer('Valid.glb', '1')", "integer"},
									 {"self:SetEnvironment('Valid.hdr', -1, 0)", "environment"},
									 {"self:SetEnvironment('../Escape.hdr', 1, 0)", "path"},
									 {"self:SetDirectionalLight(2, 1, 1, 1)", "color"},
									 {"self:SetDirectionalLight(1, 1, 1, -1)", "intensity"},
									 {"self:SetRenderSettings(17, true, true, 1, 0, 1)", "Exposure"},
									 {"self:SetRenderSettings(0, 1, true, 1, 0, 1)", "boolean"},
									 {"self:SetRenderSettings(0, true, true, 1, 2, 1)", "ambient"}})
			Reject(scene, "return {OnUpdate=function(self) " + std::string(call) + " end}", message);
		// Failed additions must remove the tentative component and preserve every handle.
		auto other = scene.CreateEntity("Other");
		const auto target = "Aster.FindEntity('" + scene.GetUUID(other).ToString() + "')";
		Reject(scene, "return {OnUpdate=function(self) " + target + ":SetEnvironment('Other.hdr',1,0) end}",
			   "one environment");
		Reject(scene, "return {OnUpdate=function(self) " + target + ":SetRenderSettings(0,true,true,1,0,1) end}",
			   "one render");
		for (int index = 0; index < 3; ++index)
			scene.AddComponent<Aster::DirectionalLightComponent>(scene.CreateEntity("Light"));
		Reject(scene, "return {OnUpdate=function(self) " + target + ":SetDirectionalLight(1,1,1,1) end}", "four");
		Check(scene.IsAlive(entity) && scene.IsAlive(other));
		Run(scene, R"(
return {OnUpdate=function(self)
 self:SetCamera(0.5, 1, 50)
 self:SetMeshRenderer('Other.glb', 0)
 self:SetEnvironment('Other.hdr', 0, -1)
 self:SetDirectionalLight(0,0,0,0)
 self:SetRenderSettings(0,true,false,1,0,1)
 assert(self:RemoveCamera() and self:GetCamera() == nil)
 assert(self:RemoveMeshRenderer() and self:GetMeshRenderer() == nil)
 assert(self:RemoveEnvironment() and self:GetEnvironment() == nil)
 assert(self:RemoveDirectionalLight() and self:GetDirectionalLight() == nil)
 assert(self:RemoveRenderSettings() and self:GetRenderSettings() == nil)
end})");
		// Validation also applies when the component did not previously exist.
		Reject(scene, "return {OnUpdate=function(self) self:SetCamera(1,-1,2) end}", "Camera");
		Reject(scene, "Aster.FindEntity('" + scene.GetUUID(entity).ToString() + "'):SetCamera(1,1,2); return {}",
			   "lifecycle");
		Aster::Scene stale;
		auto destroyed = Script(stale);
		bool rejected = false;
		try
		{
			Run(stale, "return {OnUpdate=function(self) self:Destroy(); self:GetCamera() end}");
		}
		catch (const std::exception& error)
		{
			rejected = std::string_view(error.what()).find("stale") != std::string_view::npos;
		}
		Check(rejected && !stale.IsAlive(destroyed));
		std::cout
			<< "Lua render component add/update/remove, absent reads, limits and rejected-write preservation passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
