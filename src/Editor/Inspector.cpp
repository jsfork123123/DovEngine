#include <DovEngine/AssetIdentity.hpp>
#include "Editor.hpp"
#include "Catalog.hpp"
#include "Hitboxes.hpp"
namespace Dov {
void Editor::updatePreview() {
    if (!materialBall || playing || !scene.meshes.contains(selection))
        return;
    try {
        materialBall->setPixmap(QPixmap::fromImage(view->preview(scene.meshes.at(selection))));
    } catch (std::exception &e) {
        materialBall->setText(QString::fromUtf8(e.what()));
    }
}
void Editor::inspect() {
    materialBall = nullptr;
    if (auto old = inspector->takeWidget()) {
        for (auto c : old->findChildren<QWidget *>())
            QObject::disconnect(c, nullptr, this, nullptr);
        old->hide();
        old->deleteLater();
    }
    auto content = new QWidget;
    content->setObjectName("inspectorBody");
    auto layout = new QVBoxLayout(content);
    layout->setSpacing(9);
    layout->setContentsMargins(12, 13, 12, 12);
    auto id = selection;
    if (!scene.contains(id)) {
        layout->addWidget(label("Select an object to edit it.", "muted"));
        layout->addStretch();
        inspector->setWidget(content);
        return;
    }
    auto &o = scene.at(id);
    auto row = [&]() {
        auto line = new QHBoxLayout;
        line->setSpacing(5);
        layout->addLayout(line);
        return line;
    };
    auto header = new QFrame;
    header->setObjectName("surfaceCard");
    auto title = new QHBoxLayout(header);
    title->setContentsMargins(8, 7, 8, 7);
    layout->addWidget(header);
    auto type = scene.cameras.contains(id) ? "Camera" : scene.lights.contains(id) ? "Light" : "Cube";
    auto glyph = label("");
    glyph->setPixmap(objectIcon(type).pixmap(19, 19));
    title->addWidget(glyph);
    auto active = new QCheckBox;
    active->setAccessibleName("Object active");
    active->setChecked(o.active);
    title->addWidget(active);
    auto name = new QLineEdit(q(o.name));
    name->setAccessibleName("Object name");
    title->addWidget(name, 1);
    connect(active, &QCheckBox::toggled, this, [this, id](bool state) {
        scene.at(id).active = state;
        commit();
    });
    connect(name, &QLineEdit::editingFinished, this, [this, id, name] {
        if (scene.contains(id) && !name->text().isEmpty()) {
            scene.at(id).name = name->text().toStdString();
            commit(false);
            populate();
        }
    });
    auto meta = row();
    meta->addWidget(label("Tag", "muted"));
    auto tag = new QLineEdit(q(o.tag));
    meta->addWidget(tag, 1);
    connect(tag, &QLineEdit::editingFinished, this, [this, id, tag] {
        if (scene.contains(id)) {
            scene.at(id).tag = tag->text().toStdString();
            commit(false);
        }
    });
    meta->addWidget(label("Layer", "muted"));
    auto layer = new QSpinBox;
    layer->setRange(0, 31);
    layer->setValue(o.layer);
    meta->addWidget(layer);
    connect(layer, &QSpinBox::valueChanged, this, [this, id](int i) {
        scene.at(id).layer = i;
        commit(false);
    });
    auto section = [&](QString text, std::function<void()> remove = {}) {
        auto h = row();
        h->addWidget(label(text, "section"), 1);
        if (remove) {
            auto b = button("−", [this, remove] {
                remove();
                commit();
            });
            b->setToolTip("Remove component");
            b->setFixedSize(31, 28);
            h->addWidget(b);
        }
    };
    auto number = [&](QHBoxLayout *h, float &v, double lo, double hi, double step) {
        auto box = new QDoubleSpinBox;
        box->setRange(lo, hi);
        box->setDecimals(step < .001 ? 5 : 3);
        box->setValue(v);
        box->setSingleStep(step);
        box->setKeyboardTracking(false);
        box->setButtonSymbols(QAbstractSpinBox::NoButtons);
        box->setMinimumWidth(38);
        box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        h->addWidget(box, 1);
        connect(box, &QDoubleSpinBox::valueChanged, this, [this, &v](double x) {
            v = float(x);
            commit(false);
        });
        return box;
    };
    auto vector = [&](QString caption, Vec3 &v, double low = -100000, double step = .1) {
        layout->addWidget(label(caption, "muted"));
        auto h = row();
        const QString colors[] = {"#f5837b", "#81dba0", "#83b6ff"};
        for (int i = 0; i < 3; i++) {
            auto axis = label(QString("XYZ").mid(i, 1));
            axis->setStyleSheet("color:" + colors[i]);
            h->addWidget(axis);
            number(h, v[i], low, 100000, step);
        }
    };
    auto color = [&](QString caption, Vec3 &v) {
        auto line = row();
        line->addWidget(label(caption, "muted"));
        auto rgb =
            QColor::fromRgbF(glm::clamp(v.x, 0.f, 1.f), glm::clamp(v.y, 0.f, 1.f), glm::clamp(v.z, 0.f, 1.f));
        auto b = button(rgb.name().toUpper(), [this, rgb, &v, id] {
            bool oldPause = paused;
            paused = true;
            auto next = QColorDialog::getColor(rgb, this, "Color");
            paused = oldPause;
            if (next.isValid() && selection == id) {
                v = {next.redF(), next.greenF(), next.blueF()};
                commit();
            }
        });
        b->setStyleSheet("background:" + rgb.name() +
                         ";color:" + (rgb.lightnessF() > .49 ? "#101010" : "white"));
        line->addWidget(b, 1);
    };
    auto addAssets = [](QComboBox *box, const fs::path &directory, const QStringList &extensions,
                        const std::string &current, QString empty) {
        box->addItem(empty, QString{});
        QString selected;
        if (!current.empty()) {
            try {
                selected = showPath(AssetIdentity::resolve(directory, current).lexically_relative(directory));
            } catch (const std::exception &) {
                selected.clear();
            }
        }
        QStringList names;
        if (fs::is_directory(directory))
            for (const auto &entry : fs::recursive_directory_iterator(directory))
                if (entry.is_regular_file() && !entry.is_symlink() &&
                    extensions.contains(showPath(entry.path().extension()).toLower()))
                    names.append(showPath(entry.path().lexically_relative(directory)));
        names.sort(Qt::CaseInsensitive);
        for (const auto &name : names) box->addItem(name, name);
        if (!current.empty() && (selected.isEmpty() || box->findData(selected) < 0)) {
            box->addItem("Missing / " + q(current), QString{});
            box->setCurrentIndex(box->count() - 1);
        } else if (!selected.isEmpty()) {
            box->setCurrentIndex(box->findData(selected));
        }
    };
    const auto textures = project.root() / "Assets/Textures";
    const QStringList textureExtensions{".png", ".jpg", ".jpeg", ".ppm", ".bmp", ".tga", ".hdr"};
    section("TRANSFORM");
    vector("Position", o.transform.position);
    vector("Rotation   /   degrees", o.transform.rotation, -100000, 1);
    vector("Scale", o.transform.scale, .001);
    if (scene.meshes.contains(id)) {
        auto &m = scene.meshes.at(id);
        section("MESH RENDERER", [this, id] { scene.meshes.erase(id); });
        auto shape = new QComboBox;
        shape->addItems({"Cube", "Sphere", "Cylinder", "Capsule", "Plane", "Quad", "Triangle", "Sprite"});
        if (m.shape.starts_with("model:"))
            shape->addItem(q(m.shape));
        shape->setCurrentText(q(m.shape));
        layout->addWidget(shape);
        connect(shape, &QComboBox::currentTextChanged, this, [this, id](QString s) {
            scene.meshes.at(id).shape = s.toStdString();
            commit(false);
            populate();
        });
        if (view->usesVulkan() && !playing) {
            materialBall = label("");
            materialBall->setObjectName("MaterialPreview");
            materialBall->setFixedSize(156, 156);
            materialBall->setWordWrap(true);
            layout->addWidget(materialBall, 0, Qt::AlignCenter);
            updatePreview();
        }
        color("Albedo", m.albedo);
        if (m.shape != "Sprite" && m.shape != "Triangle") {
            auto rough = row();
            rough->addWidget(label("Roughness", "muted"));
            number(rough, m.roughness, .08, 1, .05);
            auto metal = row();
            metal->addWidget(label("Metallic", "muted"));
            number(metal, m.metallic, 0, 1, .05);
        }
        if (view->usesVulkan()) {
            section("PBR MATERIAL");
            auto field = [&](QString text, float &v, float high) {
                auto line = row();
                line->addWidget(label(text, "muted"));
                number(line, v, 0, high, .05);
            };
            color("Emission", m.emission);
            field("Emission strength", m.strength, 100);
            field("Normal strength", m.normalScale, 5);
            field("Opacity", m.opacity, 1);
            field("Alpha cutoff", m.cutoff, 1);
            auto toggle = [&](QString text, bool Mesh::*member) {
                auto box = new QCheckBox(text);
                box->setChecked(m.*member);
                layout->addWidget(box);
                connect(box, &QCheckBox::toggled, this, [this, id, member](bool b) {
                    scene.meshes.at(id).*member = b;
                    commit(false);
                });
            };
            toggle("Blend texture alpha", &Mesh::blend);
            toggle("Double sided", &Mesh::doubleSided);
            toggle("Cast shadows", &Mesh::castShadows);
            toggle("Receive shadows", &Mesh::receiveShadows);
            auto uv = [&](QString title, glm::vec2 &v) {
                auto line = row();
                line->addWidget(label(title, "muted"));
                number(line, v.x, -1000, 1000, .1);
                number(line, v.y, -1000, 1000, .1);
            };
            uv("UV tiling", m.tiling);
            uv("UV offset", m.offset);
            section("TEXTURE MAPS");
            QStringList titles{"Albedo", "Normal", "Metallic", "Roughness", "Occlusion", "Emission"};
            for (int i = 0; i < 6; ++i) {
                auto line = row();
                auto combo = new QComboBox;
                combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
                combo->setMinimumWidth(75);
                addAssets(combo, textures, textureExtensions, i == 0 ? m.texture : m.maps[i - 1], "None");
                line->addWidget(label(titles[i], "muted"));
                line->addWidget(combo, 1);
                auto assign = [this, id, i](std::string name) {
                    if (!name.empty()) {
                        const auto directory = project.root() / "Assets/Textures";
                        name = AssetIdentity::reference(directory, AssetIdentity::resolve(directory, name));
                        Assets::texture(name);
                    }
                    auto &mesh = scene.meshes.at(id);
                    (i == 0 ? mesh.texture : mesh.maps[i - 1]) = name;
                    if (!name.empty() && i == 5 && mesh.strength == 0)
                        mesh.strength = 1;
                    if (!name.empty() && i == 2 && mesh.metallic == 0)
                        mesh.metallic = 1;
                    commit();
                };
                connect(combo, &QComboBox::activated, this, [this, combo, assign](int j) {
                    guard(this, [&] { assign(j ? combo->currentData().toString().toStdString() : std::string{}); });
                });
                auto add = button("+", [this, assign] {
                    guard(this, [&] {
                        auto path = QFileDialog::getOpenFileName(
                            this, "Import map", {}, "Textures (*.png *.jpg *.jpeg *.tga *.bmp *.ppm)");
                        if (!path.isEmpty()) {
                            assign(Assets::importFile(pathOf(path), true));
                            browse();
                        }
                    });
                });
                add->setEnabled(!playing);
                line->addWidget(add);
            }
            section("SAMPLING");
            {
                auto choice = [&](QString text, QStringList options, int current, auto apply) {
                    auto line = row();
                    line->addWidget(label(text, "muted"));
                    auto combo = new QComboBox;
                    combo->addItems(options);
                    combo->setCurrentIndex(current);
                    line->addWidget(combo, 1);
                    connect(combo, &QComboBox::activated, this, [this, id, apply](int i) {
                        apply(scene.meshes.at(id).sampling, i);
                        commit(false);
                    });
                };
                auto &t = m.sampling;
                choice("Filter", {"Nearest", "Bilinear", "Trilinear"}, t.filter,
                       [](Sampling &s, int i) { s.filter = i; });
                choice("Wrap", {"Clamp", "Repeat", "Mirror"}, t.wrap, [](Sampling &s, int i) { s.wrap = i; });
                choice("Anisotropy", {"1x", "2x", "4x", "8x", "16x"}, int(std::log2(t.anisotropy)),
                       [](Sampling &s, int i) { s.anisotropy = 1 << i; });
                choice("Max size", {"256", "512", "1024", "2048", "4096", "8192"},
                       int(std::log2(t.maxSize)) - 8, [](Sampling &s, int i) { s.maxSize = 256 << i; });
                auto bc = new QCheckBox("BC1 for opaque textures");
                bc->setChecked(t.compress);
                layout->addWidget(bc);
                connect(bc, &QCheckBox::toggled, this, [this, id](bool b) {
                    scene.meshes.at(id).sampling.compress = b;
                    commit(false);
                });
            }
        } else if (!m.texture.empty()) {
            auto tex = row();
            auto name = label(q(m.texture), "muted");
            name->setWordWrap(true);
            tex->addWidget(name, 1);
            tex->addWidget(button("Clear", [this, id] {
                scene.meshes.at(id).texture.clear();
                commit();
            }));
        }
    }
    if (scene.lights.contains(id)) {
        auto &light = scene.lights.at(id);
        section("LIGHT", [this, id] { scene.lights.erase(id); });
        auto type = new QComboBox;
        type->addItems({"Directional", "Point", "Spot"});
        type->setCurrentIndex(light.type);
        layout->addWidget(type);
        connect(type, &QComboBox::activated, this, [this, id](int i) {
            scene.lights.at(id).type = i;
            commit();
        });
        auto field = [&](QString name, float &v, float lo, float hi, float step = .1f) {
            auto line = row();
            line->addWidget(label(name, "muted"));
            number(line, v, lo, hi, step);
        };
        if (light.type)
            field("Range", light.range, .01, 100000);
        if (light.type == 2) {
            field("Inner angle", light.inner, 0, 89);
            field("Outer angle", light.outer, .1, 89);
        }
        if (view->usesVulkan() || !light.type) {
            auto shadows = new QCheckBox("Shadows");
            shadows->setChecked(light.shadows);
            layout->addWidget(shadows);
            connect(shadows, &QCheckBox::toggled, this, [this, id](bool b) {
                scene.lights.at(id).shadows = b;
                commit(false);
            });
        }
        color("Color", light.color);
        auto line = row();
        line->addWidget(label("Intensity", "muted"));
        number(line, light.intensity, 0, 100000, .05);
        section("SCENE LIGHTING");
        if (view->usesVulkan()) {
            auto selectionBox = [&](QString text, QStringList choices, int current, auto apply) {
                auto line = row();
                line->addWidget(label(text, "muted"));
                auto list = new QComboBox;
                list->addItems(choices);
                list->setCurrentIndex(current);
                line->addWidget(list, 1);
                connect(list, &QComboBox::activated, this, [this, apply](int i) {
                    apply(scene.shadows, i);
                    commit(false);
                });
            };
            auto &cfg = scene.shadows;
            selectionBox("Shadow size", {"512", "1024", "2048", "4096"}, int(std::log2(cfg.resolution)) - 9,
                         [](ShadowSettings &s, int i) { s.resolution = 512 << i; });
            selectionBox("Filter", {"Hard", "PCF 3x3", "PCF 5x5", "PCF 7x7"}, cfg.filter,
                         [](ShadowSettings &s, int i) { s.filter = i; });
            field("Shadow distance", cfg.distance, 1, 100000);
            field("Depth bias", cfg.bias, 0, .1, .00005);
            field("Normal bias", cfg.normalBias, 0, 10, .001);
        }
        color("Ambient", scene.ambient);
        field("Environment power", scene.environmentPower, 0, 100000);
        auto env = new QComboBox;
        addAssets(env, textures, textureExtensions, scene.environment, "No environment");
        layout->addWidget(env);
        connect(env, &QComboBox::activated, this, [this, env, textures](int i) {
            guard(this, [&] {
                auto selected = env->currentData().toString().toStdString();
                if (i && selected.empty()) return;
                scene.environment = i ? AssetIdentity::reference(textures, AssetIdentity::resolve(textures, selected)) : "";
                commit(false);
            });
        });
    }
    if (scene.cameras.contains(id)) {
        auto &c = scene.cameras.at(id);
        if (view->usesVulkan()) {
            section("SCENE OUTPUT");
            auto aa = new QComboBox;
            aa->addItems({"AA disabled", "FXAA", "MSAA 2x", "MSAA 4x", "MSAA 8x"});
            aa->setCurrentIndex(scene.post.aa ? 1 + int(std::log2(scene.post.aa)) : 0);
            layout->addWidget(aa);
            connect(aa, &QComboBox::activated, this, [this](int i) {
                scene.post.aa = i ? (1 << (i - 1)) : 0;
                commit(false);
            });
            auto toggle = [&](QString text, bool PostSettings::*member) {
                auto box = new QCheckBox(text);
                box->setChecked(scene.post.*member);
                layout->addWidget(box);
                connect(box, &QCheckBox::toggled, this, [this, member](bool b) {
                    scene.post.*member = b;
                    commit(false);
                });
            };
            toggle("HDR", &PostSettings::hdr);
            toggle("ACES tone mapping (HDR)", &PostSettings::aces);
            auto exposure = row();
            exposure->addWidget(label("Exposure EV (HDR)", "muted"));
            number(exposure, scene.post.exposure, -16, 16, .1);
        }
        if (view->usesVulkan()) {
            section("ATMOSPHERE");
            auto &a = scene.air;
            auto airField = [&](QString text, float &v, float low, float high, double step) {
                auto line = row();
                line->addWidget(label(text, "muted"));
                number(line, v, low, high, step);
            };
            airField("Wind", a.wind, -10, 10, .005);
            airField("Haze", a.haze, 0, 10, .1);
            airField("Distance fog", a.fog, 0, 1, .001);
            airField("Height fog", a.height, 0, 1, .001);
            airField("Fog base", a.base, -10000, 10000, .1);
            airField("Height falloff", a.falloff, 0, 10, .01);
            auto sync = new QCheckBox("Sync first directional light to sky");
            sync->setChecked(a.sync);
            layout->addWidget(sync);
            connect(sync, &QCheckBox::toggled, this, [this](bool b) {
                scene.air.sync = b;
                commit(false);
            });
        }
        section("CAMERA", [this, id] { scene.cameras.erase(id); });
        auto ortho = new QCheckBox("Orthographic");
        ortho->setChecked(c.orthographic);
        layout->addWidget(ortho);
        connect(ortho, &QCheckBox::toggled, this, [this, id](bool b) {
            scene.cameras.at(id).orthographic = b;
            commit();
        });
        auto line = row();
        line->addWidget(label(c.orthographic ? "Size" : "Field of view", "muted"));
        if (c.orthographic)
            number(line, c.orthoSize, .05, 500, .1);
        else
            number(line, c.fov, 1, 178, 1);
        auto clip = row();
        clip->addWidget(label("Near", "muted"));
        number(clip, c.nearPlane, .001, 1, .01);
        clip->addWidget(label("Far", "muted"));
        number(clip, c.farPlane, 1.1, 100000, 1);
        color("Background", c.background);
        auto sky = new QCheckBox("Procedural sky");
        sky->setChecked(c.skybox);
        layout->addWidget(sky);
        connect(sky, &QCheckBox::toggled, this, [this, id](bool b) {
            scene.cameras.at(id).skybox = b;
            commit(false);
        });
        auto time = row();
        time->addWidget(label("Hour   /   0–24", "muted"));
        number(time, c.hour, 0, 24, .25);
        auto clouds = row();
        clouds->addWidget(label("Cloud cover   /   0–1", "muted"));
        number(clouds, c.clouds, 0, 1, .05);
    }
    if (scene.spins.contains(id)) {
        section("SPIN", [this, id] { scene.spins.erase(id); });
        vector("Angular speed   /   ° per second", scene.spins.at(id).degrees, -100000, 1);
    }
    if (scene.motion.contains(id)) {
        if (playing)
            section("MOTION");
        else
            section("MOTION", [this, id] { scene.motion.erase(id); });
        auto &m = scene.motion.at(id);
        auto mass = row();
        mass->addWidget(label("Mass (kg)", "muted"));
        number(mass, m.mass, .001, 100000, .1);
        vector("Velocity (m/s)", m.velocity);
        vector("Force (N)", m.force);
        vector("Impulse (N·s, next tick)", m.impulse);
        vector("Acceleration (m/s²)", m.acceleration);
        auto gravity = new QCheckBox("Use scene gravity");
        gravity->setChecked(m.useGravity);
        layout->addWidget(gravity);
        connect(gravity, &QCheckBox::toggled, this, [this, id](bool value) {
            scene.motion.at(id).useGravity = value;
            commit(false);
        });
        vector("Scene gravity (m/s²)", scene.gravity);
        auto hint = label("World axes. Add Collision to both objects to block motion.", "muted");
        hint->setWordWrap(true);
        layout->addWidget(hint);
    }
    if (scene.bodies.contains(id)) {
        if (playing) section("RIGID BODY");
        else section("RIGID BODY", [this,id]{ scene.bodies.erase(id); });
        auto &body = scene.bodies.at(id);
        auto controls = row();
        controls->addWidget(label("Type", "muted"));
        auto mode = new QComboBox;
        mode->addItems({"Static", "Dynamic", "Kinematic", "Character"});
        mode->setCurrentIndex(int(body.mode));
        mode->setEnabled(!playing);
        controls->addWidget(mode,1);
        connect(mode,&QComboBox::activated,this,[this,id](int index){
            auto &b=scene.bodies.at(id);
            b.mode=BodyMode(index);
            b.idle=0;
            if (b.mode!=BodyMode::Static) scene.motion.try_emplace(id);
            commit();
        });
        auto value = [&](QString title,float &slot,double lo,double hi,double step){
            auto line=row();
            line->addWidget(label(title,"muted"));
            number(line,slot,lo,hi,step);
        };
        auto toggle = [&](QString title,bool &slot){
            auto check=new QCheckBox(title);
            check->setChecked(slot);
            check->setEnabled(!playing);
            layout->addWidget(check);
            connect(check,&QCheckBox::toggled,this,[this,&slot](bool value){ slot=value; commit(false); });
        };
        if (body.mode==BodyMode::Dynamic) {
            value("Restitution",body.restitution,0,1,.05);
            vector("Torque (N·m)",body.torque);
            toggle("Allow sleep",body.allowSleep);
        }
        if (body.mode==BodyMode::Dynamic || body.mode==BodyMode::Kinematic) {
            vector("Angular velocity (rad/s)",body.angularVelocity);
            toggle("Continuous translation",body.continuous);
        }
        if (body.mode==BodyMode::Character) {
            value("Step height",body.stepHeight,0,10,.05);
            value("Max slope (°)",body.slope,0,89,1);
            if (playing) layout->addWidget(label(body.grounded?"Grounded":"In air","muted"));
        }
    }
    if (scene.collisions.contains(id)) {
        if (playing)
            section("COLLISION");
        else
            section("COLLISION", [this, id] { scene.collisions.erase(id); });
        auto enabled = new QCheckBox("Enabled");
        enabled->setChecked(scene.collisions.at(id).enabled);
        enabled->setEnabled(!playing);
        layout->addWidget(enabled);
        connect(enabled, &QCheckBox::toggled, this, [this, id](bool value) {
            scene.collisions.at(id).enabled = value;
            commit(false);
        });
        auto &shape = scene.collisions.at(id);
        auto trigger = new QCheckBox("Trigger");
        trigger->setChecked(shape.trigger);
        trigger->setEnabled(!playing);
        layout->addWidget(trigger);
        connect(trigger,&QCheckBox::toggled,this,[this,id](bool value){
            scene.collisions.at(id).trigger=value;
            commit(false);
        });
        auto filter = [&](QString title,unsigned &field,int maximum){
            auto line=row();
            line->addWidget(label(title,"muted"));
            auto spin=new QSpinBox;
            spin->setRange(0,maximum);
            spin->setValue(int(field));
            spin->setEnabled(!playing);
            if (maximum==65535) {
                spin->setDisplayIntegerBase(16);
                spin->setPrefix("0x");
                spin->setToolTip("One bit per collision layer. Bit 0 allows layer 0.");
            }
            line->addWidget(spin,1);
            connect(spin,&QSpinBox::valueChanged,this,[this,&field](int value){ field=unsigned(value); commit(false); });
        };
        filter("Collision layer",shape.layer,15);
        filter("Collision mask",shape.mask,65535);
        auto line = row();
        line->addWidget(label("Friction", "muted"));
        number(line, scene.collisions.at(id).friction, 0, 2, .05);
        auto edit = button("Edit hitboxes…", [this, id] {
            guard(this, [&] {
                auto copy = scene.collisions.at(id);
                if (editHitboxes(this, scene, id, copy)) {
                    scene.collisions.at(id) = std::move(copy);
                    commit();
                }
            });
        });
        edit->setEnabled(!playing);
        layout->addWidget(edit);
    }
    if (scene.scripts.contains(id)) {
        for (size_t index = 0; index < scene.scripts.at(id).size(); ++index) {
            auto &script = scene.scripts.at(id)[index];
            if (playing)
                section("DOVSCRIPT");
            else
                section("DOVSCRIPT", [this, id, index] {
                    auto &list = scene.scripts.at(id);
                    list.erase(list.begin() + index);
                    if (list.empty())
                        scene.scripts.erase(id);
                });
            auto line = row();
            auto on = new QCheckBox(q(script.file));
            on->setToolTip(q(script.file));
            on->setChecked(script.enabled);
            line->addWidget(on, 1);
            connect(on, &QCheckBox::toggled, this, [this, id, index](bool b) {
                scene.scripts.at(id)[index].enabled = b;
                commit(false);
            });
            auto edit = button("Edit", [this, id, index] {
                guard(this, [&] { openScript(id, scene.scripts.at(id)[index].file); });
            });
            edit->setEnabled(!playing);
            line->addWidget(edit);
            try {
                auto code = Script::compile(Script::source(project.root() / "Assets/Scripts", script.file));
                for (auto &[key, def] : Script::fields(code)) {
                    auto h = row();
                    auto caption = label(q(key), "muted");
                    caption->setToolTip("Default   " + QString::number(def));
                    h->addWidget(caption, 1);
                    auto box = new QDoubleSpinBox;
                    box->setRange(-1000000, 1000000);
                    box->setDecimals(4);
                    box->setSingleStep(.25);
                    box->setButtonSymbols(QAbstractSpinBox::NoButtons);
                    box->setKeyboardTracking(false);
                    box->setEnabled(!playing);
                    box->setValue(script.values.contains(key) ? script.values.at(key) : def);
                    h->addWidget(box, 1);
                    connect(box, &QDoubleSpinBox::valueChanged, this,
                            [this, id, index, field = key](double v) {
                                scene.scripts.at(id)[index].values[field] = float(v);
                                commit(false);
                            });
                }
            } catch (std::exception &e) {
                auto error = label(QString::fromUtf8(e.what()));
                error->setWordWrap(true);
                error->setStyleSheet("color:#ffac98");
                layout->addWidget(error);
            }
            if (!playing) {
                auto h = row();
                auto reset = button("Reset values", [this, id, index] {
                    scene.scripts.at(id)[index].values.clear();
                    commit();
                });
                reset->setEnabled(!script.values.empty());
                h->addWidget(reset);
            }
        }
    }
    if (view->usesVulkan() && scene.volumes.contains(id)) {
        section("POST PROCESSING VOLUME", [this, id] { scene.volumes.erase(id); });
        auto &p = scene.volumes.at(id);
        layout->addWidget(label("Global · last active volume wins", "muted"));
        auto field = [&](QString title, float &value, double low, double high) {
            auto line = row();
            line->addWidget(label(title, "muted"));
            number(line, value, low, high, .05);
        };
        auto toggle = [&](QString title, bool PostSettings::*member) {
            auto box = new QCheckBox(title);
            box->setChecked(p.*member);
            layout->addWidget(box);
            connect(box, &QCheckBox::toggled, this, [this, id, member](bool b) {
                scene.volumes.at(id).*member = b;
                commit(false);
            });
        };
        toggle("HDR", &PostSettings::hdr);
        toggle("ACES tone mapping (HDR)", &PostSettings::aces);
        field("Exposure EV (HDR)", p.exposure, -16, 16);
        field("Bloom", p.bloom, 0, 5);
        field("Bloom threshold", p.threshold, 0, 32);
        color("Grade tint", p.grade);
        field("Contrast", p.contrast, 0, 3);
        field("Saturation", p.saturation, 0, 3);
        field("Vignette", p.vignette, 0, 1);
        field("SSAO", p.ssao, 0, 3);
        field("AO radius", p.radius, .01, 5);
        field("Depth of field (px)", p.dof, 0, 16);
        field("Focus distance", p.focus, .01, 10000);
        field("Camera motion blur", p.blur, 0, 2);
        field("Screen reflections", p.ssr, 0, 1);
    }
    if (scene.audioListeners.contains(id)) {
        if (playing) section("AUDIO LISTENER");
        else section("AUDIO LISTENER", [this,id]{ scene.audioListeners.erase(id); });
        auto &listener=scene.audioListeners.at(id);
        auto line=row();
        line->addWidget(label("Master volume","muted"));
        number(line,listener.volume,0,1,.05);
        auto enabled=new QCheckBox("Enabled");
        enabled->setChecked(listener.enabled);
        layout->addWidget(enabled);
        connect(enabled,&QCheckBox::toggled,this,[this,id](bool value){
            scene.audioListeners.at(id).enabled=value;
            commit(false);
        });
    }
    if (scene.audioSources.contains(id)) {
        if (playing) section("AUDIO SOURCE");
        else section("AUDIO SOURCE", [this,id]{ scene.audioSources.erase(id); });
        auto &source=scene.audioSources.at(id);
        auto clip=row();
        clip->addWidget(label("WAV clip","muted"));
        auto picker=new QComboBox;
        auto directory = project.root() / "Assets/Audio";
        addAssets(picker, directory, {".wav"}, source.clip, "No clip");
        picker->setEnabled(!playing);
        clip->addWidget(picker,1);
        connect(picker, &QComboBox::activated, this, [this, id, picker, directory](int index) {
            guard(this, [&] {
                auto selected = picker->currentData().toString().toStdString();
                if (index && selected.empty()) return;
                scene.audioSources.at(id).clip = index ?
                    AssetIdentity::reference(directory, AssetIdentity::resolve(directory, selected)) : "";
                commit(false);
            });
        });
        auto numeric=[&](QString title,float &slot,double lo,double hi,double step){
            auto line=row();
            line->addWidget(label(title,"muted"));
            return number(line,slot,lo,hi,step);
        };
        numeric("Volume",source.volume,0,1,.05);
        auto near=numeric("Near distance",source.nearDistance,0,source.farDistance-.001,.1);
        auto far=numeric("Far distance",source.farDistance,source.nearDistance+.001,100000,.5);
        connect(near,&QDoubleSpinBox::valueChanged,far,[far](double value){far->setMinimum(value+.001);});
        connect(far,&QDoubleSpinBox::valueChanged,near,[near](double value){near->setMaximum(value-.001);});
        auto toggle=[&](QString title,bool &slot){
            auto check=new QCheckBox(title);
            check->setChecked(slot);
            layout->addWidget(check);
            connect(check,&QCheckBox::toggled,this,[this,&slot](bool value){ slot=value; commit(false); });
        };
        toggle("Enabled",source.enabled);
        toggle("Spatial",source.spatial);
        toggle("Loop",source.loop);
        toggle("Play on start",source.playOnStart);
    }
    auto property = [&](QString caption, float &value, double low, double high, double step) {
        auto line = row();
        line->addWidget(label(caption, "muted"));
        number(line, value, low, high, step);
    };
    if (scene.constantForces.contains(id)) {
        section("CONSTANT FORCE", [this, id] { scene.constantForces.erase(id); });
        vector("World force / N", scene.constantForces.at(id));
        if (!scene.motion.contains(id))
            layout->addWidget(label("Add Motion or a dynamic Rigid Body to apply this force.", "muted"));
    }
    if (scene.ambientLights.contains(id)) {
        section("AMBIENT LIGHT", [this, id] { scene.ambientLights.erase(id); });
        auto &light = scene.ambientLights.at(id);
        color("Color", light.color);
        property("Intensity", light.intensity, 0, 16, .05);
    }
    if (scene.fogVolumes.contains(id)) {
        section("FOG VOLUME", [this, id] { scene.fogVolumes.erase(id); });
        auto &fog = scene.fogVolumes.at(id);
        property("Radius", fog.radius, .01, 100000, .5);
        property("Density", fog.density, 0, 4, .005);
    }
    if (scene.lodGroups.contains(id)) {
        section("LOD GROUP", [this, id] { scene.lodGroups.erase(id); });
        auto &lod = scene.lodGroups.at(id);
        property("Switch distance", lod.distance, .01, 100000, .5);
        auto shape = new QComboBox;
        shape->addItems({"Cube", "Quad", "Sphere", "None"});
        shape->setCurrentText(q(lod.farShape));
        shape->setToolTip("Mesh used beyond the switch distance");
        layout->addWidget(shape);
        connect(shape, &QComboBox::textActivated, this, [this, id](const QString &text) {
            scene.lodGroups.at(id).farShape = text.toStdString();
            commit(false);
        });
        if (!scene.meshes.contains(id))
            layout->addWidget(label("Add a Mesh Renderer to use LOD.", "muted"));
    }
    std::vector<CatalogItem> choices;
    auto offer = [&](bool available, QString name, QString group, QString description, QString icon,
                     std::function<void()> apply) {
        if (available)
            choices.push_back({name, group, description, icon, [this, apply] { apply(); commit(); }});
    };
    if (!playing) {
        choices.push_back({"Script Behaviour", "Utilities", "Create or attach a DovScript Behaviour.", "Empty",
                           [this, id] { openScript(id); }});
        offer(!scene.audioSources.contains(id), "Audio Source", "Audio", "Play a WAV clip locally or in 3D space.", "Audio",
              [this, id] { scene.audioSources.try_emplace(id); });
        offer(!scene.audioListeners.contains(id), "Audio Listener", "Audio", "Set the point of reference for 3D audio.", "Audio",
              [this, id] { scene.audioListeners.try_emplace(id); });
        offer(!scene.bodies.contains(id), "Rigid Body", "Physics", "Add a body with motion and collision.", "Cube",
              [this, id] { scene.bodies.try_emplace(id); scene.motion.try_emplace(id); scene.collisions.try_emplace(id); });
        offer(!scene.collisions.contains(id), "Collision", "Physics", "Edit a collider with one or more hitboxes.", "Cube",
              [this, id] { scene.collisions.try_emplace(id); });
        offer(!scene.motion.contains(id), "Motion", "Physics", "Set velocity, force, acceleration and gravity.", "Cube",
              [this, id] { scene.motion.try_emplace(id); });
        offer(!scene.constantForces.contains(id), "Constant Force", "Physics", "Apply a continuous world-space force to Motion.", "Cube",
              [this, id] { scene.constantForces.try_emplace(id, Vec3(0)); });
        offer(!scene.ambientLights.contains(id), "Ambient Light", "Lighting & Environment", "Add a uniform light contribution to the scene.", "Light",
              [this, id] { scene.ambientLights.try_emplace(id); });
        offer(!scene.fogVolumes.contains(id), "Fog Volume", "Lighting & Environment", "Blend distance fog in as the camera enters the volume.", "Light",
              [this, id] { scene.fogVolumes.try_emplace(id); });
        offer(!scene.lodGroups.contains(id), "LOD Group", "Rendering", "Use a simpler mesh at a configurable distance.", "Cube",
              [this, id] { scene.lodGroups.try_emplace(id); });
    }
    offer(view->usesVulkan() && !scene.volumes.contains(id), "Post Processing Volume", "Rendering", "Configure the camera's post-processing effects.", "Camera",
          [this, id] { scene.volumes[id] = scene.post; });
    offer(!scene.meshes.contains(id), "Mesh Renderer", "Rendering", "Render a mesh with an editable material.", "Cube",
          [this, id] { scene.meshes.try_emplace(id); });
    offer(!scene.spins.contains(id), "Spin", "Utilities", "Rotate continuously around the local axes.", "Cube",
          [this, id] { scene.spins.try_emplace(id); });
    offer(!scene.cameras.contains(id), "Camera", "Utilities", "Render the scene from this object's position.", "Camera",
          [this, id] { scene.cameras.try_emplace(id); });
    if (!scene.lights.contains(id))
        for (auto [name, type, description] : std::initializer_list<std::tuple<QString, int, QString>>{
                 {"Directional Light", 0, "Illuminate the scene with parallel rays."},
                 {"Point Light", 1, "Illuminate nearby surfaces in every direction."},
                 {"Spot Light", 2, "Project light in a configurable cone."}})
            offer(true, name, "Lighting & Environment", description, "Light",
                  [this, id, type] { scene.lights[id].type = type; });
    if (!choices.empty()) {
        layout->addSpacing(7);
        layout->addWidget(button("+  Add component", [this, choices] {
            guard(this, [&] { chooseTool(this, "Add Component", "componentCatalog", choices); });
        }, "primary"));
    }
    layout->addStretch();
    auto uuid = label("ID    " + q(id.substr(0, 8)), "muted");
    uuid->setToolTip(q(id));
    layout->addWidget(uuid);
    inspector->setWidget(content);
}
} // namespace Dov
