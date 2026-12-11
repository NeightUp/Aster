#include "Aster/Assets/GltfJSON.h"
#include "Aster/Assets/ModelAsset.h"
#include "Aster/Assets/TangentGenerator.h"

#include <cgltf.h>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <new>
#include <stdexcept>
#include <string_view>

namespace Aster
{

	namespace
	{
		constexpr size_t MaxFileBytes = 64 * 1024 * 1024;
		constexpr size_t MaxBytes = 256 * 1024 * 1024;
		constexpr size_t MaxVertices = 1000000;
		constexpr size_t MaxIndices = 3000000;

		struct ImportContext
		{
			std::filesystem::path Root;
			size_t Allocated = 0;
			size_t Read = 0;
		};

		struct alignas(std::max_align_t) Allocation
		{
			size_t Bytes;
		};

		std::filesystem::path UTF8Path(std::string_view value)
		{
			std::u8string encoded;
			encoded.reserve(value.size());
			for (char byte : value)
				encoded.push_back(static_cast<char8_t>(static_cast<unsigned char>(byte)));
			return std::filesystem::path(encoded);
		}

		void* Allocate(void* user, cgltf_size size)
		{
			auto& context = *static_cast<ImportContext*>(user);
			if (size > MaxBytes - context.Allocated)
				return nullptr;
			auto* allocation = static_cast<Allocation*>(std::malloc(sizeof(Allocation) + size));
			if (!allocation)
				return nullptr;
			allocation->Bytes = size;
			context.Allocated += size;
			return allocation + 1;
		}

		void Free(void* user, void* pointer)
		{
			if (!pointer)
				return;
			auto& context = *static_cast<ImportContext*>(user);
			auto* allocation = static_cast<Allocation*>(pointer) - 1;
			context.Allocated -= allocation->Bytes;
			std::free(allocation);
		}

		std::filesystem::path ContainedPath(const ImportContext& context, const std::filesystem::path& path)
		{
			auto resolved = std::filesystem::weakly_canonical(path);
			auto relative = resolved.lexically_relative(context.Root);
			if (relative.empty() || relative.is_absolute() || *relative.begin() == "..")
				throw std::invalid_argument("Asset resource escapes its source directory");
			return resolved;
		}

		cgltf_result ReadFile(const cgltf_memory_options* memory, const cgltf_file_options* options, const char* path,
							  cgltf_size* size, void** data)
		{
			void* allocation = nullptr;
			try
			{
				auto& context = *static_cast<ImportContext*>(options->user_data);
				auto resolved = ContainedPath(context, UTF8Path(path));
				auto bytes = std::filesystem::file_size(resolved);
				if (bytes == 0 || bytes > MaxFileBytes || bytes > MaxBytes - context.Read || (size && *size > bytes))
					return cgltf_result_data_too_short;
				std::ifstream input(resolved, std::ios::binary);
				if (!input)
					return cgltf_result_file_not_found;
				allocation = memory->alloc_func(memory->user_data, static_cast<size_t>(bytes));
				if (!allocation)
					return cgltf_result_out_of_memory;
				if (!input.read(static_cast<char*>(allocation), static_cast<std::streamsize>(bytes)))
				{
					memory->free_func(memory->user_data, allocation);
					return cgltf_result_io_error;
				}
				context.Read += static_cast<size_t>(bytes);
				*size = static_cast<size_t>(bytes);
				*data = allocation;
				return cgltf_result_success;
			}
			catch (...)
			{
				if (allocation)
					memory->free_func(memory->user_data, allocation);
				return cgltf_result_io_error;
			}
		}

		void ReleaseFile(const cgltf_memory_options* memory, const cgltf_file_options*, void* data)
		{
			memory->free_func(memory->user_data, data);
		}

		void Require(cgltf_result result, const char* operation)
		{
			if (result != cgltf_result_success)
				throw std::invalid_argument(std::string("glTF ") + operation + " failed (code " +
											std::to_string(result) + ")");
		}

		void Finite(float value)
		{
			if (!std::isfinite(value))
				throw std::invalid_argument("glTF contains a non-finite value");
		}

