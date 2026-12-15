#include "AssetExplorer.hpp"
#include <DovEngine/AssetIdentity.hpp>
#include <algorithm>
#include <array>
#include <QDesktopServices>
#include <QImageReader>
#include <QMimeData>
#include <QDropEvent>
#include <QDrag>
#include <QShortcut>

namespace Dov {
namespace {
QString kind(const QFileInfo &f) {
    if (f.isDir())
        return "Folder";
    const auto suffix = f.suffix().toLower();
    if (QStringList{"png", "jpg", "jpeg", "bmp", "tga", "ppm", "hdr", "gif"}.contains(suffix))
        return "Texture";
    if (QStringList{"obj", "stl", "fbx", "glb", "gltf", "dae", "3ds", "ply"}.contains(suffix))
        return "Model";
    if (suffix == "wav")
        return "Audio";
    if (suffix == "dovscript")
        return "Script";
    if (suffix == "dovscene")
        return "Scene";
    if (suffix == "dovmat")
        return "Material";
    return "Other";
}
bool within(const fs::path &root, const fs::path &path) {
    auto rel = fs::weakly_canonical(path).lexically_relative(fs::weakly_canonical(root));
    return !rel.empty() && !rel.has_root_path() && *rel.begin() != "..";
}
fs::path domain(const fs::path &root, const fs::path &path) {
    auto relative = path.lexically_relative(root);
    return relative.has_parent_path() ? root / (*relative.begin()) : root;
}
QStringList importFilters() {
    return {"Assets (*.obj *.stl *.glb *.gltf *.fbx *.3ds *.ply *.dae *.png *.jpg *.jpeg *.tga *.bmp *.ppm "
            "*.hdr *.wav *.dovscript)"};
}
template <class Base> class AssetView final : public Base {
  public:
    std::function<QList<QUrl>()> urls;
    std::function<void(const QList<QUrl> &, QPoint, bool)> receive;

  protected:
    void startDrag(Qt::DropActions) override {
        auto drag = new QDrag(this);
        auto data = new QMimeData;
        data->setUrls(urls());
        drag->setMimeData(data);
        drag->exec(Qt::CopyAction, Qt::CopyAction);
        drag->deleteLater();
    }
    void dragEnterEvent(QDragEnterEvent *event) override {
        if (event->mimeData()->hasUrls())
            event->acceptProposedAction();
    }
    void dragMoveEvent(QDragMoveEvent *event) override {
        if (event->mimeData()->hasUrls())
            event->acceptProposedAction();
    }
    void dropEvent(QDropEvent *event) override {
        if (!event->mimeData()->hasUrls())
            return;
        const bool internal = dynamic_cast<AssetView<QTreeWidget> *>(event->source()) ||
                              dynamic_cast<AssetView<QListWidget> *>(event->source());
        receive(event->mimeData()->urls(), event->position().toPoint(), internal);
        event->acceptProposedAction();
    }
};
} // namespace
AssetExplorer::AssetExplorer(fs::path assetRoot)
    : root(fs::absolute(std::move(assetRoot))), current(root), history{root} {
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(5, 5, 5, 5);
    layout->setSpacing(5);
    auto tools = new QHBoxLayout;
    layout->addLayout(tools);
    auto act = [&](QString name, std::function<void()> fn) {
        auto b = button(name, [this, fn] { guard(this, fn); });
        tools->addWidget(b);
        return b;
    };
    back = act("‹", [this] {
        if (cursor > 0)
            navigate(history[--cursor], false);
    });
    back->setAccessibleName("Previous folder");
    forward = act("›", [this] {
        if (cursor + 1 < history.size())
            navigate(history[++cursor], false);
    });
    forward->setAccessibleName("Next folder");
    breadcrumb = new QComboBox;
    breadcrumb->setAccessibleName("Asset folder breadcrumb");
    tools->addWidget(breadcrumb, 1);
    connect(breadcrumb, &QComboBox::activated, this,
            [this](int i) { navigate(pathOf(breadcrumb->itemData(i).toString())); });
    act("Import…", [this] { importFiles(); });
    act("Favorites", [this] {
        QMenu menu(this);
        auto key = "assetFavorites/" + showPath(root);
        auto favorites = QSettings().value(key).toStringList();
        menu.addAction(favorites.contains(showPath(current)) ? "Remove current folder"
                                                             : "Favorite current folder",
                       this, [&, this] {
                           if (!favorites.removeAll(showPath(current)))
                               favorites.prepend(showPath(current));
                           QSettings().setValue(key, favorites);
                       });
        if (!favorites.empty())
            menu.addSeparator();
        for (auto &folder : favorites)
            menu.addAction(folder, this, [this, folder] { navigate(pathOf(folder)); });
        menu.exec(QCursor::pos());
    });
    act("Recent", [this] {
        QMenu menu(this);
        for (auto &file : QSettings().value("assetRecent/" + showPath(root)).toStringList())
            menu.addAction(QFileInfo(file).fileName(), this,
                           [this, file] { guard(this, [&] { activate(pathOf(file)); }); });
        if (menu.isEmpty())
            menu.addAction("No recently opened assets")->setEnabled(false);
        menu.exec(QCursor::pos());
    });
    act("Refresh", [this] {
        if (changed)
            changed();
        refresh();
    });
    auto controls = new QHBoxLayout;
    layout->addLayout(controls);
    query = new QLineEdit;
    query->setPlaceholderText("Search in this folder");
    query->setClearButtonEnabled(true);
    controls->addWidget(query, 1);
    filter = new QComboBox;
    filter->addItems({"All", "Folder", "Texture", "Model", "Audio", "Material", "Script", "Scene", "Other"});
    controls->addWidget(filter);
    sort = new QComboBox;
    sort->addItems({"Name", "Size", "Type", "Modified"});
    controls->addWidget(sort);
    auto mode = new QComboBox;
    mode->addItems({"List", "Grid"});
    controls->addWidget(mode);
    auto size = new QSpinBox;
    size->setRange(32, 144);
    size->setValue(60);
    size->setSuffix(" px");
    size->setAccessibleName("Thumbnail size");
    controls->addWidget(size);
    view = new QStackedWidget;
    layout->addWidget(view, 1);
    auto tree = new AssetView<QTreeWidget>;
    details = tree;
    details->setHeaderLabels({"Name", "Type", "Size", "Modified"});
    details->setRootIsDecorated(false);
    details->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    auto tiles = new AssetView<QListWidget>;
    grid = tiles;
    auto receive = [this](const QList<QUrl> &urls, const fs::path &target, bool internal) {
        std::vector<fs::path> files;
        for (const auto &url : urls)
            if (url.isLocalFile())
                files.push_back(pathOf(url.toLocalFile()));
        if (internal) {
            if (fs::is_directory(target))
                guard(this, [&] { transfer(files, target, true); });
        } else if (import) {
            for (const auto &file : files)
                guard(this, [&] { import(file); });
        }
    };
    tree->receive = [details = details, receive](const auto &urls, QPoint pos, bool internal) {
        const auto item = details->itemAt(pos);
        receive(urls, item ? pathOf(item->data(0, Qt::UserRole).toString()) : fs::path{}, internal);
    };
    tiles->receive = [grid = grid, receive](const auto &urls, QPoint pos, bool internal) {
        const auto item = grid->itemAt(pos);
        receive(urls, item ? pathOf(item->data(Qt::UserRole).toString()) : fs::path{}, internal);
    };
    auto urls = [this] {
        QList<QUrl> paths;
        for (const auto &file : selected())
            if (fs::is_regular_file(file))
                paths.append(QUrl::fromLocalFile(showPath(file)));
        return paths;
    };
    tree->urls = tiles->urls = urls;
    grid->setViewMode(QListView::IconMode);
    grid->setResizeMode(QListView::Adjust);
    grid->setMovement(QListView::Static);
    grid->setIconSize(QSize(60, 60));
    grid->setGridSize(QSize(114, 91));
    grid->setWordWrap(true);
    view->addWidget(details);
    view->addWidget(grid);
    summary = label("", "muted");
    layout->addWidget(summary);
    for (auto *w : std::array<QAbstractItemView *, 2>{details, grid}) {
        w->setSelectionMode(QAbstractItemView::ExtendedSelection);
        w->setDragDropMode(QAbstractItemView::DragDrop);
        w->setDefaultDropAction(Qt::CopyAction);
        auto shortcut = [&](const QKeySequence &keys, std::function<void()> action) {
            auto key = new QShortcut(keys, w);
            key->setContext(Qt::WidgetWithChildrenShortcut);
            connect(key, &QShortcut::activated, this, [this, action] { guard(this, action); });
        };
        shortcut(QKeySequence::Cut, [this] { copySelection(true); });
        w->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(w, &QWidget::customContextMenuRequested, this,
                [this, w](QPoint p) { contextMenu(w->viewport()->mapToGlobal(p)); });
    }
    connect(details, &QTreeWidget::itemActivated, this, [this](auto *item) {
        guard(this, [&] { activate(pathOf(item->data(0, Qt::UserRole).toString())); });
    });
    connect(grid, &QListWidget::itemActivated, this, [this](auto *item) {
        guard(this, [&] { activate(pathOf(item->data(Qt::UserRole).toString())); });
    });
    connect(mode, &QComboBox::activated, this, [this](int index) {
        view->setCurrentIndex(index);
        refresh();
    });
    connect(query, &QLineEdit::textChanged, this, [this] { refresh(); });
    connect(filter, &QComboBox::activated, this, [this] { refresh(); });
    connect(sort, &QComboBox::activated, this, [this] { refresh(); });
    connect(size, &QSpinBox::valueChanged, this, [this](int value) {
        grid->setIconSize(QSize(value, value));
        grid->setGridSize(QSize(value + 45, value + 31));
        refresh();
    });
    watcher = new QFileSystemWatcher(this);
    rescan = new QTimer(this);
    rescan->setSingleShot(true);
    auto invalidate = [this] { rescan->start(220); };
    connect(watcher, &QFileSystemWatcher::directoryChanged, this, invalidate);
    connect(watcher, &QFileSystemWatcher::fileChanged, this, invalidate);
    connect(rescan, &QTimer::timeout, this, [this] {
        guard(this, [this] {
            if (changed)
                changed();
            refresh();
        });
    });
    navigate(root, false);
}
void AssetExplorer::setRoot(const fs::path &assetRoot) {
    if (root == fs::absolute(assetRoot))
        return;
    root = fs::absolute(assetRoot);
    current = root;
    history = {root};
    clipboard.clear();
    cursor = 0;
    navigate(root, false);
}
std::vector<fs::path> AssetExplorer::selected() const {
    std::vector<fs::path> rows;
    if (view->currentIndex() == 0)
        for (auto *item : details->selectedItems())
            rows.push_back(pathOf(item->data(0, Qt::UserRole).toString()));
    else
        for (auto *item : grid->selectedItems())
            rows.push_back(pathOf(item->data(Qt::UserRole).toString()));
    return rows;
}
void AssetExplorer::navigate(fs::path dir, bool record) {
    if (!fs::is_directory(dir) || !within(root, dir))
        return;
    if (record && current != dir) {
        history.resize(cursor + 1);
        history.push_back(dir);
        cursor = history.size() - 1;
    }
    current = std::move(dir);
    query->clear();
    refresh();
}
void AssetExplorer::refresh() {
    if (!fs::is_directory(current))
        current = root;
    auto selection = selected();
    details->clear();
    grid->clear();
    breadcrumb->clear();
    breadcrumb->addItem("Assets", showPath(root));
    auto path = root;
    auto relative = current.lexically_relative(root);
    if (relative != ".")
        for (auto &part : relative) {
            path /= part;
            breadcrumb->addItem(showPath(part), showPath(path));
        }
    breadcrumb->setCurrentIndex(breadcrumb->count() - 1);
    back->setEnabled(cursor > 0);
    forward->setEnabled(cursor + 1 < history.size());
    auto files =
        QDir(showPath(current)).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::NoSymLinks);
    std::sort(files.begin(), files.end(), [&](const auto &a, const auto &b) {
        if (a.isDir() != b.isDir())
            return a.isDir();
        switch (sort->currentIndex()) {
        case 1:
            if (a.size() != b.size())
                return a.size() < b.size();
            break;
        case 2:
            if (kind(a) != kind(b))
                return kind(a) < kind(b);
            break;
        case 3:
            if (a.lastModified() != b.lastModified())
                return a.lastModified() > b.lastModified();
            break;
        }
        return QString::localeAwareCompare(a.fileName(), b.fileName()) < 0;
    });
    auto watched = watcher->files();
    watched.append(watcher->directories());
    if (!watched.empty())
        watcher->removePaths(watched);
    if (fs::is_directory(current))
        watcher->addPath(showPath(current));
    if (current != root && fs::is_directory(root))
        watcher->addPath(showPath(root));
    int count = 0;
    for (auto &file : files) {
        auto type = kind(file), name = file.fileName(), asset = file.absoluteFilePath();
        if (name.endsWith(".meta"))
            continue;
        if (file.isFile())
            watcher->addPath(asset);
        if (!name.contains(query->text(), Qt::CaseInsensitive) ||
            (filter->currentIndex() && type != filter->currentText()))
            continue;
        ++count;
        QIcon icon = objectIcon(file.isDir() ? "Group" : type == "Texture" ? "Sprite" : "Cube");
        if (view->currentIndex() == 1 && type == "Texture") {
            QImageReader reader(asset);
            auto imgSize = reader.size();
            if (imgSize.isValid() && imgSize.width() <= 8192 && imgSize.height() <= 8192) {
                imgSize.scale(grid->iconSize(), Qt::KeepAspectRatio);
                reader.setScaledSize(imgSize);
                auto image = reader.read();
                if (!image.isNull())
                    icon = QIcon(QPixmap::fromImage(image));
            }
        }
        auto item = new QTreeWidgetItem(
            details, {name, type, file.isDir() ? "" : QLocale().formattedDataSize(file.size()),
                      file.lastModified().toString("yyyy-MM-dd HH:mm")});
        item->setData(0, Qt::UserRole, asset);
        item->setIcon(0, icon);
        auto tile = new QListWidgetItem(icon, name, grid);
        tile->setData(Qt::UserRole, asset);
        tile->setToolTip(asset);
        if (std::ranges::find(selection, pathOf(asset)) != selection.end()) {
            item->setSelected(true);
            tile->setSelected(true);
        }
    }
    QStringList missing;
    if (references)
        for (auto &use : references()) {
            try {
                const auto file = showPath(AssetIdentity::resolve(use.directory, use.reference));
                if (!watcher->files().contains(file))
                    watcher->addPath(file);
            } catch (const std::exception &) {
                missing << use.owner + " / " + q(use.reference);
            }
        }
    summary->setText(
        QString("%1 items").arg(count) +
        (missing.empty() ? "" : QString("  ·  %1 missing scene references").arg(missing.size())));
    summary->setToolTip(missing.join("\n"));
}
void AssetExplorer::activate(const fs::path &file) {
    if (fs::is_directory(file)) {
        navigate(file);
        return;
    }
    if (!fs::is_regular_file(file))
        throw std::runtime_error("Asset no longer exists");
    if (open)
        open(file);
    auto key = "assetRecent/" + showPath(root);
    auto recent = QSettings().value(key).toStringList();
    recent.removeAll(showPath(file));
    recent.prepend(showPath(file));
    QSettings().setValue(key, recent.mid(0, 12));
}
bool AssetExplorer::hasListFocus() const {
    auto focus = QApplication::focusWidget();
    return focus &&
           (focus == details || focus == grid || details->isAncestorOf(focus) || grid->isAncestorOf(focus));
}
void AssetExplorer::importFiles() {
    if (!import)
        return;
    const auto files = QFileDialog::getOpenFileNames(this, "Import assets", {}, importFilters().join(";;"));
    for (const auto &file : files)
        guard(this, [&] { import(pathOf(file)); });
}
void AssetExplorer::copySelection(bool cut) {
    clipboard = selected();
    cutting = cut;
}
void AssetExplorer::trashSelection() {
    const auto files = selected();
    if (files.empty())
        return;
    if (!std::ranges::all_of(files, [](const fs::path &file) {
            return fs::is_regular_file(file) && file.extension() != ".dovscene";
        }))
        throw std::runtime_error("Select asset files. Folders and scenes cannot be trashed here.");
    if (QMessageBox::question(this, "Move assets to trash", "Move the selected files to the system trash?",
                              QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    for (const auto &file : files) {
        if (!QFile::moveToTrash(showPath(file)))
            throw std::runtime_error("Could not move asset to trash");
        const auto metadata = AssetIdentity::sidecar(file);
        if (fs::exists(metadata) && !QFile::moveToTrash(showPath(metadata)))
            log("Asset moved to trash. Its metadata could not be moved.");
    }
    if (changed)
        changed();
    refresh();
}
void AssetExplorer::paste(bool duplicate) {
    if (duplicate) {
        for (const auto &file : selected())
            transfer({file}, file.parent_path(), false);
    } else {
        transfer(clipboard, current, cutting);
        if (cutting)
            clipboard.clear();
    }
}
void AssetExplorer::transfer(const std::vector<fs::path> &files, const fs::path &target, bool move) {
    if (!within(root, target))
        return;
    if (move)
        for (const auto &file : files)
            if (!within(root, file) || file.extension() == ".dovscene" ||
                domain(root, file) != domain(root, target / file.filename()))
                throw std::runtime_error(
                    "Move files inside their original asset category. Scene moves are unavailable.");
    for (const auto &file : files) {
        if (!fs::is_regular_file(file) || fs::is_symlink(file))
            continue;
        if (move && file.parent_path() == target)
            continue;
        auto destination = target / file.filename();
        for (int suffix = 2; fs::exists(destination) || fs::exists(AssetIdentity::sidecar(destination));
             ++suffix)
            destination =
                target / (file.stem().u8string() + u8"_" + utf8Path(std::to_string(suffix)).u8string() +
                          file.extension().u8string());
        if (move)
            AssetIdentity::move(domain(root, file), file, destination);
        else {
            fs::copy_file(file, destination);
            try {
                AssetIdentity::reference(domain(root, destination), destination);
            } catch (...) {
                std::error_code error;
                fs::remove(destination, error);
                throw;
            }
        }
    }
    if (changed)
        changed();
    refresh();
}
void AssetExplorer::contextMenu(QPoint position) {
    auto files = selected();
    QMenu menu(this);
    auto add = [&](QString text, std::function<void()> command) {
        return menu.addAction(text, this, [this, command] { guard(this, command); });
    };
    add("Create folder", [this] {
        bool ok = false;
        auto name =
            QInputDialog::getText(this, "Create folder", "Name", QLineEdit::Normal, {}, &ok).trimmed();
        if (!ok || name.isEmpty())
            return;
        auto part = pathOf(name);
        if (part.has_parent_path() || part.has_root_path() || part == "." || part == ".." ||
            name.contains(':') || name.contains('\\'))
            throw std::runtime_error("Invalid folder name");
        if (!fs::create_directory(current / part))
            throw std::runtime_error("Folder already exists");
        refresh();
    });
    if (!clipboard.empty())
        add("Paste", [this] { paste(); });
    add("Show folder in file manager",
        [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(showPath(current))); });
    if (files.size() == 1) {
        auto file = files.front();
        add("Open", [this, file] { activate(file); });
        if (fs::is_regular_file(file)) {
            add("Open in associated application",
                [file] { QDesktopServices::openUrl(QUrl::fromLocalFile(showPath(file))); });
            auto type = kind(QFileInfo(showPath(file)));
            if (preview && (type == "Texture" || type == "Model" || type == "Audio" || type == "Material"))
                add("Preview", [this, file] { preview(file); });
            if (applyToScene && (type == "Texture" || type == "Model" || type == "Script"))
                add("Use in scene", [this, file] { applyToScene(file); });
            add("Copy persistent asset reference", [this, file] {
                QApplication::clipboard()->setText(q(AssetIdentity::reference(domain(root, file), file)));
            });
            add("Rename", [this, file] {
                bool ok = false;
                auto name = QInputDialog::getText(this, "Rename asset", "Name without extension",
                                                  QLineEdit::Normal, showPath(file.stem()), &ok)
                                .trimmed();
                if (!ok || name.isEmpty())
                    return;
                auto part = pathOf(name);
                if (part.has_parent_path() || part.has_root_path() || part == "." || part == ".." ||
                    name.contains(':') || name.contains('\\'))
                    throw std::runtime_error("Invalid file name");
                auto destination = file.parent_path() / part;
                destination += file.extension();
                if (file == destination)
                    return;
                if (file.extension() == ".dovscene")
                    throw std::runtime_error("Use Save Scene As to rename a scene");
                AssetIdentity::move(domain(root, file), file, destination);
                if (changed)
                    changed();
                refresh();
            });
            add("Scene dependencies", [this, file] {
                QStringList dependencies;
                if (references)
                    for (auto &use : references()) {
                        try {
                            if (fs::equivalent(file, AssetIdentity::resolve(use.directory, use.reference)))
                                dependencies << use.owner;
                        } catch (const std::exception &) {
                        }
                    }
                QMessageBox::information(this, "Scene dependencies",
                                         dependencies.isEmpty()
                                             ? "This asset has no references in the open scene."
                                             : dependencies.join("\n"));
            });
        }
    }
    if (!files.empty() && std::ranges::all_of(files, [](auto &f) { return fs::is_regular_file(f); })) {
        add("Copy", [this, files] {
            clipboard = files;
            cutting = false;
        });
        if (std::ranges::none_of(files, [](auto &f) { return f.extension() == ".dovscene"; }))
            add("Cut", [this, files] {
                clipboard = files;
                cutting = true;
            });
        add("Duplicate", [this] { paste(true); });
        if (std::ranges::none_of(files, [](const auto &file) { return file.extension() == ".dovscene"; }))
            add("Move to trash", [this] { trashSelection(); });
        if (reimport)
            add("Reimport from disk", [this, files] {
                for (const auto &file : files)
                    reimport(file);
                refresh();
            });
    }
    menu.exec(position);
}
} // namespace Dov
