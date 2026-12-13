# DovEngine — Gameplay roadmap

Development proceeds in small, independently compiled and tested changes. No feature is considered verified until its relevant tests pass. Windows graphics and input tests also require a compatible interactive machine or graphics runner.

1. **0.2.2** — Deprecate OpenGL: Vulkan by default, no automatic fallback, explicit legacy support only. New projects use Vulkan. Existing OpenGL project settings remain readable. Windows CI succeeded for the code (run 49141431681); the user confirmed it works.
2. **0.2.3** — Implement object collision detection and resolution in-house (DovPhysics), with automated tests. Windows build and non-graphics tests passed (run 49142711643).
3. **0.2.4** — Smooth shading and imported vertex normals (graphics prioritized by the user).
4. **0.2.5** — Build a character controller using the collision system.
5. **0.2.6** — Add rigid bodies.
6. **0.2.7** — Add configurable box colliders with editor-only red wireframe bounds.
7. **0.2.8** — Add gravity, movement script presets and basic gameplay APIs.
8. **0.2.9** — Improve shadow filtering; add mouse locking, mouse movement and five mouse buttons (left, right, middle, X1, X2).
9. **0.3.0** — Add Windows x64 game export and test standalone output.
10. **0.3.1** — Improve rendering quality and verify against representative scenes.
11. Compile and test each stage before advancing.

Physics must be implemented internally, without Jolt, Bullet or PhysX. Animation authoring is out of scope; future support is limited to importing and playing existing FBX/GLB animations.