		void ValidateResourceURI(std::string_view uri)
		{
			if (uri.starts_with("data:"))
				return;
			auto hex = [](char character)
			{
				if (character >= '0' && character <= '9')
					return character - '0';
				if (character >= 'a' && character <= 'f')
					return character - 'a' + 10;
				if (character >= 'A' && character <= 'F')
					return character - 'A' + 10;
				return -1;
			};
			for (size_t index = 0; index < uri.size(); ++index)
			{
				if (uri[index] != '%')
					continue;
				if (uri.size() - index < 3)
					throw std::invalid_argument("Malformed percent escape in glTF resource URI");
				const int high = hex(uri[index + 1]), low = hex(uri[index + 2]);
				if (high < 0 || low < 0)
					throw std::invalid_argument("Malformed percent escape in glTF resource URI");
				if (high == 0 && low == 0)
					throw std::invalid_argument("glTF resource URI must not decode to a NUL byte");
				index += 2;
			}
		}

		void DecodeStrings(cgltf_data& data)
		{
			auto decode = [](char* text)
			{
				if (!text)
					return;
				// Unicode escapes were normalized to UTF-8 before cgltf parsed its
				// keys. Only ASCII JSON escapes remain; cgltf's UCS-2 helper is not
				// used on surrogate pairs. These owned buffers can only shrink.
				const auto bytes = cgltf_decode_string(text);
				if (std::string_view(text, bytes).find('\0') != std::string_view::npos)
					throw std::invalid_argument("glTF strings must not contain NUL bytes");
			};
			for (size_t index = 0; index < data.buffers_count; ++index)
				decode(data.buffers[index].uri);
			for (size_t index = 0; index < data.images_count; ++index)
			{
				decode(data.images[index].uri);
				decode(data.images[index].mime_type);
				decode(data.images[index].name);
			}
			for (size_t index = 0; index < data.materials_count; ++index)
				decode(data.materials[index].name);
			for (size_t index = 0; index < data.meshes_count; ++index)
				decode(data.meshes[index].name);
			for (size_t index = 0; index < data.nodes_count; ++index)
				decode(data.nodes[index].name);
			for (size_t index = 0; index < data.extensions_required_count; ++index)
				decode(data.extensions_required[index]);
		}

		void Preflight(const cgltf_data& data)
		{
			if (data.meshes_count > 100000 || data.nodes_count > 100000 || data.images_count > 4096 ||
				data.materials_count > 100000)
				throw std::invalid_argument("glTF object count limit exceeded");
			// Validate before cgltf's buffer loader or the image adapter decodes a
			// URI into a C filename. Otherwise %00 silently aliases an existing file.
			for (size_t index = 0; index < data.buffers_count; ++index)
				if (data.buffers[index].uri)
					ValidateResourceURI(data.buffers[index].uri);
			for (size_t index = 0; index < data.images_count; ++index)
				if (data.images[index].uri)
					ValidateResourceURI(data.images[index].uri);
			for (size_t index = 0; index < data.extensions_required_count; ++index)
			{
				std::string extension = data.extensions_required[index];
				if (extension != "KHR_materials_unlit" && extension != "KHR_texture_transform")
					throw std::invalid_argument("Unsupported required glTF extension: " + extension);
			}
			if (data.skins_count || data.animations_count)
				throw std::invalid_argument("Animated/skinned glTF assets are not supported yet");
			for (size_t index = 0; index < data.nodes_count; ++index)
			{
				size_t depth = 0;
				for (const auto* node = &data.nodes[index]; node; node = node->parent)
					if (++depth > 256)
						throw std::invalid_argument("glTF node hierarchy is cyclic or exceeds depth 256");
			}
			for (size_t index = 0; index < data.buffer_views_count; ++index)
			{
				const auto& view = data.buffer_views[index];
				if (!view.buffer || view.has_meshopt_compression || view.offset > view.buffer->size ||
					view.size > view.buffer->size - view.offset)
					throw std::invalid_argument("Invalid or compressed glTF buffer view");
			}
			for (size_t index = 0; index < data.accessors_count; ++index)
			{
				const auto& accessor = data.accessors[index];
				size_t element = cgltf_calc_size(accessor.type, accessor.component_type);
				if (accessor.is_sparse || !accessor.buffer_view || element == 0 || accessor.count == 0 ||
					accessor.count > MaxIndices)
					throw std::invalid_argument("Invalid or unsupported sparse glTF accessor");
				size_t available = accessor.buffer_view->size;
				if (accessor.offset > available || element > available - accessor.offset || accessor.stride < element ||
					accessor.count - 1 > (available - accessor.offset - element) / accessor.stride)
					throw std::invalid_argument("glTF accessor exceeds buffer view bounds");
			}
		}

