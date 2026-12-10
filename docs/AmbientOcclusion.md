# Screen-space ambient occlusion

`AmbientOcclusion` reconstructs world positions and geometric normals from an
unbiased camera-depth prepass. Sixteen rotated hemisphere samples estimate local
occlusion, then a 5x5 bilateral filter weights spatial distance and reconstructed
view-depth separation. Clear depth remains fully visible, and samples outside
the screen/frustum contribute no occlusion. Neighbor reconstruction chooses the
closer depth derivative on each axis to reduce silhouette artifacts.

The shared scene renderer uses this path in both editor and runtime. The
prepass reuses the alpha-mask, UV and mirrored-culling rules of mesh rendering,
with a separate pipeline that omits shadow raster bias. Blended transparent
surfaces are excluded, avoiding opaque occlusion from those cards.
Transparent materials sample the same opaque-depth visibility approximation.
Its private D32 texture is not the active material-pass depth attachment. Raw
and filtered outputs are distinct R8 textures; their bindings avoid
sampled/attachment feedback.

The material pass multiplies only ambient illumination, including diffuse and
specular IBL, by screen visibility and material occlusion. Direct lighting,
emission, unlit materials and sky remain unchanged. Standalone model previews
retain full ambient visibility unless an occlusion image is explicitly supplied.

Defaults are radius 0.5 world units, bias 0.02 and strength 1. The pass API accepts
radius [0.001,10000], bias [0,radius] and strength [0,4]; zero strength returns
full visibility. A scene's optional `RenderSettings` component exposes these
parameters and the enable switch to the inspector and agent commands. Disabled
SSAO skips its prepass and filtering, restoring full ambient visibility. Targets resize
transactionally within [1,4096] per dimension. Private depth plus two R8 outputs
retain six bytes per pixel, independent of the HDR/display targets.

This is a depth-only screen-space approximation. Hidden/off-screen geometry does
not contribute, geometric normal reconstruction cannot represent normal-map
microdetail, and there is no temporal accumulation. Fixed defaults need tuning
for different world scales. Multi-resolution processing and temporal filtering
remain renderer work.

GPU tests verify a flat surface stays visible, an asymmetric nearby occluder
darkens the expected image region, background and separated geometry avoid
dark halos, strength zero disables occlusion, and resizing replaces resources
correctly. Material readback checks prove that only ambient lighting is affected,
while direct light, emission and unlit color survive a fully occluded input.
The Linux CI job requires Khronos validation for the standalone pass test.
