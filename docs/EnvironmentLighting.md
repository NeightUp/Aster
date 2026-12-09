# HDR environment preparation

`EnvironmentMap` owns decoded linear HDR radiance and prepares nine real spherical
harmonic coefficients for diffuse lighting. Scene authoring and GPU diffuse
lighting, split-sum specular IBL and a perspective HDR sky are implemented.
Decode Radiance HDR bytes with `ImageDecoder::DecodeHDR`, then pass the
owned pixels to its constructor. No image flip or gamma conversion is performed.

The lat-long convention is +Y up, +X at u=0.5, +Z at u=0.75, with the seam at -X.
Rows run north to south. Radiance sampling uses bilinear filtering, horizontal
wrap and vertical clamp. Owned lower-resolution mips use spherical texel area
weights, including odd dimensions, and fractional LOD sampling is trilinear.
The cache payload budget includes these mips. Directions need not be unit length
but must be finite and nonzero. The asset is noncopyable and nonmovable; share an immutable owner
when needed. Const sampling is safe concurrently after construction.

Add one `Environment` component in the inspector (HDR path, intensity and Y
rotation), or use the same fields through scene commands. `SceneAssets` confines
the HDR file to the project root, limits its encoded size to 64 MiB, and shares
the decoded owner within its combined 16-asset/256-MiB model/environment cache.
Reload is explicit. `Examples/Graphics.asterproject` includes an Aster-authored
constant studio environment; no external download is needed for this fixture.

The viewport evaluates the diffuse coefficients after normal mapping, applies
intensity/rotation, diffuse Fresnel and metallic weighting, and multiplies ambient
light by material occlusion. Unlit materials ignore lighting. Without an
environment, the existing simple ambient term remains. Rendering copies the SH
coefficients, so the source owner need not survive the draw. GPU coefficients
are bounded to magnitude 1e30 to retain arithmetic headroom at intensity 10000.
`EnvironmentTextures` uploads the prefiltered cubemap and BRDF table as linear
RGBA16F, bounding uploaded channels to [0,65504]. The viewport shares one table
per graphics context and one cube per source asset; intensity/rotation edits
reuse those textures. Removing/reloading the environment updates material bindings
with retained resource ownership. Occlusion affects diffuse and specular IBL;
unlit materials ignore both. Preprocessing is synchronous and bounded; cache
reload can pause interaction while baking. Production asset preprocessing and
asynchronous loading remain future work.
The runtime's `--scene` mode loads scene environments through the same renderer
as the editor. Its separate `--model` preview does not select an environment.

The viewport sky samples the original HDR radiance at its source resolution,
with horizontal wrapping and vertical clamping. It uses the same environment
intensity and Y rotation as lighting, so camera orbit reveals the matching sky.
The pass runs before meshes, writes no depth, and receives the shared display
exposure/tone mapping afterward. Zero intensity draws black; removing the
environment restores the viewport's clear background. `ClearScene` and asset
reload discard the active sky reference along with the scene draw list.

Diffuse preparation integrates each SH polynomial over the complete spherical
texel, treating source radiance as constant within that texel. This avoids polar
area bias and preserves constant environments even at 1x1 resolution. The
coefficients include Lambert convolution divided by pi, so a constant environment
of value C evaluates to C. Sampling clamps negative low-order reconstruction
ringing to zero; this remains an approximation for concentrated illumination.
The SH basis and convolution follow [Ramamoorthi and Hanrahan's irradiance
representation](https://graphics.stanford.edu/papers/envmap/envmap.pdf).

Limits match HDR decoding: dimensions up to 16384 and at most 16,777,216 pixels.
RGBA shape and finite channels are validated; RGB must be nonnegative. Alpha is
retained but unused. Projection accumulates in double precision and rejects SH
coefficients that exceed float storage. Construction owns isolated data and
publishes no partial result. Tests cover constant HDR energy, exact hemispherical
Lambert response, independently integrated quarter-sphere coefficients, cardinal
orientation, pole rows, seam filtering and invalid inputs.

## Specular preparation

`PrefilterEnvironment` builds a linear floating-point cubemap mip chain using
deterministic GGX importance sampling. Faces use Vulkan order +X, -X, +Y, -Y,
+Z, -Z with top-left image coordinates. Level zero filters to the cube texel's
solid angle; GGX samples select source mip footprints from their probability
density and the latitude-dependent panorama texel area. This reduces aliasing
and noise from small bright lights without increasing the sample count. The
remaining levels span perceptual roughness through 1. Constants retain their
energy. Finite sample counts approximate concentrated/high-frequency lights.

`IntegrateEnvironmentBRDF` computes the split-sum scale/bias with correlated
Smith visibility; `BuildEnvironmentBRDF` tabulates it with NdotV along X and
roughness along Y. The representation is F0 * scale + bias. The material pass
samples the cubemap at roughness-scaled LOD and applies the table in linear HDR. The
method follows the [Khronos IBL sampler's GGX filtering and integration
model](https://github.com/KhronosGroup/glTF-IBL-Sampler).

Bake edges must be powers of two in [2,256], sample counts in [16,4096], and each
bake is limited to 33,554,432 sample evaluations before allocation. Defaults are
64-pixel cube faces / 256 samples and a 128-square BRDF table / 256 samples.
Outputs own their pixels; errors publish no partial bake. Tests check all face
centers and shared edges, constant HDR energy through every mip, directional
blurring, smooth-surface Fresnel limits and the analytic fully rough normal-view
integral 1-ln(2), plus invalid inputs and work budgets.
