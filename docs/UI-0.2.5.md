# DovEngine 0.2.5 — Black & Red UI
The Qt editor and DovHub use a near-black and neutral charcoal palette with red accents, a new red logo colorway, clearer focus/selection states, a distinct stop control, and a prominent Add Component button. Toolbar and viewport controls have consistent spacing. The script editor and console use the shared stylesheet; syntax highlighting, semantic axis colors, and success indicators retain distinct colors for readability. Existing dock names, keyboard shortcuts, renderer, scene format, and editor functionality are retained.

The update introduces no dependencies. The Windows build runs the existing Hub create/reopen/remove test with Qt's offscreen platform, plus palette/branding assertions. The test does not verify physical GPU rendering or every interaction. Manual checks: open Hub, create a project, inspect hierarchy/selection, resize docks, add a component, edit and check a script, play/pause/stop, and reopen the project. Compare at normal and high DPI. Existing screenshots in the documentation are historical, not previews of this version.

Status: submitted for CI; visual validation pending. No public release is created.
