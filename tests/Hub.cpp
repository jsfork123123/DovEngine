#include "UI.hpp"
#include <iostream>

using namespace Dov;

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    if (!tmp.isValid())
        return 1;
    app.setOrganizationName("DovChecks");
    app.setApplicationName("HubTest");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
    theme();
    if (app.palette().color(QPalette::Window) != QColor("#151920") ||
        app.palette().color(QPalette::Highlight) != QColor("#643344") ||
        app.palette().color(QPalette::HighlightedText) != QColor("#ffffff") ||
        !app.styleSheet().contains("QPushButton#primary") || logo().isNull())
        return 5;

    // Drive real Qt controls, keeping the project and user preferences in a temporary directory.
    bool searchWorked = false;
    auto click = [&](QString action, QString base = {}, QString filter = {}) {
        QTimer::singleShot(0, qApp, [action, base, filter, &searchWorked] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d)
                return;
            auto field = [d](const QString &name) -> QLineEdit * {
                for (auto *box : d->findChildren<QLineEdit *>())
                    if (box->accessibleName() == name)
                        return box;
                return nullptr;
            };
            if (!base.isEmpty()) {
                auto name = field("Project name"), location = field("Project location");
                if (!name || !location) {
                    d->reject();
                    return;
                }
                name->setText("Isola di prova");
                location->setText(base);
            }
            if (!filter.isEmpty()) {
                auto search = field("Search recent projects");
                if (!search) {
                    d->reject();
                    return;
                }
                search->setText("no such project");
                for (auto *b : d->findChildren<QPushButton *>())
                    if (b->text() == "Open project")
                        searchWorked = !b->isEnabled();
                search->setText(filter);
            }
            for (auto *b : d->findChildren<QPushButton *>()) {
                if (b->text() != action || !b->isEnabled())
                    continue;
                b->click();
                if (action == "Remove")
                    d->reject();
                return;
            }
            d->reject();
        });
    };
    click("Create project", tmp.path());
    auto p = hub();
    if (!p || !p->load().camera() || !p->load().scripts.empty() || !fs::exists(p->file))
        return 2;
    auto other = Project::create(pathOf(tmp.path()), "Other project", "Empty 3D");
    auto order = QStringList{showPath(other.file), showPath(p->file)};
    QSettings().setValue("recent", order);
    click("Open project", {}, "Isola");
    auto reopened = hub();
    if (!searchWorked || !reopened || reopened->file != p->file)
        return 3;
    QSettings().setValue("recent", order);
    click("Remove", {}, "Isola");
    if (hub() || QSettings().value("recent").toStringList() != QStringList{showPath(other.file)} ||
        !fs::exists(p->file))
        return 4;
    std::cout << "DovHub UI: create, filter, reopen and remove without deleting OK\n";
}
