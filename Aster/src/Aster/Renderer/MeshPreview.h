#pragma once

#include "Aster/Assets/EnvironmentMap.h"
#include "Aster/Assets/ModelAsset.h"
#include "Aster/Scene/SceneLighting.h"

#include <nvrhi/nvrhi.h>

#include <map>
#include <span>
#include <tuple>

namespace Aster
{
	class EnvironmentTextures;

	// Linear HDR material pass for asset previews and explicit scene mesh instances.
	// Draw targets RGBA16F; apply ToneMapper once after all scene meshes.
	// The owning Vulkan context outlives all resources.
	class MeshPreview
	{
	public:
		struct MeshInstance
		{
			size_t MeshIndex = 0;
			glm::mat4 World{1};
		};
		struct DrawItem
		{
			size_t PrimitiveIndex = 0;
			glm::mat4 World{1};
			double Depth = 0;
			bool Blended = false;
		};
		// Owned CPU draw metadata with preview-local primitive indices. Collect on
		// the renderer thread; this preview must outlive DrawItems. Sort metadata is
		// advisory: actual material/pipeline state is always taken from the preview.
		std::vector<DrawItem> CollectDrawItems(std::span<const MeshInstance> meshes,
											   const glm::mat4& viewProjection) const;
		// Color pass in supplied order. Caller draws opaque first and blended items
		// back-to-front across previews. No sorting or depth writes for blended items.
		void DrawItems(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, std::span<const DrawItem> items,
					   const glm::mat4& viewProjection, glm::vec3 cameraPosition);
		MeshPreview(nvrhi::IDevice* device, const ModelAsset& model, bool useAssetHierarchy = true);
		void SetDirectionalLights(std::span<const DirectionalLight> lights);
		// Retains the D32 array and copies up to four public camera matrices in
		// light order. Null plus an empty span disables shadow reception.
		void SetShadows(nvrhi::ITexture* shadows, std::span<const glm::mat4> matrices);
		// Retains an optional R8 visibility image; null restores full ambient light.
		void SetAmbientOcclusion(nvrhi::ITexture* occlusion);
		// Copies diffuse coefficients and retains optional specular textures. Source
		// owners need not span Draw. Null textures select diffuse-only lighting.
		void SetEnvironment(const EnvironmentMap* environment, float intensity = 1, float rotation = 0,
							const EnvironmentTextures* textures = nullptr);
		void Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, const glm::mat4& viewProjection,
				  glm::vec3 cameraPosition = {0, 0, 5});
		void DrawMesh(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, size_t meshIndex,
					  const glm::mat4& world, const glm::mat4& viewProjection, glm::vec3 cameraPosition);
		void DrawMeshes(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
						std::span<const MeshInstance> meshes, const glm::mat4& viewProjection,
						glm::vec3 cameraPosition);
		void DrawShadowMeshes(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
							  std::span<const MeshInstance> meshes, const glm::mat4& viewProjection);
		void DrawDepthMeshes(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
							 std::span<const MeshInstance> meshes, const glm::mat4& viewProjection);
		glm::mat4 GetPreviewCamera(float aspect) const;
		glm::vec3 GetPreviewCameraPosition(float aspect) const;

	private:
		struct Primitive
		{
			nvrhi::BufferHandle Vertices, Indices, Constants;
			uint32_t IndexCount = 0;
			MaterialAsset Material;
			nvrhi::BindingSetHandle Bindings, ShadowBindings;
			glm::vec3 Minimum{0}, Maximum{0};
		};
		using Instance = DrawItem;
		void DescribeDrawItems(std::span<DrawItem> items, const glm::mat4& viewProjection) const;
		void DrawInstances(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
						   const glm::mat4& viewProjection, glm::vec3 cameraPosition,
						   std::span<const Instance> instances, bool shadow = false, bool depthBias = true);
		void DrawMeshBatch(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
						   std::span<const MeshInstance> meshes, const glm::mat4& viewProjection,
						   glm::vec3 cameraPosition, bool shadow, bool depthBias = true);
		nvrhi::DeviceHandle m_Device;
		nvrhi::ShaderHandle m_VertexShader, m_FragmentShader, m_ShadowFragmentShader;
		nvrhi::InputLayoutHandle m_InputLayout;
		nvrhi::BindingLayoutHandle m_BindingLayout, m_ShadowLayout;
		nvrhi::BufferHandle m_FrameConstants;
		std::array<glm::vec4, MaxDirectionalLights> m_LightDirections{{{0.35f, 0.75f, 1, 0}}};
		std::array<glm::vec4, MaxDirectionalLights> m_LightRadiance{{{3, 3, 3, 0}}};
		size_t m_LightCount = 1;
		nvrhi::TextureHandle m_EmptyShadows, m_Shadows;
		std::array<glm::mat4, MaxDirectionalLights> m_ShadowMatrices{};
		size_t m_ShadowCount = 0;
		nvrhi::TextureHandle m_AmbientTexture;
		bool m_AmbientEnabled = false;
		glm::vec4 m_Environment{0, 1, 0, 1};
		glm::vec4 m_SpecularInfo{0};
		nvrhi::TextureHandle m_BlackEnvironment, m_Specular, m_BRDF;
		std::array<glm::vec4, 9> m_Diffuse{};
		std::vector<nvrhi::TextureHandle> m_Textures;
		std::vector<nvrhi::SamplerHandle> m_Samplers;
		std::map<std::tuple<nvrhi::Format, nvrhi::Format, bool, bool, bool, bool>, nvrhi::GraphicsPipelineHandle>
			m_Pipelines;
		std::vector<Primitive> m_Primitives;
		std::vector<size_t> m_MeshOffsets;
		std::vector<Instance> m_Instances;
		glm::vec3 m_Center{0};
		float m_Radius = 1;
	};

}
