#include "UI.hpp"
namespace Dov {
QIcon logo() {
    QPixmap img(80, 80);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#5ae1bb"));
    p.drawPolygon(QPolygonF{{10, 8},
                            {44, 8},
                            {72, 36},
                            {72, 44},
                            {44, 72},
                            {10, 72},
                            {24, 55},
                            {38, 55},
                            {53, 40},
                            {38, 25},
                            {24, 25}});
    p.setBrush(QColor("#95adff"));
    p.drawPolygon(QPolygonF{{11, 23}, {29, 40}, {11, 57}});
    return QIcon(img);
}
QIcon objectIcon(QString type) {
    QPixmap img(40, 40);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#a8b8d5"), 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (type == "Light") {
        p.setPen(QPen(QColor("#ffc266"), 2.6));
        p.drawEllipse(QPoint(20, 20), 8, 8);
        p.translate(20, 20);
        for (int i = 0; i < 8; i++) {
            p.drawLine(13, 0, 18, 0);
            p.rotate(45);
        }
    } else if (type == "Camera") {
        p.setPen(QPen(QColor("#8dbeff"), 3));
        p.drawRoundedRect(QRectF(3, 10, 22, 20), 3, 3);
        p.drawPolygon(QPolygonF{{25, 16}, {36, 10}, {36, 30}, {25, 24}});
    } else if (type == "Group") {
        p.drawRoundedRect(QRectF(4, 11, 32, 23), 3, 3);
        p.drawLine(5, 8, 18, 8);
    } else if (type == "Sphere")
        p.drawEllipse(QPoint(20, 20), 15, 15);
    else if (type == "Triangle")
        p.drawPolygon(QPolygonF{{4, 34}, {20, 5}, {36, 34}});
    else {
        p.drawPolygon(QPolygonF{{5, 11}, {20, 3}, {35, 11}, {35, 29}, {20, 37}, {5, 29}});
        p.drawPolyline(QPolygonF{{5, 11}, {20, 20}, {35, 11}});
        p.drawLine(20, 20, 20, 37);
    }
    return QIcon(img);
}
void theme() {
    QApplication::setStyle("Fusion");
    QApplication::setWindowIcon(logo());
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#1a1e26"));
    palette.setColor(QPalette::WindowText, QColor("#e2e7f2"));
    palette.setColor(QPalette::Base, QColor("#141820"));
    palette.setColor(QPalette::Text, QColor("#e2e7f2"));
    palette.setColor(QPalette::Button, QColor("#2b313c"));
    palette.setColor(QPalette::ButtonText, QColor("#e2e7f2"));
    palette.setColor(QPalette::Highlight, QColor("#28554f"));
    palette.setColor(QPalette::HighlightedText, QColor("#f0fffa"));
    palette.setColor(QPalette::PlaceholderText, QColor("#8894a8"));
    QApplication::setPalette(palette);
    qApp->setStyleSheet(R"CSS(
    QWidget {font-size:13px;color:#dce2ed}
    QMainWindow, QDialog {background:#191d25}
    QMainWindow::separator {background:#10141a;width:4px;height:4px}
    QMainWindow::separator:hover {background:#46b79f}
    QDockWidget::title {font-weight:600;background:#222731;padding:9px 10px;color:#e6eaf2}
    QToolBar {background:#20252e;border:0;border-bottom:1px solid #10141a;spacing:4px;padding:5px}
    QMenuBar {padding:2px;background:#191d25}
    QMenuBar::item {padding:4px 9px}
    QMenuBar::item:selected,QMenu::item:selected {background:#355550}
    QMenu {background:#252b36;border:1px solid #3c4656;padding:4px}
    QMenu::item {padding:6px 24px 6px 12px}
    QToolButton,QPushButton,QComboBox {border:1px solid #353d4c;background:#292f3b;border-radius:4px;padding:6px 10px}
    QToolButton:hover,QPushButton:hover,QComboBox:hover {background:#353f50}
    QToolButton:checked,QPushButton:checked {color:#81f2ce;background:#204941;border-color:#326258}
    QPushButton#primary {color:#112b26;background:#64ddba;font-weight:600;border-color:#64ddba}
    QPushButton#primary:hover {background:#8ff5d5}
    QPushButton:disabled,QToolButton:disabled {color:#667285;background:#202632;border-color:#303643}
    QTreeWidget,QListWidget,QPlainTextEdit {background:#191d25;border:none;outline:none}
    QTreeWidget::item,QListWidget::item{border-radius:3px;padding:4px 2px}
    QTreeWidget::item:selected,QListWidget::item:selected {background:#255048;color:#c3fff1}
    QTreeWidget::item:hover,QListWidget::item:hover {background:#303945}
    QLineEdit,QDoubleSpinBox,QSpinBox {border:1px solid #343d4c;background:#12161e;padding:5px;border-radius:4px;selection-background-color:#336056}
    QLineEdit:focus,QDoubleSpinBox:focus,QSpinBox:focus {border:1px solid #56c5a5}
    QScrollArea {border:none}
    QScrollBar:vertical {width:9px;background:#1a1e26}
    QScrollBar::handle:vertical {background:#404958;border-radius:4px;min-height:20px}
    QScrollBar::sub-line:vertical,QScrollBar::add-line:vertical {height:0}
    QTabWidget::pane {border:0}
    QTabBar::tab {padding:9px 16px;color:#9eabc0;border-bottom:2px solid transparent}
    QTabBar::tab:selected {border-bottom:2px solid #64ddba;color:#e7fff7;background:#222731}
    QLabel#title {font-size:25px;font-weight:700;color:#f2f6ff}
    QLabel#muted {color:#95a3b8;font-size:12px}
    QLabel#brand {color:#66e8bf;font-weight:700;padding:0 6px;font-size:15px}
    QLabel#section {color:#a7b6cd;font-weight:600;font-size:12px;padding:9px 0 3px;border-top:1px solid #303846}
    QStatusBar{background:#12171f;border-top:1px solid #303643;padding:2px 6px}
    QStatusBar::item{border:0}
    QCheckBox::indicator {width:15px;height:15px}
    QToolTip {color:white;background:#2b3240;border:1px solid #465163;padding:4px}
    )CSS");
}
std::optional<Project> hub(QString capture) {
    QDialog d;
    d.setWindowTitle("DovHub");
    d.resize(860, 505);
    auto layout = new QVBoxLayout(&d);
    layout->setContentsMargins(26, 22, 26, 24);
    layout->setSpacing(18);
    auto bar = new QHBoxLayout;
    layout->addLayout(bar);
    auto icon = label("");
    icon->setPixmap(logo().pixmap(38, 38));
    bar->addWidget(icon);
    bar->addWidget(label("DovHub", "title"));
    bar->addSpacing(10);
    bar->addWidget(label("Build without limits.", "muted"));
    bar->addStretch();
    bar->addWidget(label("DovEngine   0.2.1", "brand"));
    auto cols = new QHBoxLayout;
    cols->setSpacing(25);
    layout->addLayout(cols, 1);
    auto left = new QVBoxLayout;
    cols->addLayout(left, 5);
    left->setSpacing(10);
    left->addWidget(label("RECENT PROJECTS", "section"));
    auto list = new QListWidget;
    list->setWordWrap(true);
    left->addWidget(list, 1);
    auto empty = label("Open a .dovproject file or create a project.\n\nFor a first look, try Sky Pilot.",
                       "muted");
    empty->setAlignment(Qt::AlignCenter);
    left->addWidget(empty, 1);
    QSettings settings;
    QStringList recent = settings.value("recent").toStringList();
    auto refresh = [&]() {
        list->clear();
        list->setVisible(!recent.empty());
        empty->setVisible(recent.empty());
        for (auto &path : recent) {
            QString name = QFileInfo(path).baseName();
            try {
                name = q(Project::open(pathOf(path)).name);
            } catch (...) {
                name += " (unavailable)";
            }
            auto row = new QListWidgetItem(
                objectIcon("Group"),
                name + "\n" + QFontMetrics(list->font()).elidedText(path, Qt::ElideMiddle, 315), list);
            row->setToolTip(path);
            row->setSizeHint({300, 51});
        }
        if (list->count())
            list->setCurrentRow(0);
    };
    refresh();
    std::optional<Project> result;
    auto accept = [&](Project p) {
        p.load();
        auto path = showPath(p.file);
        recent.removeAll(path);
        recent.prepend(path);
        settings.setValue("recent", recent.mid(0, 20));
        result = p;
        d.accept();
    };
    auto open = [&](QString path) {
        if (!path.isEmpty())
            guard(&d, [&] { accept(Project::open(pathOf(path))); });
    };
    auto current = [&]() { return recent.value(list->currentRow()); };
    QObject::connect(list, &QListWidget::itemDoubleClicked, &d, [&] { open(current()); });
    auto ops = new QHBoxLayout;
    left->addLayout(ops);
    auto rename = button("Rename", [&] {
        guard(&d, [&] {
            auto p = Project::open(pathOf(current()));
            auto n = QInputDialog::getText(&d, "Rename", "Display name", QLineEdit::Normal, q(p.name));
            if (!n.isEmpty()) {
                p.name = n.trimmed().toStdString();
                p.save();
                refresh();
            }
        });
    });
    ops->addWidget(rename);
    auto duplicate = button("Duplicate", [&] {
        guard(&d, [&] {
            auto p = Project::open(pathOf(current()));
            auto n =
                QInputDialog::getText(&d, "Duplicate", "New project", QLineEdit::Normal, q(p.name) + " Copy");
            if (!n.isEmpty())
                accept(p.duplicate(p.root().parent_path(), n.trimmed().toStdString()));
        });
    });
    ops->addWidget(duplicate);
    auto forget = button("Remove", [&] {
        if (list->currentRow() >= 0) {
            recent.removeAt(list->currentRow());
            settings.setValue("recent", recent);
            refresh();
        }
    });
    forget->setToolTip("Remove from Recents. Files are kept.");
    ops->addWidget(forget);
    auto openRow = new QHBoxLayout;
    left->addLayout(openRow);
    openRow->addWidget(button("Browse…", [&] {
        open(QFileDialog::getOpenFileName(&d, "Open project", {}, "Dov projects (*.dovproject)"));
    }));
    auto chosen = button("Open project", [&] { open(current()); });
    openRow->addWidget(chosen, 1);
    auto enable = [&](int i) {
        for (auto b : {chosen, rename, duplicate, forget})
            b->setEnabled(i >= 0);
    };
    enable(list->currentRow());
    QObject::connect(list, &QListWidget::currentRowChanged, &d, enable);
    auto right = new QVBoxLayout;
    cols->addLayout(right, 4);
    right->setSpacing(10);
    right->addWidget(label("NEW PROJECT", "section"));
    auto name = new QLineEdit("MyGame");
    right->addWidget(name);
    auto row = new QHBoxLayout;
    right->addLayout(row);
    auto path =
        new QLineEdit(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/DovProjects");
    row->addWidget(path);
    row->addWidget(button("…", [&] {
        auto dir = QFileDialog::getExistingDirectory(&d, "Project location", path->text());
        if (!dir.isEmpty())
            path->setText(dir);
    }));
    auto templ = new QComboBox;
    templ->addItems({"Sky Pilot", "Beacon Island", "Core Demo", "Empty 3D", "Empty 2D"});
    right->addWidget(label("Template", "muted"));
    right->addWidget(templ);
    auto api = new QComboBox;
    api->addItems({"Auto", "Vulkan", "OpenGL"});
    right->addWidget(label("Graphics API", "muted"));
    right->addWidget(api);
    auto profile = new QComboBox;
    profile->addItems({"Standard", "Lightweight"});
    right->addWidget(label("Viewport profile", "muted"));
    right->addWidget(profile);
    right->addStretch();
    right->addWidget(button(
        "Create project",
        [&] {
            guard(&d, [&] {
                if (path->text().isEmpty())
                    throw std::runtime_error("Choose a folder");
                accept(Project::create(pathOf(path->text()), name->text().trimmed().toStdString(),
                                       templ->currentText().toStdString(), api->currentText().toStdString(),
                                       profile->currentText().toStdString()));
            });
        },
        "primary"));
    if (!capture.isEmpty()) {
        d.show();
        qApp->processEvents();
        d.grab().save(capture);
        return {};
    }
    d.exec();
    return result;
}
} // namespace Dov
