#include "CanvasEditor.hpp"
#include <QtWidgets>

using namespace Dov;
static bool addPanel(int result) {
    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
    if (!dialog)
        return false;
    bool added = false;
    for (auto button : dialog->findChildren<QPushButton *>())
        if (button->text() == "Add") {
            button->click();
            auto list = dialog->findChild<QListWidget *>();
            added = list && list->count() == 1 && list->item(0)->text().contains("Panel");
            break;
        }
    dialog->done(result);
    return added;
}
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    GameCanvas canvas;
    bool clicked = false;
    QTimer::singleShot(0, &app, [&] { clicked = addPanel(QDialog::Rejected); });
    if (editCanvas(nullptr, canvas, {}) || !clicked || !canvas.widgets.empty())
        return 1;
    clicked = false;
    QTimer::singleShot(0, &app, [&] { clicked = addPanel(QDialog::Accepted); });
    if (!editCanvas(nullptr, canvas, {}) || !clicked || canvas.widgets.size() != 1)
        return 2;
    return canvas.widgets[0].kind == WidgetKind::Panel ? 0 : 3;
}
