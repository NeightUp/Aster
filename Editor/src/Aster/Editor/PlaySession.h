#pragma once
#include "Aster/Audio/AudioEngine.h"
#include "Aster/Editor/SceneDocument.h"
#include "Aster/Input/InputState.h"
#include "Aster/Physics/FixedStepClock.h"
#include <filesystem>

namespace Aster
{
	enum class PlayState
	{
		Stopped,
		Running,
		Paused,
		Faulted
	};
	// Editor-thread simulation on an isolated UUID-preserving scene clone. Never
	// writes the authoring document. Optional input must outlive the session and
	// is consumed after each successful tick. Audio defaults to device-free mixing;
	// device preview is explicit and uses the backend's internal mixing thread.
	class PlaySession
	{
	public:
		PlaySession();
		~PlaySession(); // Releases resources; call Stop for OnDestroy callbacks.
		PlaySession(const PlaySession&) = delete;
		PlaySession& operator=(const PlaySession&) = delete;
		void Start(const SceneDocument& document, const std::filesystem::path& root, InputState* input = nullptr,
				   AudioOutput audioOutput = AudioOutput::Offline);
		void Stop(); // Discards the clone even if an OnDestroy callback fails.
		void SetPaused(bool paused);
		FixedStepResult Advance(double elapsed);
		void Step(); // Exactly one tick, only while paused.
		// One paused tick with an explicit input snapshot. Requires the input
		// service supplied to Start. Restores that service even if gameplay faults;
		// the caller's snapshot is copied and never retained or consumed.
		void Step(const InputState& input);
		PlayState GetState() const;
		const Scene* GetScene() const; // Expires on Stop/destruction; requery handles by UUID.
		uint64_t GetTickCount() const;
		AudioOutput GetAudioOutput() const; // Offline when stopped; no device is retained.
		// Control revision changes on start/pause/resume/step/stop/fault. Automatic
		// running ticks leave it stable so a running session can be paused reliably.
		UUID GetRevision() const
		{
			return m_Revision;
		}

	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
		UUID m_Revision = UUID::Generate();
	};
}
