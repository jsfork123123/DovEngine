# DovScript in DovEngine 0.2.1 (source preview)

> The 0.2.1 additions are source changes awaiting a full build and runtime verification. See [Update-0.2.1](Update-0.2.1.md).

DovScript runs on the engine’s own bytecode interpreter. The same source files run in the editor and in DovRuntime. You can try it without installing an external compiler.

## Your first change

1. Create a **Sky Pilot** project, press **Play**, and use W, A, S and D or the arrow keys to fly. Hold **Shift** to speed up the scenery. Press **Space** once for night and again for daylight. Click the Game view if the keyboard focus moved to another panel.
2. Press **Stop** and select **Glider**. In the Inspector change **speed** from 4 to 7, press Enter, then play again. **Reset values** restores the defaults from the script for that object.
3. Press **Stop**. Click **Edit** beside `Pilot.dovscript`. Find `sky.hour = 22` and change 22 to 21. Use **Check** to compile, then **Save script**. The next Play loads the new code. A syntax error highlights the relevant line.
4. Save the scene with **Ctrl+S** to keep attachments and Inspector overrides. The script file is saved separately. All objects using the file share the source but have independent variables. Scene undo and Stop do not revert file edits.

![Pilot behaviour in the built-in editor](ScriptEditor.png)

## Make a new behaviour

Create a cube, select it, click **Script** in the toolbar and choose **New movement script**. Enter `Hover`, click **Create and edit**, then replace the starter with this code. Press **Save and attach**, save the scene and press **Play**.

```text
import dov.engine
import dov.math

class Hover extends Behaviour:
    public float amplitude = 0.4
    public float turn = 55
    private float base = 0

    override void start():
        base = transform.position.y

    override void update(float deltaTime):
        transform.position.y = base + Math.sin(Time.time * 2) * amplitude
        transform.rotation.y += turn * deltaTime
```

The cube floats around its starting height and turns at 55 degrees per second. Change `amplitude` in the Inspector to adjust the travel distance. If the object is outside the camera view, check **Game** before pressing **Play**.

To reuse the file, select another object, choose **Script**, pick `Hover.dovscript` in the list and click **Attach script**. Click **Script** again or **Add component → DovScript** to attach another script. Use the minus button to detach the component without deleting its file. Double-clicking a file in Project opens the code editor. To import an external script, use **Ctrl+I**. A valid script attaches automatically if an object is selected and Play is stopped.

## Sky controls

The **Sky** menu changes the active camera. Daylight sets 14.0, Sunset sets 17.4 and Night sets 22.0. Solid uses the camera’s background colour. Select the active camera and vary **Hour** or **Cloud cover** for finer control. Decimal hours use fractions of an hour, so 17.5 means 17:30. A higher cloud value increases cover. The directional light controls how bright the objects appear. Sky Pilot uses `Sunlight.dovscript` to dim this light at night. In other projects you can attach the same script to a directional light.

A script on any active object can advance the sky. Enable the procedural sky first. This example completes one cycle in 120 seconds.

```text
import dov.engine

class Clock extends Behaviour:
    public float hoursPerSecond = 0.2

    override void update(float deltaTime):
        sky.hour += hoursPerSecond * deltaTime
```

## Language reference

Use one class extending `Behaviour` per file under `Assets/Scripts`. Indent each block consistently. Tab inserts four spaces in the editor. Both `#` and `//` start a comment. Imports available in this alpha are `dov.engine`, `dov.math` and `dov.input`.

