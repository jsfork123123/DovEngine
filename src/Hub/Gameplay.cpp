#include "FirstPerson.hpp"
namespace Dov {
void installGameplay(const fs::path &directory) {
    // Shared, editable behaviours. Existing project customizations always take precedence.
    fs::create_directories(directory);
    if (fs::is_symlink(directory))
        throw std::runtime_error("Invalid Scripts folder");
    auto add = [&](std::string name, std::string_view code) {
        auto path = directory / (name + ".dovscript");
        if (!fs::exists(path) && !fs::is_symlink(path))
            write(path, code);
    };
    add("DovPilot", R"(class DovPilot extends Behaviour:
    public float speed = 6
    public float sensitivity = 0.13
    public float health = 100
    public float credits = 60
    private float altitude = 0
    private float lift = 0

    override void start():
        Input.capture(true)
        State.set("pilot", 0, Scene.self())
        State.set("hp", 0, health)
        State.set("credits", 0, credits)
        State.set("maxhp", 0, health)

    override void update(float dt):
        State.set("range", 0, 100000)
        if body.isCharacter:
            motion.velocity.x = 0
            motion.velocity.z = 0
        if State.get("won", 0):
            Input.capture(false)
            return
        if State.get("hp", 0) <= 0:
            if Input.getKeyDown("Enter"):
                State.set("hp", 0, health)
                State.set("shield", 0, 3)
                State.set("credits", 0, Math.max(0, State.get("credits", 0) - 25))
            return
        if Input.getKeyDown("B"):
            State.set("shop", 0, 1 - State.get("shop", 0))
        if State.get("shop", 0):
            return
        State.set("shield", 0, Math.max(0, State.get("shield", 0) - dt))
        float yaw = State.get("yaw", 0) - Input.mouseX * sensitivity - (Input.getKey("Right") - Input.getKey("Left")) * dt * 110
        float pitch = Math.clamp(State.get("pitch", 0) - Input.mouseY * sensitivity + (Input.getKey("Up") - Input.getKey("Down")) * dt * 85, -80, 80)
        State.set("yaw", 0, yaw)
        State.set("pitch", 0, pitch)
        float r = yaw * 0.017453293
        var f = Vector3(-Math.sin(r), 0, -Math.cos(r))
        var side = Vector3(Math.cos(r), 0, -Math.sin(r))
        var walk = Vector3.normalize(f * Input.getAxis("WASDVertical") + side * Input.getAxis("WASDHorizontal"))
        float pace = speed * (1 + Input.getKey("Shift") * 0.55)
        if body.isCharacter:
            motion.velocity.x = walk.x * pace
            motion.velocity.z = walk.z * pace
            if Input.getKeyDown("Space") and body.grounded:
                motion.velocity.y = 5.2
            return
        if Input.getKeyDown("Space") and altitude <= 0:
            lift = 6
        lift -= dt * 17
        float next = Math.max(0, altitude + lift * dt)
        transform.position += walk * pace * dt + Vector3(0, next - altitude, 0)
        altitude = next
        if altitude == 0:
            lift = 0
)");
    add("DovShop", R"(class DovShop extends Behaviour:
    public float healPrice = 20
    public float cellPrice = 30
    public float boostPrice = 60
    override void update(float dt):
        if not State.get("shop", 0):
            return
        float balance = State.get("credits", 0)
        if Input.getKeyDown("1") and balance >= healPrice and State.get("hp", 0) < State.get("maxhp", 0):
            State.set("hp", 0, Math.min(State.get("maxhp", 0), State.get("hp", 0) + 45))
            balance -= healPrice
        if Input.getKeyDown("2") and balance >= cellPrice:
            State.set("capacity", 0, State.get("capacity", 0) + 6)
            balance -= cellPrice
        if Input.getKeyDown("3") and balance >= boostPrice:
            State.set("boost", 0, State.get("boost", 0) + 1)
            balance -= boostPrice
        State.set("credits", 0, balance)
        var teal = Vector3(0.23, 1, 0.87)
        HUD.text("DEPOT   /   B CLOSE", 0.21, 0.25, 0.051, teal, 0)
        HUD.text("1   REPAIR 45    / {}", 0.21, 0.33, 0.044, Vector3(1,1,1), healPrice)
        HUD.text("2   CELLS +6     / {}", 0.21, 0.39, 0.044, Vector3(1,1,1), cellPrice)
        HUD.text("3   PULSE +1     / {}", 0.21, 0.45, 0.044, Vector3(1,1,1), boostPrice)
        HUD.text("CREDITS  {}", 0.21, 0.54, 0.051, teal, balance)
)");
    add("DovPulse", R"(class DovPulse extends Behaviour:
    public float capacity = 12
    public float reloadTime = 1.25
    public float spread = 0.009
    public float delay = 0.18
    private float cooldown = 0
    private float loading = 0
    private float marker = 0
    override void start():
        State.set("capacity", 0, capacity)
        State.set("cells", 0, capacity)
    override void update(float dt):
        if State.get("shop", 0) or State.get("hp", 0) <= 0 or State.get("won", 0):
            return
        transform.rotation = Vector3(State.get("pitch", 0), State.get("yaw", 0), 0)
        float aim = Input.getKey("MouseRight")
        camera.fov = 76 - 22 * aim
        float cells = State.get("cells", 0)
        float full = State.get("capacity", 0)
        cooldown -= dt
        marker -= dt
        if loading > 0:
            loading -= dt
            if loading <= 0:
                cells = full
        if loading <= 0 and cells < full and (Input.getKeyDown("R") or cells <= 0):
            loading = Math.max(0.1, reloadTime)
        if loading <= 0 and cooldown <= 0 and cells > 0 and Input.getKey("MouseLeft"):
            cooldown = delay
            cells -= 1
            var jitter = Vector3(Math.random() - 0.5, Math.random() - 0.5, Math.random() - 0.5)
            var direction = transform.forward + jitter * spread * (2 - aim * 1.7)
            float hit = Physics.raycast(Scene.position(Scene.self()), direction, 110, State.get("pilot", 0))
            if hit > 0 and State.get("drone", hit) > 0:
                State.set("drone", hit, State.get("drone", hit) - 1 - State.get("boost", 0))
                marker = 0.14
        State.set("cells", 0, cells)
        State.set("reload", 0, Math.max(0, loading))
        State.set("kick", 0, Math.max(0, cooldown))
        State.set("marker", 0, marker)
)");
    add("DovDisplay", R"(class DovDisplay extends Behaviour:
    override void lateUpdate(float dt):
        var ice = Vector3(0.27, 1, 0.88)
        var gold = Vector3(1, 0.69, 0.28)
        var white = Vector3(0.94, 0.96, 1)
        var red = Vector3(1, 0.25, 0.18)
        if State.get("won", 0):
            HUD.text("SECTOR CLEAR", 0.24, 0.4, 0.065, ice, 0)
            HUD.text("CREDITS  {}", 0.24, 0.49, 0.048, gold, State.get("credits", 0))
            return
        if State.get("hp", 0) <= 0:
            HUD.text("OFFLINE", 0.27, 0.4, 0.07, red, 0)
            HUD.text("ENTER  /  REBOOT", 0.27, 0.5, 0.045, white, 0)
            return
        HUD.text("DRONES  {}", 0.025, 0.035, 0.042, gold, State.get("remaining", 0))
        HUD.text("B SHOP  /  {}", 0.025, 0.09, 0.036, white, State.get("credits", 0))
        if State.get("shop", 0):
            return
        if State.get("range", 0) < 100000:
            float distance = Math.ceil(State.get("range", 0))
            if State.get("ahead", 0) > 0.75:
                HUD.text("BACK {} M", 0.71, 0.035, 0.04, gold, distance)
            else:
                if State.get("ahead", 0) < -0.96:
                    HUD.text("AHEAD {} M", 0.71, 0.035, 0.04, ice, distance)
                else:
                    if State.get("bearing", 0) > 0:
                        HUD.text("LEFT {} M", 0.71, 0.035, 0.04, gold, distance)
                    else:
                        HUD.text("RIGHT {} M", 0.71, 0.035, 0.04, gold, distance)
        HUD.text("HP {}", 0.025, 0.897, 0.053, ice, State.get("hp", 0))
        HUD.text("CELL {}", 0.71, 0.897, 0.052, white, State.get("cells", 0))
        if State.get("reload", 0) > 0:
            HUD.text("RECHARGING", 0.405, 0.6, 0.039, gold, 0)
        if State.get("marker", 0) > 0:
            HUD.text("+", 0.5, 0.5, 0.067, red, 0)
        else:
            HUD.text("+", 0.5, 0.5, 0.044, white, 0)
        if State.get("hurt", 0) > Time.time:
            HUD.text("HIT", 0.466, 0.37, 0.039, red, 0)
        if Time.time < 7:
            HUD.text("WASD  SHIFT  SPACE  R RELOAD", 0.255, 0.82, 0.033, ice, 0)
)");
    add("DovDrone", R"(class DovDrone extends Behaviour:
    public float durability = 3
    public float speed = 2.8
    public float damage = 8
    public float reward = 25
    public float radius = 30
    private float timer = 0
    private float phase = 0
    private float last = 0
    private float flash = 0
    override void start():
        State.set("drone", Scene.self(), durability)
        State.set("remaining", 0, State.get("remaining", 0) + 1)
        last = durability
        phase = Math.random() * 6.28
        timer = 1.7 + Math.random()
    override void update(float dt):
        float hp = State.get("drone", Scene.self())
        if hp <= 0:
            State.set("credits", 0, State.get("credits", 0) + reward)
            State.set("remaining", 0, State.get("remaining", 0) - 1)
            if State.get("remaining", 0) <= 0:
                State.set("won", 0, 1)
            gameObject.active = false
            return
        float pilot = State.get("pilot", 0)
        if pilot <= 0 or State.get("shop", 0) or State.get("hp", 0) <= 0:
            return
        if hp < last:
            flash = 0.13
        last = hp
        flash -= dt
        renderer.color = Vector3(0.85, 0.16, 0.065)
        if flash > 0:
            renderer.color = Vector3(1, 1, 1)
        var pos = transform.position
        var delta = Scene.position(pilot) - pos
        delta.y = 0
        float dist = Vector3.length(delta)
        var heading = Vector3.normalize(delta)
        var side = Vector3(heading.z, 0, -heading.x)
        if dist < State.get("range", 0):
            State.set("range", 0, dist)
            float yaw = State.get("yaw", 0) * 0.017453293
            State.set("bearing", 0, Vector3.dot(heading, Vector3(Math.cos(yaw), 0, -Math.sin(yaw))))
            State.set("ahead", 0, Vector3.dot(heading, Vector3(-Math.sin(yaw), 0, -Math.cos(yaw))))
        phase += dt
        var move = Vector3(Math.cos(phase), 0, Math.sin(phase)) * 0.4
        if dist < radius:
            transform.rotation.y = Math.atan2(heading.x, heading.z) * 57.29578
            var sight = Scene.position(pilot) - pos
            float visible = Physics.raycast(pos, sight, radius + 1, Scene.self()) == pilot
            if visible:
                move = side * Math.sin(phase * 2) * 0.55
                if dist > 8:
                    move += heading
                if dist < 5:
                    move -= heading
                if dist < 17:
                    timer -= dt
                if timer < 0.35:
                    renderer.color = Vector3(1, 0.86, 0.15)
                if dist < 17 and timer <= 0 and State.get("shield", 0) <= 0:
                    State.set("hp", 0, State.get("hp", 0) - damage)
                    State.set("hurt", 0, Time.time + 0.25)
                    timer = 2 + Math.random()
            else:
                move = heading * 0.48 + side * Math.sin(phase * 0.55)
        transform.position += move * dt * speed
)");
    add("DovEmitter", R"(class DovEmitter extends Behaviour:
    override void lateUpdate(float dt):
        float down = Math.min(1, State.get("reload", 0) * 3)
        float kick = State.get("kick", 0)
        transform.position = Vector3(0.29, -0.245 - down * 0.24, -0.53 + kick * 0.32)
        transform.rotation.x = kick * 28 - down * 32
)");
}
} // namespace Dov
