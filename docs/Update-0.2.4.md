# DovEngine 0.2.4 — Smooth Shading Update

Status: Windows compilation and non-graphics tests passed (run 49143912821). Visual validation on a physical Vulkan GPU is separate.

The graphics update comes before the character controller at the user's request. The renderer previously assigned the same geometric normal to every vertex of a triangle and passed it as a flat shader varying, making even smoothly modeled curves look faceted.

## Changes

- Sphere and capsule normals are computed analytically; cylinder sides use radial normals and caps stay flat.
- Imported models preserve authored vertex normals through Assimp. Missing/invalid normals retain the existing face-normal fallback; no smoothing is forced on intentionally flat models.
- Normals are transformed by the inverse transpose of the world transform, including nonuniform scales.
- Both shader stages interpolate the normal and the fragment shader renormalizes it before existing PBR calculations. No GPU vertex layout changes, no new dependencies.
- Cube faces and the existing unlit sprite/sky behavior are retained.

The geometry remains the same polygon count; this improves lighting, not silhouettes. Shadow filtering, texture filtering, anti-aliasing, additional lights and postprocessing are not changed in this version. The legacy OpenGL backend shares the shader changes but remains deprecated.

## Verification

The new smooth_geometry CTest requires no graphics device. It checks smooth sphere normals under nonuniform scaling, hard cube faces, cylinder side/cap normals and imported authored normals. Windows CI compiles GLSL to SPIR-V and runs the new test alongside existing collision, script, core, asset and project tests. Existing rendered-pixel tests are still separate GPU tests.

Manual comparison: create a sphere, capsule, cylinder and cube under a directional light. Set roughness around 0.25, metallic 0, then orbit the editor camera. The curved faces should have continuous highlights without smoothing the cube's edges. Repeat with an imported model containing smooth normals and a nonuniform scale. Compare using the same camera/light/material settings against 0.2.3.
