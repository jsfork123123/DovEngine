#pragma once
#include <QtWidgets>
namespace Dov {
class Colors final : public QSyntaxHighlighter {
    const QRegularExpression pattern{
        R"rx((#[^\n]*|//[^\n]*)|("[^"]*"|'[^']*')|\b(import|class|extends|override|void|public|private|if|else|while|return|pass|true|false|and|or|not|var)\b|\b(Behaviour|Vector3|bool|float|Input|Time|Debug|Math|transform|sky|renderer|light|camera|spin|gameObject|Scene|State|HUD|UI|Physics|motion|collision)\b|\b([0-9]+(?:\.[0-9]+)?)\b|([A-Za-z_]\w*)(?=\())rx"};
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
} // namespace Dov
