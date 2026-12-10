#include "Aster/Audio/AudioWorld.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Audio world check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected audio world rejection");
	}
	double Energy(std::span<const float> samples)
	{
		double sum = 0;
		for (float sample : samples)
			sum += std::abs(sample);
		return sum / static_cast<double>(samples.size());
	}
}
int main(int argc, char** argv)
{
	try
	{
		Check(argc == 2);
		Aster::Scene scene;
		Aster::AudioWorld audio(scene, argv[1]);
		audio.SetOutputPaused(true);
		Check(audio.IsOutputPaused());
		std::vector<float> output(4096, 1);
		audio.Render(output);
		Check(Energy(output) == 0 && audio.GetClipCount() == 0);
		Reject([&] { audio.SetListener({0, 0, 0}, {0, 0, 0}, {0, 1, 0}); });
		auto entity = scene.CreateEntity("Audio");
		scene.AddComponent<Aster::AudioSourceComponent>(entity, "Tone.wav", 0.5f, true, false, false);
		scene.AddComponent<Aster::TransformComponent>(entity);
		audio.Synchronize();
		Check(audio.GetClipCount() == 1 && audio.GetVoiceCount() == 1 && !audio.IsPlaying(entity));
		audio.Render(output);
		Check(Energy(output) == 0);
		audio.Play(entity);
		audio.Render(output);
		Check(audio.IsPlaying(entity) && Energy(output) == 0);
		audio.SetOutputPaused(false);
		Check(!audio.IsOutputPaused());
		audio.Render(output);
		Check(audio.IsPlaying(entity) && Energy(output) > 0.07 && Energy(output) < 0.09);
		audio.Pause(entity);
		audio.Render(output);
		Check(Energy(output) == 0 && !audio.IsPlaying(entity));
		audio.Resume(entity);
		Check(audio.IsPlaying(entity));
		scene.GetComponent<Aster::AudioSourceComponent>(entity).Volume = 0.25f;
		audio.Synchronize();
		audio.Render(output);
		Check(Energy(output) > 0.035 && Energy(output) < 0.045);
		scene.GetComponent<Aster::AudioSourceComponent>(entity).Asset = "../escape.wav";
		Reject([&] { audio.Synchronize(); });
		Check(audio.IsPlaying(entity));
		scene.GetComponent<Aster::AudioSourceComponent>(entity).Asset = "Tone.wav";
		audio.Synchronize();
		auto encoded = Aster::SceneSerializer::Serialize(scene);
		Check(Aster::SceneSerializer::Serialize(*Aster::SceneSerializer::Deserialize(encoded)) == encoded);
		auto json = nlohmann::json::parse(encoded);
		for (auto [field, value] : std::vector<std::pair<std::string, nlohmann::json>>{{"volume", -1},
																					   {"volume", 5},
																					   {"loop", "true"},
																					   {"spatial", 1},
																					   {"autoPlay", 0},
																					   {"asset", "../escape.wav"},
																					   {"unknown", 0}})
		{
			auto invalid = json;
			invalid["entities"][0]["components"]["AudioSource"][field] = value;
			Reject([&] { Aster::SceneSerializer::Deserialize(invalid.dump()); });
		}
		Aster::Scene foreign;
		auto other = foreign.CreateEntityWithUUID(scene.GetUUID(entity));
		Reject([&] { audio.Play(other); });
		Check(!audio.IsPlaying(other));
		audio.Stop(entity);
		audio.Synchronize();
		Check(!audio.IsPlaying(entity) && audio.GetVoiceCount() == 0);
		scene.GetComponent<Aster::AudioSourceComponent>(entity).AutoPlay = true;
		audio.Synchronize();
		Check(audio.IsPlaying(entity));
		scene.GetComponent<Aster::AudioSourceComponent>(entity).Asset = "MonoTone.wav";
		audio.Synchronize();
		Check(audio.GetClipCount() == 2 && audio.IsPlaying(entity));
		auto id = scene.GetUUID(entity);
		scene.DestroyEntity(entity);
		Check(!audio.IsPlaying(entity));
		audio.Synchronize();
		Check(audio.GetVoiceCount() == 0);
		auto replacement = scene.CreateEntityWithUUID(id);
		scene.AddComponent<Aster::AudioSourceComponent>(replacement, "Tone.wav", 0.5f, true, false, false);
		Reject([&] { audio.Play(entity); });
		audio.Synchronize();
		Check(!audio.IsPlaying(replacement));
		scene.AddComponent<Aster::ScriptComponent>(replacement, "Audio.lua");
		Aster::ScriptWorld scripts(
			scene,
			[](std::string_view)
			{
				return R"(
return {OnCreate = function(self)
 assert(not self:IsAudioPlaying())
 self:PlayAudio(); assert(self:IsAudioPlaying())
 self:PauseAudio(); assert(not self:IsAudioPlaying())
 self:ResumeAudio(); assert(self:IsAudioPlaying())
end, OnDestroy = function(self) self:StopAudio() end})";
			},
			nullptr, {}, &audio);
		scripts.Step();
		audio.Render(output);
		Check(Energy(output) > 0.07);
		scripts.Stop();
		Check(!audio.IsPlaying(replacement) && audio.GetVoiceCount() == 0);
		Aster::Scene excessive;
		for (int index = 0; index < 257; ++index)
			excessive.AddComponent<Aster::AudioSourceComponent>(excessive.CreateEntity(), "Tone.wav");
		Reject([&] { Aster::SceneSerializer::Serialize(excessive); });
		{
			Aster::Scene invalid;
			auto source = invalid.CreateEntity("Transform rollback");
			invalid.AddComponent<Aster::AudioSourceComponent>(source, "Tone.wav");
			invalid.AddComponent<Aster::ScriptComponent>(source, "Invalid.lua");
			Aster::ScriptWorld failed(invalid, [](std::string_view)
									  { return "return {OnUpdate=function(self) self:SetPosition(1000001,0,0) end}"; });
			bool rejected = false;
			try
			{
				failed.Step();
			}
			catch (const std::runtime_error&)
			{
				rejected = true;
			}
			Check(rejected && !invalid.HasComponent<Aster::TransformComponent>(source));
		}
		audio.Play(replacement);
		Check(audio.GetVoiceCount() == 1);
		audio.SilenceOnFault();
		audio.SilenceOnFault();
		Check(audio.GetVoiceCount() == 0 && audio.IsOutputPaused());
		bool rejectedFault = false;
		try
		{
			audio.SetOutputPaused(false);
		}
		catch (const std::logic_error&)
		{
			rejectedFault = true;
		}
		Check(rejectedFault);
		std::cout << "Audio scene authoring, cache, ownership, persistence and Lua playback controls passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
