#include "UI.hpp"

namespace Dov {
QIcon controlIcon(Control glyph) {
    QPixmap img(44, 44);
    img.setDevicePixelRatio(2);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#dce3f0"), 1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (glyph) {
    case Control::Play:
    case Control::Step:
        p.setBrush(QColor("#f8f9fc"));
        p.drawPolygon(QPolygonF{{6, 4}, {glyph == Control::Play ? 17.0 : 14.0, 11}, {6, 18}});
        if (glyph == Control::Step)
            p.drawLine(17, 5, 17, 17);
        break;
    case Control::Pause:
        p.drawLine(8, 5, 8, 17);
        p.drawLine(14, 5, 14, 17);
        break;
    case Control::Stop:
        p.drawRoundedRect(QRectF(6, 6, 10, 10), 1.5, 1.5);
        break;
    case Control::Save:
        p.drawRoundedRect(QRectF(4, 4, 14, 14), 2, 2);
        p.drawRect(QRectF(8, 12, 6, 6));
        p.drawLine(8, 4, 8, 8);
        p.drawLine(8, 8, 14, 8);
        break;
    case Control::Code:
        p.drawPolyline(QPolygonF{{7, 7}, {3, 11}, {7, 15}});
        p.drawPolyline(QPolygonF{{15, 7}, {19, 11}, {15, 15}});
        p.drawLine(12, 5, 10, 17);
        break;
    case Control::Focus:
        p.drawPolyline(QPolygonF{{8, 4}, {4, 4}, {4, 8}});
        p.drawPolyline(QPolygonF{{14, 4}, {18, 4}, {18, 8}});
        p.drawPolyline(QPolygonF{{18, 14}, {18, 18}, {14, 18}});
        p.drawPolyline(QPolygonF{{8, 18}, {4, 18}, {4, 14}});
        p.drawEllipse(QPointF(11, 11), 2, 2);
        break;
    }
    return QIcon(img);
}

