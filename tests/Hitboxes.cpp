#include "Hitboxes.hpp"
#include <QtWidgets>
using namespace Dov;
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    Scene s;
    auto id = s.create("Object", "Cube");
    auto &c = s.collisions[id];
    auto before = s.serialize();
    for (bool apply : {false, true}) {
        bool tested = false;
        QTimer::singleShot(30, [&] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d)
                std::abort();
            auto list = d->findChild<QListWidget *>();
            auto combo = d->findChild<QComboBox *>();
            auto add = d->findChild<QPushButton *>("addBox");
            auto merge = d->findChild<QPushButton *>("mergeBoxes");
            auto change = d->findChild<QPushButton *>("changeBox");
            combo->setCurrentIndex(3);
            change->click();
            if (!list->item(0)->text().contains("Sphere"))
                std::abort();
            combo->setCurrentIndex(0);
            change->click();
            for (int i = 1; i <= 3; i++) {
                combo->setCurrentIndex(i);
                add->click();
                d->findChild<QDoubleSpinBox *>("field0")->setValue(i * .1);
            }
            auto canvas = d->findChild<QWidget *>("hitboxCanvas");
            canvas->repaint();
            QPointF center = canvas->rect().center();
            QMouseEvent pick(QEvent::MouseButtonPress, center, center, Qt::LeftButton, Qt::LeftButton,
                             Qt::ControlModifier);
            QApplication::sendEvent(canvas, &pick);
            if (list->selectedItems().size() != 2)
                std::abort();
            list->setCurrentRow(3, QItemSelectionModel::ClearAndSelect);
            for (int i = 0; i < 3; i++) {
                QPointF point = list->visualItemRect(list->item(i)).center();
                for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
                    QMouseEvent event(type, point, point, Qt::LeftButton,
                                      type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton,
                                      Qt::ControlModifier);
                    QApplication::sendEvent(list->viewport(), &event);
                }
            }
            if (list->selectedItems().size() == 4 && merge->isEnabled()) {
                merge->click();
                tested = list->count() == 1 && list->item(0)->text().contains("Custom");
            }
            d->done(apply ? QDialog::Accepted : QDialog::Rejected);
        });
        if (editHitboxes(nullptr, s, id, c) != apply || !tested)
            return 1;
        if (!apply && before != s.serialize())
            return 2;
    }
    auto &parts = c.boxes.at(0).parts;
    if (parts.size() != 4)
        return 3;
    for (int i = 0; i < 4; i++)
        if (int(parts[i].shape) != i || std::abs(parts[i].basis[3].x - i * .1f) > .001f)
            return 4;
}
