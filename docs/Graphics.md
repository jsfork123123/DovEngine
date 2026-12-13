# Graphics development log

## 0.2.6 · Native presentation and resident geometry

The SDL runtime and the native Windows and XCB Qt viewport use a Vulkan surface, FIFO presentation and two independently fenced command buffers. Each swapchain image owns its depth attachment, framebuffer and present semaphore. Resizing waits for the device before replacing this generation. Devices without a compatible graphics/present queue or supported UNORM surface use the readback fallback. Force the diagnostic path with DovRuntime --offscreen or DOV_OFFSCREEN=1 in DovEditor. Qt --verify always uses the offscreen path for screenshots.

Geometry is keyed by shape and asset revision. Indexed vertices preserve UV seams and normal discontinuities. A staging buffer transfers each mesh once, then the renderer keeps a device-local vertex/index buffer. The per-frame input stream carries instance transforms and material parameters. The CPU still builds shadow maps and rasterizes editor gizmos. Diagnostic wireframe, the deprecated OpenGL path and compatibility tests can request expanded vertices.

### Reproduce

Configure with -DDOV_WSI_TESTS=ON. Set DOV_VALIDATION=1 and VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT before ctest --output-on-failure. A Vulkan surface is required for these additional tests. For Linux software runs use SDL_VIDEO_DRIVER=offscreen with VK_EXT_headless_surface and QT_QPA_PLATFORM=offscreen. Inspect the complete test log for validation errors.

The Linux Mesa software run passed 22 tests including three scenes with 10 frames each, two swapchain generations and zero readbacks per scene. Five visible cubes shared one indexed draw. Updating a transform transferred 576 bytes and no mesh data. The reference comparison found no channel difference above two levels. Windows x64 cross-build and DLL import checks passed. Native Win32 and XCB presentation, editor overlay interaction and physical GPU timings still need hardware testing.