		std::optional<MaterialTexture> TextureView(const cgltf_texture_view& view, const cgltf_data& data)
		{
			if (!view.texture)
				return {};
			MaterialTexture result;
			result.Texture = static_cast<size_t>(view.texture - data.textures);
			result.TexCoord = view.texcoord;
			result.Scale = view.scale;
			if (view.has_transform)
			{
				result.Offset = glm::make_vec2(view.transform.offset);
				result.UVScale = glm::make_vec2(view.transform.scale);
				result.Rotation = view.transform.rotation;
				if (view.transform.has_texcoord)
					result.TexCoord = view.transform.texcoord;
			}
			if (result.TexCoord < 0 || result.TexCoord > 1)
				throw std::invalid_argument("Only glTF UV sets 0 and 1 are supported");
			Finite(result.Scale);
			Finite(result.Rotation);
			for (int index = 0; index < 2; ++index)
			{
				Finite(result.Offset[index]);
				Finite(result.UVScale[index]);
			}
			return result;
		}

		MeshPrimitive ImportPrimitive(const cgltf_primitive& source, const cgltf_data& data, size_t& vertexCount,
									  size_t& indexCount)
		{
			if (source.type != cgltf_primitive_type_triangles || source.targets_count ||
				source.has_draco_mesh_compression)
				throw std::invalid_argument("Only uncompressed static glTF triangle primitives are supported");
			const auto* positions = cgltf_find_accessor(&source, cgltf_attribute_type_position, 0);
			if (!positions || positions->type != cgltf_type_vec3 ||
				positions->component_type != cgltf_component_type_r_32f)
				throw std::invalid_argument("glTF primitive requires float VEC3 positions");
			if (positions->count > MaxVertices - vertexCount)
				throw std::invalid_argument("glTF vertex limit exceeded");
			vertexCount += positions->count;
			MeshPrimitive result;
			result.Vertices.resize(positions->count);
			if (source.material)
				result.Material = static_cast<size_t>(source.material - data.materials);
			const auto* normals = cgltf_find_accessor(&source, cgltf_attribute_type_normal, 0);
			const auto* tangents = cgltf_find_accessor(&source, cgltf_attribute_type_tangent, 0);
			const auto* colors = cgltf_find_accessor(&source, cgltf_attribute_type_color, 0);
			result.HasTangents = normals && tangents;
			auto read = [](const cgltf_accessor* accessor, size_t vertex, float* destination, size_t components,
						   cgltf_type type)
			{
				if (accessor &&
					(accessor->type != type || !cgltf_accessor_read_float(accessor, vertex, destination, components)))
					throw std::invalid_argument("Invalid glTF vertex attribute");
				for (size_t component = 0; component < components; ++component)
					Finite(destination[component]);
			};
			for (size_t index = 0; index < positions->count; ++index)
			{
				auto& vertex = result.Vertices[index];
				read(positions, index, glm::value_ptr(vertex.Position), 3, cgltf_type_vec3);
				read(normals, index, glm::value_ptr(vertex.Normal), 3, cgltf_type_vec3);
				read(tangents, index, glm::value_ptr(vertex.Tangent), 4, cgltf_type_vec4);
				if (colors)
					read(colors, index, glm::value_ptr(vertex.Color), colors->type == cgltf_type_vec3 ? 3 : 4,
						 colors->type == cgltf_type_vec3 ? cgltf_type_vec3 : cgltf_type_vec4);
				for (int uv = 0; uv < 2; ++uv)
					read(cgltf_find_accessor(&source, cgltf_attribute_type_texcoord, uv), index,
						 glm::value_ptr(vertex.TexCoords[static_cast<size_t>(uv)]), 2, cgltf_type_vec2);
			}
			size_t count = source.indices ? source.indices->count : positions->count;
			if (count % 3 || count > MaxIndices - indexCount)
				throw std::invalid_argument("Invalid glTF triangle index count");
			indexCount += count;
			result.Indices.reserve(count);
			for (size_t index = 0; index < count; ++index)
			{
				size_t value = source.indices ? cgltf_accessor_read_index(source.indices, index) : index;
				if (value >= result.Vertices.size())
					throw std::invalid_argument("glTF vertex index is out of range");
				result.Indices.push_back(static_cast<uint32_t>(value));
			}
			if (!normals)
			{
				// glTF requires flat normals when NORMAL is absent, so split shared vertices.
				if (count > MaxVertices - (vertexCount - result.Vertices.size()))
					throw std::invalid_argument("Generated glTF vertex limit exceeded");
				vertexCount = vertexCount - result.Vertices.size() + count;
				std::vector<MeshVertex> flat;
				flat.reserve(count);
				for (size_t triangle = 0; triangle < count; triangle += 3)
				{
					auto a = result.Vertices[result.Indices[triangle]],
						 b = result.Vertices[result.Indices[triangle + 1]],
						 c = result.Vertices[result.Indices[triangle + 2]];
					auto normal = glm::cross(b.Position - a.Position, c.Position - a.Position);
					float length = glm::length(normal);
					Finite(length);
					normal = length > 1e-12f ? normal / length : glm::vec3(0, 1, 0);
					a.Normal = b.Normal = c.Normal = normal;
					flat.push_back(a);
					flat.push_back(b);
					flat.push_back(c);
				}
				result.Vertices = std::move(flat);
				for (auto& vertex : result.Vertices)
					vertex.Tangent = {1, 0, 0, 1};
				for (size_t index = 0; index < count; ++index)
					result.Indices[index] = static_cast<uint32_t>(index);
			}
			if (source.material)
			{
				auto normalTexture = TextureView(source.material->normal_texture, data);
				if (normalTexture && !source.material->unlit && !result.HasTangents)
				{
					if (!cgltf_find_accessor(&source, cgltf_attribute_type_texcoord, normalTexture->TexCoord))
						throw std::invalid_argument("Normal-mapped primitive is missing its UV set");
					auto previousCount = result.Vertices.size();
					result =
						GenerateTangents(result, normalTexture->TexCoord, MaxVertices - (vertexCount - previousCount));
					vertexCount = vertexCount - previousCount + result.Vertices.size();
				}
			}
			return result;
		}
	}

