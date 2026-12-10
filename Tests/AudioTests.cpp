#include "Aster/Audio/AudioEngine.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Audio check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected audio rejection");
	}
	double Energy(std::span<const float> samples, size_t channel)
	{
		double sum = 0;
		for (size_t index = channel; index < samples.size(); index += 2)
			sum += std::abs(samples[index]);
		return sum / static_cast<double>(samples.size() / 2);
	}
}
int main(int argc, char** argv)
{
	try
	{
		Check(argc == 2);
		for (auto asset : {"Tone.wav", "MonoTone.wav"})
		{
			auto clip = Aster::LoadAudioClip(argv[1], asset);
			Check(clip->GetFrameCount() >= 4798 && clip->GetFrameCount() <= 4802);
			Check(Energy(clip->GetSamples(), 0) > 0.15 && Energy(clip->GetSamples(), 0) < 0.17);
			for (size_t index = 0; index < clip->GetSamples().size(); index += 2)
				Check(clip->GetSamples()[index] == clip->GetSamples()[index + 1]);
		}
		Reject([&] { Aster::LoadAudioClip(argv[1], "../Tone.wav"); });
		Reject([] { Aster::AudioClip::Decode({}); });
		std::vector<uint8_t> garbage(64, 0);
		Reject([&] { Aster::AudioClip::Decode(garbage); });
		std::vector<float> samples(4800 * 2, 0.25f);
		auto clip = Aster::AudioClip::FromPCM(samples);
		samples[0] = std::numeric_limits<float>::quiet_NaN();
		Reject([&] { Aster::AudioClip::FromPCM(samples); });
		samples[0] = 17;
		Reject([&] { Aster::AudioClip::FromPCM(samples); });
		Reject([&] { Aster::AudioClip::FromPCM(std::span(samples).first(3)); });
		Check(clip->GetSamples().front() == 0.25f); // immutable copy, not caller's buffer
		Aster::AudioEngine engine, foreign;
		auto voice = engine.Play(clip, {.Volume = 1, .Loop = true});
		Check(engine.IsPlaying(voice) && !foreign.IsPlaying(voice) && !engine.IsPlaying({}));
		std::vector<float> output(2048);
		Reject([&] { engine.Render(std::span(output).first(3)); });
		engine.Render({});
		engine.Render(output);
		Check(std::abs(Energy(output, 0) - 0.25) < 0.001);
		Check(std::abs(Energy(output, 1) - 0.25) < 0.001);
		engine.SetVolume(voice, 0.5f);
		engine.Render(output);
		Check(std::abs(Energy(output, 0) - 0.125) < 0.001);
		engine.Pause(voice);
		Check(!engine.IsPlaying(voice));
		engine.Render(output);
		Check(Energy(output, 0) < 1e-6);
		engine.Resume(voice);
		Check(engine.IsPlaying(voice));
		std::vector<float> fullSecond(48000 * 2);
		engine.Render(fullSecond);
		Check(std::abs(Energy(fullSecond, 0) - 0.125) < 0.001); // crosses the clip end repeatedly
		Reject([&] { foreign.Stop(voice); });
		Reject([&] { engine.SetVolume(voice, -1); });
		Reject([&] { engine.SetPosition(voice, {std::numeric_limits<float>::infinity(), 0, 0}); });
		engine.Stop(voice);
		Check(!engine.IsPlaying(voice) && engine.GetVoiceCount() == 0);
		Reject([&] { engine.Resume(voice); });
		engine.Render(output);
		Check(Energy(output, 0) < 1e-6);
		auto once = engine.Play(clip);
		engine.Render(fullSecond);
		engine.CollectFinished();
		Check(!engine.IsPlaying(once) && engine.GetVoiceCount() == 0);
		engine.SetListener({0, 0, 0}, {0, 0, -1}, {0, 1, 0});
		Reject([&] { engine.SetListener({0, 0, 0}, {0, 1, 0}, {0, 1, 0}); });
		auto spatial = engine.Play(clip, {.Volume = 1, .Loop = true, .Spatial = true, .Position = {5, 0, -1}});
		engine.Render(output);
		Check(Energy(output, 1) > Energy(output, 0) * 1.2);
		engine.SetPosition(spatial, {-5, 0, -1});
		engine.Render(output);
		engine.Render(output); // let spatial gain smoothing settle
		Check(Energy(output, 0) > Energy(output, 1) * 1.2);
		engine.Stop(spatial);
		for (size_t index = 0; index < 256; ++index)
			engine.Play(clip, {.Volume = 0, .Loop = true});
		Check(engine.GetVoiceCount() == 256);
		Reject([&] { engine.Play(clip); });
		Reject([&] { engine.Play(nullptr); });
		{
			std::vector<float> pattern(4800 * 2);
			for (size_t index = 0; index < pattern.size(); ++index)
				pattern[index] = static_cast<float>((index / 2) % 97) / 200;
			auto sequence = Aster::AudioClip::FromPCM(pattern);
			Aster::AudioEngine reference, paused(Aster::AudioOutput::Offline, true);
			const auto referenceVoice = reference.Play(sequence, {.Loop = true});
			const auto pausedVoice = paused.Play(sequence, {.Loop = true});
			Check(!reference.IsOutputPaused() && paused.IsOutputPaused() && paused.IsPlaying(pausedVoice));
			std::vector<float> expected(1024), actual(1024, 1);
			for (int round = 0; round < 3; ++round)
			{
				paused.SetOutputPaused(true);
				paused.SetOutputPaused(true);
				paused.Render(actual);
				Check(Energy(actual, 0) == 0 && paused.IsPlaying(pausedVoice));
				paused.SetOutputPaused(false);
				paused.SetOutputPaused(false);
				reference.Render(expected);
				paused.Render(actual);
				for (size_t index = 0; index < expected.size(); ++index)
					Check(std::abs(expected[index] - actual[index]) < 1e-6f);
			}
			paused.Pause(pausedVoice);
			paused.SetOutputPaused(true);
			paused.SetOutputPaused(false);
			Check(!paused.IsPlaying(pausedVoice) && reference.IsPlaying(referenceVoice));
			paused.Render(actual);
			Check(Energy(actual, 0) == 0);
		}
		std::cout
			<< "Device-free audio decode/resampling, mixing, loops, pause, spatialization and voice ownership passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