| Feature | Supported in this build |
| --- | --- |
| Fields | `public float` in the Inspector. Private fields can be `float`, `bool` or `Vector3` with literal initializers |
| Locals | `float`, `bool`, `Vector3` and inferred `var` with an initializer. Booleans use numeric 0 and 1 |
| Statements | Assignment, `+=`, `-=`, `*=`, `/=`, `if`, `else`, `while`, `return` and `pass` |
| Expressions | Parentheses, arithmetic, comparisons, `and`, `or`, `not`. Logical operations evaluate both operands |
| Vectors | `Vector3(x, y, z)`, vector addition and subtraction, scalar multiplication and division, individual `.x`, `.y`, `.z` components; `Vector3.length`, `normalize`, `dot`, `cross` |
| Maths | `Math.sin`, `cos`, `sqrt`, `abs`, `min`, `max`, `clamp` with the Math prefix. Also `Math.floor`, `ceil`, `atan2`, `lerp`, `tan`, `pow`. Trig uses radians |
| Local transform | `transform.position`, `transform.rotation` in degrees, `transform.scale` with nonzero components |
| Graphics | `renderer.color` is an RGB vector in 0–1 on a mesh. `light.intensity` is 0–10 on a directional light. `sky.hour` wraps at 24 and `sky.clouds` is 0–1 |
| Time | Read-only `Time.time` and `Time.deltaTime` in seconds |
| Axes | `Input.getAxis("Horizontal")` uses A/D or left/right. `Input.getAxis("Vertical")` uses S/W or down/up. Values are −1, 0 or 1. `WASDHorizontal` and `WASDVertical` exclude arrows. `Mouse X` and `Mouse Y` return per-frame pixel deltas in update/lateUpdate. |
| Keys | `Input.getKey("Shift")` while held. `Input.getKeyDown("Space")` on a new press; `Input.getKeyUp("Space")` on release. Supports A–Z, 0–9, arrows, Space, Shift, Ctrl, Alt, Tab, Backspace, Enter and MouseLeft/MouseRight/MouseMiddle (editor shortcuts may take priority). |
| Output | `Debug.log("Ready")` or a numeric/vector expression. Messages appear in Console and the standalone log |

## Lifecycle and limits

On first activation each instance receives `awake()`, `onEnable()` and `start()`. An enabled instance can receive `fixedUpdate(float deltaTime)` at 60 simulation steps per second, then `update(float deltaTime)` and `lateUpdate(float deltaTime)` once per frame. Use update for key presses. Pause suspends simulation and Step advances by 1/60 second. Disabling triggers `onDisable()`, reactivating calls `onEnable()`, and Stop calls `onDestroy()` on started instances. Stop restores the original scene.

The engine supports multiple different scripts per object. Each attachment has its own fields, lifecycle and enabled state. Callbacks run in attachment order within each object. Duplicate filenames are rejected by the editor. Source files are limited to 64 KiB. A callback has a budget of 12,000 VM instructions. An error stops that instance for the session and prints a diagnostic. Check the Console, stop, fix the script and press Play again. All referenced files are compiled on Play, including disabled components. Keep the Scripts folder together with the scene when moving the project.

See the 0.2.21 section for helper methods. Physics callbacks, a breakpoint debugger and live code reload during Play are future work. The sample rings are visual markers. Sky Pilot demonstrates movement and sky controls without collision detection or scoring.

## 0.2.18 · DovPhysics Motion

Open examples/FreeFall/FreeFall.dovproject and press Play. Two cubes with different masses fall together. Add Motion to an object in the Inspector to simulate translation. Add Collision to both the moving object and the floor to stop it on contact. Existing scenes have no automatic motion.

DovPhysics runs after each fixedUpdate at 60 Hz. The existing clock caps catch-up at six ticks per frame. Use world axes, metres and seconds. Positive Y points up. With gravity enabled, the scene gravity is added to the object's constant acceleration. The existing swept box collision stops velocity on blocked axes and allows sliding. Initial overlaps are not automatically separated.

```text
class Fall extends Behaviour:
    override void start():
        motion.mass = 2
        motion.useGravity = true
        motion.velocity = Vector3(1, 0, 0)
        motion.acceleration = Vector3(0, 0, 0)
        physics.gravity.y = -9.81
```

The motion properties require Motion on the scripted object. Mass is positive, in kg, and does not change free fall. This version does not simulate force exchange between bodies, angular dynamics or bounce. Scene gravity affects every Motion component with gravity enabled.

### Forces, impulses and contact friction (0.2.19)

Attach Motion and Collision to the scripted object and Collision to the floor.

```dovscript
class Push extends Behaviour:
    override void start():
        motion.mass = 2
        motion.force = Vector3(4, 0, 0)
        motion.impulse += Vector3(0, 6, 0)
        collision.friction = 0.5
```

Force in newtons persists until reassigned. Set it to Vector3(0, 0, 0) to stop applying it. Impulses in N·s accumulate until the next active physics tick and then reset. Both use world axes. The example adds 2 m/s² along X and a one-time 3 m/s along Y before gravity.

Friction ranges from 0 to 2 and defaults to 0. On a blocked world axis the larger contact coefficient times the lost normal speed reduces tangential speed down to zero. This applies to simulated motion. Scripted position changes still use collision sweeps directly.

