#pragma once
#include "Aster/Audio/AudioClip.h"
#include <glm/glm.hpp>

namespace Aster
{
	void ValidateAudioListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up);
	class AudioEngine;
	class AudioVoice
	{
	public:
		AudioVoice() = default;
		bool operator==(const AudioVoice&) const = default;

	private:
		friend class AudioEngine;
		uint64_t m_Engine = 0, m_Voice = 0;
	};
	enum class AudioOutput
	{
		Offline,
		Device
	};
	struct AudioPlayback
	{
		float Volume = 1;
		bool Loop = false, Spatial = false, StartPaused = false;
		glm::vec3 Position{0};
	};
	// Single control thread; the device's internal mixing thread never sees scene
	// data. Offline mode performs identical mixing when Render is called.
	class AudioEngine
	{
	public:
		explicit AudioEngine(AudioOutput output = AudioOutput::Offline, bool startPaused = false);
		~AudioEngine();
		AudioEngine(const AudioEngine&) = delete;
		AudioEngine& operator=(const AudioEngine&) = delete;
		AudioVoice Play(std::shared_ptr<const AudioClip> clip, AudioPlayback playback = {});
		void Stop(AudioVoice voice); // Releases the voice; subsequent commands reject it.
		void Pause(AudioVoice voice);
		void Resume(AudioVoice voice);
		bool IsPlaying(AudioVoice voice) const; // false for stale/foreign/default voices
		bool HasVoice(AudioVoice voice) const;
		void SetVolume(AudioVoice voice, float volume);
		void SetPosition(AudioVoice voice, glm::vec3 position);
		void SetListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up);
		// Master transport pause preserves individual voice state and playheads.
		// Device mode stops/starts the mixing device; offline Render emits silence
		// without advancing while paused. Calls stay on the control thread.
		void SetOutputPaused(bool paused);
		bool IsOutputPaused() const;
		void CollectFinished();
		size_t GetVoiceCount() const;
		void Render(std::span<float> stereo); // Offline only, at most one second/call.
	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
	};
}
