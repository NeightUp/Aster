# HDR environment preparation

`EnvironmentMap` owns decoded linear HDR radiance and prepares nine real spherical
harmonic coefficients for diffuse lighting. It is currently a CPU asset API;
scene authoring, GPU lighting, sky rendering and GGX specular prefiltering remain
pending. Decode Radiance HDR bytes with `ImageDecoder::DecodeHDR`, then pass the
owned pixels to its constructor. No image flip or gamma conversion is performed.

The lat-long convention is +Y up, +X at u=0.5, +Z at u=0.75, with the seam at -X.
Rows run north to south. Radiance sampling uses bilinear filtering, horizontal
wrap and vertical clamp. Directions need not be unit length but must be finite
and nonzero. The asset is noncopyable and nonmovable; share an immutable owner
when needed. Const sampling is safe concurrently after construction.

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
