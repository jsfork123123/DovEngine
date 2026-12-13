# DovEngine 0.2.3 — Object Collision Update

Status: Windows compilation and non-graphics tests passed (GitHub Actions run 49142711643). Manual graphics/Inspector verification is still separate.

## Use it

1. Create a Cube as the moving object and a second Cube as a wall.
2. Select both individually and add the Collision component via Inspector > Add component.
3. Scale the wall to form a barrier. The default collision shape is a local unit box, transformed by position, rotation and scale. Imported meshes use this same conservative approximation, not their triangle geometry.
4. Attach an existing movement DovScript to the moving object. Enter Play and move toward the wall. Position assignments (including += and individual axes) are clamped to the available space.
5. For a floor use a thin scaled Cube, not a Plane: every Collision component currently has a unit box volume.
6. Disable or remove Collision on either object to allow movement through the other. Stop restores the saved scene.

The runtime's unscripted camera translation uses the same collision function when the camera has the component. Editor transform operations are intentionally unconstrained.

## Implementation

DovPhysics is an internal C++20 library without a third-party physics engine. It builds conservative world-space axis-aligned bounding boxes (AABBs) from the unit box and the full scene transform. Movement sweeps one world axis at a time (X, Y, Z), stops at contact and permits sliding on the remaining axes. Large translations cannot tunnel through a static box along a tested axis. Parent transforms are respected when setting local position. Active collision objects are solid to each other; disabled/inactive objects and ancestors/descendants of the mover are excluded. Existing scenes stay non-colliding until the component is added.

The initial version has no rigid bodies, gravity, forces, collision callbacks, dynamic contact impulses, automatic overlap separation, capsule/triangle collisions, configurable collider size or debug wireframe. Movement inherited from a parent, rotation/scale changes and direct editor transforms are not swept. Existing overlap can be escaped by moving outward; exact diagonal trajectories use axis-ordered sliding rather than a continuous multidimensional sweep. The algorithm scans enabled colliders per movement, intended for small scenes. Character controller and configurable colliders are later versions.

The optional collision property is serialized with scene format 1 and copied by duplicate and clipboard. Back up projects before saving them in older versions (older engines do not retain this component).

## Verification

The new object_collision CTest covers sweeping, sliding, disabled/inactive objects, negative and vertical movement, parent-space bounds, serialization, duplicate/delete and real DovScript movement. Windows CI runs it alongside existing non-graphics tests.

Manual: make a wall and moving cube, attach Collision to both, try movement at normal and high speed, verify enable/disable, duplicate, save/reopen, Play/Stop, and run in the standalone runtime. Test on a real Vulkan device.
