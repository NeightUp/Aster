#include "Aster/Audio/AudioWorld.h"
#include <algorithm>
#include <map>
#include <set>

namespace Aster
{
	class AudioWorld::Impl
	{
	public:
		struct Entry
		{
			AudioSourceDefinition Definition;
			std::shared_ptr<const AudioClip> Clip;
			AudioVoice Voice;
		};
		Impl(Scene& scene, std::filesystem::path root, AudioOutput output)
			: m_Scene(scene), m_Root(std::filesystem::canonical(root)), m_Output(output)
		{
			if (!std::filesystem::is_directory(m_Root))
				throw std::invalid_argument("Audio root must be a directory");
			if (output != AudioOutput::Offline && output != AudioOutput::Device)
				throw std::invalid_argument("Invalid audio output mode");
		}
		void Check() const
		{
			if (m_Faulted)
				throw std::logic_error("Audio world faulted; repair inputs and recreate it");
		}
		AudioPlayback Playback(const AudioSourceDefinition& definition, bool paused) const
		{
			return {.Volume = definition.Source.Volume,
					.Loop = definition.Source.Loop,
					.Spatial = definition.Source.Spatial,
					.StartPaused = paused,
					.Position = definition.Position};
		}
		std::shared_ptr<const AudioClip> Clip(std::string_view asset)
		{
			auto path = ResolveAssetPath(m_Root, asset);
			if (auto found = m_Clips.find(path); found != m_Clips.end())
				return found->second;
			if (m_Clips.size() == 16)
				throw std::invalid_argument("Audio cache exceeds 16 clips");
			auto clip = LoadAudioClip(m_Root, asset);
			auto bytes = clip->GetSamples().size_bytes();
			if (bytes > 256 * 1024 * 1024 - m_ClipBytes)
				throw std::invalid_argument("Audio cache exceeds 256 MiB");
			m_Clips.emplace(path, clip);
			m_ClipBytes += bytes;
			return clip;
		}
		void Remove(Entry& entry)
		{
			if (m_Engine && m_Engine->HasVoice(entry.Voice))
				m_Engine->Stop(entry.Voice);
			entry.Voice = {};
		}
		void Synchronize(Entity suppressAutoPlay = {})
		{
			Check();
			auto definitions = PrepareAudioSources(m_Scene);
			std::map<UUID, std::shared_ptr<const AudioClip>> clips;
			std::set<UUID> present;
			for (const auto& definition : definitions)
			{
				clips.emplace(definition.ID, Clip(definition.Source.Asset));
				present.insert(definition.ID);
			}
			// Loading/preflight errors leave voices unchanged. The cache may retain
			// successfully loaded files, just as the shared graphics asset cache does.
			if (!m_Engine && !definitions.empty())
			{
				auto engine = std::make_unique<AudioEngine>(m_Output, m_OutputPaused);
				engine->SetListener(m_ListenerPosition, m_ListenerForward, m_ListenerUp);
				m_Engine = std::move(engine);
			}
			try
			{
				if (m_Engine)
					m_Engine->CollectFinished();
				for (auto position = m_Entries.begin(); position != m_Entries.end();)
					if (!present.contains(position->first))
					{
						Remove(position->second);
						position = m_Entries.erase(position);
					}
					else
						++position;
				for (const auto& definition : definitions)
				{
					auto found = m_Entries.find(definition.ID);
					if (found != m_Entries.end())
					{
						const auto& old = found->second.Definition;
						if (old.Handle != definition.Handle || old.Source.Asset != definition.Source.Asset ||
							old.Source.Loop != definition.Source.Loop ||
							old.Source.Spatial != definition.Source.Spatial ||
							old.Source.AutoPlay != definition.Source.AutoPlay)
						{
							Remove(found->second);
							m_Entries.erase(found);
							found = m_Entries.end();
						}
					}
					if (found == m_Entries.end())
					{
						auto [entry, inserted] =
							m_Entries.emplace(definition.ID, Entry{definition, clips.at(definition.ID), {}});
						(void)inserted;
						entry->second.Voice = m_Engine->Play(
							entry->second.Clip,
							Playback(definition, !definition.Source.AutoPlay || definition.Handle == suppressAutoPlay));
					}
					else
					{
						auto& entry = found->second;
						if (m_Engine->HasVoice(entry.Voice))
						{
							m_Engine->SetVolume(entry.Voice, definition.Source.Volume);
							m_Engine->SetPosition(entry.Voice, definition.Position);
						}
						entry.Definition = definition;
					}
				}
			}
			catch (...)
			{
				m_Faulted = true;
				throw;
			}
		}
		Entry& Resolve(Entity entity)
		{
			Check();
			if (!m_Scene.IsAlive(entity) || !m_Scene.HasComponent<AudioSourceComponent>(entity))
				throw std::invalid_argument("Audio command requires a live source in this scene");
			Synchronize(entity);
			auto& entry = m_Entries.at(m_Scene.GetUUID(entity));
			if (entry.Definition.Handle != entity)
				throw std::invalid_argument("Audio entity is stale");
			return entry;
		}
		Scene& m_Scene;
		std::filesystem::path m_Root;
		AudioOutput m_Output;
		std::unique_ptr<AudioEngine> m_Engine;
		std::map<std::filesystem::path, std::shared_ptr<const AudioClip>> m_Clips;
		std::map<UUID, Entry> m_Entries;
		size_t m_ClipBytes = 0;
		bool m_Faulted = false;
		bool m_OutputPaused = false;
		glm::vec3 m_ListenerPosition{0}, m_ListenerForward{0, 0, -1}, m_ListenerUp{0, 1, 0};
	};
	AudioWorld::AudioWorld(Scene& scene, std::filesystem::path root, AudioOutput output)
		: m_Impl(std::make_unique<Impl>(scene, std::move(root), output))
	{
	}
	AudioWorld::~AudioWorld() = default;
	void AudioWorld::SetOutputPaused(bool paused)
	{
		m_Impl->Check();
		if (m_Impl->m_Engine)
			m_Impl->m_Engine->SetOutputPaused(paused);
		m_Impl->m_OutputPaused = paused;
	}
	bool AudioWorld::IsOutputPaused() const
	{
		return m_Impl->m_OutputPaused;
	}
	void AudioWorld::SilenceOnFault() noexcept
	{
		m_Impl->m_Faulted = true;
		m_Impl->m_OutputPaused = true;
		m_Impl->m_Engine.reset();
	}
	void AudioWorld::Synchronize()
	{
		m_Impl->Synchronize();
	}
	void AudioWorld::Play(Entity entity)
	{
		auto& entry = m_Impl->Resolve(entity);
		m_Impl->Remove(entry);
		entry.Voice = m_Impl->m_Engine->Play(entry.Clip, m_Impl->Playback(entry.Definition, false));
	}
	void AudioWorld::Stop(Entity entity)
	{
		m_Impl->Remove(m_Impl->Resolve(entity));
	}
	void AudioWorld::Pause(Entity entity)
	{
		auto& entry = m_Impl->Resolve(entity);
		if (m_Impl->m_Engine->HasVoice(entry.Voice))
			m_Impl->m_Engine->Pause(entry.Voice);
	}
	void AudioWorld::Resume(Entity entity)
	{
		auto& entry = m_Impl->Resolve(entity);
		if (m_Impl->m_Engine->HasVoice(entry.Voice))
			m_Impl->m_Engine->Resume(entry.Voice);
	}
	bool AudioWorld::IsPlaying(Entity entity) const
	{
		m_Impl->Check();
		if (!m_Impl->m_Scene.IsAlive(entity) || !m_Impl->m_Scene.HasComponent<AudioSourceComponent>(entity))
			return false;
		auto found = m_Impl->m_Entries.find(m_Impl->m_Scene.GetUUID(entity));
		return found != m_Impl->m_Entries.end() && found->second.Definition.Handle == entity && m_Impl->m_Engine &&
			   m_Impl->m_Engine->IsPlaying(found->second.Voice);
	}
	void AudioWorld::SetListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up)
	{
		m_Impl->Check();
		ValidateAudioListener(position, forward, up);
		if (m_Impl->m_Engine)
			m_Impl->m_Engine->SetListener(position, forward, up);
		m_Impl->m_ListenerPosition = position;
		m_Impl->m_ListenerForward = forward;
		m_Impl->m_ListenerUp = up;
	}
	void AudioWorld::Render(std::span<float> stereo)
	{
		m_Impl->Check();
		if (m_Impl->m_Output != AudioOutput::Offline)
			throw std::logic_error("Manual mixing requires offline output");
		if (stereo.size() % AudioClip::Channels || stereo.size() / AudioClip::Channels > AudioClip::SampleRate)
			throw std::invalid_argument("Audio render requires stereo frames, at most one second");
		if (m_Impl->m_Engine)
			m_Impl->m_Engine->Render(stereo);
		else
			std::fill(stereo.begin(), stereo.end(), 0.0f);
	}
	size_t AudioWorld::GetVoiceCount() const
	{
		return m_Impl->m_Engine ? m_Impl->m_Engine->GetVoiceCount() : 0;
	}
	size_t AudioWorld::GetClipCount() const
	{
		return m_Impl->m_Clips.size();
	}
}
