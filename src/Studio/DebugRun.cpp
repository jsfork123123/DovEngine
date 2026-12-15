#include <DovEngine/AssetIdentity.hpp>
#include "DebugRun.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <algorithm>

namespace Dov {
QJsonObject debugRun(const Project &project, const Script::SourceOverrides &overrides) {
    auto scene = project.load();
    auto directory = project.root() / "Assets/Scripts";
    QJsonArray issues;
    std::map<fs::path, const std::string *> overridesByPath;
    Script::SourceOverrides references = overrides;
    // Open documents include unattached files. Check their syntax even if the scene can't run them.
    for (const auto &[file, text] : overrides) {
        overridesByPath.emplace(AssetIdentity::resolve(directory, file), &text);
        try {
            Script::compile(text);
        } catch (const Script::Diagnostic &error) {
            issues.append(QJsonObject{{"file", QString::fromStdString(file)},
                                      {"event", "compile"},
                                      {"line", error.line},
                                      {"message", QString::fromUtf8(error.what())}});
        }
    }
    if (!issues.empty())
        return {{"issues", issues}, {"frames", 0}, {"callbacks", 0}};
    Script::World world;
    for (const auto &[id, components] : scene.scripts)
        for (const auto &script : components) {
            try {
                auto source = overridesByPath.find(AssetIdentity::resolve(directory, script.file));
                if (source != overridesByPath.end()) references[script.file] = *source->second;
            } catch (const std::exception &) {
                // World reports unresolved attached scripts alongside other runtime diagnostics.
            }
        }
    world.start(scene, directory, references);
    constexpr int frames = 120;
    QElapsedTimer clock;
    qint64 slowest = 0;
    for (int i = 0; i < frames; ++i) {
        clock.start();
        world.advance(scene, 1.f / 60.f);
        slowest = std::max(slowest, clock.nsecsElapsed());
    }
    world.stop(scene);
    for (const auto &failure : world.failures()) {
        auto name = scene.contains(failure.object) ? scene.at(failure.object).name : failure.object;
        issues.append(QJsonObject{{"file", QString::fromStdString(failure.file)},
                                  {"event", QString::fromStdString(failure.event)},
                                  {"object", QString::fromStdString(name)},
                                  {"line", failure.line},
                                  {"message", QString::fromStdString(failure.message)}});
    }
    return {{"issues", issues},
            {"frames", frames},
            {"callbacks", double(world.callbacks())},
            {"peakMs", double(slowest) / 1e6}};
}

void verifyDebugRun(const Project &project) {
    auto scene = project.load();
    auto object = scene.objects.front().id;
    scene.scripts[object].push_back({"A.dovscript"});
    auto original = scene.serialize();
    write(project.mainScene(), original);
    auto clean = debugRun(project, {});
    if (!clean.value("issues").toArray().isEmpty() || clean.value("callbacks").toInt() < 120)
        throw std::runtime_error("Clean Debug Check failed");
    QTemporaryDir directory;
    if (!directory.isValid())
        throw std::runtime_error("Cannot create worker test folder");
    auto input = directory.filePath("input.json");
    auto output = directory.filePath("report.json");
    write(fs::path(input.toStdU16String()),
          QJsonDocument(QJsonObject{{"A.dovscript", R"(class A extends Behaviour:
    override void update(float dt):
        transform.position.x = 1 / 0
)"}})
              .toJson()
              .toStdString());
    QProcess worker;
    worker.start(QCoreApplication::applicationFilePath(),
                 {"--debug-check", QString::fromStdU16String(project.file.u16string()), input, output});
    if (!worker.waitForFinished(6000) || worker.exitStatus() != QProcess::NormalExit || worker.exitCode())
        throw std::runtime_error("Debug Check worker failed");
    auto failed =
        QJsonDocument::fromJson(QByteArray::fromStdString(read(fs::path(output.toStdU16String())))).object();
    auto failure = failed.value("issues").toArray().at(0).toObject();
    if (failure.value("event") != "update" || failure.value("line").toInt() != 3 ||
        !failure.value("message").toString().contains("Division by zero"))
        throw std::runtime_error("Runtime failure was not reported");
    auto runaway = debugRun(project, {{"A.dovscript", R"(class A extends Behaviour:
    override void start():
        while true:
            pass
)"}});
    if (runaway.value("issues").toArray().isEmpty())
        throw std::runtime_error("Runaway script was not reported");
    auto syntax = debugRun(project, {{"B.dovscript", "class Broken:"}});
    if (syntax.value("frames").toInt() != 0 || syntax.value("issues").toArray().size() != 1)
        throw std::runtime_error("Syntax failure in unattached script was not reported");
    if (read(project.mainScene()) != original)
        throw std::runtime_error("Debug Check modified the saved scene");
}
} // namespace Dov
