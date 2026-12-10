#pragma once
#include "Aster/Audio/AudioEngine.h"
#include "Aster/Audio/AudioSourceComponent.h"

namespace Aster
{
	// Scene must outlive this single-threaded adapter. Asset cache is local to
	// its fixed root. The engine/device is created lazily on first synchronization
	// of a source. Recreate the world to reload changed files or recover a fault.
	class AudioWorld
	{
	public:
		AudioWorld(Scene& scene, std::filesystem::path root, AudioOutput output = AudioOutput::Offline);
		~AudioWorld();
		AudioWorld(const AudioWorld&) = delete;
		AudioWorld& operator=(const AudioWorld&) = delete;
		void Synchronize();
		void Play(Entity entity); // Restarts from the beginning.
		void Stop(Entity entity);
		void Pause(Entity entity);
		void Resume(Entity entity);
		bool IsPlaying(Entity entity) const;
		void SetListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up);
		// Applies to a lazily created engine too, without starting a paused device.
		void SetOutputPaused(bool paused);
		bool IsOutputPaused() const;
		// Irrecoverable host failure: release all voices/device immediately and
		// reject later audio commands. Recreate the world to recover. Never throws.
		void SilenceOnFault() noexcept;
		void Render(std::span<float> stereo); // Offline output only.
		size_t GetVoiceCount() const;
		size_t GetClipCount() const;

	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
	};
}
