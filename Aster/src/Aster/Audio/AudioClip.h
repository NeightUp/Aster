#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace Aster
{
	// Immutable interleaved stereo float PCM at 48 kHz. No device is needed.
	class AudioClip
	{
	public:
		static constexpr uint32_t SampleRate = 48000, Channels = 2;
		static constexpr size_t MaxFrames = SampleRate * 120;
		static std::shared_ptr<const AudioClip> FromPCM(std::span<const float> samples);
		static std::shared_ptr<const AudioClip> Decode(std::span<const uint8_t> encoded);
		std::span<const float> GetSamples() const
		{
			return m_Samples;
		}
		size_t GetFrameCount() const
		{
			return m_Samples.size() / Channels;
		}
		AudioClip(const AudioClip&) = delete;
		AudioClip& operator=(const AudioClip&) = delete;

	private:
		explicit AudioClip(std::vector<float> samples) : m_Samples(std::move(samples))
		{
		}
		std::vector<float> m_Samples;
	};
	std::shared_ptr<const AudioClip> LoadAudioClip(const std::filesystem::path& root, std::string_view asset);
}
