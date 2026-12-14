#include <DovEngine/DriverProbe.hpp>
#include "Editor.hpp"
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <iostream>
namespace Dov {
void Editor::verify(const QString &path) {
    auto check = [](bool pass, const char *why) {
        if (!pass)
            throw std::runtime_error(why);
    };
    ticker.stop();
    show();
    qApp->processEvents();
    auto original = scene.serialize();
    auto initialEye = view->eye;
    auto initialCamera = view->camera;
    auto initialSelection = selection;
    bool pilot = scene.scripts.contains(selection) && !scene.scripts.at(selection).empty() &&
                 scene.scripts.at(selection).front().file == "Pilot.dovscript";
    check(!stats->text().isEmpty(), "Viewport did not draw");
    if(view->usesVulkan()){
        bool changed=false;
        QTimer::singleShot(0,this,[&]{
            if(auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())){
                if(auto list=dialog->findChild<QComboBox*>("GraphicsPreset")){
                    list->setCurrentIndex(2);
                    list->activated(2);
                    auto boxes=dialog->findChildren<QDoubleSpinBox*>();
                    changed=list->count()==5 && !boxes.empty() && boxes.front()->value()==1920;
                }
                dialog->reject();
            }
        });
        graphicsSettings();
        check(changed,"Graphics preset UI");
    }
    auto fixtureDir = project.root().parent_path().parent_path() / "tests/fixtures";
    if (fs::is_regular_file(fixtureDir / "peak.obj")) {
        QTemporaryDir tmp;
        check(tmp.isValid(), "Temporary project");
        auto previous = project;
        project = Project::create(pathOf(tmp.path()), "ImportTest", "Empty 3D");
        Assets::use(project.root() / "Assets");
        importAsset(fixtureDir / "peak.obj");
        importAsset(fixtureDir / "stripes.ppm");
        check(scene.meshes.at(selection).shape == "model:peak.obj" &&
                  scene.meshes.at(selection).texture == "stripes.ppm",
              "Import pipeline");
        if(view->usesVulkan()){
            check(materialBall&&!materialBall->pixmap().isNull(),"Missing preview");
            auto prior=materialBall->pixmap().toImage();
            scene.meshes.at(selection).strength=.8f;
            commit(false);
            check(prior!=materialBall->pixmap().toImage(),"Preview ignored emission");
            scene.meshes.at(selection).strength=0;
            commit(false);
        }
        if (pilot) {
            bool checked = false;
            QTimer::singleShot(0, this, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                auto box = dialog->findChild<QPlainTextEdit *>("code");
                auto btn = dialog->findChild<QPushButton *>("checkScript");
                auto saveBtn = dialog->findChild<QPushButton *>("primary");
                if (box && btn && saveBtn) {
                    auto src = box->toPlainText();
                    auto find = dialog->findChild<QLineEdit *>("codeSearch");
                    auto replace = dialog->findChild<QLineEdit *>("codeReplace");
                    auto all = dialog->findChild<QPushButton *>("replaceAll");
                    auto completion = box->findChild<QCompleter *>();
                    if (!find || !replace || !all || !completion) { dialog->done(0); return; }
                    find->setText("speed");
                    replace->setText("travelSpeed");
                    all->click();
                    bool toolsOk = box->toPlainText().contains("travelSpeed") &&
                        completion->model()->match(completion->model()->index(0,0), Qt::DisplayRole,
                                                   "Physics.raycast", 1, Qt::MatchExactly).size() == 1;
                    box->undo();
                    toolsOk = toolsOk && box->toPlainText() == src;
                    box->setPlainText("class Broken:");
                    btn->click();
                    checked = toolsOk && dialog->findChild<QLabel *>("diagnostic")->text().startsWith("Line ");
                    box->setPlainText(src);
                    saveBtn->click();
                }
                if (dialog->isVisible())
                    dialog->done(0);
            });
            editSource(selection, "Verify.dovscript", true);
            check(checked && scene.scripts.contains(selection), "Code editor or attachment failed");
            check(scene.scripts.at(selection).front().file == "Verify.dovscript", "Wrong script attached");
            check(Script::fields(
                      Script::compile(Script::source(project.root() / "Assets/Scripts", "Verify.dovscript")))
                          .at("speed") == 4,
                  "Script save");
            auto second = project.root() / "Assets/Scripts/Second.dovscript";
            write(second, Script::starter("Second"));
            attachScript(selection, "Second.dovscript");
            check(scene.scripts.at(selection).size() == 2, "Second attachment");
            attachScript(selection, "Second.dovscript");
            check(scene.scripts.at(selection).size() == 2, "Duplicate attachment prevention");
        }
        save();
        check(project.load().serialize() == scene.serialize(), "Scene save and reload");
        project = previous;
        Assets::use(project.root() / "Assets");
        scene = Scene::parse(original);
        saved = checkpoint = original;
        undoList.clear();
        redoList.clear();
        view->eye = initialEye;
        view->camera = initialCamera;
        selection = initialSelection;
        browse();
        refresh();
    }
    check(tree->topLevelItemCount() > 0, "Empty hierarchy");
    if (pilot) {
        auto pathTo = [&](QString name) { return QFileInfo(path).dir().filePath(name); };
        auto id = initialSelection;
        auto camera = scene.camera().value();
        skyPreset->activated(2);
        check(scene.cameras.at(camera).hour == 22, "Night preset");
        history(false);
        check(scene.serialize() == original, "Sky undo");
        bool captured = false;
        QTimer::singleShot(0, this, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            captured = path.isEmpty() || dialog->grab().save(pathTo("ScriptEditor.png"));
            dialog->reject();
        });
        openScript(id, "Pilot.dovscript");
        check(captured, "Script editor preview");
        statusBar()->clearMessage();
        console->clear();
        auto before = scene.at(id).transform.position;
        run(true);
        pause();
        auto key = [&](QEvent::Type t, Qt::Key k) {
            QKeyEvent e(t, k, Qt::NoModifier);
            QApplication::sendEvent(view, &e);
        };
        key(QEvent::KeyPress, Qt::Key_D);
        key(QEvent::KeyPress, Qt::Key_Space);
        step();
        check(scene.at(id).transform.position.x > before.x && scene.cameras.at(camera).hour == 22 &&
                  !simulation.errors(),
              "Scripted keyboard input");
        step();
        check(scene.cameras.at(camera).hour == 22, "Repeated keyDown");
        check(scene.lights.begin()->second.intensity < .4f, "Night lighting script");
        key(QEvent::KeyRelease, Qt::Key_D);
        key(QEvent::KeyRelease, Qt::Key_Space);
        qApp->processEvents();
        if (!path.isEmpty())
            check(grab().save(pathTo("SkyNight.png")), "Night capture");
        run(false);
        check(scene.serialize() == original, "Script state leaked after Stop");
        run(true);
        qApp->processEvents();
        if (!path.isEmpty())
            check(grab().save(pathTo("SkyGame.png")), "Game capture");
        run(false);
    }
    create("Cube");
    auto id = selection;
    scene.spins[id] = {};
    commit();
    auto edited = scene.serialize();
    history(false);
    check(!scene.spins.contains(id), "Undo failed");
    history(true);
    check(scene.serialize() == edited, "Redo failed");
    choose(id);
    copy();
    paste();
    check(selection != id && scene.spins.contains(selection), "Copy failed");
    history(false);
    run(true);
    pause();
    step();
    qApp->processEvents();
    check(scene.serialize() != edited, "Step failed");
    run(false);
    check(scene.serialize() == edited, "Play state leaked");
    history(false);
    history(false);
    check(scene.serialize() == original, "Restore failed");
    bottom->setCurrentIndex(0);
    for (auto &o : scene.objects)
        if (o.name == "Lighthouse" || o.name == "Prism" || o.name == "Glider") {
            choose(o.id);
            break;
        }
    qApp->processEvents();
    auto image = grab();
    check(!image.isNull(), "No editor frame");
    if (!path.isEmpty())
        check(image.save(path), "Screenshot failed");
    log("Editor integration OK");
}
} // namespace Dov
int main(int argc, char **argv) {
#ifdef _WIN32
    if (argc == 3 && std::string_view(argv[1]) == "--dov-vk-probe")
        return Dov::driverProbeMain(argv[2]);
#endif
    using namespace Dov;
    QApplication app(argc, argv);
    app.setOrganizationName("DovEngine");
    app.setApplicationName("DovEditor");
    theme();
    auto args = app.arguments();
    SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        QMessageBox::critical(nullptr, "SDL3", QString::fromUtf8(SDL_GetError()));
        return 1;
    }
    struct Quit {
        ~Quit() { SDL_Quit(); }
    } quit;
    bool test = args.contains("--verify");
    try {
        if (args.contains("--hub-preview")) {
            hub(args.last());
            return 0;
        }
        auto project = args.size() > 1 ? std::optional<Project>(Project::open(pathOf(args[1]))) : hub();
        if (!project)
            return 0;
        if (args.contains("--gl"))
            project->api = "OpenGL";
#ifdef _WIN32
        if (!test && project->api != "OpenGL" && !std::getenv("DOV_OFFSCREEN"))
            prepareVulkanDriver();
#endif
        Editor editor(*project, test);
        if (test) {
            editor.verify(args.value(args.indexOf("--verify") + 1));
            return 0;
        }
        editor.showMaximized();
        return app.exec();
    } catch (std::exception &e) {
        log(e.what());
        if (!test)
            QMessageBox::critical(nullptr, "DovEngine", QString::fromUtf8(e.what()));
        return 1;
    }
}
