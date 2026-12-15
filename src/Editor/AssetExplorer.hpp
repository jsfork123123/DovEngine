#pragma once
#include "UI.hpp"
#include <QFileSystemWatcher>

namespace Dov {
struct AssetUse {
    fs::path directory;
    std::string reference;
    QString owner;
};
class AssetExplorer final : public QWidget {
    fs::path root, current;
    std::vector<fs::path> history, clipboard;
    size_t cursor = 0;
    bool cutting = false;
    QTreeWidget *details;
    QListWidget *grid;
    QStackedWidget *view;
    QLineEdit *query;
    QComboBox *filter, *sort, *breadcrumb;
    QLabel *summary;
    QPushButton *back, *forward;
    QFileSystemWatcher *watcher;
    QTimer *rescan;
    std::vector<fs::path> selected() const;
    void navigate(fs::path dir, bool record = true);
    void activate(const fs::path &asset);
    void contextMenu(QPoint position);
    void transfer(const std::vector<fs::path> &files, const fs::path &target, bool move);

  public:
    std::function<void(const fs::path &)> open, import, applyToScene, preview, reimport;
    std::function<void()> changed;
    std::function<std::vector<AssetUse>()> references;
    explicit AssetExplorer(fs::path assetRoot);
    void setRoot(const fs::path &assetRoot);
    void refresh();
    bool hasListFocus() const;
    void importFiles();
    void copySelection(bool cut = false);
    void paste(bool duplicate = false);
    void trashSelection();
};
} // namespace Dov