void theme() {
    QApplication::setStyle("Fusion");
    QApplication::setWindowIcon(logo());
    auto font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPointSizeF(9.5);
    QApplication::setFont(font);

    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#151920"));
    palette.setColor(QPalette::WindowText, QColor("#e6ebf4"));
    palette.setColor(QPalette::Base, QColor("#101319"));
    palette.setColor(QPalette::AlternateBase, QColor("#171c25"));
    palette.setColor(QPalette::Text, QColor("#e6ebf4"));
    palette.setColor(QPalette::Button, QColor("#242b37"));
    palette.setColor(QPalette::ButtonText, QColor("#e6ebf4"));
    palette.setColor(QPalette::Highlight, QColor("#643344"));
    palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    palette.setColor(QPalette::PlaceholderText, QColor("#8e9aaf"));
    palette.setColor(QPalette::ToolTipBase, QColor("#222938"));
    palette.setColor(QPalette::ToolTipText, QColor("#f3f5fa"));
    palette.setColor(QPalette::Link, QColor("#ff9aab"));
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, QColor("#8490a2"));
    QApplication::setPalette(palette);
    qApp->setStyleSheet(R"CSS(
    QMainWindow, QDialog { background: #151920; }
    QMainWindow::separator { background: #11151c; width: 5px; height: 5px; }
    QMainWindow::separator:hover { background: #a44f64; }
    QDockWidget { color: #e6ebf4; font-weight: 600; }
    QDockWidget::title { background: #222834; border-bottom: 1px solid #30394a; padding: 8px 9px; }
    QDockWidget::close-button, QDockWidget::float-button { border: 0; border-radius: 3px; background: transparent; }
    QDockWidget::close-button:hover, QDockWidget::float-button:hover { background: #343e51; }
    QToolBar, QWidget#workspaceBar { background: #1b202a; border: 0; border-bottom: 1px solid #30394a; }
    QToolBar { padding: 6px 9px; spacing: 5px; }
    QToolBar::separator { width: 1px; background: #394254; margin: 4px 5px; }
    QMenuBar { background: #141820; border-bottom: 1px solid #292f3c; padding: 2px 6px; }
    QMenuBar::item { padding: 5px 10px; border-radius: 4px; background: transparent; }
    QMenuBar::item:selected, QMenu::item:selected { background: #333d50; color: #ffffff; }
    QMenu { background: #222834; border: 1px solid #414a5d; padding: 5px; }
    QMenu::item { padding: 6px 24px 6px 13px; border-radius: 4px; }
    QMenu::separator { height: 1px; background: #394254; margin: 4px 7px; }
    QToolButton, QPushButton, QComboBox {
        border: 1px solid #3b465b; border-radius: 6px; background: #252c39; padding: 5px 9px;
        min-height: 16px;
    }
    QToolBar QToolButton { border-color: transparent; background: transparent; }
    QPushButton::menu-indicator { subcontrol-origin: padding; right: 3px; }
    QComboBox { padding-right: 23px; }
    QToolButton:hover, QPushButton:hover, QComboBox:hover { background: #303b4e; border-color: #53617b; }
    QToolButton:pressed, QPushButton:pressed { background: #1c222d; border-color: #db6c83; }
    QToolButton:checked, QPushButton:checked { background: #4a2a3a; border-color: #985269; color: #ffd9e2; }
    QPushButton#primary { color: #fff7f9; background: #a8324e; border-color: #c55770; font-weight: 600; }
    QPushButton#primary:hover { background: #ba3f5b; }
    QPushButton#primary:pressed { background: #903048; }
    QPushButton#stop { color: #ffbccb; background: #352431; border-color: #694355; }
    QPushButton#stop:hover { background: #503043; }
    QPushButton:focus, QToolButton:focus, QComboBox:focus { border-color: #ef8298; }
    QPushButton:disabled, QToolButton:disabled, QComboBox:disabled,
    QPushButton#primary:disabled, QPushButton#stop:disabled {
        color: #78859b; background: #1d222d; border-color: #2b3444;
    }
    QTreeWidget, QListWidget, QPlainTextEdit { background: #171c25; border: none; }
    QTreeWidget::item, QListWidget::item { border-radius: 4px; padding: 5px 5px; }
    QTreeWidget::item:hover, QListWidget::item:hover { background: #252f40; }
    QTreeWidget::item:selected, QListWidget::item:selected { background: #394154; color: #fff2f5; }
    QTreeWidget::item:selected:active, QListWidget::item:selected:active { background: #4d3042; }
    QLineEdit, QDoubleSpinBox, QSpinBox {
        background: #11161e; border: 1px solid #354053; border-radius: 5px; padding: 5px;
        selection-background-color: #643344;
    }
    QLineEdit:focus, QDoubleSpinBox:focus, QSpinBox:focus { border-color: #e7758d; }
    QScrollArea { border: none; background: #151920; }
    QScrollBar:vertical { width: 9px; background: #171c25; }
    QScrollBar:horizontal { height: 9px; background: #171c25; }
    QScrollBar::handle { background: #45516a; border-radius: 4px; min-height: 22px; min-width: 22px; }
    QScrollBar::handle:hover { background: #697994; }
    QScrollBar::sub-line, QScrollBar::add-line { height: 0; width: 0; }
    QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
    QTabWidget::pane { border: 0; border-top: 1px solid #30394a; }
    QTabBar::tab { background: #1b202a; color: #aeb9cd; border-bottom: 2px solid transparent; padding: 8px 13px; }
    QTabBar::tab:hover { background: #272f3f; }
    QTabBar::tab:selected { background: #242b38; color: #ffffff; border-bottom-color: #ec7892; }
    QTabBar::tab:focus { color: #ffc9d5; }
    QLabel#title { font-size: 30px; font-weight: 700; color: #f5f7fb; }
    QLabel#muted { color: #a6b1c6; }
    QLabel#brand { color: #ffa0b2; font-weight: 700; padding: 0 4px; }
    QLabel#section { color: #ced7e7; font-weight: 600; padding: 8px 0 3px; border-top: 1px solid #354053; }
    QLabel#panelTitle { color: #f2f5fb; font-weight: 700; font-size: 16px; }
    QLabel#fieldLabel { color: #bcc7d9; font-weight: 600; }
    QFrame#surfaceCard { background: #1c222d; border: 1px solid #333d50; border-radius: 10px; }
    QListWidget#recentProjects { background: #151a23; border: 1px solid #30394a; border-radius: 6px; padding: 4px; }
    QWidget#panelBody, QWidget#inspectorBody, QWidget#inspectorHeader { background: #1a202b; }
    QWidget#inspectorHeader { border: 1px solid #354053; border-radius: 6px; }
    QStatusBar { background: #131720; border-top: 1px solid #30394a; padding: 2px 6px; }
    QStatusBar::item { border: 0; }
    QToolTip { color: #f4f6fb; background: #262e3e; border: 1px solid #4a5771; padding: 4px; }
    QPlainTextEdit#code { background: #121720; color: #deebfd; selection-background-color: #633c54; }
    QPlainTextEdit#console { background: #11161e; color: #d3ddeb; border: 1px solid #2e3748; border-radius: 4px; }
    QWidget#viewportBar { background: #171c25; border-bottom: 1px solid #30394a; }
    )CSS");
}
} // namespace Dov
