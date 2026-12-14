#include "CodeBox.hpp"
#include "Editor.hpp"
#include <algorithm>

namespace Dov {
namespace {
class Colors final : public QSyntaxHighlighter {
    const QRegularExpression pattern{
        R"rx((#[^\n]*|//[^\n]*)|("[^"]*"|'[^']*')|\b(import|class|extends|override|void|public|private|if|else|while|return|pass|true|false|and|or|not|var)\b|\b(Behaviour|Vector3|bool|float|Input|Time|Debug|Math|transform|sky|renderer|light|camera|spin|gameObject|Scene|State|HUD|Physics|motion|collision)\b|\b([0-9]+(?:\.[0-9]+)?)\b|([A-Za-z_]\w*)(?=\())rx"};
    void highlightBlock(const QString &line) override {
        const QColor colors[]{"#9b9b9b", "#ffcf94", "#d6b7ff", "#8ce1b6", "#ff8c9d", "#8ecbff"};
        auto it = pattern.globalMatch(line);
        while (it.hasNext()) {
            auto m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), colors[m.lastCapturedIndex() - 1]);
        }
    }

  public:
    using QSyntaxHighlighter::QSyntaxHighlighter;
};
class CodeDialog final : public QDialog {
  public:
    CodeBox *box{};
    using QDialog::QDialog;
    void reject() override {
        if (!box->document()->isModified() ||
            QMessageBox::question(this, "Close script", "Discard unsaved script changes?",
                                  QMessageBox::Discard | QMessageBox::Cancel,
                                  QMessageBox::Cancel) == QMessageBox::Discard)
            QDialog::reject();
    }
};
} // namespace
void Editor::attachScript(const Id &id, const std::string &file) {
    if (playing || !scene.contains(id))
        return;
    auto &components = scene.scripts[id];
    if (std::none_of(components.begin(), components.end(), [&](const auto &sc) { return sc.file == file; })) {
        components.push_back(ScriptComponent{file});
        commit();
        log("Attached " + file + " to " + scene.at(id).name);
        statusBar()->showMessage("Script attached. Save the scene to keep this link.", 4500);
    } else
        inspect();
}
void Editor::openScript(Id id, std::string file) {
    if (playing)
        return;
    if (!file.empty()) {
        editSource(id, file);
        return;
    }
    if (!scene.contains(id)) {
        statusBar()->showMessage("Select a GameObject in Hierarchy, then click Script.", 5000);
        return;
    }
    auto folder = project.root() / "Assets/Scripts";
    fs::create_directories(folder);
    QDialog d(this);
    d.setWindowTitle("DovScript");
    d.setMinimumWidth(405);
    auto body = new QVBoxLayout(&d);
    body->setContentsMargins(20, 18, 20, 18);
    body->setSpacing(12);
    body->addWidget(label("Script for " + q(scene.at(id).name), "brand"));
    auto files = new QComboBox;
    files->addItem("New movement script");
    QStringList names;
    for (const auto &item : fs::directory_iterator(folder))
        if (!item.is_symlink() && item.is_regular_file() && item.path().extension() == ".dovscript")
            names << showPath(item.path().filename());
    names.sort();
    files->addItems(names);
    body->addWidget(files);
    auto name = new QLineEdit;
    name->setPlaceholderText("Class name");
    std::string suggest = "Move";
    for (int n = 2; fs::exists(folder / (suggest + ".dovscript")); n++)
        suggest = "Move" + std::to_string(n);
    name->setText(q(suggest));
    name->selectAll();
    body->addWidget(name);
    auto explanation = label("Use WASD to move and edit speed in the Inspector.", "muted");
    explanation->setWordWrap(true);
    body->addWidget(explanation);
    auto ok = button("Create and edit", [&] { d.accept(); }, "primary");
    body->addWidget(ok);
    connect(files, &QComboBox::currentIndexChanged, &d, [&](int i) {
        name->setVisible(!i);
        ok->setText(i ? "Attach script" : "Create and edit");
        explanation->setText(i ? "Each object gets its own field values."
                               : "Use WASD to move and edit speed in the Inspector.");
    });
    connect(name, &QLineEdit::returnPressed, &d, &QDialog::accept);
    name->setFocus();
    while (d.exec() == QDialog::Accepted) {
        if (files->currentIndex()) {
            file = files->currentText().toStdString();
            Script::compile(Script::source(folder, file));
            attachScript(id, file);
            return;
        }
        auto stem = name->text().trimmed();
        if (!QRegularExpression("^[a-zA-Z_][a-zA-Z0-9_]{0,62}$").match(stem).hasMatch()) {
            explanation->setText(
                "Start with a letter or underscore. Use up to 63 letters, digits and underscores.");
            continue;
        }
        file = stem.toStdString() + ".dovscript";
        if (fs::exists(Script::location(folder, file))) {
            explanation->setText("That script already exists. Select it above to attach it.");
            continue;
        }
        editSource(id, file, true);
        return;
    }
}
void Editor::editSource(Id id, std::string file, bool create) {
    auto folder = project.root() / "Assets/Scripts";
    auto dest = Script::location(folder, file);
    auto original =
        create ? Script::starter(showPath(dest.stem()).toStdString()) : Script::source(folder, file);
    CodeDialog d(this);
    d.setWindowTitle(q(file) + "   /   DovScript");
    d.resize(900, 690);
    auto layout = new QVBoxLayout(&d);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);
    auto head = new QHBoxLayout;
    head->addWidget(label("DovScript", "brand"));
    head->addSpacing(12);
    head->addWidget(label("Assets  /  Scripts  /  " + q(file), "muted"));
    head->addStretch();
    auto cursorPos = label("", "muted");
    head->addWidget(cursorPos);
    layout->addLayout(head);
    auto box = d.box = new CodeBox;
    box->setObjectName("code");
    box->setLineWrapMode(QPlainTextEdit::NoWrap);
    box->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    box->setTabStopDistance(4 * box->fontMetrics().horizontalAdvance(' '));
    auto search = new QLineEdit;
    search->setObjectName("codeSearch");
    search->setPlaceholderText("Find   Ctrl+F");
    auto replacement = new QLineEdit;
    replacement->setObjectName("codeReplace");
    replacement->setPlaceholderText("Replace with");
    auto find = [&] {
        if (search->text().isEmpty()) return;
        if (!box->find(search->text(), QTextDocument::FindCaseSensitively)) {
            auto match = box->document()->find(search->text(), 0, QTextDocument::FindCaseSensitively);
            if (!match.isNull()) box->setTextCursor(match);
        }
    };
    auto tools = new QHBoxLayout;
    tools->addWidget(search);
    tools->addWidget(button("Next", find));
    tools->addWidget(replacement);
    tools->addWidget(button("Replace all", [&] {
        if (search->text().isEmpty()) return;
        auto text = box->toPlainText();
        auto count = text.count(search->text());
        if (text.size() + count * (replacement->text().size() - search->text().size()) > 65536) {
            QMessageBox::warning(&d, "Replace", "The replacement would exceed the script size limit.");
            return;
        }
        auto c = box->textCursor();
        c.beginEditBlock();
        auto hit = box->document()->find(search->text(), 0, QTextDocument::FindCaseSensitively);
        while (!hit.isNull()) {
            hit.insertText(replacement->text());
            hit = box->document()->find(search->text(), hit.position(), QTextDocument::FindCaseSensitively);
        }
        c.endEditBlock();
    }, "replaceAll"));
    auto jump = [&] {
        bool ok = false;
        int line = QInputDialog::getInt(&d, "Go to line", "Line", box->textCursor().blockNumber()+1,
                                        1, box->blockCount(), 1, &ok);
        if (ok) {
            box->setTextCursor(QTextCursor(box->document()->findBlockByNumber(line-1)));
            box->centerCursor();
            box->setFocus();
        }
    };
    tools->addWidget(button("Go to line", jump));
    layout->addLayout(tools);
    connect(search, &QLineEdit::returnPressed, &d, find);
    new QShortcut(QKeySequence::Find, &d, [&]{search->setFocus(); search->selectAll();});
    new QShortcut(QKeySequence("F3"), &d, find);
    new QShortcut(QKeySequence("Ctrl+G"), &d, jump);
    layout->addWidget(box, 1);
    layout->addWidget(label("Ctrl+Space  Complete     Ctrl+/  Comment     Ctrl+G  Line     Ctrl+S  Save", "muted"));
    auto info = label("", "muted");
    info->setWordWrap(true);
    info->setObjectName("diagnostic");
    layout->addWidget(info);
    new Colors(box->document());
    connect(box, &QPlainTextEdit::cursorPositionChanged, &d, [&] {
        auto c = box->textCursor();
        cursorPos->setText(QString("Ln %1    Col %2").arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1));
    });
    connect(box, &QPlainTextEdit::textChanged, &d, [&] {
        info->setStyleSheet("color:#b0b0b0");
        info->setText("Tab inserts four spaces. Press Ctrl+S to check and save.");
        box->setExtraSelections({});
    });
    box->setPlainText(q(original));
    auto check = [&](bool jumpToError = true) {
        try {
            auto code = Script::compile(box->toPlainText().toStdString());
            info->setStyleSheet("color:#8ce1b6");
            info->setText(
                QString("Compiled successfully. Public fields    %1").arg(Script::fields(code).size()));
            box->setExtraSelections({});
            return true;
        } catch (const Script::Diagnostic &e) {
            info->setStyleSheet("color:#ff9aaa");
            info->setText(QString::fromUtf8(e.what()));
            auto block = box->document()->findBlockByNumber(std::max(e.line - 1, 0));
            if (block.isValid()) {
                QTextEdit::ExtraSelection error;
                error.cursor = QTextCursor(block);
                error.format.setBackground(QColor("#641e2d"));
                error.format.setProperty(QTextFormat::FullWidthSelection, true);
                box->setExtraSelections({error});
                if (jumpToError) {
                    box->setTextCursor(error.cursor);
                    box->centerCursor();
                }
            }
            if (jumpToError) box->setFocus();
            return false;
        }
    };
    QTimer lint;
    lint.setSingleShot(true);
    connect(box, &QPlainTextEdit::textChanged, &d, [&]{lint.start(350);});
    connect(&lint, &QTimer::timeout, &d, [&]{check(false);});
    auto saveSource = [&] {
        guard(&d, [&] {
            if (!check())
                return;
            auto next = box->toPlainText().toStdString();
            dest = Script::location(folder, file);
            if (create && fs::exists(dest))
                throw std::runtime_error("A file with this name already exists.");
            if (!create && Script::source(folder, file) != original)
                throw std::runtime_error("The script changed on disk. Copy your edits and reopen it.");
            if (create || original != next)
                write(dest, next);
            box->document()->setModified(false);
            d.accept();
        });
    };
    auto buttons = new QHBoxLayout;
    buttons->addWidget(button("Check", [&]{check();}, "checkScript"));
    buttons->addStretch();
    buttons->addWidget(button("Cancel", [&] { d.reject(); }));
    buttons->addWidget(button(create ? "Save and attach" : "Save script", saveSource, "primary"));
    layout->addLayout(buttons);
    auto shortcut = new QShortcut(QKeySequence::Save, &d);
    connect(shortcut, &QShortcut::activated, &d, saveSource);
    check();
    box->setFocus();
    if (d.exec() != QDialog::Accepted)
        return;
    log("Saved " + file);
    if (scene.contains(id))
        attachScript(id, file);
    else
        inspect();
    browse();
}
} // namespace Dov
