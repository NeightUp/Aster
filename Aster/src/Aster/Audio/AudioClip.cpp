#include "Aster/Audio/AudioClip.h"
#include "Aster/Assets/AssetPath.h"
#include <array>
#include <cmath>
#include <fstream>
#include <miniaudio.h>
#include <stdexcept>

namespace Aster
{
	std::shared_ptr<const AudioClip> AudioClip::FromPCM(std::span<const float> samples)
	{
		if (samples.empty() || samples.size() % Channels || samples.size() / Channels > MaxFrames)
			throw std::invalid_argument("Audio PCM must contain stereo frames within the 120-second limit");
		for (float sample : samples)
			if (!std::isfinite(sample) || std::abs(sample) > 16)
				throw std::invalid_argument("Audio samples must be finite and within +/-16");
		return std::shared_ptr<const AudioClip>(new AudioClip({samples.begin(), samples.end()}));
	}
	std::shared_ptr<const AudioClip> AudioClip::Decode(std::span<const uint8_t> encoded)
	{
		if (encoded.empty() || encoded.size() > 64 * 1024 * 1024)
			throw std::invalid_argument("Encoded audio must contain at most 64 MiB");
		struct Decoder
		{
			ma_decoder Value{};
			bool Initialized = false;
			~Decoder()
			{
				if (Initialized)
					ma_decoder_uninit(&Value);
			}
		} decoder;
		auto config = ma_decoder_config_init(ma_format_f32, Channels, SampleRate);
		if (ma_decoder_init_memory(encoded.data(), encoded.size(), &config, &decoder.Value) != MA_SUCCESS)
			throw std::invalid_argument("Cannot decode audio asset");
		decoder.Initialized = true;
		ma_uint64 length = 0;
		if (ma_decoder_get_length_in_pcm_frames(&decoder.Value, &length) != MA_SUCCESS)
			length = 0;
		if (length > MaxFrames)
			throw std::invalid_argument("Decoded audio exceeds 120 seconds");
		std::vector<float> samples;
		if (length)
			samples.reserve(static_cast<size_t>(length) * Channels);
		std::array<float, 4096 * Channels> block{};
		while (true)
		{
			ma_uint64 read = 0;
			auto result = ma_decoder_read_pcm_frames(&decoder.Value, block.data(), 4096, &read);
			if (result != MA_SUCCESS && result != MA_AT_END)
				throw std::invalid_argument("Audio decoding failed");
			if (read > 4096 || read > MaxFrames - samples.size() / Channels)
				throw std::invalid_argument("Decoded audio exceeds 120 seconds");
			samples.insert(samples.end(), block.begin(), block.begin() + static_cast<ptrdiff_t>(read * Channels));
			if (!read || result == MA_AT_END)
				break;
		}
		// Validate before publishing; the returned clip cannot later invalidate a
		// mixer's borrowed PCM pointer through mutation or reallocation.
		return FromPCM(samples);
	}
	std::shared_ptr<const AudioClip> LoadAudioClip(const std::filesystem::path& root, std::string_view asset)
	{
		auto path = ResolveAssetPath(root, asset);
		auto size = std::filesystem::file_size(path);
		if (size > 64 * 1024 * 1024)
			throw std::invalid_argument("Encoded audio exceeds 64 MiB");
		std::vector<uint8_t> encoded(static_cast<size_t>(size));
		std::ifstream input(path, std::ios::binary);
		if (!input.read(reinterpret_cast<char*>(encoded.data()), static_cast<std::streamsize>(size)) ||
			input.peek() != std::char_traits<char>::eof())
			throw std::invalid_argument("Cannot read stable audio asset");
		return AudioClip::Decode(encoded);
	}
}
