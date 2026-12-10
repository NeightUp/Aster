# Directional shadow maps

The shared scene renderer creates one 1024-square D32 shadow layer for each of up
to four directional lights, including the default inspection key. A retained
four-layer array uses 16 MiB. The optional `RenderSettings` component can disable
shadow rendering through the inspector or agent commands. Each enabled frame clears the layers and renders scene mesh
instances from their light cameras before the HDR material pass. Dedicated depth
bindings exclude the sampled shadow array, preventing attachment feedback.

The depth pass uses the same geometry, mirrored/double-sided culling, vertex and
material alpha, base-color UV set/transform, and alpha cutoff as the material
pass. Opaque surfaces cast full coverage; alpha masks discard depth. Unlit
surfaces cast shadows but do not receive lighting. Blended transparent primitives
are excluded from shadow depth; colored/translucent shadow transmission is not
implemented. They can still receive opaque-surface shadows in the color pass.

`FitDirectionalShadow` is GPU-independent. It fits all world mesh bounds in
double precision, handles vertical lights and degenerate bounds, includes a
filter border and snaps the projected world origin to texels. Bounds are limited
to magnitude 1e8, matching the inspection camera range. Light direction is finite
and nonzero. Public matrices retain the +Y-up, flipped-Vulkan-Y, [0,1] depth
convention; the NVRHI vertex adapter applies its usual viewport compensation.

Material shading applies a 3x3 kernel of bilinear depth comparisons to each
light's direct PBR contribution. Raster slope bias and a small receiver bias
limit self-shadow artifacts. Sky, diffuse/specular IBL and emission are not
darkened by direct-light visibility. Camera depth is independent of shadow depth.

This is a fixed-footprint PCF implementation over the full scene bounds. It does
not yet provide cascades, contact-hardening penumbras, per-light resolution/bias
authoring, or a floating origin. Large or sparse scene bounds reduce useful
shadow resolution; dynamic bounds can change the fitted texel scale. These
limitations remain renderer work, rather than claims of completed production
shadow quality for all scene scales.

CPU tests cover fitted clip bounds, orientation, zero-thickness bounds, vertical
lights, invalid inputs and sub-texel stability. GPU checks cover an off-camera
occluder, removal, a fractional filtered edge, alpha-masked depth coverage and
unchanged camera depth. Strict Khronos validation also runs through the Linux
shared-renderer integration job.
