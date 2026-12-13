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
    if (app.palette().color(QPalette::Window) != QColor("#151515") ||
        app.palette().color(QPalette::Highlight) != QColor("#a91b30") ||
        app.palette().color(QPalette::HighlightedText) != QColor("#ffffff") ||
        !app.styleSheet().contains("QPushButton#primary") || logo().isNull())
        return 5;

    // Drive real Qt controls, keeping the project and user preferences in a temporary directory.
    auto click = [](QString action, QString base = {}) {
        QTimer::singleShot(0, qApp, [action, base] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d)
                return;
            if (!base.isEmpty()) {
                auto fields = d->findChildren<QLineEdit *>();
                if (fields.size() != 2) {
                    d->reject();
                    return;
                }
                fields[0]->setText("Isola di prova");
                fields[1]->setText(base);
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
    if (!p || p->load().meshes.empty() || !fs::exists(p->file))
        return 2;
    click("Open project");
    auto reopened = hub();
    if (!reopened || reopened->file != p->file)
        return 3;
    click("Remove");
    if (hub() || !QSettings().value("recent").toStringList().isEmpty() || !fs::exists(p->file))
        return 4;
    std::cout << "DovHub UI: create, reopen, remove without deleting OK\n";
}
