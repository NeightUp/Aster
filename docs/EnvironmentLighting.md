# HDR environment preparation

`EnvironmentMap` owns decoded linear HDR radiance and prepares nine real spherical
harmonic coefficients for diffuse lighting. Scene authoring and GPU diffuse
lighting are implemented; sky rendering and GGX specular prefiltering remain
pending. Decode Radiance HDR bytes with `ImageDecoder::DecodeHDR`, then pass the
owned pixels to its constructor. No image flip or gamma conversion is performed.

The lat-long convention is +Y up, +X at u=0.5, +Z at u=0.75, with the seam at -X.
Rows run north to south. Radiance sampling uses bilinear filtering, horizontal
wrap and vertical clamp. Directions need not be unit length but must be finite
and nonzero. The asset is noncopyable and nonmovable; share an immutable owner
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
The runtime's whole-model preview does not yet load scene environments.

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
