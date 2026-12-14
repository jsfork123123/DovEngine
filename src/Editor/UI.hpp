#pragma once
#include <DovEngine/Project.hpp>
#include <QtWidgets>
namespace Dov {
inline QString q(const std::string &s) {
    return QString::fromStdString(s);
}
inline QString showPath(const fs::path &path) {
    return QString::fromStdU16String(path.u16string());
}
inline fs::path pathOf(const QString &path) {
    return fs::path(path.toStdU16String());
}
inline QLabel *label(QString text, QString role = "") {
    auto w = new QLabel(text);
    w->setObjectName(role);
    return w;
}
inline QPushButton *button(QString text, std::function<void()> fn, QString role = "") {
    auto w = new QPushButton(text);
    w->setObjectName(role);
    w->setCursor(Qt::PointingHandCursor);
    w->setAutoDefault(false);
    QObject::connect(w, &QPushButton::clicked, w, [fn]() { fn(); });
    return w;
}
inline void guard(QWidget *parent, std::function<void()> fn) {
    try {
        fn();
    } catch (std::exception &e) {
        log(e.what());
        QMessageBox::warning(parent, "DovEngine", QString::fromUtf8(e.what()));
    }
}
void theme();
enum class Control { Play, Pause, Stop, Step, Save, Code, Focus };
QIcon controlIcon(Control glyph);
QIcon logo();
QIcon objectIcon(QString name);
std::optional<Project> hub(QString capture = {});
} // namespace Dov