	ModelAsset GltfImporter::Import(const std::filesystem::path& path)
	{
		auto sourcePath = std::filesystem::canonical(path);
		ImportContext context{sourcePath.parent_path()};
		cgltf_options options{};
		options.memory = {Allocate, Free, &context};
		options.file = {ReadFile, ReleaseFile, &context};
		auto sourceUTF8 = sourcePath.u8string();
		std::string source(sourceUTF8.begin(), sourceUTF8.end());
		void* fileBytes = nullptr;
		size_t fileSize = 0;
		Require(ReadFile(&options.memory, &options.file, source.c_str(), &fileSize, &fileBytes), "source read");
		auto releaseInput = [&](void* bytes) { Free(&context, bytes); };
		std::unique_ptr<void, decltype(releaseInput)> input(fileBytes, releaseInput);
		{
			const auto canonical =
				Detail::CanonicalizeGltfSource(std::string_view(static_cast<const char*>(input.get()), fileSize));
			auto* bytes = Allocate(&context, canonical.size());
			if (!bytes)
				throw std::bad_alloc();
			std::memcpy(bytes, canonical.data(), canonical.size());
			input.reset(bytes);
			fileSize = canonical.size();
		}
		cgltf_data* raw = nullptr;
		Require(cgltf_parse(&options, input.get(), fileSize, &raw), "parse");
		std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
		DecodeStrings(*data);
		Preflight(*data);
		Require(cgltf_load_buffers(&options, data.get(), source.c_str()), "buffer load");
		for (size_t index = 0; index < data->buffers_count; ++index)
			if (!data->buffers[index].data)
				throw std::invalid_argument("glTF buffer has no data");
		Require(cgltf_validate(data.get()), "validation");
		ModelAsset result;
		size_t imageBytes = 0;
		for (size_t index = 0; index < data->images_count; ++index)
		{
			const auto& image = data->images[index];
			ImageAsset output;
			output.Name = image.name ? image.name : "";
			output.MimeType = image.mime_type ? image.mime_type : "";
			if (image.buffer_view)
			{
				if (image.buffer_view->size > MaxFileBytes || image.buffer_view->size > MaxBytes - imageBytes)
					throw std::invalid_argument("Encoded image budget exceeded");
				const auto* bytes = cgltf_buffer_view_data(image.buffer_view);
				output.EncodedData.assign(bytes, bytes + image.buffer_view->size);
			}
			else if (image.uri)
			{
				std::string uri = image.uri;
				void* bytes = nullptr;
				size_t size = 0;
				if (uri.starts_with("data:"))
				{
					auto comma = uri.find(',');
					if (comma == std::string::npos || comma < 12 || uri.substr(comma - 7, 7) != ";base64")
						throw std::invalid_argument("Image data URI must use base64");
					output.MimeType = uri.substr(5, comma - 12);
					auto encoded = uri.substr(comma + 1);
					if (encoded.empty() || encoded.size() % 4)
						throw std::invalid_argument("Invalid image base64 length");
					size = encoded.size() / 4 * 3 - static_cast<size_t>(encoded.back() == '=') -
						   static_cast<size_t>(encoded[encoded.size() - 2] == '=');
					if (size > MaxFileBytes || size > MaxBytes - imageBytes)
						throw std::invalid_argument("Encoded image budget exceeded");
					Require(cgltf_load_buffer_base64(&options, size, encoded.c_str(), &bytes), "image decode");
				}
				else
				{
					if (uri.find(':') != std::string::npos)
						throw std::invalid_argument("Remote image URIs are not supported");
					uri.resize(cgltf_decode_uri(uri.data()));
					auto resourcePath = (context.Root / UTF8Path(uri)).u8string();
					std::string resource(resourcePath.begin(), resourcePath.end());
					Require(ReadFile(&options.memory, &options.file, resource.c_str(), &size, &bytes), "image read");
				}
				auto release = [&](void* pointer) { Free(&context, pointer); };
				std::unique_ptr<void, decltype(release)> owned(bytes, release);
				if (size > MaxBytes - imageBytes)
					throw std::invalid_argument("Encoded image budget exceeded");
				auto* begin = static_cast<const uint8_t*>(bytes);
				output.EncodedData.assign(begin, begin + size);
			}
			else
				throw std::invalid_argument("glTF image has no source");
			imageBytes += output.EncodedData.size();
			output.Pixels = ImageDecoder::Decode(output.EncodedData);
			if (output.Pixels.RGBA.size() > MaxBytes - imageBytes)
				throw std::invalid_argument("Decoded image budget exceeded");
			imageBytes += output.Pixels.RGBA.size();
			result.Images.push_back(std::move(output));
		}
		for (size_t index = 0; index < data->textures_count; ++index)
		{
			const auto& texture = data->textures[index];
			if (!texture.image)
				throw std::invalid_argument("Texture requires a core glTF image source");
			TextureAsset output;
			output.Image = static_cast<size_t>(texture.image - data->images);
			if (texture.sampler)
			{
				if (texture.sampler->min_filter)
					output.MinFilter = texture.sampler->min_filter;
				if (texture.sampler->mag_filter)
					output.MagFilter = texture.sampler->mag_filter;
				output.WrapS = texture.sampler->wrap_s;
				output.WrapT = texture.sampler->wrap_t;
			}
			output.Validate();
			result.Textures.push_back(output);
		}
		for (size_t index = 0; index < data->materials_count; ++index)
		{
			const auto& material = data->materials[index];
			MaterialAsset output;
			output.Name = material.name ? material.name : "";
			output.BaseColor = glm::make_vec4(material.pbr_metallic_roughness.base_color_factor);
			output.Metallic = material.pbr_metallic_roughness.metallic_factor;
			output.Roughness = material.pbr_metallic_roughness.roughness_factor;
			output.Emissive = glm::make_vec3(material.emissive_factor);
			output.AlphaCutoff = material.alpha_cutoff;
			output.AlphaMode = static_cast<MaterialAlphaMode>(material.alpha_mode);
			output.DoubleSided = material.double_sided != 0;
			output.Unlit = material.unlit != 0;
			for (int channel = 0; channel < 4; ++channel)
			{
				Finite(output.BaseColor[channel]);
				if (output.BaseColor[channel] < 0 || output.BaseColor[channel] > 1)
					throw std::invalid_argument("Base color factor outside [0,1]");
			}
			Finite(output.Metallic);
			Finite(output.Roughness);
			Finite(output.AlphaCutoff);
			for (int channel = 0; channel < 3; ++channel)
				Finite(output.Emissive[channel]);
			if (output.Metallic < 0 || output.Metallic > 1 || output.Roughness < 0 || output.Roughness > 1)
				throw std::invalid_argument("Metallic/roughness outside [0,1]");
			output.BaseColorTexture = TextureView(material.pbr_metallic_roughness.base_color_texture, *data);
			output.MetallicRoughnessTexture =
				TextureView(material.pbr_metallic_roughness.metallic_roughness_texture, *data);
			output.NormalTexture = TextureView(material.normal_texture, *data);
			output.OcclusionTexture = TextureView(material.occlusion_texture, *data);
			output.EmissiveTexture = TextureView(material.emissive_texture, *data);
			output.Validate();
			result.Materials.push_back(std::move(output));
		}
		size_t vertices = 0, indices = 0;
		for (size_t mesh = 0; mesh < data->meshes_count; ++mesh)
		{
			MeshAsset output;
			output.Name = data->meshes[mesh].name ? data->meshes[mesh].name : "";
			for (size_t primitive = 0; primitive < data->meshes[mesh].primitives_count; ++primitive)
				output.Primitives.push_back(
					ImportPrimitive(data->meshes[mesh].primitives[primitive], *data, vertices, indices));
			result.Meshes.push_back(std::move(output));
		}
		for (size_t index = 0; index < data->nodes_count; ++index)
		{
			const auto& node = data->nodes[index];
			ModelNode output;
			output.Name = node.name ? node.name : "";
			if (node.has_mesh_gpu_instancing)
				throw std::invalid_argument("GPU glTF instancing extension is not supported yet");
			if (node.mesh)
				output.Mesh = static_cast<size_t>(node.mesh - data->meshes);
			if (node.parent)
				output.Parent = static_cast<size_t>(node.parent - data->nodes);
			cgltf_node_transform_local(&node, glm::value_ptr(output.LocalTransform));
			cgltf_node_transform_world(&node, glm::value_ptr(output.WorldTransform));
			for (int column = 0; column < 4; ++column)
				for (int row = 0; row < 4; ++row)
				{
					Finite(output.LocalTransform[column][row]);
					Finite(output.WorldTransform[column][row]);
				}
			result.Nodes.push_back(std::move(output));
		}
		if (data->scene)
			for (size_t index = 0; index < data->scene->nodes_count; ++index)
				result.SceneRoots.push_back(static_cast<size_t>(data->scene->nodes[index] - data->nodes));
		else
			for (size_t index = 0; index < result.Nodes.size(); ++index)
				if (!result.Nodes[index].Parent)
					result.SceneRoots.push_back(index);
		return result;
	}

}
