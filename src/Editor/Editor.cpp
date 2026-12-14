#include "CanvasEditor.hpp"
#include "../Hub/Package.hpp"
#include "../Hub/FirstPerson.hpp"
#include "Editor.hpp"
#include <algorithm>
namespace Dov {
fs::path Editor::cache() const {
    return project.root() / "Cache" / (project.mainScene().filename().string() + ".autosave");
}
Editor::Editor(Project p, bool test) : project(p), scene(p.load()), testing(test) {
    Assets::use(project.root() / "Assets");
    setAcceptDrops(true);
    saved = checkpoint = scene.serialize();
    if (!test && fs::exists(cache()) &&
        fs::last_write_time(cache()) > fs::last_write_time(project.mainScene())) {
        if (QMessageBox::question(this, "Recovery", "Restore the newer autosave?") == QMessageBox::Yes) {
            guard(this, [&] {
                scene = Scene::parse(read(cache()));
                checkpoint = scene.serialize();
            });
        } else
            fs::remove(cache());
    }
    const auto available = QGuiApplication::primaryScreen()->availableGeometry().size();
    resize(test ? QSize(1450, 900) : QSize(1450, 900).boundedTo(available - QSize(36, 64)));
    setWindowTitle(q(p.name) + "   /   DovEngine [*]");
    setWindowModified(saved != checkpoint);
    view = new Viewport(scene);
    view->select = [this](Id id) { choose(id); };
    view->changed = [this] { commit(); };
    auto center = new QWidget;
    auto layout = new QVBoxLayout(center);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto viewportBar = new QWidget;
    viewportBar->setObjectName("viewportBar");
    auto top = new QHBoxLayout(viewportBar);
    top->setContentsMargins(8, 3, 9, 3);
    top->setSpacing(5);
    layout->addWidget(viewportBar);
    tabs = new QTabBar;
    tabs->addTab("Scene");
    tabs->addTab("Game");
    tabs->setAccessibleName("Viewport mode");
    tabs->setDocumentMode(true);
    tabs->setDrawBase(false);
    top->addWidget(tabs);
    top->addStretch();
    auto mode = [&](QString text, bool value, auto set) {
        auto w = new QPushButton(text);
        w->setCheckable(true);
        w->setChecked(value);
        top->addWidget(w);
        connect(w, &QPushButton::toggled, this, [this, set](bool x) {
            set(x);
            view->update();
        });
        connect(tabs, &QTabBar::currentChanged, w, [w](int i) { w->setVisible(!i); });
    };
    top->addWidget(label("Sky", "muted"));
    skyPreset = new QComboBox;
    skyPreset->addItems({"Daylight", "Sunset", "Night", "Solid"});
    skyPreset->setToolTip("Change the active camera sky. Select the camera to adjust the hour and clouds.");
    top->addWidget(skyPreset);
    connect(skyPreset, &QComboBox::activated, this, [this](int i) {
        if (auto id = scene.camera()) {
            auto &cam = scene.cameras.at(*id);
            cam.skybox = i != 3;
            if (cam.skybox)
                cam.hour = i == 0 ? 14.f : i == 1 ? 17.4f : 22.f;
            commit();
            if (view->game)
                view->setFocus();
        }
    });
    mode("Grid", view->grid, [this](bool b) { view->grid = b; });
    mode("Wire", false, [this](bool b) { view->wire = b; });
    mode("Ortho", view->camera.orthographic, [this](bool b) { view->camera.orthographic = b; });
    connect(tabs, &QTabBar::currentChanged, this, [this](int i) {
        view->resetInput();
        view->game = i == 1;
        view->setFocus();
        view->update();
    });
    layout->addWidget(view, 1);
    setCentralWidget(center);
    view->initialize(p.api,testing);
    view->graphics=Graphics::load(project.root()/"Assets");
    if(view->usesVulkan()){
        auto modeList=new QComboBox;
        modeList->addItems({"Lit","Unlit","Normals","Shadow map"});
        modeList->setToolTip("Scene shading. Disable Wire to inspect material output.");
        top->addWidget(modeList);
        connect(modeList,&QComboBox::activated,this,[this](int i){view->debugMode=i;view->update();});
        connect(tabs,&QTabBar::currentChanged,modeList,[modeList](int i){modeList->setVisible(!i);});
    }
    toolbar();
    panels();
    auto device = label(q(view->device()), "muted");
    device->setToolTip(device->text());
    device->setText(device->fontMetrics().elidedText(device->text(), Qt::ElideRight, 380));
    statusBar()->addWidget(device);
    stats = label("", "muted");
    statusBar()->addPermanentWidget(stats);
    view->stats = [this](QString s) { stats->setText(s); };
    defaultState = saveState();
    if (!test) {
        auto state = QSettings().value("layout").toByteArray();
        if (!state.isEmpty())
            restoreState(state);
    }
    setLogSink([out = QPointer<QPlainTextEdit>(console)](std::string text) {
        if (out)
            QMetaObject::invokeMethod(
                out,
                [out, text] {
                    if (out)
                        out->appendPlainText(q(text));
                },
                Qt::QueuedConnection);
    });
    log("Opened " + project.name);
    log(view->device());
    for (auto &o : scene.objects)
        if (scene.meshes.contains(o.id) && o.parent.empty()) {
            selection = o.id;
            break;
        }
    for (auto &o : scene.objects)
        if (scene.scripts.contains(o.id) && o.parent.empty()) {
            selection = o.id;
            break;
        }
    if (selection.empty() && scene.objects.size() > 3)
        selection = scene.objects[3].id;
    refresh();
    browse();
    connect(&ticker, &QTimer::timeout, this, [this] { onFrame(); });
    clock.start();
    auto fps=view->graphics.fps;
    if(p.profile=="Lightweight" && !fs::exists(project.root()/"Assets/Graphics.json"))fps=30;
    ticker.start(fps?std::max(1,int(std::round(1000./fps))):0);
    connect(&autosave, &QTimer::timeout, this, [this] {
        if (!playing && checkpoint == saved) {
            std::error_code ec;
            fs::remove(cache(), ec);
        }
        if (!playing && checkpoint != saved)
            try {
                write(cache(), checkpoint);
                log("Recovery copy saved");
            } catch (std::exception &e) {
                log(e.what());
            }
    });
    if (!test)
        autosave.start(30000);
}
Editor::~Editor() {
    setLogSink({});
}
void Editor::toolbar() {
    auto file = menuBar()->addMenu("File");
    auto edit = menuBar()->addMenu("Edit");
    createMenu = menuBar()->addMenu("GameObject");
    auto action = [this](QMenu *m, QString text, QKeySequence key, std::function<void()> fn) {
        auto a = m->addAction(text);
        a->setShortcut(key);
        connect(a, &QAction::triggered, this, [this, fn] { guard(this, fn); });
        return a;
    };
    action(file, "Import asset…", QKeySequence("Ctrl+I"), [this] {
        auto file = QFileDialog::getOpenFileName(this, "Import asset", {},
                                                 "Assets (*.obj *.stl *.glb *.gltf *.fbx *.3ds *.ply *.dae "
                                                 "*.png *.jpg *.jpeg *.tga *.bmp *.ppm *.hdr *.wav *.dovscript)");
        if (!file.isEmpty())
            importAsset(pathOf(file));
    });
    action(file, "Save scene", QKeySequence::Save, [this] { save(); });
    action(file, "Save scene as…", QKeySequence::SaveAs, [this] {
        if (playing)
            return;
        auto file = QFileDialog::getSaveFileName(
            this, "New scene", showPath(project.root() / "Assets/Scenes"), "Dov scene (*.dovscene)");
        if (file.isEmpty())
            return;
        if (!file.endsWith(".dovscene"))
            file += ".dovscene";
        auto path = pathOf(file);
        auto rel = fs::relative(path, project.root());
        if (rel.empty() || *rel.begin() != "Assets")
            throw std::runtime_error("Choose a path inside the Assets folder");
        auto old = cache();
        write(path, scene.serialize());
        project.entry = showPath(rel).toStdString();
        project.save();
        saved = checkpoint;
        setWindowModified(false);
        fs::remove(old);
        browse();
    });
    action(file, "Build Game…", QKeySequence("Ctrl+Shift+B"), [this] {
        if (playing) throw std::runtime_error("Stop Play Mode before building");
        auto parent = QFileDialog::getExistingDirectory(this, "Build Game / Select output parent folder",
                                                       showPath(project.root() / "Builds"));
        if (parent.isEmpty()) return;
        auto name = q(project.name);
        auto output = pathOf(parent) / pathOf(name);
        for (int i=2; fs::exists(output); ++i)
            output = pathOf(parent) / pathOf(name+"-"+QString::number(i));
        save();
#ifdef _WIN32
        constexpr bool windows = true;
#else
        constexpr bool windows = false;
#endif
        auto exe = buildGame(project, pathOf(QCoreApplication::applicationDirPath()), output, windows);
        QMessageBox::information(this, "Game built", "Start " + showPath(exe.filename()) +
            "\nShare the entire folder, including GameData and libraries.\n" + showPath(output));
        QDesktopServices::openUrl(QUrl::fromLocalFile(showPath(output)));
    });
    action(file, "Export Project…", {}, [this] {
        if (playing) throw std::runtime_error("Stop Play Mode before exporting");
        auto name = QFileDialog::getSaveFileName(this, "Export editable project",
            showPath(project.root().parent_path()) + "/" + q(project.name) + ".dovpack",
            "Dov project package (*.dovpack)");
        if (name.isEmpty()) return;
        if (!name.endsWith(".dovpack")) name += ".dovpack";
        save();
        packProject(project, pathOf(name));
        statusBar()->showMessage("Project exported to " + name, 7000);
    });
    action(file, "Open project folder", {},
           [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(showPath(project.root()))); });
    action(file, "Close", QKeySequence::Close, [this] { close(); });
    action(edit, "Undo", QKeySequence::Undo, [this] { history(false); });
    action(edit, "Redo", QKeySequence::Redo, [this] { history(true); });
    action(edit, "Copy object", QKeySequence::Copy, [this] { copy(); });
    action(edit, "Paste object", QKeySequence::Paste, [this] { paste(); });
    action(edit, "Duplicate", QKeySequence("Ctrl+D"), [this] {
        if (scene.contains(selection)) {
            selection = scene.duplicate(selection);
            scene.at(selection).transform.position.x += .6f;
            commit();
        }
    });
    action(edit, "Delete", QKeySequence(Qt::Key_Delete), [this] {
        std::vector<Id> ids;
        for (auto w : tree->selectedItems())
            ids.push_back(w->data(0, Qt::UserRole).toString().toStdString());
        for (auto &id : ids)
            if (scene.contains(id))
                scene.erase(id);
        selection.clear();
        commit();
    });
    for (auto name : {"Empty", "Cube", "Triangle", "Sphere", "Cylinder", "Capsule", "Plane", "Quad", "Sprite",
                      "Camera", "Light"})
        action(createMenu, name, {}, [this, name] { create(name); });
    auto gameplay = createMenu->addMenu("Gameplay");
    for (int kind = 0; kind < 3; ++kind) {
        action(gameplay, kind == 0 ? "Install gameplay scripts" : kind == 1 ? "First person player" : "AI drone", {}, [this, kind] {
            if (playing) return;
            installGameplay(project.root() / "Assets/Scripts");
            browse();
            if (kind == 0) return;
            if (kind == 1)
                for (auto &[id, scripts] : scene.scripts)
                    for (auto &script : scripts)
                        if (script.file == "DovPilot.dovscript")
                            throw std::runtime_error("This scene already contains a first person player.");
            selection = kind == 1 ? addPilot(scene, {0, .91f, 0}) : addDrone(scene, {0, 1.56f, -8});
            commit();
        });
    }
    auto window = menuBar()->addMenu("Window");
    window->setObjectName("window");
    if(view->usesVulkan()){
        action(window,"Graphics Settings…",{},[this]{graphicsSettings();});
        action(window,"Lighting…",{},[this]{
            QStringList entries;
            std::vector<Id> ids;
            for(auto &o:scene.objects)if(scene.lights.contains(o.id)||scene.cameras.contains(o.id)){
                entries<<QString::number(ids.size()+1)+"    "+q(o.name)+(scene.lights.contains(o.id)?"  /  Light":"  /  Atmosphere");
                ids.push_back(o.id);
            }
            if(entries.empty()){QMessageBox::information(this,"Lighting","Add a Light or Camera to edit lighting.");return;}
            auto item=QInputDialog::getItem(this,"Lighting","Edit in Inspector",entries,0,false);
            if(!item.isEmpty())choose(ids.at(entries.indexOf(item)));
        });
    }
    action(window, "Game UI…", {}, [this] {
        if (playing) throw std::runtime_error("Stop Play Mode before editing Game UI.");
        if (editCanvas(this,scene.canvas,project.root()/"Assets/Textures")) commit();
    });
    action(window, "Reset layout", {}, [this] { restoreState(defaultState); });
    tools = addToolBar("Tools");
    tools->setObjectName("tools");
    tools->setMovable(false);
    tools->setContextMenuPolicy(Qt::PreventContextMenu);
    auto icon = label("");
    icon->setPixmap(logo().pixmap(28, 28));
    tools->addWidget(icon);
    auto identity = new QWidget;
    auto identityLayout = new QVBoxLayout(identity);
    identityLayout->setSpacing(0);
    identityLayout->setContentsMargins(3, 0, 5, 0);
    auto projectName = label(q(project.name), "fieldLabel");
    projectName->setToolTip(showPath(project.file));
    projectName->setText(projectName->fontMetrics().elidedText(q(project.name), Qt::ElideRight, 135));
    identityLayout->addWidget(projectName);
    identityLayout->addWidget(label("DovEngine " DOV_ENGINE_VERSION, "muted"));
    tools->addWidget(identity);
    tools->addSeparator();
    auto group = new QActionGroup(this);
    int index = 0;
    for (QString name : {"Move", "Rotate", "Scale"}) {
        int i = index++;
        auto a = tools->addAction(name);
        group->addAction(a);
        a->setCheckable(true);
        a->setChecked(!i);
        a->setShortcut(QKeySequence(QString::number(i + 1)));
        connect(a, &QAction::triggered, this, [this, i] {
            view->tool = i;
            view->update();
        });
    }
    auto toggle = [this](QString text, bool &flag) {
        auto a = tools->addAction(text);
        a->setCheckable(true);
        connect(a, &QAction::toggled, this, [this, &flag](bool state) {
            flag = state;
            view->update();
        });
    };
    toggle("Local", view->local);
    toggle("Snap", view->snap);
    auto spacer = [this] {
        auto w = new QWidget;
        w->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        tools->addWidget(w);
    };
    spacer();
    tools->addWidget(playBtn = button("Play", [this] { run(true); }, "primary"));
    tools->addWidget(pauseBtn = button("Pause", [this] { pause(); }));
    tools->addWidget(stepBtn = button("Step", [this] { step(); }));
    tools->addWidget(stopBtn = button("Stop", [this] { run(false); }, "stop"));
    playBtn->setIcon(controlIcon(Control::Play));
    pauseBtn->setIcon(controlIcon(Control::Pause));
    stepBtn->setIcon(controlIcon(Control::Step));
    stopBtn->setIcon(controlIcon(Control::Stop));
    spacer();
    tools->addWidget(scriptButton = button("Script", [this] {
                         guard(this, [this] {
                             openScript(selection);
                         });
                     }));
    scriptButton->setToolTip("Create, attach or edit a DovScript on the selected object");
    scriptButton->setIcon(controlIcon(Control::Code));
    auto focus = button("Focus", [this] { view->focusSelection(); });
    focus->setIcon(controlIcon(Control::Focus));
    tools->addWidget(focus);
    auto saveScene = button("Save scene", [this] { guard(this, [this] { save(); }); });
    saveScene->setIcon(controlIcon(Control::Save));
    tools->addWidget(saveScene);
}
void Editor::panels() {
    auto dock = [this](QString name, Qt::DockWidgetArea area, QWidget *body) {
        auto d = new QDockWidget(name, this);
        d->setObjectName(name);
        d->setWidget(body);
        addDockWidget(area, d);
        findChild<QMenu *>("window")->addAction(d->toggleViewAction());
        return d;
    };
    auto left = new QWidget;
    left->setObjectName("panelBody");
    auto l = new QVBoxLayout(left);
    l->setContentsMargins(7, 8, 7, 5);
    auto row = new QHBoxLayout;
    l->addLayout(row);
    search = new QLineEdit;
    search->setPlaceholderText("Search objects");
    search->setAccessibleName("Search hierarchy");
    search->setClearButtonEnabled(true);
    row->addWidget(search);
    auto add = new QPushButton("+");
    add->setObjectName("primary");
    add->setMenu(createMenu);
    add->setToolTip("Create GameObject");
    row->addWidget(add);
    tree = new Hierarchy;
    l->addWidget(tree);
    tree->setHeaderHidden(true);
    tree->setIndentation(16);
    tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tree->setDragDropMode(QAbstractItemView::InternalMove);
    tree->setDefaultDropAction(Qt::MoveAction);
    tree->setEditTriggers(QAbstractItemView::EditKeyPressed);
    tree->parentItem = [this](Id child, Id parent) {
        guard(this, [&] {
            scene.reparent(child, parent);
            selection = child;
            commit();
        });
    };
    connect(search, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        if (item) {
            view->selected = selection = item->data(0, Qt::UserRole).toString().toStdString();
            inspect();
            view->update();
        }
    });
    connect(tree, &QTreeWidget::itemDoubleClicked, this, [this] { view->focusSelection(); });
    connect(tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item) {
        auto id = item->data(0, Qt::UserRole).toString().toStdString();
        if (!scene.contains(id))
            return;
        auto &o = scene.at(id);
        o.active = item->checkState(0) == Qt::Checked;
        playBtn->setEnabled(!playing && scene.camera().has_value());
        o.name = item->text(0).toStdString();
        commit(false);
        inspect();
    });
    auto a = dock("Hierarchy", Qt::LeftDockWidgetArea, left);
    inspector = new QScrollArea;
    inspector->setWidgetResizable(true);
    inspector->setMinimumWidth(280);
    auto b = dock("Inspector", Qt::RightDockWidgetArea, inspector);
    resizeDocks({a, b}, {238, 315}, Qt::Horizontal);
    bottom = new QTabWidget;
    bottom->setDocumentMode(true);
    bottom->tabBar()->setDrawBase(false);
    auto browser = new QWidget;
    browser->setObjectName("panelBody");
    auto flow = new QVBoxLayout(browser);
    flow->setContentsMargins(6, 5, 6, 5);
    auto bar = new QHBoxLayout;
    flow->addLayout(bar);
    bar->addWidget(button("Import…", [this] {
        guard(this, [this] {
            auto file =
                QFileDialog::getOpenFileName(this, "Import asset", {},
                                             "Assets (*.obj *.stl *.glb *.gltf *.fbx *.3ds *.ply "
                                             "*.dae *.png *.jpg *.jpeg *.tga *.bmp *.ppm *.hdr *.wav *.dovscript)");
            if (!file.isEmpty())
                importAsset(pathOf(file));
        });
    }));
    bar->addWidget(button("+ Material", [this] { guard(this, [this] { saveMaterial(); }); }));
    bar->addWidget(button("Refresh", [this] {
        guard(this, [this] {
            Assets::use(project.root() / "Assets");
            browse();
            inspect();
            view->update();
        });
    }));
    bar->addStretch();
    assets = new QTreeWidget;
    assets->setHeaderHidden(true);
    assets->setIndentation(18);
    flow->addWidget(assets);
    connect(assets, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *i) {
        guard(this, [&] { assetOpen(pathOf(i->data(0, Qt::UserRole).toString())); });
    });
    bottom->addTab(browser, "Project");
    auto panel = new QWidget;
    panel->setObjectName("panelBody");
    auto area = new QVBoxLayout(panel);
    area->setContentsMargins(6, 4, 6, 4);
    console = new QPlainTextEdit;
    console->setObjectName("console");
    console->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    console->setReadOnly(true);
    console->setMaximumBlockCount(2000);
    area->addWidget(console);
    auto head = new QHBoxLayout;
    area->addLayout(head);
    auto query = new QLineEdit;
    query->setPlaceholderText("Find in console");
    query->setAccessibleName("Find in console");
    query->setClearButtonEnabled(true);
    head->addWidget(query);
    connect(query, &QLineEdit::returnPressed, this, [this, query] {
        if (!console->find(query->text())) {
            console->moveCursor(QTextCursor::Start);
            console->find(query->text());
        }
    });
    head->addWidget(button("Clear", [this] { console->clear(); }));
    bottom->addTab(panel, "Console");
    auto c = dock("Assets", Qt::BottomDockWidgetArea, bottom);
    resizeDocks({c}, {203}, Qt::Vertical);
    setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
}
void Editor::browse() {
    assets->clear();
    auto base = project.root() / "Assets";
    if (!fs::is_directory(base))
        return;
    std::map<fs::path, QTreeWidgetItem *> nodes;
    nodes[base] = assets->invisibleRootItem();
    for (auto &e : fs::recursive_directory_iterator(base)) {
        auto file = e.path();
        if (e.is_regular_file() && file.extension() == ".meta")
            continue;
        auto parent = nodes.at(file.parent_path());
        auto node = new QTreeWidgetItem(parent, {showPath(file.filename())});
        nodes[file] = node;
        node->setData(0, Qt::UserRole, showPath(file));
        node->setIcon(0, objectIcon(e.is_directory() ? "Group" : "Cube"));
        if (file.extension() == ".dovscene" || file.extension() == ".dovscript") {
            parent->setExpanded(true);
            node->setForeground(0, QColor("#ff9aaa"));
        }
    }
    for (QString folder : {"Scenes", "Scripts", "Audio"})
        for (int i = 0; i < assets->topLevelItemCount(); ++i)
            if (assets->topLevelItem(i)->text(0) == folder) {
                auto scenes = assets->takeTopLevelItem(i);
                assets->insertTopLevelItem(0, scenes);
                scenes->setExpanded(true);
                break;
            }
}
void Editor::assetOpen(const fs::path &path) {
    if (playing || !fs::is_regular_file(path))
        return;
    if (path.extension() == ".dovscript" && path.parent_path() == project.root() / "Assets/Scripts") {
        openScript({}, showPath(path.filename()).toStdString());
        return;
    }
    if (path.extension() == ".dovmat") {
        if (!scene.meshes.contains(selection))
            throw std::runtime_error("Select an object with a mesh first");
        auto loaded=loadMaterialFile(path);
        if(!loaded.texture.empty())Assets::texture(loaded.texture);
        for(auto &file:loaded.maps)if(!file.empty())Assets::texture(file);
        auto &m=scene.meshes.at(selection);
        loaded.shape=m.shape;
        m=std::move(loaded);
        commit();
        return;
    }
    if (path.extension() != ".dovscene") {
        importAsset(path);
        return;
    }
    if (!confirm())
        return;
    auto next = Scene::parse(read(path));
    project.entry = showPath(fs::relative(path, project.root())).toStdString();
    project.save();
    scene = std::move(next);
    saved = checkpoint = scene.serialize();
    undoList.clear();
    redoList.clear();
    selection.clear();
    setWindowModified(false);
    refresh();
    log("Loaded " + project.entry);
}
void Editor::dragEnterEvent(QDragEnterEvent *e) {
    if (!playing && e->mimeData()->hasUrls() && e->mimeData()->urls().first().isLocalFile())
        e->acceptProposedAction();
}
void Editor::dropEvent(QDropEvent *e) {
    for (auto &url : e->mimeData()->urls())
        if (url.isLocalFile())
            guard(this, [&] { importAsset(pathOf(url.toLocalFile())); });
    e->acceptProposedAction();
}
void Editor::importAsset(const fs::path &file) {
    if (playing)
        throw std::runtime_error("Stop Play Mode before importing");
    auto ext = showPath(file.extension()).toLower();
    if (ext == ".wav") {
        auto folder=project.root()/"Assets/Audio";
        fs::create_directories(folder);
        if (fs::is_symlink(folder)) throw std::runtime_error("Linked Audio folders are unsupported");
        auto destination=folder/file.filename();
        if (fs::exists(destination) && !fs::equivalent(destination,file))
            throw std::runtime_error("An audio clip with that name already exists");
        Audio::validateWav(file);
        if (!fs::exists(destination)) fs::copy_file(file,destination);
        browse();
        inspect();
        statusBar()->showMessage("Audio imported / "+showPath(file.filename()),4500);
        return;
    }
    if (ext == ".dovscript") {
        auto folder = project.root() / "Assets/Scripts";
        auto name = showPath(file.filename()).toStdString();
        auto destination = Script::location(folder, name);
        auto text = Script::source(file.parent_path(), name);
        Script::compile(text);
        fs::create_directories(folder);
        if (!fs::exists(destination))
            write(destination, text);
        else if (!fs::equivalent(destination, file))
            throw std::runtime_error("A script with this name exists. Rename the file before importing.");
        browse();
        if (scene.contains(selection))
            attachScript(selection, name);
        else
            statusBar()->showMessage("Script imported. Select an object and click Script to attach it.",
                                     4500);
        return;
    }
    const QStringList images{".png", ".jpg", ".jpeg", ".tga", ".bmp", ".ppm", ".hdr"};
    const QStringList formats{".obj", ".stl", ".gltf", ".glb", ".fbx", ".dae", ".3ds", ".ply"};
    bool image = images.contains(ext);
    if (!image && !formats.contains(ext))
        throw std::runtime_error("Unsupported file format");
    auto name = Assets::importFile(file, image);
    if (image) {
        if (!scene.meshes.contains(selection))
            selection = scene.create(showPath(file.stem()).toStdString(), "Sprite");
        auto &m = scene.meshes.at(selection);
        m.albedo = Vec3(1);
        m.texture = name;
        if (m.shape == "Sprite") {
            auto &t = Assets::texture(name);
            scene.at(selection).transform.scale.x = float(t.width) / t.height;
        }
    } else {
        selection = scene.create(showPath(file.stem()).toStdString(), "model:" + name);
        scene.at(selection).transform.position.y = .5f;
        scene.meshes.at(selection).albedo = Vec3(.85f);
    }
    log("Imported " + name);
    commit();
    browse();
    view->focusSelection();
}
void Editor::saveMaterial() {
    if (playing || !scene.meshes.contains(selection))
        throw std::runtime_error("Select a mesh outside Play Mode");
    auto folder = project.root() / "Assets/Materials";
    fs::create_directories(folder);
    auto dest = QFileDialog::getSaveFileName(this, "Create material", showPath(folder / "Material.dovmat"),
                                             "Dov material (*.dovmat)");
    if (dest.isEmpty())
        return;
    if (!dest.endsWith(".dovmat"))
        dest += ".dovmat";
    auto m = scene.meshes.at(selection);
    saveMaterialFile(pathOf(dest),m);
    log("Material saved");
    browse();
}
void Editor::populate() {
    QSignalBlocker block(tree);
    QSet<QString> expanded;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
        if ((*it)->isExpanded())
            expanded.insert((*it)->data(0, Qt::UserRole).toString());
    tree->clear();
    std::map<Id, QTreeWidgetItem *> nodes;
    for (auto &o : scene.objects) {
        auto n = new QTreeWidgetItem(QStringList{q(o.name)});
        nodes[o.id] = n;
        n->setData(0, Qt::UserRole, q(o.id));
        n->setFlags(n->flags() | Qt::ItemIsEditable | Qt::ItemIsUserCheckable);
        n->setCheckState(0, o.active ? Qt::Checked : Qt::Unchecked);
        n->setIcon(0, objectIcon(scene.cameras.contains(o.id)  ? "Camera"
                                 : scene.lights.contains(o.id) ? "Light"
                                 : scene.meshes.contains(o.id) ? q(scene.meshes.at(o.id).shape)
                                                               : "Group"));
    }
    for (auto &o : scene.objects)
        if (o.parent.empty())
            tree->addTopLevelItem(nodes[o.id]);
        else
            nodes.at(o.parent)->addChild(nodes[o.id]);
    for (auto &[key, node] : nodes)
        node->setExpanded(expanded.contains(q(key)));
    filter();
    if (nodes.contains(selection)) {
        tree->setCurrentItem(nodes.at(selection));
        tree->scrollToItem(nodes.at(selection));
    }
}
void Editor::filter() {
    QSignalBlocker block(tree);
    for (QTreeWidgetItemIterator it(tree); *it; ++it) {
        auto n = *it;
        bool match = n->text(0).contains(search->text(), Qt::CaseInsensitive);
        n->setHidden(!match);
        if (match && !search->text().isEmpty())
            while ((n = n->parent())) {
                n->setHidden(false);
                n->setExpanded(true);
            }
    }
}
void Editor::choose(Id id) {
    selection = id;
    refresh();
}
void Editor::syncSky() {
    auto id = scene.camera();
    skyPreset->setEnabled(id.has_value());
    if (!id)
        return;
    const auto &c = scene.cameras.at(*id);
    int index = !c.skybox ? 3 : c.hour < 5 || c.hour >= 19 ? 2 : c.hour >= 16 || c.hour < 7 ? 1 : 0;
    if (skyPreset->currentIndex() != index)
        skyPreset->setCurrentIndex(index);
}
void Editor::refresh() {
    syncSky();
    scriptButton->setEnabled(!playing);
    if (!scene.contains(selection))
        selection.clear();
    view->selected = selection;
    playBtn->setEnabled(!playing && scene.camera().has_value());
    pauseBtn->setEnabled(playing);
    pauseBtn->setText(paused ? "Resume" : "Pause");
    stepBtn->setEnabled(playing && paused);
    stopBtn->setEnabled(playing);
    populate();
    inspect();
    view->update();
}
void Editor::commit(bool rebuild) {
    syncSky();
    if(!rebuild)updatePreview();
    if (!playing) {
        auto state = scene.serialize();
        if (checkpoint != state) {
            undoList.push_back(checkpoint);
            if (undoList.size() > 70)
                undoList.erase(undoList.begin());
            checkpoint = std::move(state);
            redoList.clear();
            setWindowModified(checkpoint != saved);
        }
    }
    if (rebuild)
        refresh();
    else
        view->update();
}
void Editor::history(bool redo) {
    if (playing)
        return;
    auto &from = redo ? redoList : undoList;
    auto &dest = redo ? undoList : redoList;
    if (from.empty())
        return;
    auto restored = Scene::parse(from.back());
    dest.push_back(checkpoint);
    checkpoint = from.back();
    from.pop_back();
    scene = std::move(restored);
    setWindowModified(checkpoint != saved);
    refresh();
}
void Editor::create(std::string kind) {
    selection = scene.create(kind, kind);
    auto &t = scene.at(selection).transform;
    if (kind == "Camera")
        t = view->eye;
    else if (kind == "Light")
        t = {{2, 4, 2}, {-45, -25, 0}};
    else
        t.position = {0, .5, 0};
    commit();
}
void Editor::copy() {
    if (!scene.contains(selection))
        return;
    auto clone = scene;
    clone.reparent(selection, {});
    std::vector<Id> others;
    for (auto &o : clone.objects)
        if (o.parent.empty() && o.id != selection)
            others.push_back(o.id);
    for (auto &i : others)
        clone.erase(i);
    auto text = "DovObject\n" + q(clone.serialize());
    if (testing)
        testClipboard = text;
    else
        QApplication::clipboard()->setText(text);
}
void Editor::paste() {
    auto text = testing ? testClipboard : QApplication::clipboard()->text();
    if (!text.startsWith("DovObject\n"))
        return;
    auto source = Scene::parse(text.mid(10).toStdString());
    std::map<Id, Id> ids;
    for (auto &o : source.objects)
        ids[o.id] = uuid();
    for (auto o : source.objects) {
        auto id = o.id;
        o.id = ids.at(id);
        if (o.parent.empty()) {
            selection = o.id;
            o.transform.position.x += .5f;
        } else
            o.parent = ids.at(o.parent);
        scene.objects.push_back(o);
        auto add = [&](auto &from, auto &to) {
            if (from.contains(id))
                to[o.id] = from.at(id);
        };
        add(source.meshes, scene.meshes);
        add(source.spins, scene.spins);
        add(source.collisions, scene.collisions);
        add(source.cameras, scene.cameras);
        add(source.lights, scene.lights);
        add(source.scripts, scene.scripts);
    }
    commit();
}
void Editor::save() {
    if (playing) {
        statusBar()->showMessage("Stop Play Mode before saving.", 2500);
        return;
    }
    write(project.mainScene(), scene.serialize());
    saved = checkpoint = scene.serialize();
    setWindowModified(false);
    fs::remove(cache());
    log("Saved " + project.entry);
    statusBar()->showMessage("Saved " + q(project.entry), 2500);
    browse();
}
void Editor::run(bool start) {
    if (start == playing)
        return;
    if (start) {
        if (!scene.camera())
            return;
        playSnapshot = scene.serialize();
        log("Play started");
        simulation.start(scene, project.root() / "Assets/Scripts");
        audio.start(project.root() / "Assets/Audio");
        if (!scene.scripts.empty())
            bottom->setCurrentIndex(1);
    } else {
        audio.stop();
        simulation.stop(scene);
        scene = Scene::parse(playSnapshot);
        playSnapshot.clear();
        log("Stopped. Scene restored.");
    }
    playing = start;
    view->gameUiInput = start;
    paused = false;
    view->resetInput();
    tabs->setCurrentIndex(start ? 1 : 0);
    refresh();
    view->setFocus();
    clock.restart();
}
void Editor::pause() {
    if (playing) {
        paused = !paused;
        audio.pause(paused);
        view->takeMouseDelta();
        refresh();
        if (!paused)
            view->setFocus();
    }
}
void Editor::step() {
    if (playing && paused) {
        simulation.advance(scene, 1.f / 60, view->input(), view->takeMouseDelta());
        syncSky();
        inspect();
        view->update();
    }
}
void Editor::onFrame() {
    float dt = std::min(.1f, clock.restart() * .001f);
    view->moveKeys(dt);
    if (playing && !paused) {
        auto count = simulation.errors();
        simulation.advance(scene, dt, view->input(), view->takeMouseDelta());
        audio.update(scene);
        if (simulation.errors() > count)
            bottom->setCurrentIndex(1);
        syncSky();
        view->update();
    }
}
bool Editor::confirm() {
    if (saved == checkpoint)
        return true;
    auto result = QMessageBox::question(this, "Unsaved scene", "Save changes before closing the scene?",
                                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (result == QMessageBox::Cancel)
        return false;
    if (result == QMessageBox::Save)
        save();
    else
        fs::remove(cache());
    return true;
}
void Editor::closeEvent(QCloseEvent *e) {
    e->ignore();
    guard(this, [&] {
        if (playing)
            run(false);
        if (confirm()) {
            if (!testing)
                QSettings().setValue("layout", saveState());
            e->accept();
        }
    });
}
} // namespace Dov
