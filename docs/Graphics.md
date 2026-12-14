# Graphics development log

## 0.2.6 · Native presentation and resident geometry

The SDL runtime and the native Windows and XCB Qt viewport use a Vulkan surface, FIFO presentation and two independently fenced command buffers. Each swapchain image owns its depth attachment, framebuffer and present semaphore. Resizing waits for the device before replacing this generation. Devices without a compatible graphics/present queue or supported UNORM surface use the readback fallback. Force the diagnostic path with DovRuntime --offscreen or DOV_OFFSCREEN=1 in DovEditor. Qt --verify always uses the offscreen path for screenshots.

Geometry is keyed by shape and asset revision. Indexed vertices preserve UV seams and normal discontinuities. A staging buffer transfers each mesh once, then the renderer keeps a device-local vertex/index buffer. The per-frame input stream carries instance transforms and material parameters. The CPU still builds shadow maps and rasterizes editor gizmos. Diagnostic wireframe, the deprecated OpenGL path and compatibility tests can request expanded vertices.

### Reproduce

Configure with -DDOV_WSI_TESTS=ON. Set DOV_VALIDATION=1 and VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT before ctest --output-on-failure. A Vulkan surface is required for these additional tests. For Linux software runs use SDL_VIDEO_DRIVER=offscreen with VK_EXT_headless_surface and QT_QPA_PLATFORM=offscreen. Inspect the complete test log for validation errors.

The Linux Mesa software run passed 22 tests including three scenes with 10 frames each, two swapchain generations and zero readbacks per scene. Five visible cubes shared one indexed draw. Updating a transform transferred 576 bytes and no mesh data. The reference comparison found no channel difference above two levels. Windows x64 cross-build and DLL import checks passed. Native Win32 and XCB presentation, editor overlay interaction and physical GPU timings still need hardware testing.

## 0.2.7 · Texture sampling

Assign a texture to a mesh in a Vulkan project. The Inspector stores the filter (nearest, bilinear, trilinear), wrapping (clamp, repeat, mirror), maximum edge and requested anisotropy in the scene. The device clamps anisotropy to its supported limit. Nearest keeps level zero. Bilinear chooses the nearest mip level and trilinear interpolates between levels. Mips are averaged in linear space on first upload. The optional in-house BC1 encoder handles opaque maps on BC-capable hardware. Alpha and incompatible formats keep RGBA8.

The indexed path samples device-local images through combined image/sampler descriptors. The legacy OpenGL and expanded diagnostic stream still use the old atlas. Texture loading and mip creation are synchronous. Large maps need space for decoding, staging and GPU storage. A lower max size reduces GPU storage but the source is still decoded in full.

23 Linux tests passed, including Vulkan sampling, wrapping, linear-light filtering, mip and cache checks. The software Vulkan driver reported 16x and one BC1 upload. A separate 8192 × 8192 RLE TGA smoke test presented seven frames across two swapchains with zero readbacks. Windows x64 cross-build and import checks passed.

## 0.2.8 · Materials

Indexed Vulkan draws sample albedo, tangent-space normal, metalness, roughness, occlusion and emission textures. Color maps use sRGB decoding. Scalar maps use the red channel. UV tiling, offset, alpha cutoff, opacity and double-sided lighting are saved in scenes and .dovmat assets. Transparent batches are sorted by center and do not write depth. Intersecting transparent geometry can still sort incorrectly. The Inspector renders a small offscreen material sphere on edits. Blending still targets the display attachment until the HDR stage.

25 tests passed under Linux software Vulkan with synchronization validation, including a mixed swapchain and preview test, material round trips, alpha masks and image comparisons. Windows x64 cross-build and 14 PE checks passed. Native Windows execution and hardware timings are pending.

## 0.2.9 · Lighting

Add a light component, choose Directional, Point or Spot and rotate the object's local negative Z axis toward the subject. Range is in world units. Spot cones use half angles in degrees. Linear light intensity falls off with inverse squared distance and a smooth range cutoff. Scenes without lights keep the default sun.

