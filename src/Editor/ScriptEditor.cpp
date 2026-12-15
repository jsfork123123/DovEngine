#include <DovEngine/AssetIdentity.hpp>
#include "Editor.hpp"
#include <QProcess>
#include <algorithm>

namespace Dov {
void Editor::attachScript(const Id &id, const std::string &file) {
    if (playing || !scene.contains(id))
        return;
    auto &components = scene.scripts[id];
    const auto directory = project.root() / "Assets/Scripts";
    const auto path = AssetIdentity::resolve(directory, file);
    auto attached = [&](const auto &sc) {
        if (sc.file == file) return true;
        try {
            return AssetIdentity::resolve(directory, sc.file) == path;
        } catch (const std::exception &) {
            return false;
        }
    };
    if (std::none_of(components.begin(), components.end(), attached)) {
        components.push_back(ScriptComponent{file});
        commit();
        log("Attached " + file + " to " + scene.at(id).name);
        statusBar()->showMessage("Script attached. Save the scene to keep this link.", 4500);
    } else
        inspect();
}
void Editor::openScript(Id id, std::string file) {
    if (playing)
        return;
    if (!file.empty()) {
        launchStudio(file);
        return;
    }
    if (!scene.contains(id)) {
        launchStudio({});
        return;
    }
    auto folder = project.root() / "Assets/Scripts";
    fs::create_directories(folder);
    QDialog d(this);
    d.setWindowTitle("DovScript");
    d.setMinimumWidth(405);
    auto body = new QVBoxLayout(&d);
    body->setContentsMargins(20, 18, 20, 18);
    body->setSpacing(12);
    body->addWidget(label("Script for " + q(scene.at(id).name), "brand"));
    auto files = new QComboBox;
    files->addItem("New Behaviour");
    QStringList names;
    for (const auto &item : fs::recursive_directory_iterator(folder))
        if (!item.is_symlink() && item.is_regular_file() && item.path().extension() == ".dovscript")
            names << showPath(item.path().lexically_relative(folder));
    names.sort();
    files->addItems(names);
    body->addWidget(files);
    auto name = new QLineEdit;
    name->setPlaceholderText("Class name");
    std::string suggest = "NewBehaviour";
    for (int n = 2; fs::exists(folder / (suggest + ".dovscript")); n++)
        suggest = "NewBehaviour" + std::to_string(n);
    name->setText(q(suggest));
    name->selectAll();
    body->addWidget(name);
    auto explanation = label("Create an empty Behaviour with lifecycle callbacks.", "muted");
    explanation->setWordWrap(true);
    body->addWidget(explanation);
    auto ok = button("Create and edit", [&] { d.accept(); }, "primary");
    body->addWidget(ok);
    connect(files, &QComboBox::currentIndexChanged, &d, [&](int i) {
        name->setVisible(!i);
        ok->setText(i ? "Attach and open" : "Create and edit");
        explanation->setText(i ? "Each object gets its own field values."
                               : "Create an empty Behaviour with lifecycle callbacks.");
    });
    connect(name, &QLineEdit::returnPressed, &d, &QDialog::accept);
    name->setFocus();
    while (d.exec() == QDialog::Accepted) {
        if (files->currentIndex()) {
            file = files->currentText().toStdString();
            Script::compile(Script::source(folder, file));
            auto path = AssetIdentity::resolve(folder, file);
            attachScript(id, AssetIdentity::reference(folder, path));
            launchStudio(file);
            return;
        }
        auto stem = name->text().trimmed();
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]{0,62}$").match(stem).hasMatch()) {
            explanation->setText(
                "Start with a letter or underscore. Use up to 63 letters, digits and underscores.");
            continue;
        }
        file = stem.toStdString() + ".dovscript";
        if (fs::exists(Script::location(folder, file))) {
            explanation->setText("That script already exists. Select it above to attach it.");
            continue;
        }
        createScript(id, file);
        launchStudio(file);
        return;
    }
}
void Editor::createScript(const Id &id, const std::string &file) {
    auto path = Script::location(project.root() / "Assets/Scripts", file);
    if (fs::exists(path))
        throw std::runtime_error("A file with this name already exists.");
    write(path, Script::starter(showPath(path.stem()).toStdString()));
    attachScript(id, AssetIdentity::reference(path.parent_path(), path));
    browse();
}
void Editor::launchStudio(const std::string &file) {
    auto executable = QCoreApplication::applicationDirPath() + "/DovStudio";
#ifdef _WIN32
    executable += ".exe";
#endif
    QStringList args{showPath(project.file)};
    if (!file.empty())
        args.append(q(file));
    if (!QProcess::startDetached(executable, args))
        throw std::runtime_error("Cannot launch DovStudio. Keep it alongside DovEditor.");
}
} // namespace Dov
