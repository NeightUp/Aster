#include "Aster/Audio/AudioEngine.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <map>
#include <miniaudio.h>
#include <set>
#include <stdexcept>

namespace Aster
{
	namespace
	{
		std::atomic<uint64_t> s_NextEngine{1};
		uint64_t Identity()
		{
			auto value = s_NextEngine.load();
			while (true)
			{
				if (value == std::numeric_limits<uint64_t>::max())
					throw std::overflow_error("Audio identity exhausted");
				if (s_NextEngine.compare_exchange_weak(value, value + 1))
					return value;
			}
		}
		void Require(ma_result result)
		{
			if (result != MA_SUCCESS)
				throw std::runtime_error("Audio backend error: " + std::string(ma_result_description(result)));
		}
		void Volume(float volume)
		{
			if (!std::isfinite(volume) || volume < 0 || volume > 4)
				throw std::invalid_argument("Audio volume must be in [0,4]");
		}
		void Position(glm::vec3 position)
		{
			for (int channel = 0; channel < 3; ++channel)
				if (!std::isfinite(position[channel]) || std::abs(position[channel]) > 1000000)
					throw std::invalid_argument("Audio positions must be finite and within +/-1000000");
		}
	}
	class AudioEngine::Impl
	{
	public:
		struct Voice
		{
			Voice() = default;
			Voice(const Voice&) = delete;
			Voice& operator=(const Voice&) = delete;
			std::shared_ptr<const AudioClip> Clip;
			ma_audio_buffer Buffer{};
			ma_sound Sound{};
			bool BufferReady = false, SoundReady = false;
			~Voice()
			{
				if (SoundReady)
					ma_sound_uninit(&Sound);
				if (BufferReady)
					ma_audio_buffer_uninit(&Buffer);
			}
		};
		explicit Impl(AudioOutput output, bool startPaused) : Output(output), OutputPaused(startPaused), ID(Identity())
		{
			if (output != AudioOutput::Offline && output != AudioOutput::Device)
				throw std::invalid_argument("Unknown audio output mode");
			auto config = ma_engine_config_init();
			config.noDevice = output == AudioOutput::Offline;
			config.noAutoStart = startPaused;
			config.channels = AudioClip::Channels;
			config.sampleRate = AudioClip::SampleRate;
			Require(ma_engine_init(&config, &Engine));
		}
		~Impl()
		{
			Voices.clear();
			ma_engine_uninit(&Engine);
		}
		Voice& Resolve(uint64_t engine, uint64_t voice) const
		{
			auto found = Voices.find(voice);
			if (engine != ID || found == Voices.end())
				throw std::invalid_argument("Audio voice is stale or foreign");
			return *found->second;
		}
		uint64_t Play(std::shared_ptr<const AudioClip> clip, const AudioPlayback& playback)
		{
			if (!clip)
				throw std::invalid_argument("Audio clip is required");
			Volume(playback.Volume);
			Position(playback.Position);
			CollectFinished();
			if (Voices.size() == 256)
				throw std::invalid_argument("Audio voice limit exceeded");
			std::set<const AudioClip*> unique{clip.get()};
			size_t retained = clip->GetSamples().size_bytes();
			for (const auto& [id, voice] : Voices)
			{
				(void)id;
				if (unique.insert(voice->Clip.get()).second)
				{
					auto bytes = voice->Clip->GetSamples().size_bytes();
					if (bytes > 256 * 1024 * 1024 - retained)
						throw std::invalid_argument("Audio clip retention exceeds 256 MiB");
					retained += bytes;
				}
			}
			if (retained > 256 * 1024 * 1024)
				throw std::invalid_argument("Audio clip retention exceeds 256 MiB");
			if (NextVoice == std::numeric_limits<uint64_t>::max())
				throw std::overflow_error("Audio voice identity exhausted");
			auto voice = std::make_unique<Voice>();
			voice->Clip = std::move(clip);
			auto config = ma_audio_buffer_config_init(ma_format_f32, AudioClip::Channels, voice->Clip->GetFrameCount(),
													  voice->Clip->GetSamples().data(), nullptr);
			config.sampleRate = AudioClip::SampleRate;
			Require(ma_audio_buffer_init(&config, &voice->Buffer));
			voice->BufferReady = true;
			ma_uint32 flags = playback.Spatial ? 0 : MA_SOUND_FLAG_NO_SPATIALIZATION;
			Require(ma_sound_init_from_data_source(&Engine, &voice->Buffer, flags, nullptr, &voice->Sound));
			voice->SoundReady = true;
			ma_sound_set_volume(&voice->Sound, playback.Volume);
			ma_sound_set_looping(&voice->Sound, playback.Loop);
			ma_sound_set_position(&voice->Sound, playback.Position.x, playback.Position.y, playback.Position.z);
			auto id = NextVoice++;
			// Publish ownership before starting the voice. If starting fails, its
			// node and borrowed data source are removed together.
			auto [found, inserted] = Voices.emplace(id, std::move(voice));
			(void)inserted;
			try
			{
				if (!playback.StartPaused)
					Require(ma_sound_start(&found->second->Sound));
			}
			catch (...)
			{
				Voices.erase(found);
				throw;
			}
			return id;
		}
		void CollectFinished()
		{
			for (auto position = Voices.begin(); position != Voices.end();)
				if (ma_sound_at_end(&position->second->Sound))
					position = Voices.erase(position);
				else
					++position;
		}
		AudioOutput Output;
		bool OutputPaused;
		uint64_t ID, NextVoice = 1;
		ma_engine Engine{};
		std::map<uint64_t, std::unique_ptr<Voice>> Voices;
	};
	AudioEngine::AudioEngine(AudioOutput output, bool startPaused) : m_Impl(std::make_unique<Impl>(output, startPaused))
	{
	}
	AudioEngine::~AudioEngine() = default;
	void AudioEngine::SetOutputPaused(bool paused)
	{
		if (m_Impl->OutputPaused == paused)
			return;
		if (m_Impl->Output == AudioOutput::Device)
			Require(paused ? ma_engine_stop(&m_Impl->Engine) : ma_engine_start(&m_Impl->Engine));
		m_Impl->OutputPaused = paused;
	}
	bool AudioEngine::IsOutputPaused() const
	{
		return m_Impl->OutputPaused;
	}
	AudioVoice AudioEngine::Play(std::shared_ptr<const AudioClip> clip, AudioPlayback playback)
	{
		AudioVoice voice;
		voice.m_Voice = m_Impl->Play(std::move(clip), playback);
		voice.m_Engine = m_Impl->ID;
		return voice;
	}
	void AudioEngine::Stop(AudioVoice voice)
	{
		(void)m_Impl->Resolve(voice.m_Engine, voice.m_Voice);
		m_Impl->Voices.erase(voice.m_Voice);
	}
	void AudioEngine::Pause(AudioVoice voice)
	{
		Require(ma_sound_stop(&m_Impl->Resolve(voice.m_Engine, voice.m_Voice).Sound));
	}
	void AudioEngine::Resume(AudioVoice voice)
	{
		Require(ma_sound_start(&m_Impl->Resolve(voice.m_Engine, voice.m_Voice).Sound));
	}
	bool AudioEngine::IsPlaying(AudioVoice voice) const
	{
		if (voice.m_Engine != m_Impl->ID)
			return false;
		auto found = m_Impl->Voices.find(voice.m_Voice);
		return found != m_Impl->Voices.end() && ma_sound_is_playing(&found->second->Sound);
	}
	bool AudioEngine::HasVoice(AudioVoice voice) const
	{
		return voice.m_Engine == m_Impl->ID && m_Impl->Voices.contains(voice.m_Voice);
	}
	void AudioEngine::SetVolume(AudioVoice voice, float volume)
	{
		Volume(volume);
		ma_sound_set_volume(&m_Impl->Resolve(voice.m_Engine, voice.m_Voice).Sound, volume);
	}
	void AudioEngine::SetPosition(AudioVoice voice, glm::vec3 position)
	{
		Position(position);
		ma_sound_set_position(&m_Impl->Resolve(voice.m_Engine, voice.m_Voice).Sound, position.x, position.y,
							  position.z);
	}
	void AudioEngine::SetListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up)
	{
		ValidateAudioListener(position, forward, up);
		forward = glm::normalize(forward);
		up = glm::normalize(up);
		ma_engine_listener_set_position(&m_Impl->Engine, 0, position.x, position.y, position.z);
		ma_engine_listener_set_direction(&m_Impl->Engine, 0, forward.x, forward.y, forward.z);
		ma_engine_listener_set_world_up(&m_Impl->Engine, 0, up.x, up.y, up.z);
	}
	void ValidateAudioListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up)
	{
		Position(position);
		Position(forward);
		Position(up);
		double forwardLength = glm::length(glm::dvec3(forward)), upLength = glm::length(glm::dvec3(up));
		if (forwardLength < 1e-6 || upLength < 1e-6 ||
			glm::length(glm::cross(glm::dvec3(forward) / forwardLength, glm::dvec3(up) / upLength)) < 1e-6)
			throw std::invalid_argument("Audio listener requires independent forward/up vectors");
	}
	void AudioEngine::CollectFinished()
	{
		m_Impl->CollectFinished();
	}
	size_t AudioEngine::GetVoiceCount() const
	{
		return m_Impl->Voices.size();
	}
	void AudioEngine::Render(std::span<float> stereo)
	{
		if (m_Impl->Output != AudioOutput::Offline)
			throw std::logic_error("Manual mixing requires offline output");
		if (stereo.size() % AudioClip::Channels || stereo.size() / AudioClip::Channels > AudioClip::SampleRate)
			throw std::invalid_argument("Audio render requires stereo frames, at most one second");
		if (stereo.empty())
			return;
		std::fill(stereo.begin(), stereo.end(), 0.0f);
		if (m_Impl->OutputPaused)
			return;
		Require(
			ma_engine_read_pcm_frames(&m_Impl->Engine, stereo.data(), stereo.size() / AudioClip::Channels, nullptr));
	}
}
