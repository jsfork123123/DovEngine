#include <DovEngine/AssetIdentity.hpp>
#include "Package.hpp"
#include <DovEngine/Script.hpp>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <iostream>
using namespace Dov;
static void check(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
template <class F> void reject(F fn) {
    try {
        fn();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error("Expected rejection");
}
int main(int argc, char **argv) {
    if (argc == 4) {
        buildGame(Project::open(argv[1]), argv[2], argv[3], true);
        return 0;
    }
    QTemporaryDir dir;
    check(dir.isValid(), "temp path");
    auto base = fs::path(dir.path().toStdU16String());
    auto p = Project::create(base, "City Drift", "Sky Pilot");
    auto scene = p.load();
    auto scriptDir = p.root() / "Assets/Scripts";
    fs::create_directory(scriptDir / "Nested");
    auto script = AssetIdentity::reference(scriptDir, scriptDir / "Pilot.dovscript");
    AssetIdentity::move(scriptDir, scriptDir / "Pilot.dovscript", scriptDir / "Nested/Pilot.dovscript");
    for (auto &[id, list] : scene.scripts)
        for (auto &entry : list)
            if (entry.file == "Pilot.dovscript") {
                entry.file = script;
                scene.constantForces[id] = Vec3(0);
            }
    write(p.mainScene(), scene.serialize());
    write(p.root() / "ProjectSettings/controls.txt", "custom");
    write(p.root() / "Cache/old", "cache");
    write(p.root() / "Builds/old", "irrelevant");
    auto archive = base / "copy.dovpack";
    packProject(p, archive);
    auto restored = unpackProject(archive, base / "Imported");
    check(restored.load().serialize() == p.load().serialize(), "scene");
    check(read(restored.root() / "ProjectSettings/controls.txt") == "custom" &&
              !fs::exists(restored.root() / "Cache/old") && !fs::exists(restored.root() / "Builds/old"),
          "project files");
    reject([&] { unpackProject(archive, p.root()); });
    auto bytes = read(archive);
    bytes.back() ^= 1;
    write(archive, bytes);
    reject([&] { unpackProject(archive, base / "Bad"); });
    check(!fs::exists(base / "Bad"), "partial import");
    auto bin = fs::absolute(argv[1]);
#ifdef _WIN32
    constexpr bool windows = true;
#else
    constexpr bool windows = false;
#endif
    auto exe = buildGame(restored, bin, base / "Out", windows);
    reject([&] { buildGame(restored, bin, base / "Out", windows); });
    write(restored.root() / "Assets/Scripts/Nested/Pilot.dovscript", "broken");
    reject([&] { buildGame(restored, bin, base / "Bad", windows); });
    fs::remove_all(p.root());
    fs::remove_all(restored.root());
    auto moved = base / "New location";
    fs::rename(base / "Out", moved);
    QProcess game;
    game.setWorkingDirectory(dir.path());
    game.start(QString::fromStdU16String((moved / exe.filename()).u16string()), {"--frames", "3"});
    check(game.waitForFinished(30000), "timeout");
    auto log = game.readAllStandardError() + game.readAllStandardOutput();
    std::cout << log.toStdString();
    check(game.exitStatus() == QProcess::NormalExit && game.exitCode() == 0 && log.contains("Pilot ready"),
          "relocated game");
    auto lab = Project::create(base, "Audio project", "Audio Lab");
    auto labExe = buildGame(lab, bin, base / "Audio build", windows);
    auto clip = lab.root() / "Assets/Audio/Beacon.wav";
    check(read(labExe.parent_path() / "GameData/Assets/Audio/Beacon.wav") == read(clip), "standalone WAV");
    fs::remove(clip);
    reject([&] { buildGame(lab, bin, base / "Missing WAV", windows); });
    fs::remove_all(lab.root());
    QProcess audioGame;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("SDL_AUDIO_DRIVER", "dummy");
    audioGame.setProcessEnvironment(environment);
    audioGame.setWorkingDirectory(dir.path());
    audioGame.start(QString::fromStdU16String(labExe.u16string()), {"--frames", "3"});
    check(audioGame.waitForFinished(30000), "audio runtime timed out");
    auto audioLog = audioGame.readAllStandardError() + audioGame.readAllStandardOutput();
    check(audioGame.exitStatus() == QProcess::NormalExit && audioGame.exitCode() == 0 &&
              !audioLog.contains("Audio /") && !audioLog.contains("Audio device"),
          "standalone audio runtime");
    auto uiLab = Project::create(base, "Canvas project", "Game UI Lab");
    auto uiExe = buildGame(uiLab, bin, base / "Canvas build", windows);
    auto uiAssets = uiExe.parent_path() / "GameData/Assets";
    check(fs::is_regular_file(uiAssets / "Textures/UiBanner.ppm") &&
              Scene::parse(read(uiExe.parent_path() / "GameData/Main.dovscene")).canvas.widgets.size() > 4,
          "standalone canvas and texture");
    fs::remove_all(uiLab.root());
    QProcess uiGame;
    uiGame.setWorkingDirectory(dir.path());
    uiGame.start(QString::fromStdU16String(uiExe.u16string()), {"--frames", "3"});
    check(uiGame.waitForFinished(30000), "canvas runtime timed out");
    check(uiGame.exitStatus() == QProcess::NormalExit && uiGame.exitCode() == 0, "standalone canvas runtime");
}
