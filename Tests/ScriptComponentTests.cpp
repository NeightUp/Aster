#include "Aster/Audio/AudioWorld.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <array>
#include <iostream>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Script component check failed at line " + std::to_string(location.line()));
	}
	void Reject(Aster::Scene& scene, std::string code, std::string_view message)
	{
		const auto before = Aster::SceneSerializer::Serialize(scene);
		Aster::ScriptWorld scripts(scene, [&](std::string_view) { return code; });
		try
		{
			scripts.Step();
		}
		catch (const std::exception& error)
		{
			Check(std::string_view(error.what()).find(message) != std::string_view::npos);
			Check(Aster::SceneSerializer::Serialize(scene) == before);
			return;
		}
		throw std::runtime_error("Expected component setter rejection");
	}
	double Energy(const std::array<float, 1600>& samples)
	{
		double result = 0;
		for (auto sample : samples)
			result += sample * sample;
		return result;
	}
}

int main(int argc, char** argv)
{
	try
	{
		Check(argc == 2);
		Aster::Scene scene;
		auto entity = scene.CreateEntity("Script replacement");
		scene.AddComponent<Aster::ScriptComponent>(entity, "First.lua");
		Aster::ScriptWorld scripts(scene,
								   [](std::string_view asset)
								   {
									   if (asset == "First.lua")
										   return std::string(R"(return {
OnCreate=function(self) assert(self:GetScript() == 'First.lua') end,
OnUpdate=function(self) self:SetScript('Second.lua'); assert(self:GetScript() == 'Second.lua') end,
OnDestroy=function(self) self:SetName('Old destroyed') end})");
									   Check(asset == "Second.lua");
									   return std::string(R"(return {
OnCreate=function(self) assert(self:GetName() == 'Old destroyed'); self:SetName('New created') end,
OnUpdate=function(self) assert(self:RemoveScript()); assert(self:GetScript() == nil); assert(not self:RemoveScript()) end,
OnDestroy=function(self) self:SetName('New destroyed') end})");
								   });
		scripts.Step();
		Check(scene.GetComponent<Aster::TagComponent>(entity).Tag == "Old destroyed" &&
			  scripts.GetInstanceCount() == 0);
		scripts.Step();
		Check(scene.GetComponent<Aster::TagComponent>(entity).Tag == "New destroyed" &&
			  scripts.GetInstanceCount() == 0);
		scripts.Step();
		scripts.Stop();
		Check(scene.IsAlive(entity) && !scene.HasComponent<Aster::ScriptComponent>(entity));
		scene.AddComponent<Aster::ScriptComponent>(entity, "Check.lua");
		for (auto [call, message] : {std::pair{"self:SetScript('../Escape.lua')", "path"},
									 {"self:SetScript(false)", "string"},
									 {"self:SetAudioSource('Tone.wav',-1,false,false,false)", "volume"},
									 {"self:SetAudioSource('Tone.wav',1,1,false,false)", "boolean"},
									 {"self:SetAudioSource('../Escape.wav',1,false,false,false)", "path"}})
			Reject(scene, "return {OnUpdate=function(self) " + std::string(call) + " end}", message);
		{
			auto target = scene.CreateEntity("Source limit");
			for (int index = 0; index < 256; ++index)
				scene.AddComponent<Aster::AudioSourceComponent>(scene.CreateEntity(), "Tone.wav");
			Reject(scene,
				   "return {OnUpdate=function(self) Aster.FindEntity('" + scene.GetUUID(target).ToString() +
					   "'):SetAudioSource('Tone.wav',1,false,false,false) end}",
				   "256 audio");
		}
		{
			Aster::Scene limit;
			for (int index = 0; index < 256; ++index)
				limit.AddComponent<Aster::ScriptComponent>(limit.CreateEntity(), "Check.lua");
			auto target = limit.CreateEntity("Script limit");
			Reject(limit,
				   "return {OnUpdate=function(self) Aster.FindEntity('" + limit.GetUUID(target).ToString() +
					   "'):SetScript('New.lua') end}",
				   "256 script");
		}
		{
			Aster::Scene audioScene;
			auto source = audioScene.CreateEntity("Lua audio");
			audioScene.AddComponent<Aster::ScriptComponent>(source, "Audio.lua");
			Aster::AudioWorld audio(audioScene, argv[1]);
			Aster::ScriptWorld driver(
				audioScene,
				[](std::string_view)
				{
					return R"(local tick=0
return {OnUpdate=function(self)
 tick=tick+1
 if tick==1 then
  assert(self:GetAudioSource() == nil and not self:RemoveAudioSource())
  self:SetAudioSource('Tone.wav',0.5,true,false,true)
  local p,v,l,s,a=self:GetAudioSource(); assert(p=='Tone.wav' and v==0.5 and l and not s and a)
 elseif tick==2 then self:SetAudioSource('Tone.wav',0.25,true,false,true)
 else assert(self:RemoveAudioSource()); assert(self:GetAudioSource() == nil) end
end})";
				},
				nullptr, {}, &audio);
			std::array<float, 1600> samples;
			driver.Step();
			audio.Synchronize();
			audio.Render(samples);
			const auto loud = Energy(samples);
			Check(loud > 0 && audio.IsPlaying(source));
			driver.Step();
			audio.Synchronize();
			audio.Render(samples);
			const auto quiet = Energy(samples);
			Check(quiet > loud * 0.20 && quiet < loud * 0.30);
			driver.Step();
			audio.Synchronize();
			audio.Render(samples);
			Check(audio.GetVoiceCount() == 0 && !audio.IsPlaying(source) && Energy(samples) == 0);
			driver.Stop();
		}
		std::cout << "Lua script replacement/removal, limits, validated audio source edits and offline synchronization "
					 "passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
