#include "../Hub/Package.hpp"
#include "UI.hpp"
namespace Dov {
QIcon logo() {
    QPixmap img(80, 80);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#df344b"));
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
    p.setBrush(QColor("#f5d7dc"));
    p.drawPolygon(QPolygonF{{11, 23}, {29, 40}, {11, 57}});
    return QIcon(img);
}
QIcon objectIcon(QString type) {
    QPixmap img(40, 40);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#b5b5bc"), 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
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
    palette.setColor(QPalette::Window, QColor("#151515"));
    palette.setColor(QPalette::WindowText, QColor("#f2f2f2"));
    palette.setColor(QPalette::Base, QColor("#0d0d0d"));
    palette.setColor(QPalette::AlternateBase, QColor("#191919"));
    palette.setColor(QPalette::Text, QColor("#f2f2f2"));
    palette.setColor(QPalette::Button, QColor("#252525"));
    palette.setColor(QPalette::ButtonText, QColor("#f2f2f2"));
    palette.setColor(QPalette::Highlight, QColor("#a91b30"));
    palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    palette.setColor(QPalette::PlaceholderText, QColor("#a8a8a8"));
    palette.setColor(QPalette::ToolTipBase, QColor("#222222"));
    palette.setColor(QPalette::ToolTipText, QColor("#f2f2f2"));
    palette.setColor(QPalette::Link, QColor("#ff8393"));
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, QColor("#858585"));
    QApplication::setPalette(palette);
    qApp->setStyleSheet(R"CSS(
    QWidget {font-size:13px;color:#f2f2f2}
    QWidget:disabled {color:#858585}
    QMainWindow,QDialog {background:#151515}
    QMainWindow::separator {background:#0d0d0d;width:5px;height:5px}
    QMainWindow::separator:hover {background:#b91f35}
    QDockWidget::title {font-weight:600;background:#202020;padding:9px 10px;color:#f0f0f0;border-left:3px solid #b91f35}
    QToolBar {background:#191919;border:0;border-bottom:1px solid #333333;spacing:5px;padding:7px}
    QToolBar::separator {width:1px;background:#383838;margin:4px}
    QMenuBar {padding:3px;background:#101010}
    QMenuBar::item {padding:5px 10px}
    QMenuBar::item:selected,QMenu::item:selected {background:#a91b30;color:white}
    QMenu {background:#202020;border:1px solid #3c3c3c;padding:5px}
    QMenu::item {padding:7px 25px 7px 13px}
    QMenu::separator {height:1px;background:#383838;margin:4px 8px}
    QToolButton,QPushButton,QComboBox {border:1px solid #414141;background:#242424;border-radius:4px;padding:6px 10px}
    QToolButton:hover,QPushButton:hover,QComboBox:hover {background:#333333;border-color:#626262}
    QToolButton:pressed,QPushButton:pressed {background:#121212;border-color:#b91f35}
    QToolButton:checked,QPushButton:checked {color:white;background:#7c1727;border-color:#d23a4e}
    QPushButton#primary {color:white;background:#b91f35;font-weight:600;border-color:#d23a4e}
    QPushButton#primary:hover {background:#c8273e}
    QPushButton#primary:pressed {background:#861629}
    QPushButton#stop {color:#ffb5bf;background:#34181d;border-color:#963246;font-weight:600}
    QPushButton#stop:hover {background:#7c1727;color:white}
    QPushButton:disabled,QToolButton:disabled,QComboBox:disabled,QPushButton#primary:disabled,QPushButton#stop:disabled {color:#858585;background:#1b1b1b;border-color:#333333}
    QPushButton:focus,QToolButton:focus,QComboBox:focus {border:1px solid #ee6578}
    QTreeWidget,QListWidget,QPlainTextEdit {background:#151515;border:none;outline:none}
    QTreeWidget::item,QListWidget::item {border-radius:3px;padding:5px 3px}
    QTreeWidget::item:hover,QListWidget::item:hover {background:#303030}
    QTreeWidget::item:selected,QListWidget::item:selected {background:#a91b30;color:#ffffff}
    QLineEdit,QDoubleSpinBox,QSpinBox {border:1px solid #414141;background:#0d0d0d;padding:5px;border-radius:4px;selection-background-color:#a91b30}
    QLineEdit:focus,QDoubleSpinBox:focus,QSpinBox:focus {border:1px solid #e34a60}
    QScrollArea {border:none;background:#151515}
    QScrollBar:vertical {width:10px;background:#151515}
    QScrollBar:horizontal {height:10px;background:#151515}
    QScrollBar::handle:vertical,QScrollBar::handle:horizontal {background:#484848;border-radius:4px;min-height:20px;min-width:20px}
    QScrollBar::handle:hover {background:#777777}
    QScrollBar::sub-line,QScrollBar::add-line {height:0;width:0}
    QScrollBar::add-page,QScrollBar::sub-page {background:transparent}
    QTabWidget::pane {border:0}
    QTabBar::tab {padding:9px 16px;color:#b8b8b8;border-bottom:2px solid transparent;background:#191919}
    QTabBar::tab:hover {background:#292929}
    QTabBar::tab:selected {border-bottom:2px solid #e13a51;color:#ffffff;background:#242424}
    QLabel#title {font-size:25px;font-weight:700;color:#ffffff}
    QLabel#muted {color:#b0b0b0;font-size:12px}
    QLabel#brand {color:#ff7185;font-weight:700;padding:0 6px;font-size:15px}
    QLabel#section {color:#f0b0ba;font-weight:600;font-size:12px;padding:9px 0 4px;border-top:1px solid #3a3a3a}
    QStatusBar {background:#0d0d0d;border-top:1px solid #303030;padding:3px 6px}
    QStatusBar::item {border:0}
    QCheckBox::indicator {width:15px;height:15px}
    QToolTip {color:#f2f2f2;background:#222222;border:1px solid #555555;padding:5px}
    QPlainTextEdit#code {background:#0d0d0d;border:1px solid #383838;padding:10px;font-size:14px;color:#f2f2f2;selection-background-color:#a91b30}
    QPlainTextEdit#console {background:#0d0d0d;color:#dedede;font-size:12px}
    QWidget#viewportBar {background:#191919;border-bottom:1px solid #333333}
    )CSS");
}
std::optional<Project> hub(QString capture) {
    QDialog d;
    d.setWindowTitle("DovHub");
    d.resize(940, 550);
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
    bar->addWidget(label("DovEngine   " DOV_ENGINE_VERSION, "brand"));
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
    openRow->addWidget(button("Import Project…", [&] {
        guard(&d, [&] {
            auto file = QFileDialog::getOpenFileName(&d, "Import project", {}, "Dov project package (*.dovpack)");
            if (file.isEmpty()) return;
            auto folder = QFileDialog::getExistingDirectory(&d, "Select a parent folder for the new project");
            if (folder.isEmpty()) return;
            auto base = QFileInfo(file).completeBaseName();
            if (base.isEmpty() || base.startsWith('.')) base = "Imported";
            auto dest = pathOf(folder) / pathOf(base);
            for (int i=2; fs::exists(dest); ++i)
                dest = pathOf(folder) / pathOf(base+"-"+QString::number(i));
            accept(unpackProject(pathOf(file), dest));
        });
    }));
    auto chosen = button("Open project", [&] { open(current()); }, "primary");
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
    templ->addItems({"Sky Pilot", "Beacon Island", "Core Demo", "Empty 3D", "Empty 2D", "First Person Shooter", "Physics Lab", "Audio Lab"});
    right->addWidget(label("Template", "muted"));
    right->addWidget(templ);
    auto api = new QComboBox;
    api->addItems({"Vulkan"});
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
