#pragma once
#include "UI.hpp"
#include <DovEngine/Assets.hpp>
#include <DovEngine/Audio.hpp>
#include "Viewport.hpp"
namespace Dov {
class AssetExplorer;
class Hierarchy final : public QTreeWidget {
  public:
    std::function<void(Id, Id)> parentItem;
    void dropEvent(QDropEvent *e) override {
        auto from = currentItem();
        auto to = itemAt(e->position().toPoint());
        if (!from || e->source() != this)
            return;
        auto id = [](auto item) {
            return item ? item->data(0, Qt::UserRole).toString().toStdString() : Id{};
        };
        e->ignore();
        auto child = id(from), parent = id(to);
        QTimer::singleShot(0, this, [this, child, parent] { parentItem(child, parent); });
    }
};
class Editor final : public QMainWindow {
    Project project;
    Scene scene;
    Script::World simulation;
    Audio::Playback audio;
    QComboBox *skyPreset{};
    QTabWidget *bottom{};
    QPushButton *scriptButton{};
    void syncSky();
    void graphicsSettings();
    void openScript(Id id, std::string file = {});
    void createScript(const Id &id, const std::string &file);
    void launchStudio(const std::string &file);
    void attachScript(const Id &id, const std::string &file);
    Viewport *view{};
    Hierarchy *tree{};
    QLineEdit *search{};
    QScrollArea *inspector{};
    QPlainTextEdit *console{};
    AssetExplorer *assets{};
    QTabBar *tabs{};
    QToolBar *tools{};
    QMenu *createMenu{};
    QPushButton *playBtn{}, *pauseBtn{}, *stopBtn{}, *stepBtn{};
    QLabel *stats{};
    QPointer<QLabel> materialBall;
    void updatePreview();
    std::string saved, checkpoint, playSnapshot;
    std::vector<std::string> undoList, redoList;
    Id selection;
    QString testClipboard;
    bool playing = false, paused = false, testing = false;
    QElapsedTimer clock;
    QTimer ticker, autosave;
    QByteArray defaultState;
    fs::path cache() const;
    void toolbar();
    void panels();
    void populate();
    void inspect();
    void browse();
    void filter();
    void choose(Id id);
    void commit(bool rebuild = true);
    void history(bool redo);
    void create(std::string kind);
    void createObject();
    void copy();
    void paste();
    void save();
    void onFrame();
    void run(bool start);
    void pause();
    void step();
    void refresh();
    void closeEvent(QCloseEvent *) override;
    void assetOpen(const fs::path &path);
    void importAsset(const fs::path &path, bool applyToScene = true);
    void saveMaterial();
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    bool confirm();

  public:
    Editor(Project project, bool test = false);
    ~Editor() override;
    void verify(const QString &path);
};
} // namespace Dov
