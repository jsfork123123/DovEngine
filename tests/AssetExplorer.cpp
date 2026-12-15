#include "AssetExplorer.hpp"
#include "Catalog.hpp"
#include <DovEngine/AssetIdentity.hpp>

using namespace Dov;
static void check(bool result, const char *description) {
    if (!result)
        throw std::runtime_error(description);
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QTemporaryDir directory;
    check(directory.isValid(), "temporary asset folder");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    app.setOrganizationName("DovChecks");
    app.setApplicationName("AssetExplorer");

    auto root = pathOf(directory.path()) / "Assets";
    auto scripts = root / "Scripts";
    fs::create_directories(scripts);
    write(scripts / "Sky.dovscript", "class Sky extends Behaviour:\n");
    write(scripts / "Camera.dovscript", "class Camera extends Behaviour:\n");

    AssetExplorer explorer(root);
    explorer.show();
    auto tree = explorer.findChild<QTreeWidget *>();
    check(tree && tree->topLevelItemCount() == 1, "root navigation");
    tree->itemActivated(tree->topLevelItem(0), 0);
    check(tree->topLevelItemCount() == 2, "folder navigation");

    auto search = explorer.findChild<QLineEdit *>();
    check(search != nullptr, "live search field");
    search->setText("sky");
    check(tree->topLevelItemCount() == 1 && tree->topLevelItem(0)->text(0) == "Sky.dovscript", "live search");
    tree->topLevelItem(0)->setSelected(true);
    explorer.paste(true);
    check(fs::is_regular_file(scripts / "Sky_2.dovscript") && tree->topLevelItemCount() == 2,
          "asset duplication and refresh");
    search->clear();
    auto back = [&]() -> QPushButton * {
        for (auto *button : explorer.findChildren<QPushButton *>())
            if (button->accessibleName() == "Previous folder")
                return button;
        return nullptr;
    }();
    check(back && back->isEnabled(), "folder history");
    back->click();
    check(tree->topLevelItem(0)->text(0) == "Scripts", "back navigation");

    int picked = 0;
    QTimer::singleShot(0, [&] {
        auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto field = dialog->findChild<QLineEdit *>();
        if (field) {
            field->setText("sound positional");
            QMetaObject::invokeMethod(field, "returnPressed");
        }
        if (dialog->result() != QDialog::Accepted)
            dialog->reject();
    });
    chooseTool(&explorer, "Add Component", "testCatalog",
               {{"Camera", "Rendering", "Viewpoint", "Camera", [&] { picked = 1; }},
                {"Audio Source", "Sound", "Positional WAV playback", "Group", [&] { picked = 2; }}});
    check(picked == 2 && QSettings().value("testCatalog").toStringList().contains("Audio Source"),
          "catalog category and description search with recents");
}
