#pragma once
#include <QtWidgets>
#include <DovEngine/Script.hpp>
namespace Dov {
class CodeBox final : public QPlainTextEdit {
    QWidget *margin = new QWidget(this);
    QCompleter *completion = new QCompleter(this);
    QStringListModel *words = new QStringListModel(completion);
    QStringList base;
    QString prefix() const {
        auto c = textCursor();
        auto line = c.block().text().left(c.positionInBlock());
        int i = line.size();
        while (i > 0 && (line[i - 1].isLetterOrNumber() || line[i - 1] == '_' || line[i - 1] == '.'))
            --i;
        return line.mid(i);
    }
    void suggest(bool forced) {
        auto key = prefix();
        if (!forced && key.size() < 2) {
            completion->popup()->hide();
            return;
        }
        auto names = base;
        static const QRegularExpression symbols(R"(\b(?:float|bool|Vector3|void|var)\s+(\w+))");
        auto it = symbols.globalMatch(toPlainText());
        while (it.hasNext())
            names << it.next().captured(1);
        names.removeDuplicates();
        names.sort(Qt::CaseInsensitive);
        words->setStringList(names);
        completion->setCompletionPrefix(key);
        auto first = completion->completionModel()->index(0, 0);
        if (!first.isValid() || (completion->completionCount() == 1 && first.data().toString() == key)) {
            completion->popup()->hide();
            return;
        }
        completion->popup()->setCurrentIndex(first);
        auto rect = cursorRect();
        rect.setWidth(300);
        completion->complete(rect);
    }
    void resizeEvent(QResizeEvent *event) override {
        QPlainTextEdit::resizeEvent(event);
        margin->setGeometry(contentsRect().left(), contentsRect().top(), 58, contentsRect().height());
    }
    bool eventFilter(QObject *obj, QEvent *event) override {
        if (obj != margin || event->type() != QEvent::Paint)
            return QPlainTextEdit::eventFilter(obj, event);
        QPainter p(margin);
        p.fillRect(margin->rect(), QColor("#18181c"));
        p.setFont(font());
        for (auto b = firstVisibleBlock(); b.isValid(); b = b.next()) {
            int y = qRound(blockBoundingGeometry(b).translated(contentOffset()).top());
            if (y > height())
                break;
            p.setPen(b == textCursor().block() ? QColor("#ff646c") : QColor("#9999a4"));
            p.drawText(0, y, 48, fontMetrics().height(), Qt::AlignRight,
                       QString::number(b.blockNumber() + 1));
        }
        return true;
    }
    void keyPressEvent(QKeyEvent *key) override {
        int k = key->key();
        if (completion->popup()->isVisible() &&
            (k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Escape || k == Qt::Key_Tab)) {
            key->ignore();
            return;
        }
        if (k == Qt::Key_Space && key->modifiers() == Qt::ControlModifier) {
            suggest(true);
            return;
        }
        if (k == Qt::Key_Slash && key->modifiers() == Qt::ControlModifier) {
            auto c = textCursor();
            int first = document()->findBlock(c.selectionStart()).blockNumber();
            int last =
                document()->findBlock(std::max(c.selectionStart(), c.selectionEnd() - 1)).blockNumber();
            c.beginEditBlock();
            for (int i = last; i >= first; --i) {
                auto b = document()->findBlockByNumber(i);
                int start = b.text().indexOf(QRegularExpression("\\S"));
                if (start < 0)
                    continue;
                c.setPosition(b.position() + start);
                if (b.text()[start] == '#') {
                    c.deleteChar();
                    if (document()->characterAt(c.position()) == ' ')
                        c.deleteChar();
                } else
                    c.insertText("# ");
            }
            c.endEditBlock();
            return;
        }
        if (k == Qt::Key_Tab && !key->modifiers()) {
            insertPlainText("    ");
            return;
        }
        if (k == Qt::Key_Enter || k == Qt::Key_Return) {
            auto c = textCursor();
            auto line = c.block().text().left(c.positionInBlock());
            int n = 0;
            while (n < line.size() && line[n].isSpace())
                n++;
            insertPlainText("\n" + line.left(n) + (line.trimmed().endsWith(':') ? "    " : ""));
            return;
        }
        QPlainTextEdit::keyPressEvent(key);
        if (!key->text().isEmpty() || k == Qt::Key_Backspace)
            suggest(false);
    }

  public:
    CodeBox() {
        setViewportMargins(58, 0, 0, 0);
        margin->installEventFilter(this);
        connect(this, &QPlainTextEdit::updateRequest, this, [this] { margin->update(); });
        connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this] { margin->update(); });
        for (auto &name : Script::completions())
            base << QString::fromStdString(name);
        words->setStringList(base);
        completion->setWidget(this);
        completion->setModel(words);
        completion->setCaseSensitivity(Qt::CaseInsensitive);
        connect(completion, qOverload<const QString &>(&QCompleter::activated), this, [this](QString value) {
            auto c = textCursor();
            c.setPosition(c.position() - prefix().size(), QTextCursor::KeepAnchor);
            c.insertText(value);
            setTextCursor(c);
        });
    }
};
} // namespace Dov
