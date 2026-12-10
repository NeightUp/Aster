#include "Aster/Editor/PlaySession.h"
#include "Aster/Audio/AudioWorld.h"
#include "Aster/Physics/PhysicsWorld.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/Prefab.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <array>
#include <exception>
#include <limits>

namespace Aster
{
	class PlaySession::Impl
	{
	public:
		Impl(std::unique_ptr<Scene> scene, const std::filesystem::path& root, InputState* input,
			 AudioOutput audioOutput)
			: m_Scene(std::move(scene)), m_Root(std::filesystem::canonical(root)), m_Input(input),
			  m_AudioOutput(audioOutput), m_Physics(*m_Scene), m_Audio(*m_Scene, m_Root, audioOutput),
			  m_Scripts(
				  *m_Scene, [this](std::string_view asset) { return LoadScriptSource(m_Root, asset); }, &m_Physics,
				  [this](std::string_view asset) { return LoadPrefab(m_Root, asset); }, &m_Audio, input)
		{
			if (!std::filesystem::is_directory(m_Root))
				throw std::invalid_argument("Play asset root must be a directory");
		}
		void Check() const
		{
			if (m_Faulted)
				throw std::logic_error("Play session faulted; stop before restarting");
		}
		void Tick()
		{
			Check();
			try
			{
				if (m_Ticks == std::numeric_limits<uint64_t>::max())
					throw std::overflow_error("Play tick counter exhausted");
				m_Scripts.Step();
				m_Physics.Step();
				m_Audio.Synchronize();
				if (m_Audio.GetVoiceCount())
				{
					TransformComponent listener;
					for (auto entity : m_Scene->GetEntities())
						if (m_Scene->HasComponent<CameraComponent>(entity))
						{
							if (m_Scene->HasComponent<TransformComponent>(entity))
								listener = m_Scene->GetComponent<TransformComponent>(entity);
							break;
						}
					const auto rotation = glm::normalize(listener.Rotation);
					m_Audio.SetListener(listener.Position, rotation * glm::vec3(0, 0, -1),
										rotation * glm::vec3(0, 1, 0));
				}
				if (m_AudioOutput == AudioOutput::Offline)
				{
					std::array<float, 1600> samples{};
					m_Audio.Render(samples);
				}
				if (m_Input)
					m_Input->EndTick();
				++m_Ticks;
			}
			catch (...)
			{
				m_Faulted = true;
				if (m_AudioOutput == AudioOutput::Device)
					m_Audio.SilenceOnFault();
				throw;
			}
		}
		std::unique_ptr<Scene> m_Scene;
		std::filesystem::path m_Root;
		InputState* m_Input;
		AudioOutput m_AudioOutput;
		PhysicsWorld m_Physics;
		AudioWorld m_Audio;
		ScriptWorld m_Scripts;
		FixedStepClock m_Clock;
		uint64_t m_Ticks = 0;
		bool m_Paused = false, m_Faulted = false;
		UUID m_FaultRevision = UUID::Generate();
	};
	PlaySession::PlaySession() = default;
	PlaySession::~PlaySession() = default;
	void PlaySession::Start(const SceneDocument& document, const std::filesystem::path& root, InputState* input,
							AudioOutput audioOutput)
	{
		if (m_Impl || document.IsTransactionActive())
			throw std::logic_error("Finish the active gesture/play session before starting play");
		auto next =
			std::make_unique<Impl>(SceneSerializer::Deserialize(document.GetSnapshot()), root, input, audioOutput);
		const auto revision = UUID::Generate();
		if (input)
			input->EndTick();
		m_Impl = std::move(next);
		m_Revision = revision;
	}
	void PlaySession::Stop()
	{
		if (!m_Impl)
			return;
		const auto revision = UUID::Generate();
		auto previous = std::move(m_Impl);
		m_Revision = revision;
		if (previous->m_Input)
			previous->m_Input->EndTick();
		std::exception_ptr failure;
		if (previous->m_AudioOutput == AudioOutput::Device && !previous->m_Faulted)
		{
			try
			{
				// OnDestroy cannot start audible output during shutdown, including
				// sources first created by an OnDestroy callback.
				previous->m_Audio.SetOutputPaused(true);
			}
			catch (...)
			{
				failure = std::current_exception();
				previous->m_Audio.SilenceOnFault();
			}
		}
		try
		{
			previous->m_Scripts.Stop();
		}
		catch (...)
		{
			if (!failure)
				failure = std::current_exception();
		}
		if (failure)
			std::rethrow_exception(failure);
	}
	void PlaySession::SetPaused(bool paused)
	{
		if (!m_Impl)
			throw std::logic_error("Play session is stopped");
		m_Impl->Check();
		if (m_Impl->m_Paused != paused)
		{
			const auto revision = UUID::Generate();
			if (m_Impl->m_AudioOutput == AudioOutput::Device)
				m_Impl->m_Audio.SetOutputPaused(paused);
			m_Impl->m_Paused = paused;
			m_Impl->m_Clock = {};
			if (m_Impl->m_Input)
				m_Impl->m_Input->EndTick();
			m_Revision = revision;
		}
	}
	FixedStepResult PlaySession::Advance(double elapsed)
	{
		if (!std::isfinite(elapsed) || elapsed < 0)
			throw std::invalid_argument("Play elapsed time must be finite and nonnegative");
		if (!m_Impl)
			throw std::logic_error("Play session is stopped");
		m_Impl->Check();
		if (m_Impl->m_Paused)
			return {};
		try
		{
			return m_Impl->m_Clock.Advance(elapsed, [this] { m_Impl->Tick(); });
		}
		catch (...)
		{
			if (m_Impl->m_Faulted)
				m_Revision = m_Impl->m_FaultRevision;
			throw;
		}
	}
	void PlaySession::Step()
	{
		if (!m_Impl || !m_Impl->m_Paused)
			throw std::logic_error("Single step requires paused play");
		m_Impl->Check();
		const auto revision = UUID::Generate();
		try
		{
			m_Impl->Tick();
			m_Revision = revision;
		}
		catch (...)
		{
			m_Revision = m_Impl->m_FaultRevision;
			throw;
		}
	}
	void PlaySession::Step(const InputState& input)
	{
		if (!m_Impl || !m_Impl->m_Paused || !m_Impl->m_Input)
			throw std::logic_error("An input step requires paused play with an input service");
		m_Impl->Check();
		struct InputRestore
		{
			InputState& Target;
			InputState Previous;
			~InputRestore()
			{
				Target = Previous;
			}
		} restore{*m_Impl->m_Input, *m_Impl->m_Input};
		*m_Impl->m_Input = input;
		Step();
	}
	PlayState PlaySession::GetState() const
	{
		return !m_Impl			   ? PlayState::Stopped
			   : m_Impl->m_Faulted ? PlayState::Faulted
			   : m_Impl->m_Paused  ? PlayState::Paused
								   : PlayState::Running;
	}
	const Scene* PlaySession::GetScene() const
	{
		return m_Impl ? m_Impl->m_Scene.get() : nullptr;
	}
	uint64_t PlaySession::GetTickCount() const
	{
		return m_Impl ? m_Impl->m_Ticks : 0;
	}
	AudioOutput PlaySession::GetAudioOutput() const
	{
		return m_Impl ? m_Impl->m_AudioOutput : AudioOutput::Offline;
	}
}