### Hitbox Editor

In edit mode choose Collision → Edit hitboxes. Pick Box, Cylinder, Pyramid or Sphere and use Change shape for an existing primitive or Add for another. Select one to edit its local position, rotation and scale. Right-drag to orbit and scroll to zoom. Ctrl-click in the view or list and choose Merge to group the selection into one Custom collider. Its parts retain their transforms and gaps. Transform the group around the object origin. OK commits one undoable edit. Cancel discards changes.

The physics solver and preview share convex geometry. Cylinders use 24 sides, spheres use 16 segments and 8 latitude bands. Motion sweeps X, Y and Z in order. This approximation can produce faceted contacts on curved surfaces.

## Gameplay API · 0.2.20

These functions work in every project. See [First Person Shooter](FirstPerson.md) for a playable example.

| Function | Meaning |
| --- | --- |
| Scene.self() | Numeric handle of this object |
| Scene.find("Beacon") | First object with this name in scene order, or 0 |
| Scene.position(handle), Scene.forward(handle) | World position or normalized world forward as Vector3 |
| Physics.raycast(origin, direction, distance, ignore) | Nearest enabled Collision handle, or 0. Distance is in world units. Use 0 to ignore nothing. A ray starting inside a collider hits at distance zero. |
| Math.random() | Pseudorandom float from 0 inclusive to 1 exclusive |
| State.set("score", 0, value), State.get("score", 0) | Shared numeric state indexed by a literal string and an integer. Missing keys read as zero. Up to 4096 entries per session. |
| Input.capture(true) | Request relative mouse input. Click in the editor Game view to engage. Input.capture(false) releases it. |
| HUD.text("SCORE {}", 0.04, 0.1, 0.045, Vector3(1,1,1), score) | Draw pixel text for one frame. X and Y are fractions from the top left. Height is a fraction of screen height. The first {} displays an integer. A single + draws a centered reticle. |

Use handles only during the current Play session. Check for zero before reading a transform. Script state, mouse requests and HUD lines are cleared on Stop. Draw HUD lines in update or lateUpdate. The pixel font supports English letters, digits, spaces and + - : / . [ ]. Each frame allows 128 lines, with at most 100 source characters per line.

```dovscript
class Inspect extends Behaviour:
    override void update(float dt):
        float me = Scene.self()
        float hit = Physics.raycast(Scene.position(me), Scene.forward(me), 20, me)
        if hit > 0:
            HUD.text("OBJECT {}", 0.04, 0.04, 0.04, Vector3(0, 1, 1), hit)
```

## 0.2.21 · Helper methods and editor shortcuts

A Behaviour can declare typed methods alongside its lifecycle events. Parameters and return values use float, bool or Vector3. Use void for commands, and end a value-returning method with an explicit return. Methods can be called before their definition. Only lifecycle events can use override. Recursion is rejected during execution. The maximum call depth is 32 and the instruction budget is shared with the event.

```dovscript
class Energy extends Behaviour:
    private float charge = 2

    override void start():
        addEnergy(doubleValue(3))
        Debug.log(charge)

    float doubleValue(float n):
        return n * 2

    private void addEnergy(float amount):
        charge = Math.clamp(charge + amount, 0, 10)
```

Ctrl+Space opens completions, Ctrl+G jumps to a line, Ctrl+/ toggles comments and Ctrl+F focuses Find. F3 advances to the next case-sensitive match. Replace all is one undo operation. The editor checks syntax after 350 ms of inactivity. Check navigates to the first diagnostic.

## Sharing a project or a game

In DovEditor for Windows x64, stop Play, save scripts and select File → Build Game (Ctrl+Shift+B). Choose a parent directory. Copy the complete generated folder, including GameData, notices and DLLs, then launch the project-named EXE. The runtime finds the initial scene relative to its own location. The player needs a working Vulkan driver. The current Windows dependency list targets the distributed MinGW x64 build. Linux builds use host libraries. Assets and scripts are readable.

For editable projects use File → Export Project. The .dovpack contains the descriptor, Assets and ProjectSettings. DovHub → Import Project verifies entries and extracts a new folder. Cache and Builds are excluded. Both export commands save the scene first. The Windows ZIP includes an Italian guide and nine sample scripts under docs.
