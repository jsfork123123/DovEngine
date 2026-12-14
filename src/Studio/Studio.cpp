#include "Studio.hpp"
#include "../Editor/CodeBox.hpp"
#include "../Editor/ScriptColors.hpp"
#include <QSaveFile>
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
    setWindowTitle(q(project.name) + " / DovStudio");
    resize(1150, 750);
    tabs = new QTabWidget;
    tabs->setTabsClosable(true);
    tabs->setMovable(true);
    tabs->setDocumentMode(true);
    setCentralWidget(tabs);
    auto panel = [this](const QString &title, Qt::DockWidgetArea area, QWidget *body) {
        auto dock = new QDockWidget(title, this);
        dock->setWidget(body);
        addDockWidget(area, dock);
    };
    explorer = new QListWidget;
    panel("Project Scripts", Qt::LeftDockWidgetArea, explorer);
    problems = new QListWidget;
    panel("Problems", Qt::BottomDockWidgetArea, problems);
    auto file = menuBar()->addMenu("&File");
    file->addAction("&Save", QKeySequence::Save, this, [this] {
        if (auto page = current())
            guard(this, [this, page] { save(page); });
    });
    file->addAction("Save All", QKeySequence("Ctrl+Shift+S"), this, [this] {
        guard(this, [this] {
            for (auto &[name, page] : documents)
                if (page->document()->isModified() && !save(page))
                    break;
        });
    });
    file->addAction("Close Tab", QKeySequence("Ctrl+W"), this, [this] { closeTab(tabs->currentIndex()); });
    file->addAction("Refresh Project Scripts", QKeySequence("F5"), this,
                    [this] { guard(this, [this] { refresh(); }); });
    auto edit = menuBar()->addMenu("&Edit");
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
    for (const auto &entry : fs::directory_iterator(scripts))
        if (!entry.is_symlink() && entry.is_regular_file() && entry.path().extension() == ".dovscript")
            explorer->addItem(showPath(entry.path().filename()));
    explorer->sortItems();
}
void Studio::open(const QString &file) {
    auto path = Script::location(scripts, file.toStdString());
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
    page->file = file;
    page->baseline = QByteArray::fromStdString(source);
    page->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    page->setLineWrapMode(QPlainTextEdit::NoWrap);
    page->setPlainText(QString::fromUtf8(page->baseline));
    page->document()->setModified(false);
    new Colors(page->document());
    documents.emplace(key, page);
    tabs->setCurrentIndex(tabs->addTab(page, file));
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
    auto path = Script::location(scripts, page->file.toStdString());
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
