#pragma once
#include <string>
#include <string_view>

namespace Aster::Detail
{
	// Owned UTF-8 JSON/GLB input for cgltf. Validates JSON and resolves Unicode
	// escapes before cgltf interprets property names. Rejects NUL strings,
	// malformed UTF-8/surrogates, depth >256 and source/output >64 MiB. GLB binary
	// chunks are preserved; only its JSON chunk and length fields are rewritten.
	std::string CanonicalizeGltfSource(std::string_view source);
}
