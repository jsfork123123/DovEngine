#include <DovEngine/Scene.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <set>
#include <utility>
namespace Dov {
using J = nlohmann::json;
static J arr(Vec3 v) {
    return {v.x, v.y, v.z};
}
static Vec3 vec(const J &a) {
    if (!a.is_array() || a.size() != 3)
        throw std::runtime_error("Expected a vector of length 3");
    Vec3 v{a.at(0).get<float>(), a.at(1).get<float>(), a.at(2).get<float>()};
    for (int i = 0; i < 3; i++)
        if (!(std::abs(v[i]) <= 1.e7f))
            throw std::runtime_error("Invalid vector");
    return v;
}
Id Scene::create(std::string name, std::string shape) {
    Id id = uuid();
    objects.push_back({id, {}, name});
    if (shape == "Camera")
        cameras[id] = {};
    else if (shape == "Light")
        lights[id] = {};
    else if (shape != "Empty")
        meshes[id].shape = shape;
    return id;
}
const Object &Scene::at(const Id &id) const {
    auto it = std::ranges::find(objects, id, &Object::id);
    if (it == objects.end())
        throw std::runtime_error("Unknown entity " + id);
    return *it;
}
Object &Scene::at(const Id &id) {
    return const_cast<Object &>(std::as_const(*this).at(id));
}
bool Scene::contains(const Id &id) const {
    return std::ranges::find(objects, id, &Object::id) != objects.end();
}
bool Scene::enabled(const Id &id) const {
    for (Id p = id; !p.empty(); p = at(p).parent)
        if (!at(p).active)
            return false;
    return true;
}
void Scene::reparent(const Id &child, const Id &parent) {
    size_t limit = objects.size();
    for (Id p = parent; !p.empty(); p = at(p).parent)
        if (p == child || !limit--)
            throw std::runtime_error("Parenting cycle");
    at(child).parent = parent;
}
Vec3 Scene::appliedForce(const Id &id, Vec3 force) const {
    auto entry = constantForces.find(id);
    return entry == constantForces.end() ? force : force + entry->second;
}
void Scene::erase(const Id &id) {
    Id key = id;
    std::vector<Id> kids;
    for (auto &o : objects)
        if (o.parent == key)
            kids.push_back(o.id);
    for (auto &kid : kids)
        erase(kid);
    cameras.erase(key);
    spins.erase(key);
    motion.erase(key);
    audioSources.erase(key);
    audioListeners.erase(key);
    audioCommands.erase(key);
    bodies.erase(key);
    collisions.erase(key);
    meshes.erase(key);
    lights.erase(key);
    volumes.erase(key);
    scripts.erase(key);
    constantForces.erase(key);
    ambientLights.erase(key);
    fogVolumes.erase(key);
    lodGroups.erase(key);
    std::erase_if(objects, [&](auto &o) { return o.id == key; });
}
Id Scene::duplicate(const Id &id, Id root) {
    Object o = at(id);
    Id source = o.id;
    std::vector<Id> kids;
    for (auto &k : objects)
        if (k.parent == source)
            kids.push_back(k.id);
    if (root.empty())
        o.name += " copy";
    else
        o.parent = root;
    Id dest = o.id = uuid();
    objects.push_back(o);
    auto copy = [&](auto &pool) {
        if (pool.contains(source))
            pool[dest] = pool.at(source);
    };
    copy(meshes);
    copy(spins);
    copy(motion);
    copy(audioSources);
    copy(audioListeners);
    copy(bodies);
    if (bodies.contains(dest)) { bodies.at(dest).idle = 0; bodies.at(dest).grounded = false; }
    copy(collisions);
    copy(cameras);
    copy(lights);
    copy(volumes);
    copy(scripts);
    copy(constantForces);
    copy(ambientLights);
    copy(fogVolumes);
    copy(lodGroups);
    for (auto &kid : kids)
        duplicate(kid, dest);
    return dest;
}
Mat4 Scene::world(const Id &id) const {
    Mat4 m(1);
    for (Id p = id; !p.empty(); p = at(p).parent)
        m = at(p).transform.matrix() * m;
    return m;
}
std::optional<Id> Scene::camera() const {
    for (auto &o : objects)
        if (cameras.contains(o.id) && enabled(o.id))
            return o.id;
    return {};
}
void Scene::tick(float dt) {
    air.phase+=dt*air.wind;
    for (auto &[id, s] : spins)
        if (enabled(id))
            at(id).transform.rotation += s.degrees * dt;
}
static J encodeMesh(const Mesh &m){
    J j;
            j = {{"shape", m.shape}, {"albedo", arr(m.albedo)}};
            if (m.roughness != .68f)
                j["roughness"] = m.roughness;
            if (m.metallic != 0)
                j["metallic"] = m.metallic;
            auto &sampler=m.sampling;
            if(sampler!=Sampling{})j["sampling"]={{"filter",sampler.filter},{"wrap",sampler.wrap},
                {"anisotropy",sampler.anisotropy},{"maxSize",sampler.maxSize},{"compress",sampler.compress}};
            if (!m.texture.empty())
                j["texture"] = m.texture;

    if(m.maps!=Mesh{}.maps)j["maps"]=m.maps;
    if(m.tiling!=glm::vec2(1)||m.offset!=glm::vec2(0))j["uv"]={m.tiling.x,m.tiling.y,m.offset.x,m.offset.y};
    if(m.strength!=0||m.emission!=Vec3(1)){j["emission"]=arr(m.emission);j["strength"]=m.strength;}
    if(m.opacity!=1||m.cutoff!=.5f||m.blend||!m.doubleSided||m.normalScale!=1){
        j["opacity"]=m.opacity;j["cutoff"]=m.cutoff;j["blend"]=m.blend;
        j["doubleSided"]=m.doubleSided;j["normalScale"]=m.normalScale;
    }
    return j;
}
static Mesh decodeMesh(const J&m){
            Mesh out = {m.value("shape","Cube"), vec(m.at("albedo")), m.value("texture", ""),
                            m.value("roughness", .68f), m.value("metallic", 0.f)};
            if(m.contains("sampling")){
                auto &v=m.at("sampling");
                auto &t=out.sampling;
                t.filter=std::clamp(v.value("filter",2),0,2);
                t.wrap=std::clamp(v.value("wrap",0),0,2);
                t.anisotropy=std::clamp(v.value("anisotropy",1),1,16);
                t.maxSize=std::clamp(v.value("maxSize",8192),1,8192);
                t.compress=v.value("compress",false);
            }

    if(m.contains("maps"))out.maps=m.at("maps").get<std::array<std::string,5>>();
    if(m.contains("uv")){
        auto uv=m.at("uv").get<std::array<float,4>>();
        for(float v:uv)if(!std::isfinite(v))throw std::runtime_error("Invalid UV transform");
        out.tiling={uv[0],uv[1]};out.offset={uv[2],uv[3]};
    }
    if(m.contains("emission"))out.emission=vec(m.at("emission"));
    out.strength=std::clamp(m.value("strength",0.f),0.f,100.f);
    out.normalScale=std::clamp(m.value("normalScale",1.f),0.f,5.f);
    out.opacity=std::clamp(m.value("opacity",1.f),0.f,1.f);
    out.cutoff=std::clamp(m.value("cutoff",.5f),0.f,1.f);
    out.blend=m.value("blend",false);
    out.doubleSided=m.value("doubleSided",true);
    return out;
}
void saveMaterialFile(const fs::path &path,const Mesh &m){
    auto j=encodeMesh(m);j.erase("shape");j["version"]=1;j["texture"]=m.texture;
    write(path,j.dump(2));
}
Mesh loadMaterialFile(const fs::path &path){
    auto j=J::parse(read(path));
    if(j.at("version")!=1)throw std::runtime_error("Unsupported material");
    return decodeMesh(j);
}
static J encodePost(const PostSettings &p) {
    return J{{"hdr",p.hdr},{"aces",p.aces},{"exposure",p.exposure},{"aa",p.aa},{"grade",arr(p.grade)},
        {"bloom",p.bloom},
        {"threshold",p.threshold},
        {"contrast",p.contrast},
        {"saturation",p.saturation},
        {"vignette",p.vignette},
        {"ssao",p.ssao},
        {"radius",p.radius},
        {"dof",p.dof},
        {"focus",p.focus},
        {"blur",p.blur},
        {"ssr",p.ssr}};
}
static PostSettings decodePost(const J &p) {
    int aa=p.value("aa",0);
    PostSettings out{p.value("hdr",false),p.value("aces",true),std::clamp(p.value("exposure",0.f),-16.f,16.f),
                     aa==1||aa==2||aa==4||aa==8?aa:0};
    if(p.contains("grade"))out.grade=glm::clamp(vec(p.at("grade")),0.f,1.f);
    out.bloom=std::clamp(p.value("bloom",out.bloom),0.0f,5.0f);
    out.threshold=std::clamp(p.value("threshold",out.threshold),0.0f,32.0f);
    out.contrast=std::clamp(p.value("contrast",out.contrast),0.0f,3.0f);
    out.saturation=std::clamp(p.value("saturation",out.saturation),0.0f,3.0f);
    out.vignette=std::clamp(p.value("vignette",out.vignette),0.0f,1.0f);
    out.ssao=std::clamp(p.value("ssao",out.ssao),0.0f,3.0f);
    out.radius=std::clamp(p.value("radius",out.radius),0.01f,5.0f);
    out.dof=std::clamp(p.value("dof",out.dof),0.0f,16.0f);
    out.focus=std::clamp(p.value("focus",out.focus),0.01f,10000.0f);
    out.blur=std::clamp(p.value("blur",out.blur),0.0f,2.0f);
    out.ssr=std::clamp(p.value("ssr",out.ssr),0.0f,1.0f);
    return out;
}
std::string Scene::serialize() const {
    J nodes = J::array();
    for (auto &o : objects) {
        auto &t = o.transform;
        auto &i = o.id;
        J j = {{"id", i},
               {"name", o.name},
               {"parent", o.parent},
               {"active", o.active},
               {"layer", o.layer},
               {"tag", o.tag},
               {"position", arr(t.position)},
               {"rotation", arr(t.rotation)},
               {"scale", arr(t.scale)}};
        if (meshes.contains(i)) {
            j["mesh"]=encodeMesh(meshes.at(i));
            j["mesh"]["castShadows"]=meshes.at(i).castShadows;
            j["mesh"]["receiveShadows"]=meshes.at(i).receiveShadows;
        }
        if (cameras.contains(i)) {
            auto &c = cameras.at(i);
            j["camera"] = {{"fov", c.fov},        {"near", c.nearPlane},
                           {"far", c.farPlane},   {"ortho", c.orthographic},
                           {"size", c.orthoSize}, {"clear", arr(c.background)}};
            j["camera"]["skybox"] = c.skybox;
            j["camera"]["hour"] = c.hour;
            j["camera"]["clouds"] = c.clouds;
        }
        if (motion.contains(i)) {
            const auto &m = motion.at(i);
            j["motion"] = {{"mass", m.mass}, {"velocity", arr(m.velocity)},
                           {"acceleration", arr(m.acceleration)}, {"gravity", m.useGravity},
                           {"force", arr(m.force)}, {"impulse", arr(m.impulse)}};
        }
        if (audioListeners.contains(i)) {
            const auto &listener = audioListeners.at(i);
            j["audioListener"] = {{"enabled", listener.enabled}, {"volume", listener.volume}};
        }
        if (audioSources.contains(i)) {
            const auto &source = audioSources.at(i);
            j["audioSource"] = {{"clip",source.clip},{"volume",source.volume},{"enabled",source.enabled},
                {"spatial",source.spatial},{"loop",source.loop},{"playOnStart",source.playOnStart},
                {"near",source.nearDistance},{"far",source.farDistance}};
        }
        if (bodies.contains(i)) {
            const auto &b = bodies.at(i);
            j["rigidBody"] = {{"mode", int(b.mode)}, {"restitution", b.restitution},
                {"angularVelocity", arr(b.angularVelocity)}, {"torque", arr(b.torque)},
                {"continuous", b.continuous}, {"allowSleep", b.allowSleep},
                {"stepHeight", b.stepHeight}, {"slope", b.slope}};
        }
        if (collisions.contains(i)) {
            const auto &c = collisions.at(i);
            auto &out = j["collision"];
            out = {{"enabled", c.enabled}, {"friction", c.friction}};
            if (c.trigger) out["trigger"] = true;
            if (c.layer) out["layer"] = c.layer;
            if (c.mask != 65535) out["mask"] = c.mask;
            for (const auto &box : c.boxes) {
                J parts = J::array();
                for (const auto &part : box.parts) {
                    J matrix = J::array();
                    for (int k = 0; k < 16; ++k)
                        matrix.push_back(part.basis[k / 4][k % 4]);
                    parts.push_back({{"shape", int(part.shape)}, {"matrix", matrix}});
                }
                out["boxes"].push_back({{"position", arr(box.pose.position)}, {"rotation", arr(box.pose.rotation)},
                                        {"scale", arr(box.pose.scale)}, {"parts", parts}});
            }
        }
        if (constantForces.contains(i))
            j["constantForce"] = arr(constantForces.at(i));
        if (ambientLights.contains(i)) {
            const auto &light = ambientLights.at(i);
            j["ambientLight"] = {{"color", arr(light.color)}, {"intensity", light.intensity}};
        }
        if (fogVolumes.contains(i)) {
            const auto &fog = fogVolumes.at(i);
            j["fogVolume"] = {{"radius", fog.radius}, {"density", fog.density}};
        }
        if (lodGroups.contains(i)) {
            const auto &lod = lodGroups.at(i);
            j["lodGroup"] = {{"distance", lod.distance}, {"farShape", lod.farShape}};
        }
        if (spins.contains(i))
            j["spin"] = arr(spins.at(i).degrees);
        if(volumes.contains(i))j["postVolume"]=encodePost(volumes.at(i));
        if (lights.contains(i)) {
            auto &l = lights.at(i);
            j["light"] = {{"color", arr(l.color)}, {"intensity", l.intensity},
                          {"type", l.type}, {"range",l.range},{"inner",l.inner},{"outer",l.outer}};
            if (l.shadows)
                j["light"]["shadows"] = true;
        }
        if (scripts.contains(i) && !scripts.at(i).empty()) {
            const auto &list = scripts.at(i);
            auto encode = [](const ScriptComponent &sc) -> J {
                return {{"file", sc.file}, {"enabled", sc.enabled}, {"values", sc.values}};
            };
            if (list.size() == 1)
                j["script"] = encode(list.front());
            else {
                j["scripts"] = J::array();
                for (const auto &sc : list)
                    j["scripts"].push_back(encode(sc));
            }
        }
        nodes.push_back(j);
    }
    J document{{"format", 1}, {"objects", nodes},{"gravity",arr(gravity)},{"ambient",arr(ambient)},{"environment",environment},
             {"environmentPower",environmentPower},
             {"post",encodePost(post)},
             {"air",{{"wind",air.wind},{"haze",air.haze},{"fog",air.fog},{"base",air.base},
                     {"height",air.height},{"falloff",air.falloff},{"sync",air.sync}}},
             {"shadows",{{"size",shadows.resolution},{"filter",shadows.filter},{"distance",shadows.distance},
                         {"bias",shadows.bias},{"normalBias",shadows.normalBias}}}};
    if (!canvas.widgets.empty() || !canvas.modalGroup.empty() || canvas.reference != glm::vec2(1280,720) || canvas.portraitReference != glm::vec2(0)) {
        auto vec2=[](glm::vec2 v){return J{v.x,v.y};};
        auto widgets=J::array();
        for (auto &w:canvas.widgets)
            widgets.push_back({{"id",w.id},{"kind",int(w.kind)},{"group",w.group},{"text",w.text},
                {"image",w.image},{"anchor",vec2(w.anchor)},{"offset",vec2(w.offset)},{"size",vec2(w.size)},
                {"color",arr(w.color)},{"ink",arr(w.ink)},{"opacity",w.opacity},{"progress",w.progress},
                {"textHeight",w.textHeight},{"enabled",w.enabled}});
        document["canvas"]={{"reference",vec2(canvas.reference)},{"modalGroup",canvas.modalGroup},{"widgets",widgets}};
        if (canvas.portraitReference.x>0) document["canvas"]["portraitReference"]=vec2(canvas.portraitReference);
    }
    return document.dump(2);
}
Scene Scene::parse(std::string_view data) {
    auto doc = J::parse(data);
    if (doc.at("format") != 1 || !doc.at("objects").is_array())
        throw std::runtime_error("Invalid scene format");
    Scene s;
    if (doc.contains("canvas")) {
        const auto &data=doc.at("canvas");
        auto pair=[](const J &j,float min,float max){
            if (!j.is_array() || j.size()!=2) throw std::runtime_error("Expected canvas coordinate pair");
            glm::vec2 v(j[0].get<float>(),j[1].get<float>());
            if (!(v.x>=min && v.y>=min && v.x<=max && v.y<=max))
                throw std::runtime_error("Canvas coordinate out of range");
            return v;
        };
        s.canvas.reference=pair(data.at("reference"),64,8192);
        if (data.contains("portraitReference")) s.canvas.portraitReference=pair(data.at("portraitReference"),64,8192);
        s.canvas.modalGroup=data.value("modalGroup",std::string{});
        const auto &widgets=data.at("widgets");
        if (!widgets.is_array() || widgets.size()>256 || s.canvas.modalGroup.size()>64)
            throw std::runtime_error("Invalid Game UI canvas");
        std::set<std::string> ids;
        for (const auto &row:widgets) {
            GameWidget w;
            w.id=row.at("id");
            int kind=row.at("kind");
            if (kind<0 || kind>4 || w.id.empty() || w.id.size()>64 || !ids.insert(w.id).second)
                throw std::runtime_error("Invalid or duplicate Game UI widget");
            w.kind=WidgetKind(kind);
            w.group=row.value("group",std::string{});
            w.text=row.value("text",std::string{});
            w.image=row.value("image",std::string{});
            if (w.group.size()>64 || w.text.size()>160 || w.image.size()>240)
                throw std::runtime_error("Game UI widget property is too long");
            w.anchor=pair(row.at("anchor"),0,1);
            w.offset=pair(row.at("offset"),-16384,16384);
            w.size=pair(row.at("size"),1,8192);
            w.color=glm::clamp(vec(row.at("color")),0.f,1.f);
            w.ink=glm::clamp(vec(row.at("ink")),0.f,1.f);
            w.opacity=std::clamp(row.value("opacity",1.f),0.f,1.f);
            w.progress=std::clamp(row.value("progress",0.f),0.f,1.f);
            w.textHeight=std::clamp(row.value("textHeight",22.f),4.f,256.f);
            w.enabled=row.value("enabled",true);
            s.canvas.widgets.push_back(std::move(w));
        }
    }

    if (doc.contains("gravity")) s.gravity = vec(doc.at("gravity"));
    if(doc.contains("air")){
        auto &v=doc.at("air");
        s.air={v.value("wind",.025f),v.value("haze",1.f),v.value("fog",0.f),v.value("base",0.f),
               v.value("height",0.f),v.value("falloff",.2f),v.value("sync",false)};
    }
    if (doc.contains("post"))s.post=decodePost(doc.at("post"));
    if (doc.contains("shadows")) {
        auto &v=doc.at("shadows");
        auto &cfg=s.shadows;
        int n=v.value("size",1024);
        cfg.resolution=n==512 || n==2048 || n==4096 ? n : 1024;
        cfg.filter=std::clamp(v.value("filter",1),0,3);
        cfg.distance=std::clamp(v.value("distance",60.f),1.f,100000.f);
        cfg.bias=std::clamp(v.value("bias",.0003f),0.f,.1f);
        cfg.normalBias=std::clamp(v.value("normalBias",.02f),0.f,10.f);
    }
    if(doc.contains("ambient"))s.ambient=vec(doc.at("ambient"));
    s.environment=doc.value("environment","");
    s.environmentPower=doc.value("environmentPower",1.f);
    std::set<Id> seen;
    for (auto &j : doc.at("objects")) {
        Id id = j.at("id");
        if (id.empty() || !seen.insert(id).second)
            throw std::runtime_error("Invalid or duplicate ID");
        Transform t{vec(j.at("position")), vec(j.at("rotation")), vec(j.at("scale"))};
        for (int i = 0; i < 3; ++i)
            if (std::abs(t.scale[i]) < 0.0001f)
                throw std::runtime_error("Singular transform");
        s.objects.push_back({id, j.value("parent", ""), j.at("name"), j.value("tag", "Untagged"),
                             j.value("layer", 0), j.value("active", true), t});
        if (j.contains("mesh")) {
            s.meshes[id]=decodeMesh(j.at("mesh"));
            s.meshes[id].castShadows=j.at("mesh").value("castShadows",true);
            s.meshes[id].receiveShadows=j.at("mesh").value("receiveShadows",true);
        }
        if (j.contains("camera")) {
            auto &c = j.at("camera");
            s.cameras[id] = {c.at("fov"),
                             c.at("near"),
                             c.at("far"),
                             c.at("size"),
                             c.at("ortho"),
                             vec(c.at("clear")),
                             c.value("skybox", !c.at("ortho").get<bool>()),
                             std::clamp(c.value("hour", 14.f), 0.f, 24.f),
                             std::clamp(c.value("clouds", .52f), 0.f, 1.f)};
            s.cameras[id].projection(1);
        }
        auto addScript = [&](const J &sc) {
            s.scripts[id].push_back({sc.at("file").get<std::string>(),
                             sc.value("values", std::map<std::string, float>{}), sc.value("enabled", true)});
        };
        if (j.contains("scripts")) {
            if (!j.at("scripts").is_array())
                throw std::runtime_error("Expected a scripts array");
            for (const auto &sc : j.at("scripts"))
                addScript(sc);
        } else if (j.contains("script"))
            addScript(j.at("script"));
        if (j.contains("motion")) {
            const auto &v = j.at("motion");
            float mass = v.at("mass");
            if (!(mass > 0 && std::isfinite(mass)))
                throw std::runtime_error("Mass must be positive and finite");
            s.motion[id] = {mass, vec(v.at("velocity")), vec(v.at("acceleration")), v.value("gravity", true)};
            if (v.contains("force")) s.motion[id].force = vec(v.at("force"));
            if (v.contains("impulse")) s.motion[id].impulse = vec(v.at("impulse"));
        }
        if (j.contains("audioListener")) {
            const auto &data = j.at("audioListener");
            auto &listener = s.audioListeners[id];
            listener.enabled = data.value("enabled",true);
            listener.volume = data.value("volume",1.f);
            if (!(listener.volume >= 0 && listener.volume <= 1))
                throw std::runtime_error("Invalid Audio Listener volume");
        }
        if (j.contains("audioSource")) {
            const auto &data = j.at("audioSource");
            auto &source = s.audioSources[id];
            source.clip = data.value("clip",std::string{});
            source.volume = data.value("volume",1.f);
            source.enabled = data.value("enabled",true);
            source.spatial = data.value("spatial",true);
            source.loop = data.value("loop",false);
            source.playOnStart = data.value("playOnStart",true);
            source.nearDistance = data.value("near",1.f);
            source.farDistance = data.value("far",25.f);
            if (!(source.volume >= 0 && source.volume <= 1 && source.nearDistance >= 0 &&
                  source.farDistance > source.nearDistance && source.farDistance <= 100000))
                throw std::runtime_error("Invalid Audio Source volume or distances");
        }
        if (j.contains("rigidBody")) {
            auto &b = s.bodies[id];
            const auto &data = j.at("rigidBody");
            auto mode = data.value("mode", 1);
            if (mode < 0 || mode > 3) throw std::runtime_error("Invalid body mode");
            b.mode = BodyMode(mode);
            b.restitution = data.value("restitution", 0.f);
            b.stepHeight = data.value("stepHeight", .3f);
            b.slope = data.value("slope", 45.f);
            if (!(b.restitution >= 0 && b.restitution <= 1 && b.stepHeight >= 0 &&
                  b.stepHeight <= 10 && b.slope >= 0 && b.slope <= 89))
                throw std::runtime_error("Invalid rigid body settings");
            b.continuous = data.value("continuous", false);
            b.allowSleep = data.value("allowSleep", true);
            if (data.contains("angularVelocity")) b.angularVelocity = vec(data.at("angularVelocity"));
            if (data.contains("torque")) b.torque = vec(data.at("torque"));
        }
        if (j.contains("collision")) {
            auto &c = s.collisions[id];
            const auto &data = j.at("collision");
            c.enabled = data.value("enabled", true);
            c.trigger = data.value("trigger", false);
            const auto layer = data.value("layer", 0), mask = data.value("mask", 65535);
            if (layer < 0 || layer > 15 || mask < 0 || mask > 65535)
                throw std::runtime_error("Invalid collision layer or mask");
            c.layer = unsigned(layer);
            c.mask = unsigned(mask);
            c.friction = data.value("friction", 0.f);
            if (!(c.friction >= 0 && c.friction <= 2)) throw std::runtime_error("Invalid friction");
            if (data.contains("boxes")) {
                c.boxes.clear();
                for (const auto &entry : data.at("boxes").get_ref<const J::array_t &>()) {
                    auto &box = c.boxes.emplace_back();
                    box.pose.position = vec(entry.at("position"));
                    box.pose.rotation = vec(entry.at("rotation"));
                    box.pose.scale = vec(entry.at("scale"));
                    if (glm::any(glm::lessThanEqual(box.pose.scale, Vec3(0))))
                        throw std::runtime_error("Invalid hitbox dimensions");
                    box.parts.clear();
                    for (const auto &item : entry.at("parts").get_ref<const J::array_t &>()) {
                        int shape = item.at("shape");
                        const auto &matrix = item.at("matrix");
                        if (shape < 0 || shape > 3 || matrix.size() != 16)
                            throw std::runtime_error("Invalid collider part");
                        auto &part = box.parts.emplace_back();
                        part.shape = Shape(shape);
                        for (int k = 0; k < 16; ++k) {
                            float value = matrix.at(k);
                            if (!std::isfinite(value) || (k % 4 == 3 && value != float(k == 15)))
                                throw std::runtime_error("Invalid collider transform");
                            part.basis[k / 4][k % 4] = value;
                        }
                    }
                    if (box.parts.empty()) throw std::runtime_error("Empty hitbox");
                }
                if (c.boxes.empty()) throw std::runtime_error("Empty Collision");
            }
        }
        if (j.contains("constantForce"))
            s.constantForces[id] = vec(j.at("constantForce"));
        if (j.contains("ambientLight")) {
            const auto &light = j.at("ambientLight");
            s.ambientLights[id] = {glm::clamp(vec(light.at("color")), Vec3(0), Vec3(1)),
                                   std::clamp(light.at("intensity").get<float>(), 0.f, 16.f)};
        }
        if (j.contains("fogVolume")) {
            const auto &fog = j.at("fogVolume");
            s.fogVolumes[id] = {std::clamp(fog.at("radius").get<float>(), .01f, 100000.f),
                               std::clamp(fog.at("density").get<float>(), 0.f, 4.f)};
        }
        if (j.contains("lodGroup")) {
            const auto &lod = j.at("lodGroup");
            auto shape = lod.at("farShape").get<std::string>();
            if (shape != "Cube" && shape != "Quad" && shape != "Sphere" && shape != "None")
                throw std::runtime_error("Unknown LOD shape");
            s.lodGroups[id] = {std::clamp(lod.at("distance").get<float>(), .01f, 100000.f), shape};
        }
        if (j.contains("spin"))
            s.spins[id] = {vec(j.at("spin"))};
        if(j.contains("postVolume"))s.volumes[id]=decodePost(j.at("postVolume"));
        if (j.contains("light")) {
            auto &l = j.at("light");
            s.lights[id] = {vec(l.at("color")), l.at("intensity"), l.value("shadows", false),
                            std::clamp(l.value("type",0),0,2), std::max(.01f,l.value("range",10.f)),
                            std::clamp(l.value("inner",20.f),0.f,89.f),std::clamp(l.value("outer",35.f),.1f,89.f)};
        }
    }
    for (auto &o : s.objects)
        s.reparent(o.id, o.parent);
    return s;
}
Scene Scene::demo() {
    Scene s;
    auto c = s.create("Main Camera", "Camera");
    s.at(c).transform = {{0, 2.4f, 6}, {-16, 0, 0}};
    auto a = s.create("Prism", "Cube");
    s.at(a).transform = {{0.95f, 0.67f, 0}, {0, 32, 0}, Vec3(1.34f)};
    s.spins[a] = {};
    auto b = s.create("Signal", "Triangle");
    s.at(b).transform = {{-1.0f, 0.74f, 0}, {0, 0, 0}, Vec3(1.55f)};
    s.meshes[b].albedo = {1, 0.47f, 0.21f};
    auto l = s.create("Sun", "Light");
    s.at(l).transform = {{2, 4, 1}, {-50, 32, 0}};
    return s;
}
} // namespace Dov
