#include "../Hub/Package.hpp"
#include "UI.hpp"
namespace Dov {
QIcon logo() {
    QPixmap img(80, 80);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ec718c"));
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
    p.setBrush(QColor("#fceaf0"));
    p.drawPolygon(QPolygonF{{11, 23}, {29, 40}, {11, 57}});
    return QIcon(img);
}
QIcon objectIcon(QString type) {
    QPixmap img(40, 40);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#aebed6"), 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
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
std::optional<Project> hub(QString capture) {
    QDialog d;
    d.setWindowTitle("DovHub");
    d.resize(990, 564);
    auto layout = new QVBoxLayout(&d);
    layout->setContentsMargins(25, 22, 25, 24);
    layout->setSpacing(18);
    auto bar = new QHBoxLayout;
    bar->setSpacing(11);
    layout->addLayout(bar);
    auto icon = label("");
    icon->setPixmap(logo().pixmap(45, 45));
    bar->addWidget(icon);
    auto brand = new QVBoxLayout;
    brand->setSpacing(0);
    brand->addWidget(label("DovHub", "title"));
    brand->addWidget(label("DovEngine " DOV_ENGINE_VERSION, "muted"));
    bar->addLayout(brand);
    bar->addStretch();
    auto cols = new QHBoxLayout;
    cols->setSpacing(15);
    layout->addLayout(cols, 1);
    auto card = [&](int stretch) {
        auto body = new QFrame;
        body->setObjectName("surfaceCard");
        auto content = new QVBoxLayout(body);
        content->setContentsMargins(15, 14, 15, 14);
        content->setSpacing(9);
        cols->addWidget(body, stretch);
        return content;
    };
    auto left = card(6);
    left->addWidget(label("Recent projects", "panelTitle"));
    auto search = new QLineEdit;
    search->setPlaceholderText("Search by name or location");
    search->setAccessibleName("Search recent projects");
    search->setClearButtonEnabled(true);
    left->addWidget(search);
    auto projects = new QStackedWidget;
    left->addWidget(projects, 1);
    auto list = new QListWidget;
    list->setObjectName("recentProjects");
    list->setAccessibleName("Recent projects");
    list->setIconSize(QSize(21, 21));
    auto empty = label("", "muted");
    empty->setWordWrap(true);
    empty->setAlignment(Qt::AlignCenter);
    projects->addWidget(list);
    projects->addWidget(empty);
    QSettings settings;
    QStringList recent = settings.value("recent").toStringList();
    auto refresh = [&]() {
        auto previous = list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString{};
        list->clear();
        for (auto &path : recent) {
            QString name = QFileInfo(path).baseName();
            try {
                name = q(Project::open(pathOf(path)).name);
            } catch (...) {
                name += " (unavailable)";
            }
            if (!search->text().isEmpty() && !name.contains(search->text(), Qt::CaseInsensitive) &&
                !path.contains(search->text(), Qt::CaseInsensitive))
                continue;
            auto row = new QListWidgetItem(
                objectIcon("Group"),
                name + "\n" + QFontMetrics(list->font()).elidedText(path, Qt::ElideMiddle, 310), list);
            row->setData(Qt::UserRole, path);
            if (path == previous)
                list->setCurrentItem(row);
            row->setToolTip(path);
            row->setSizeHint({300, 51});
        }
        if (list->count() && !list->currentItem())
            list->setCurrentRow(0);
        empty->setText(recent.isEmpty() ? "Open a project or create one to get started."
                                        : "No projects match your search.");
        projects->setCurrentWidget(list->count() ? static_cast<QWidget *>(list) : empty);
    };
    QObject::connect(search, &QLineEdit::textChanged, &d, refresh);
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
    auto current = [&]() {
        return list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString{};
    };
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
            recent.removeAll(current());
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
            auto file =
                QFileDialog::getOpenFileName(&d, "Import project", {}, "Dov project package (*.dovpack)");
            if (file.isEmpty())
                return;
            auto folder = QFileDialog::getExistingDirectory(&d, "Select a parent folder for the new project");
            if (folder.isEmpty())
                return;
            auto base = QFileInfo(file).completeBaseName();
            if (base.isEmpty() || base.startsWith('.'))
                base = "Imported";
            auto dest = pathOf(folder) / pathOf(base);
            for (int i = 2; fs::exists(dest); ++i)
                dest = pathOf(folder) / pathOf(base + "-" + QString::number(i));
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
    auto right = card(5);
    right->addWidget(label("New project", "panelTitle"));
    right->addWidget(label("Project name", "fieldLabel"));
    auto name = new QLineEdit("MyGame");
    name->setAccessibleName("Project name");
    right->addWidget(name);
    right->addWidget(label("Location", "fieldLabel"));
    auto row = new QHBoxLayout;
    right->addLayout(row);
    auto path =
        new QLineEdit(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/DovProjects");
    path->setAccessibleName("Project location");
    row->addWidget(path, 1);
    row->addWidget(button("Choose…", [&] {
        auto dir = QFileDialog::getExistingDirectory(&d, "Project location", path->text());
        if (!dir.isEmpty())
            path->setText(dir);
    }));
    auto templ = new QComboBox;
    templ->addItems({"Sky Pilot", "Beacon Island", "Core Demo", "Empty 3D", "Empty 2D",
                     "First Person Shooter", "Physics Lab", "Audio Lab", "Game UI Lab"});
    templ->setAccessibleName("Project template");
    right->addWidget(label("Template", "fieldLabel"));
    right->addWidget(templ);
    auto profile = new QComboBox;
    profile->addItems({"Standard", "Lightweight"});
    profile->setAccessibleName("Viewport profile");
    right->addWidget(label("Viewport profile", "fieldLabel"));
    right->addWidget(profile);
    right->addWidget(label("Graphics API   Vulkan", "muted"));
    right->addStretch();
    right->addWidget(button(
        "Create project",
        [&] {
            guard(&d, [&] {
                if (path->text().isEmpty())
                    throw std::runtime_error("Choose a folder");
                accept(Project::create(pathOf(path->text()), name->text().trimmed().toStdString(),
                                       templ->currentText().toStdString(), "Vulkan",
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
