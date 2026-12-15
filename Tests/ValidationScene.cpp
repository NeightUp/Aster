#include "Aster/Audio/AudioEngine.h"
#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Input/InputState.h"
#include "Aster/Physics/PhysicsWorld.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/Prefab.h"
#include "Aster/Scene/RenderSettingsComponent.h"
#include "Aster/Scene/Scene.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptWorld.h"

#include <array>
#include <iostream>
#include <stdexcept>

int main()
{
	try
	{
		Aster::Scene scene;
		auto camera = scene.CreateEntity("Validation/Camera");
		scene.AddComponent<Aster::TransformComponent>(camera).Position.z = 5.0f;
		scene.AddComponent<Aster::CameraComponent>(camera).GetProjection(16.0f / 9.0f);
		scene.GetComponent<Aster::TransformComponent>(camera).GetViewMatrix();
		auto object = scene.CreateEntity("Validation/Object");
		scene.AddComponent<Aster::TransformComponent>(object).GetMatrix();
		scene.AddComponent<Aster::MeshRendererComponent>(object, "Models/Triangle.gltf", 0).Validate();
		scene.AddComponent<Aster::EnvironmentComponent>(object, "Environments/Studio.hdr", 1.0f, 0.0f).Validate();
		scene.AddComponent<Aster::DirectionalLightComponent>(object).Validate();
		scene.AddComponent<Aster::RenderSettingsComponent>(object).Validate();
		scene.AddComponent<Aster::AudioSourceComponent>(object, "Audio/Validation.wav", 0.5f, true, false, false)
			.Validate();
		scene.AddComponent<Aster::RigidBodyComponent>(object).Validate();
		scene.AddComponent<Aster::ColliderComponent>(object).Validate();
		Aster::PhysicsWorld physics(scene);
		scene.AddComponent<Aster::ScriptComponent>(object, "Validation.lua");
		Aster::InputState input;
		input.SetKey(Aster::Key::Space, true);
		input.SetViewport({{0, 0},
						   {640, 480},
						   scene.GetComponent<Aster::CameraComponent>(camera).GetProjection(4.0f / 3.0f) *
							   scene.GetComponent<Aster::TransformComponent>(camera).GetViewMatrix()});
		input.SetCursorPosition({320, 240});
		Aster::ScriptWorld scripts(
			scene,
			[](std::string_view)
			{
				return "return {OnUpdate = function(self, dt) assert(Aster.Input.WasKeyPressed('Space')); "
					   "local w,h=Aster.Input.GetViewportSize(); assert(w==640 and h==480); "
					   "local x,y,z,dx,dy,dz=Aster.Input.GetCursorRay(); assert(dz < -0.99); "
					   "local hit = Aster.RayCast(0,3,0,0,-6,0); assert(hit == self); "
					   "local hits = Aster.OverlapSphere(0,0,0,1); assert(#hits == 1 and hits[1] == self); "
					   "assert(#self:OverlapBody() == 0); "
					   "self:SetAngularVelocity(0,0,1); self:AddAngularImpulse(0,0,0.1); "
					   "local x,y,z = self:GetAngularVelocity(); assert(z > 1); "
					   "self:SetCamera(1,0.25,100); local f,n,z = self:GetCamera(); assert(n == 0.25); "
					   "assert(self:RemoveCamera()); "
					   "local p,m = self:GetMeshRenderer(); self:SetMeshRenderer(p,m); "
					   "local p,i,r = self:GetEnvironment(); self:SetEnvironment(p,i,r); "
					   "local r,g,b,i = self:GetDirectionalLight(); self:SetDirectionalLight(r,g,b,i); "
					   "local e,s,a,r,b,v = self:GetRenderSettings(); self:SetRenderSettings(e,s,a,r,b,v); "
					   "self:SetScript(self:GetScript()); "
					   "local p,v,l,s,a = self:GetAudioSource(); self:SetAudioSource(p,v,l,s,a); "
					   "local s,x,y,z = self:GetCollider(); assert(s == 'box'); self:SetBoxBody(x,y,z); "
					   "local m,w,f,r,g,s,c,x,y,z = self:GetRigidBody(); self:SetRigidBody(m,w,f,r,g,s,c,x,y,z); "
					   "self:SetName('Simulated') end}";
			},
			&physics, {}, nullptr, &input);
		scripts.Step();
		input.EndTick();
		physics.Step();
		scripts.Stop();
		std::array<float, 64> pcm;
		pcm.fill(0.25f);
		Aster::AudioEngine audio;
		auto voice = audio.Play(Aster::AudioClip::FromPCM(pcm), {.Volume = 1, .Loop = true});
		audio.SetOutputPaused(true);
		audio.Render(pcm);
		if (!audio.IsOutputPaused() || !audio.IsPlaying(voice))
			throw std::runtime_error("Master audio pause changed logical voice state");
		for (float sample : pcm)
			if (sample != 0)
				throw std::runtime_error("Master audio pause did not emit silence");
		audio.SetOutputPaused(false);
		audio.Render(pcm);
		if (!audio.IsPlaying(voice) || std::abs(pcm.back() - 0.25f) > 0.001f)
			throw std::runtime_error("Offline audio mixing failed: first=" + std::to_string(pcm.front()) +
									 " last=" + std::to_string(pcm.back()));
		audio.Stop(voice);
		Aster::Scene prefab;
		prefab.CreateEntity("Validation/Prefab");
		auto spawned = Aster::InstantiatePrefab(scene, prefab);
		if (spawned.size() != 1 || !scene.DestroyEntity(spawned.front()))
			throw std::runtime_error("Prefab spawning failed");
		auto temporary = scene.CreateEntity("Validation/Temporary");
		if (!scene.DestroyEntity(temporary) || scene.IsAlive(temporary))
			throw std::runtime_error("Entity destruction failed");

		const auto& readOnly = scene;
		for (auto entity : readOnly.GetEntities())
			std::cout << readOnly.GetComponent<Aster::TagComponent>(entity).Tag << '\n';
		if (readOnly.GetEntityCount() != 2)
			throw std::runtime_error("Unexpected validation scene entity count");
		auto serialized = Aster::SceneSerializer::Serialize(readOnly);
		auto loaded = Aster::SceneSerializer::Deserialize(serialized);
		if (Aster::SceneSerializer::Serialize(*loaded) != serialized)
			throw std::runtime_error("Validation scene serialization did not round-trip");
		std::cout << "Aster scene, persistence, Lua, physics and prefab validation passed.\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "Aster validation failed: " << error.what() << '\n';
		return 1;
	}
}