Under Scene Lighting, select a 2:1 equirectangular image from Assets/Textures. The indexed Vulkan renderer samples the environment at the normal for diffuse light and reflection direction for highlights, with a roughness-dependent mip level. This is a mip approximation, without GGX preconvolution. The legacy OpenGL path supports direct lighting only.

Scripts can read and write light.type (0 directional, 1 point, 2 spot), light.intensity, light.color, light.range, light.innerAngle, light.outerAngle, light.shadows, sky.ambient and sky.environmentPower.

26 tests passed including two simultaneous light colors, point attenuation and cutoff, spot rejection, ambient contribution, diffuse and metallic environment response, persistence and script access. Vulkan synchronization validation ran on Linux software Vulkan. Windows x64 cross-build and import checks passed.

## 0.2.10 · GPU shadows

Vulkan indexed scenes now render independent depth passes before shading. Each directional light uses three camera splits, each point light uses six faces, and each spotlight uses one perspective view. Up to 64 depth layers are assigned in scene order. Casters outside the camera frustum keep their indexed geometry. Cutouts use the albedo alpha. Mesh Renderer controls casting and receiving separately. Legacy expanded streams retain the old directional software reference.

Select a light to set global distance, depth bias, normal bias and filtering from hard through 7×7 PCF. Supported resolution requests are 512, 1024, 2048 and 4096. Per-slot depth storage targets the smaller of one eighth of device-local heap or 256 MiB, reducing resolution down to 512 as needed. Large numbers of casters increase work per layer. Filtering does not cross point-face seams.

27 tests passed under Linux software Vulkan including synchronization validation. A wall test measured an off-camera box shadow from all three light types, all directional splits, four map sizes, distance and bias, and both object masks. Windows x64 cross-build and import checks passed.

## 0.2.11 · HDR

Select a camera and enable HDR in Scene Output. Exposure is measured in stops. Optional ACES-style mapping follows linear HDR blending in a sampled RGBA16F color attachment and precedes sRGB encoding. On devices without the required filterable, blendable float format, the intermediate uses RGBA8 and the HDR statistic stays false. The final display remains SDR.

27 tests passed under Linux software Vulkan with synchronization validation. The offscreen and swapchain tests measured intensities 4 and 2 as sRGB 188 and 137 at -3 EV. Both previously clipped to 255. They also exercise the tone curve and switching back to direct rendering. Windows x64 cross-build and import checks passed.

## 0.2.12 · Anti-aliasing

The camera output settings select Disabled, FXAA, or 2×, 4× and 8× MSAA. The Game viewport and game runtime use the same choice. Vulkan queries both the color and depth formats, chooses the largest supported sample count up to the request, then falls back to FXAA if necessary. The renderer reports the actual choice. MSAA resolves linear samples before tone mapping. FXAA searches edges using perceptual luminance. TAA is deferred.

27 tests passed under Linux software Vulkan with synchronization validation. A rotated quad produced 0 partially covered pixels with AA disabled, 328 with FXAA and 140 with MSAA 4×. The driver supported 4×, so a 2× request exercised FXAA fallback and 8× selected 4×. Native 2× and 8× paths need hardware coverage. Windows x64 cross-build and import checks passed.

## 0.2.13 · Post Processing Volume

Add a Post Processing Volume to an object. Volumes apply globally in scene order. The last active volume overrides camera output except for AA. Disable the object to bypass it. Zero intensity disables bloom, vignette, SSAO, defocus, camera blur and SSR. White grade tint and unit contrast and saturation are neutral.

This first forward renderer uses single-pass bloom and disk defocus. SSAO and reflections reconstruct geometry from on-screen depth (sample zero for MSAA). SSR is a global screen-space approximation, without per-material roughness or offscreen hits. Motion blur reprojects the previous camera transform, without independent object velocities.

