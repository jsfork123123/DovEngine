#pragma once
#include "UI.hpp"

namespace Dov {
struct CatalogItem {
    QString name, category, description, glyph;
    std::function<void()> apply;
};
void chooseTool(QWidget *parent, QString title, QString historyKey, const std::vector<CatalogItem> &items);
} // namespace Dov
