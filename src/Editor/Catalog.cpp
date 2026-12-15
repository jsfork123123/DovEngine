#include "Catalog.hpp"

namespace Dov {
void chooseTool(QWidget *parent, QString title, QString historyKey, const std::vector<CatalogItem> &items) {
    if (items.empty())
        return;
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.resize(510, 560);
    auto layout = new QVBoxLayout(&dialog);
    auto query = new QLineEdit;
    query->setPlaceholderText("Search by name, category or description");
    query->setClearButtonEnabled(true);
    layout->addWidget(query);
    auto tree = new QTreeWidget;
    tree->setHeaderHidden(true);
    layout->addWidget(tree, 1);
    auto description = label("", "muted");
    description->setWordWrap(true);
    layout->addWidget(description);
    auto confirm = new QPushButton(title);
    confirm->setObjectName("primary");
    layout->addWidget(confirm);
    QSettings settings;
    auto recent = settings.value(historyKey).toStringList();
    auto index = [&] {
        auto row = tree->currentItem();
        auto value = row ? row->data(0, Qt::UserRole) : QVariant{};
        return value.isValid() ? value.toInt() : -1;
    };
    auto rebuild = [&] {
        tree->clear();
        auto add = [&](QTreeWidgetItem *category, int i) {
            auto &item = items[i];
            auto row = new QTreeWidgetItem(category, {item.name});
            row->setData(0, Qt::UserRole, i);
            row->setIcon(0, objectIcon(item.glyph));
            row->setToolTip(0, item.description);
            return row;
        };
        QTreeWidgetItem *first = nullptr;
        if (query->text().isEmpty()) {
            QTreeWidgetItem *group = nullptr;
            for (auto &name : recent)
                for (int i = 0; i < int(items.size()); ++i)
                    if (items[i].name == name) {
                        if (!group)
                            group = new QTreeWidgetItem(tree, {"Recently used"});
                        auto row = add(group, i);
                        if (!first)
                            first = row;
                    }
        }
        QMap<QString, QTreeWidgetItem *> groups;
        for (int i = 0; i < int(items.size()); ++i) {
            auto &item = items[i];
            auto haystack = item.name + " " + item.category + " " + item.description;
            bool matched = true;
            for (auto term : query->text().split(' ', Qt::SkipEmptyParts))
                if (!haystack.contains(term, Qt::CaseInsensitive)) {
                    matched = false;
                    break;
                }
            if (!matched)
                continue;
            auto &group = groups[item.category];
            if (!group) {
                group = new QTreeWidgetItem(tree, {item.category});
                group->setFlags(group->flags() & ~Qt::ItemIsSelectable);
            }
            auto row = add(group, i);
            if (!first)
                first = row;
        }
        tree->expandAll();
        tree->setCurrentItem(first);
        confirm->setEnabled(first);
        if (!first)
            description->setText("No matching tools.");
    };
    QObject::connect(tree, &QTreeWidget::currentItemChanged, &dialog, [&] {
        int i = index();
        confirm->setEnabled(i >= 0);
        description->setText(i >= 0 ? items[i].description : QString{});
    });
    auto accept = [&] {
        if (index() >= 0)
            dialog.accept();
    };
    QObject::connect(query, &QLineEdit::textChanged, &dialog, rebuild);
    QObject::connect(query, &QLineEdit::returnPressed, &dialog, accept);
    QObject::connect(tree, &QTreeWidget::itemActivated, &dialog, accept);
    QObject::connect(confirm, &QPushButton::clicked, &dialog, accept);
    rebuild();
    query->setFocus();
    if (dialog.exec() != QDialog::Accepted || index() < 0)
        return;
    auto &item = items[index()];
    recent.removeAll(item.name);
    recent.prepend(item.name);
    settings.setValue(historyKey, recent.mid(0, 6));
    item.apply();
}
} // namespace Dov