28 tests passed with synchronization validation on Linux software Vulkan. An emissive cube and sphere over a plane produced measured image differences for each of the nine effects, with exact restoration on volume disable. The test also covers volume saving, duplication, deletion and MSAA with effects. Windows x64 cross-build and import checks passed.

## 0.2.14 · Atmosphere

Camera Inspector controls wind, haze, distance and height fog and optional sun synchronization. The latter follows sky.hour on the first enabled directional light, or creates a virtual sun for rendering only. Turning this off keeps authored light transforms. Clouds advance during simulation. The procedural sky combines approximate single scattering, a forward aerosol lobe, a sun disc, moon and stars. A Radiance .hdr environment in Scene Lighting can replace the procedural background and illuminate surfaces.

DovScript supports sky.wind, sky.haze, sky.fog, sky.heightFog, sky.fogBase, sky.falloff and sky.syncSun alongside sky.hour and sky.clouds. Set fog and heightFog to zero to disable them.

29 tests passed on Linux software Vulkan with synchronization validation, including a known 4.0 radiance input, cloud displacement, haze, synchronized day and night, both fog models, scene round trips and DovScript. Windows x64 cross-build and import checks passed.

## 0.2.15 · Project settings and statistics

Open Window → Graphics Settings. Low, Medium, High and Ultra supply editable values. Edits switch to Custom. Save writes Assets/Graphics.json. Ship it with the Assets tree. The game window uses the initial output dimensions. Both the Game tab and game use the render scale, AA and post-processing overrides. A volume overrides project effect defaults. AA and the master post switch stay project-wide. Without a settings file, existing scenes retain their authored quality. VSync off prefers immediate, then mailbox, with FIFO fallback.

Scene view offers Lit, Unlit, Normals and the first shadow layer. Wire uses the expanded diagnostic stream. Window → Lighting opens the selected light or camera in the Inspector. The status bar reports FPS, triangles, draws, culled objects, CPU render submission time including waits, GPU timestamp intervals when available and device-local bytes explicitly allocated by the renderer. The latter excludes the swapchain and driver overhead. Timestamp results trail by two frame slots.

30 tests passed including Qt preset selection, settings round trips, fallback on invalid JSON, render scaling and debug images. A separate 12-frame swapchain run on all three example projects verified an 800 × 480 custom window rendered at 600 × 360 with FXAA and zero readbacks. Linux software Vulkan synchronization validation, Windows x64 cross-build and import checks passed.

Run python tests/Benchmark.py path/to/DovRuntime --frames 180 for a copy-only sample benchmark. Install psutil for process CPU and sampled resident memory. NVIDIA utilization is optional and device-wide for GPU 0. This environment has no physical GPU. The Vulkan timestamps here measure software rendering.

## 0.2.17 · Windows Vulkan compatibility

The normal Windows editor and runtime first test system discovery in a child process. The renderer already ranks discrete devices first, but it can only rank what the loader exposes. When the trial fails or finds only an integrated or software adapter, Dov checks the active Windows display packages and the machine's enabled Vulkan driver registrations. It tries system-directory ICDs in separate processes with a 12-second timeout per attempt. Each trial creates a hidden Win32 surface and uses the existing Vulkan renderer to draw and present a small scene. A working integrated device remains eligible if no discrete device passes.

The cache is stored at %LOCALAPPDATA%\DovEngine\Vulkan-x64.json. An empty driver path means the system loader succeeded without an override. The file records the adapter, driver version and inventory. Hardware or driver changes invalidate the cached priority. The cache is never a source of executable paths. The selected manifest is rechecked against the installed inventory and probed again. Changes to loader variables are process-local. No global settings or registry values are written.

Debug builds request the Khronos validation layer when installed. Set DOV_VALIDATION=1 for explicit validation with that layer and VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT to enable synchronization checks. The Linux tests cover selection policy, invalidation, manifest parsing and Vulkan regressions. Native Windows tests still need to cover hybrid laptops, integrated-only systems, driver updates, device removal, child process failure and both editor and standalone presentation.
