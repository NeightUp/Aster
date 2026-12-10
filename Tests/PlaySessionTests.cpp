#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Editor/PlaySession.h"
#include "Aster/Physics/PhysicsComponents.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptComponent.h"
#include <fstream>
#include <iostream>
#include <limits>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Play session check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected play session rejection");
	}
}
int main(int argc, char** argv)
{
	try
	{
		if (argc != 3)
			throw std::invalid_argument("Expected scratch and fixture roots");
		const auto root = std::filesystem::path(argv[1]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		std::filesystem::copy_file(std::filesystem::path(argv[2]) / "Tone.wav", root / "Tone.wav");
		std::ofstream script(root / "Play.lua");
		script << R"(local presses = 0
return {OnCreate = function(self) self:PlayAudio() end,
OnUpdate = function(self)
local x,y,z = self:GetPosition(); self:SetPosition(x+1,y,z)
if Aster.Input.WasKeyPressed('Space') then presses = presses + 1 end
self:SetName(tostring(presses))
end})";
		script.close();
		Check(static_cast<bool>(script));
		Aster::Scene source;
		auto body = source.CreateEntity("Authoring");
		const auto id = source.GetUUID(body);
		source.AddComponent<Aster::TransformComponent>(body).Position.y = 5;
		source.AddComponent<Aster::RigidBodyComponent>(body);
		source.AddComponent<Aster::ColliderComponent>(body);
		source.AddComponent<Aster::ScriptComponent>(body, "Play.lua");
		source.AddComponent<Aster::AudioSourceComponent>(body, "Tone.wav", 0.1f, true, false, false);
		Aster::SceneDocument document;
		document.Load(Aster::SceneSerializer::Serialize(source));
		const auto baseline = document.Save();
		Aster::InputState input;
		Aster::PlaySession play;
		Check(play.GetState() == Aster::PlayState::Stopped && !play.GetScene());
		Check(play.GetAudioOutput() == Aster::AudioOutput::Offline);
		Reject([&] { play.Step(); });
		Reject([&] { play.Step(input); });
		Reject([&] { play.SetPaused(true); });
		Reject([&] { play.Start(document, root / "Absent", &input); });
		Check(play.GetState() == Aster::PlayState::Stopped);
		const auto beforeInvalidOutput = play.GetRevision();
		Reject([&] { play.Start(document, root, &input, static_cast<Aster::AudioOutput>(-1)); });
		Check(play.GetState() == Aster::PlayState::Stopped && play.GetRevision() == beforeInvalidOutput);
		document.BeginTransaction();
		Reject([&] { play.Start(document, root, &input); });
		document.CancelTransaction();
		const auto revision = document.GetRevision();
		play.Start(document, root, &input);
		Check(play.GetAudioOutput() == Aster::AudioOutput::Offline);
		const auto runningRevision = play.GetRevision();
		Check(!play.GetScene()->IsAlive(body));
		Reject([&] { play.Start(document, root, &input); });
		Reject([&] { play.Step(); });
		Reject([&] { play.Step(input); });
		input.SetKey(Aster::Key::Space, true);
		Check(play.Advance(0.001).Steps == 0 && input.WasKeyPressed(Aster::Key::Space));
		Check(play.Advance(3 * Aster::FixedStepClock::Delta).Steps == 3);
		Check(play.GetRevision() == runningRevision);
		const auto entity = play.GetScene()->FindEntity(id);
		Check(play.GetTickCount() == 3 && play.GetScene()->GetComponent<Aster::TagComponent>(entity).Tag == "1");
		const auto pose = play.GetScene()->GetComponent<Aster::TransformComponent>(entity);
		Check(pose.Position.x == 3 && pose.Position.y < 5 && !input.WasKeyPressed(Aster::Key::Space));
		play.SetPaused(true);
		const auto pausedRevision = play.GetRevision();
		Check(pausedRevision != runningRevision);
		play.SetPaused(true);
		Check(play.GetRevision() == pausedRevision);
		Check(play.Advance(100).Steps == 0 && play.GetTickCount() == 3);
		Reject([&] { play.Advance(std::numeric_limits<double>::quiet_NaN()); });
		Check(play.GetState() == Aster::PlayState::Paused);
		play.Step();
		Check(play.GetRevision() != pausedRevision);
		Check(play.GetTickCount() == 4);
		input.SetKey(Aster::Key::D, true);
		input.SetCursorPosition({5, 6});
		input.AddScroll({2, 3});
		Aster::InputState explicitInput;
		explicitInput.SetKey(Aster::Key::Space, true);
		const auto beforeInputRevision = play.GetRevision();
		play.Step(explicitInput);
		Check(play.GetTickCount() == 5 && play.GetRevision() != beforeInputRevision);
		Check(play.GetScene()->GetComponent<Aster::TagComponent>(entity).Tag == "2");
		Check(explicitInput.WasKeyPressed(Aster::Key::Space));
		Check(input.WasKeyPressed(Aster::Key::D) && input.IsKeyDown(Aster::Key::Space) &&
			  !input.WasKeyPressed(Aster::Key::Space) && input.GetCursorPosition() == glm::dvec2(5, 6) &&
			  input.GetScroll() == glm::dvec2(2, 3));
		play.Step();
		Check(play.GetTickCount() == 6 && play.GetScene()->GetComponent<Aster::TagComponent>(entity).Tag == "2");
		Check(!input.WasKeyPressed(Aster::Key::D) && input.GetScroll() == glm::dvec2(0));
		play.SetPaused(false);
		Check(play.Advance(0).Steps == 0);
		Check(play.Advance(1).Steps == Aster::FixedStepClock::MaxSteps);
		play.Stop();
		const auto stoppedRevision = play.GetRevision();
		play.Stop();
		Check(play.GetRevision() == stoppedRevision);
		Check(play.GetState() == Aster::PlayState::Stopped && !play.GetScene() && play.GetTickCount() == 0);
		Check(document.Save() == baseline && document.GetRevision() == revision && !document.CanUndo());
		play.Start(document, root);
		play.SetPaused(true);
		const auto noInputRevision = play.GetRevision();
		Reject([&] { play.Step(explicitInput); });
		Check(play.GetTickCount() == 0 && play.GetRevision() == noInputRevision);
		play.Stop();
		// Device routing itself remains testable without hardware: with no source,
		// AudioWorld never constructs a device, including paused single steps.
		Aster::Scene noAudio;
		const auto silentEntity = noAudio.CreateEntity("No device sources");
		Aster::SceneDocument silentDocument;
		silentDocument.Load(Aster::SceneSerializer::Serialize(noAudio));
		play.Start(silentDocument, root, &input, Aster::AudioOutput::Device);
		Check(play.GetAudioOutput() == Aster::AudioOutput::Device);
		play.SetPaused(true);
		play.Step();
		Check(play.GetTickCount() == 1 && play.GetState() == Aster::PlayState::Paused);
		play.SetPaused(false);
		Check(play.Advance(Aster::FixedStepClock::Delta).Steps == 1);
		play.Stop();
		Check(play.GetAudioOutput() == Aster::AudioOutput::Offline);
		std::ofstream deviceFault(root / "DeviceFault.lua");
		deviceFault << "return {OnUpdate=function(self) error('device-mode fault without an audio source') end}";
		deviceFault.close();
		Check(static_cast<bool>(deviceFault));
		noAudio.AddComponent<Aster::ScriptComponent>(silentEntity, "DeviceFault.lua");
		silentDocument.Load(Aster::SceneSerializer::Serialize(noAudio));
		play.Start(silentDocument, root, &input, Aster::AudioOutput::Device);
		play.SetPaused(true);
		Reject([&] { play.Step(); });
		Check(play.GetState() == Aster::PlayState::Faulted);
		play.Stop();
		Check(play.GetState() == Aster::PlayState::Stopped && document.Save() == baseline);
		std::ofstream fault(root / "Play.lua");
		fault << "return {OnUpdate = function(self) error('tick') end, OnDestroy = function(self) error('stop') end}";
		fault.close();
		Check(static_cast<bool>(fault));
		play.Start(document, root, &input);
		const auto faultStartRevision = play.GetRevision();
		Reject([&] { play.Advance(Aster::FixedStepClock::Delta); });
		Check(play.GetState() == Aster::PlayState::Faulted);
		Check(play.GetRevision() != faultStartRevision);
		Reject([&] { play.Step(); });
		Reject([&] { play.SetPaused(true); });
		Reject([&] { play.Stop(); });
		Check(play.GetState() == Aster::PlayState::Stopped && !play.GetScene());
		Check(document.Save() == baseline && document.GetRevision() == revision);
		play.Start(document, root, &input);
		play.SetPaused(true);
		input.SetKey(Aster::Key::A, true);
		input.AddScroll({7, 8});
		const auto beforeFaultRevision = play.GetRevision();
		Reject([&] { play.Step(explicitInput); });
		Check(play.GetState() == Aster::PlayState::Faulted && play.GetRevision() != beforeFaultRevision);
		Check(input.WasKeyPressed(Aster::Key::A) && input.GetScroll() == glm::dvec2(7, 8));
		Check(explicitInput.WasKeyPressed(Aster::Key::Space));
		Reject([&] { play.Stop(); });
		std::cout << "Isolated play/pause/step, input, physics, offline audio, fault cleanup and document preservation "
					 "passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
