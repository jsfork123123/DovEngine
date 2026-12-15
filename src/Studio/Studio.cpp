#include <DovEngine/AssetIdentity.hpp>
#include "Studio.hpp"
#include "../Editor/CodeBox.hpp"
#include "../Editor/ScriptColors.hpp"
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <algorithm>
namespace Dov {
class ScriptPage final : public CodeBox {
  public:
    QString file, diagnostic;
    QByteArray baseline;
    int errorLine = 0;
    QTimer lint;
    void check() {
        diagnostic.clear();
        errorLine = 0;
        QList<QTextEdit::ExtraSelection> marks;
        try {
            Script::compile(toPlainText().toStdString());
        } catch (const Script::Diagnostic &error) {
            diagnostic = QString::fromUtf8(error.what());
            errorLine = error.line;
            QTextEdit::ExtraSelection mark;
            mark.cursor = QTextCursor(document()->findBlockByNumber(errorLine - 1));
            mark.format.setBackground(QColor("#602330"));
            mark.format.setProperty(QTextFormat::FullWidthSelection, true);
            marks.append(mark);
        }
        setExtraSelections(marks);
    }
};
static QByteArray diskText(const fs::path &path) {
    return QByteArray::fromStdString(read(path));
}
Studio::Studio(Project source) : project(std::move(source)), scripts(project.root() / "Assets/Scripts") {
    setWindowTitle(q(project.name) + " / DovStudio " DOV_ENGINE_VERSION);
    tabs = new QTabWidget;
    tabs->setTabsClosable(true);
    tabs->setMovable(true);
    tabs->setDocumentMode(true);
    tabs->tabBar()->setDrawBase(false);
    const auto screen = QGuiApplication::primaryScreen()->availableGeometry().size();
    resize(QSize(1150, 750).boundedTo(screen - QSize(36, 64)));
    auto center = new QWidget;
    auto layout = new QVBoxLayout(center);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto bar = new QWidget;
    bar->setObjectName("workspaceBar");
    auto commands = new QHBoxLayout(bar);
    commands->setContentsMargins(11, 7, 10, 7);
    commands->setSpacing(8);
    auto mark = label("");
    mark->setPixmap(logo().pixmap(27, 27));
    commands->addWidget(mark);
    commands->addWidget(label("DovStudio", "brand"));
    locationLabel = label("Assets / Scripts", "muted");
    locationLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    commands->addWidget(locationLabel, 1);
    layout->addWidget(bar);
    workspace = new QStackedWidget;
    auto empty = label("Open a file from Project Scripts.", "muted");
    empty->setAlignment(Qt::AlignCenter);
    workspace->addWidget(empty);
    workspace->addWidget(tabs);
    layout->addWidget(workspace, 1);
    setCentralWidget(center);
    auto panel = [this](const QString &title, Qt::DockWidgetArea area, QWidget *body) {
        auto dock = new QDockWidget(title, this);
        dock->setWidget(body);
        addDockWidget(area, dock);
    };
    auto projectPanel = new QWidget;
    projectPanel->setObjectName("panelBody");
    auto projectLayout = new QVBoxLayout(projectPanel);
    projectLayout->setContentsMargins(8, 8, 8, 7);
    auto filter = new QLineEdit;
    filter->setPlaceholderText("Filter scripts");
    filter->setAccessibleName("Filter project scripts");
    filter->setClearButtonEnabled(true);
    projectLayout->addWidget(filter);
    explorer = new QListWidget;
    explorer->setAccessibleName("Project scripts");
    explorer->setIconSize(QSize(16, 16));
    projectLayout->addWidget(explorer, 1);
    panel("Project Scripts", Qt::LeftDockWidgetArea, projectPanel);
    auto applyFilter = [this, filter] {
        for (int i = 0; i < explorer->count(); ++i)
            explorer->item(i)->setHidden(
                !explorer->item(i)->text().contains(filter->text(), Qt::CaseInsensitive));
    };
    connect(filter, &QLineEdit::textChanged, this, applyFilter);
    problems = new QListWidget;
    panel("Problems", Qt::BottomDockWidgetArea, problems);
    auto problemsDock = qobject_cast<QDockWidget *>(problems->parentWidget());
    debugOutput = new QListWidget;
    panel("Debug Check", Qt::BottomDockWidgetArea, debugOutput);
    auto debugDock = qobject_cast<QDockWidget *>(debugOutput->parentWidget());
    tabifyDockWidget(problemsDock, debugDock);
    problemsDock->raise();
    resizeDocks({problemsDock}, {150}, Qt::Vertical);
    auto file = menuBar()->addMenu("&File");
    auto edit = menuBar()->addMenu("&Edit");
    auto debug = menuBar()->addMenu("&Debug");
    debugAction = debug->addAction("Run Debug Check", QKeySequence("F6"), this,
                                   [this] { guard(this, [this] { runDebugCheck(); }); });
    auto runCheck = button("Debug Check", [this] { debugAction->trigger(); }, "primary");
    runCheck->setIcon(controlIcon(Control::Play));
    runCheck->setToolTip("Run Debug Check (F6)");
    connect(debugAction, &QAction::changed, runCheck,
            [this, runCheck] { runCheck->setEnabled(debugAction->isEnabled()); });
    commands->addWidget(runCheck);
    connect(debugOutput, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        const auto file = item->data(Qt::UserRole).toString();
        if (file.isEmpty())
            return;
        guard(this, [this, file, item] {
            open(file);
            const int line = item->data(Qt::UserRole + 1).toInt();
            if (line > 0) {
                auto page = current();
                auto block = page->document()->findBlockByNumber(line - 1);
                if (block.isValid()) {
                    page->setTextCursor(QTextCursor(block));
                    page->centerCursor();
                }
            }
        });
    });
    auto saveAction = file->addAction("&Save", QKeySequence::Save, this, [this] {
        if (auto page = current())
            guard(this, [this, page] { save(page); });
    });
    auto saveButton = button("Save", [saveAction] { saveAction->trigger(); });
    saveButton->setIcon(controlIcon(Control::Save));
    saveButton->setToolTip("Save the current script (Ctrl+S)");
    commands->insertWidget(commands->count() - 1, saveButton);
    saveButton->setEnabled(false);
    connect(tabs, &QTabWidget::currentChanged, saveButton,
            [saveButton](int index) { saveButton->setEnabled(index >= 0); });
    file->addAction("Save All", QKeySequence("Ctrl+Shift+S"), this, [this] {
        guard(this, [this] {
            for (auto &[name, page] : documents)
                if (page->document()->isModified() && !save(page))
                    break;
        });
    });
    file->addAction("Close Tab", QKeySequence("Ctrl+W"), this, [this] { closeTab(tabs->currentIndex()); });
    file->addAction("Refresh Project Scripts", QKeySequence("F5"), this, [this, applyFilter] {
        guard(this, [this, applyFilter] {
            refresh();
            applyFilter();
        });
    });
    edit->addAction("Find", QKeySequence::Find, this, [this] {
        auto page = current();
        if (!page)
            return;
        bool accepted = false;
        auto term = QInputDialog::getText(this, "Find in script", "Text", QLineEdit::Normal,
                                          page->textCursor().selectedText(), &accepted);
        if (!accepted || term.isEmpty() || page->find(term))
            return;
        auto first = page->document()->find(term);
        if (!first.isNull())
            page->setTextCursor(first);
    });
    edit->addAction("Go to Line", QKeySequence("Ctrl+G"), this, [this] {
        auto page = current();
        if (!page)
            return;
        bool accepted = false;
        int line = QInputDialog::getInt(this, "Go to Line", "Line", page->textCursor().blockNumber() + 1, 1,
                                        page->blockCount(), 1, &accepted);
        if (!accepted)
            return;
        page->setTextCursor(QTextCursor(page->document()->findBlockByNumber(line - 1)));
        page->centerCursor();
        page->setFocus();
    });
    edit->addAction("Replace", QKeySequence("Ctrl+H"), this, [this] {
        auto page = current();
        if (!page)
            return;
        bool accepted = false;
        auto term = QInputDialog::getText(this, "Replace in Script", "Find", QLineEdit::Normal,
                                          page->textCursor().selectedText(), &accepted);
        if (!accepted || term.isEmpty())
            return;
        auto replacement = QInputDialog::getText(this, "Replace in Script", "Replace all with",
                                                 QLineEdit::Normal, {}, &accepted);
        if (!accepted)
            return;
        auto source = page->toPlainText();
        const auto count = source.count(term);
        if (!count)
            return;
        if (source.size() + count * (replacement.size() - term.size()) > 65536) {
            QMessageBox::warning(this, "Replace", "The replacement would exceed the script size limit.");
            return;
        }
        auto cursor = page->textCursor();
        cursor.beginEditBlock();
        for (auto match = page->document()->find(term, 0); !match.isNull();
             match = page->document()->find(term, match.position())) {
            match.insertText(replacement);
        }
        cursor.endEditBlock();
    });
    auto nextTab = new QShortcut(QKeySequence("Ctrl+Tab"), this);
    connect(nextTab, &QShortcut::activated, this, [this] {
        if (tabs->count())
            tabs->setCurrentIndex((tabs->currentIndex() + 1) % tabs->count());
    });
    connect(explorer, &QListWidget::itemActivated, this,
            [this](auto item) { guard(this, [this, item] { open(item->text()); }); });
    connect(problems, &QListWidget::itemActivated, this, [this](auto item) {
        if (auto page = current()) {
            page->setTextCursor(
                QTextCursor(page->document()->findBlockByNumber(item->data(Qt::UserRole).toInt() - 1)));
            page->centerCursor();
            page->setFocus();
        }
    });
    connect(tabs, &QTabWidget::currentChanged, this, [this] { showProblems(); });
    connect(tabs, &QTabWidget::tabCloseRequested, this, [this](int index) { closeTab(index); });
    refresh();
    showProblems();
}
ScriptPage *Studio::current() const {
    return static_cast<ScriptPage *>(tabs->currentWidget());
}
void Studio::refresh() {
    explorer->clear();
    if (!fs::is_directory(scripts))
        return;
    for (const auto &entry : fs::recursive_directory_iterator(scripts))
        if (!entry.is_symlink() && entry.is_regular_file() && entry.path().extension() == ".dovscript")
            explorer->addItem(
                new QListWidgetItem(controlIcon(Control::Code), showPath(entry.path().lexically_relative(scripts))));
    explorer->sortItems();
}
void Studio::open(const QString &file) {
    auto path = AssetIdentity::resolve(scripts, file.toStdString());
    auto key = showPath(fs::canonical(path));
#ifdef _WIN32
    key = key.toCaseFolded();
#endif
    if (auto found = documents.find(key); found != documents.end()) {
        tabs->setCurrentWidget(found->second);
        found->second->setFocus();
        return;
    }
    auto source = Script::source(scripts, file.toStdString());
    auto page = new ScriptPage;
    page->file = showPath(path.lexically_relative(scripts));
    page->baseline = QByteArray::fromStdString(source);
    page->setObjectName("code");
    auto mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSizeF(10.5);
    page->setFont(mono);
    page->setLineWrapMode(QPlainTextEdit::NoWrap);
    page->setPlainText(QString::fromUtf8(page->baseline));
    page->document()->setModified(false);
    new Colors(page->document());
    documents.emplace(key, page);
    tabs->setCurrentIndex(tabs->addTab(page, page->file));
    tabs->setTabToolTip(tabs->indexOf(page), showPath(path));
    connect(page->document(), &QTextDocument::modificationChanged, this, [this, page](bool dirty) {
        tabs->setTabText(tabs->indexOf(page), page->file + (dirty ? " *" : ""));
    });
    page->lint.setSingleShot(true);
    connect(page, &QPlainTextEdit::textChanged, page, [page] { page->lint.start(350); });
    connect(&page->lint, &QTimer::timeout, this, [this, page] {
        page->check();
        if (page == current())
            showProblems();
    });
    connect(page, &QPlainTextEdit::cursorPositionChanged, this, [this, page] {
        if (page == current()) {
            auto cursor = page->textCursor();
            statusBar()->showMessage(
                QString("Ln %1   Col %2").arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1));
        }
    });
    page->check();
    showProblems();
    page->setFocus();
}
void Studio::showProblems() {
    problems->clear();
    auto page = current();
    workspace->setCurrentIndex(page ? 1 : 0);
    locationLabel->setText(page ? "Assets / Scripts / " + page->file : "Assets / Scripts");
    locationLabel->setToolTip(locationLabel->text());
    if (!page) {
        statusBar()->showMessage("Open a script from Project Scripts.");
        return;
    }
    auto cursor = page->textCursor();
    statusBar()->showMessage(
        QString("Ln %1   Col %2").arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1));
    if (page->errorLine) {
        auto item = new QListWidgetItem(page->file + " / " + page->diagnostic, problems);
        item->setData(Qt::UserRole, page->errorLine);
    }
}
bool Studio::save(ScriptPage *page) {
    if (!page->document()->isModified())
        return true;
    AssetIdentity::invalidate();
    auto path = AssetIdentity::resolve(scripts, page->file.toStdString());
    if (diskText(path) != page->baseline) {
        QMessageBox::warning(this, "Script changed on disk",
                             page->file +
                                 " has external changes. Copy your edits before reopening the file.");
        return false;
    }
    auto bytes = page->toPlainText().toUtf8();
    if (bytes.size() > 65536)
        throw std::runtime_error("Script exceeds 64 KiB");
    QSaveFile file(showPath(path));
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        throw std::runtime_error("Could not save " + page->file.toStdString());
    page->baseline = bytes;
    page->document()->setModified(false);
    statusBar()->showMessage("Saved " + page->file, 2500);
    return true;
}
bool Studio::closeTab(int index) {
    auto page = static_cast<ScriptPage *>(tabs->widget(index));
    if (!page)
        return true;
    if (page->document()->isModified()) {
        const auto choice = QMessageBox::question(
            this, "Save script", "Save changes to " + page->file + "?",
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel)
            return false;
        if (choice == QMessageBox::Save) {
            bool saved = false;
            guard(this, [this, page, &saved] { saved = save(page); });
            if (!saved)
                return false;
        }
    }
    std::erase_if(documents, [page](const auto &entry) { return entry.second == page; });
    tabs->removeTab(index);
    delete page;
    return true;
}
void Studio::closeEvent(QCloseEvent *event) {
    for (int i = tabs->count() - 1; i >= 0; --i) {
        if (!closeTab(i)) {
            event->ignore();
            return;
        }
    }
    event->accept();
}
void Studio::runDebugCheck() {
    auto snapshot = std::make_shared<QTemporaryDir>();
    if (!snapshot->isValid())
        throw std::runtime_error("Cannot create Debug Check workspace");
    QJsonObject documentsSnapshot;
    for (const auto &[key, page] : documents)
        if (page == current() || page->document()->isModified())
            documentsSnapshot.insert(page->file, page->toPlainText());
    auto input = snapshot->filePath("input.json");
    auto output = snapshot->filePath("report.json");
    write(pathOf(input), QJsonDocument(documentsSnapshot).toJson(QJsonDocument::Compact).toStdString());

    auto worker = new QProcess(this);
    auto timeout = new QTimer(worker);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, worker, [worker] {
        worker->setProperty("timedOut", true);
        worker->kill();
    });
    auto finish = [this, worker, snapshot, output](int status, QProcess::ExitStatus exit) {
        debugAction->setEnabled(true);
        worker->deleteLater();
        debugOutput->clear();
        if (worker->property("timedOut").toBool()) {
            debugOutput->addItem("Debug Check timed out after 15 seconds.");
            return;
        }
        if (!QFileInfo::exists(output)) {
            debugOutput->addItem("Debug Check could not produce a report. " + worker->errorString());
            return;
        }
        guard(this, [this, output, status, exit] {
            auto report = QJsonDocument::fromJson(QByteArray::fromStdString(read(pathOf(output)))).object();
            if (status || exit != QProcess::NormalExit || report.isEmpty()) {
                debugOutput->addItem("Debug Check failed / " +
                                     report.value("fatal").toString("Invalid report"));
                return;
            }
            auto issues = report.value("issues").toArray();
            auto frames = report.value("frames").toInt();
            auto callbacks = report.value("callbacks").toInt();
            if (!frames)
                debugOutput->addItem("Compilation failed. Simulation was skipped.");
            else if (!callbacks)
                debugOutput->addItem("No script callbacks ran in the saved scene.");
            else
                debugOutput->addItem(QString("%1 frames / %2 callbacks / slowest simulation step %3 ms")
                                         .arg(frames)
                                         .arg(callbacks)
                                         .arg(report.value("peakMs").toDouble(), 0, 'f', 2));
            if (issues.isEmpty() && callbacks)
                debugOutput->addItem("No errors during the idle simulation.");
            for (const auto &value : issues) {
                auto issue = value.toObject();
                auto file = issue.value("file").toString();
                auto object = issue.value("object").toString();
                auto text = file + " / " + issue.value("event").toString();
                if (!object.isEmpty())
                    text += " / " + object;
                auto row = new QListWidgetItem(text + " / " + issue.value("message").toString(), debugOutput);
                row->setData(Qt::UserRole, file);
                row->setData(Qt::UserRole + 1, issue.value("line").toInt());
            }
        });
    };
    connect(worker, &QProcess::finished, this, finish);
    connect(worker, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(-1, QProcess::CrashExit);
    });
    debugAction->setEnabled(false);
    debugOutput->clear();
    debugOutput->addItem("Checking the saved scene with the current script buffers…");
    debugOutput->parentWidget()->show();
    debugOutput->parentWidget()->raise();
    timeout->start(15000);
    worker->start(QCoreApplication::applicationFilePath(),
                  {"--debug-check", showPath(project.file), input, output});
}

void Studio::verify() {
    auto assertThat = [](bool ok) {
        if (!ok)
            throw std::runtime_error("DovStudio tab regression");
    };
    open("A.dovscript");
    auto first = current();
    first->appendPlainText("# saved by regression test");
    open("B.dovscript");
    auto second = current();
    assertThat(second != first && second->errorLine > 0 && problems->count() == 1);
    open("A.dovscript");
    assertThat(tabs->count() == 2 && current() == first && first->document()->isModified());
    assertThat(problems->count() == 0 && save(first));
    assertThat(diskText(scripts / "A.dovscript").contains("# saved by regression test"));
    assertThat(closeTab(tabs->indexOf(first)) && tabs->count() == 1 && current() == second);
}
} // namespace Dov
