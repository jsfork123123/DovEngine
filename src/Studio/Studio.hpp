#pragma once
#include "../Editor/UI.hpp"
#include <map>
namespace Dov {
class ScriptPage;
class Studio final : public QMainWindow {
    Project project;
    fs::path scripts;
    QListWidget *explorer;
    QTabWidget *tabs;
    QStackedWidget *workspace;
    QLabel *locationLabel;
    QListWidget *problems;
    QListWidget *debugOutput;
    QAction *debugAction;
    void runDebugCheck();
    std::map<QString, ScriptPage *> documents;
    ScriptPage *current() const;
    void refresh();
    void showProblems();
    bool closeTab(int index);
    void closeEvent(QCloseEvent *event) override;

  public:
    explicit Studio(Project project);
    void open(const QString &file);
    bool save(ScriptPage *page);
    void verify();
};
} // namespace Dov
