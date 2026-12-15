#include <DovEngine/AssetIdentity.hpp>
#include "CanvasEditor.hpp"
#include "UI.hpp"
#include <DovEngine/GameUI.hpp>
#include <array>
#include <algorithm>
#include <cmath>
namespace Dov {
namespace {
const QStringList kinds{"Panel", "Text", "Image", "Button", "Progress bar"};
const QStringList anchors{"Top left", "Top",         "Top right", "Left",        "Center",
                          "Right",    "Bottom left", "Bottom",    "Bottom right"};

class CanvasPreview final : public QWidget {
    GameCanvas &canvas;
    fs::path folder;
    std::map<std::string, QPixmap> images;
    QPointF previous;
    bool dragging = false;
    QRectF screen() const {
        auto area = QRectF(rect()).adjusted(16, 16, -16, -16);
        auto available = area.size();
        QSizeF size(available.width(), available.width() / aspect);
        if (size.height() > available.height())
            size = {available.height() * aspect, available.height()};
        return {area.center() - QPointF(size.width() / 2, size.height() / 2), size};
    }
    QRectF box(const GameWidget &widget) const {
        auto viewport = screen();
        auto r = GameUI::bounds(canvas, widget, aspect);
        return {viewport.left() + r.min.x * viewport.width(), viewport.top() + r.min.y * viewport.height(),
                (r.max.x - r.min.x) * viewport.width(), (r.max.y - r.min.y) * viewport.height()};
    }

  public:
    float aspect = 16.f / 9;
    int selection = -1;
    std::function<void(int)> select;
    std::function<void()> changed;
    explicit CanvasPreview(GameCanvas &value, fs::path textures)
        : canvas(value), folder(std::move(textures)) {
        setMinimumSize(320, 270);
        setObjectName("canvasPreview");
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#10141e"));
        auto area = screen();
        p.setClipRect(area);
        p.fillRect(area, QColor("#232d40"));
        const float scale = float(area.height()) * GameUI::scale(canvas, aspect);
        for (size_t i = 0; i < canvas.widgets.size(); ++i) {
            const auto &w = canvas.widgets[i];
            if (!w.enabled)
                continue;
            auto cell = box(w);
            QColor color = QColor::fromRgbF(w.color.r, w.color.g, w.color.b, w.opacity);
            QColor ink = QColor::fromRgbF(w.ink.r, w.ink.g, w.ink.b);
            if (w.kind != WidgetKind::Text && w.kind != WidgetKind::Image)
                p.fillRect(cell, color);
            if (w.kind == WidgetKind::Progress)
                p.fillRect(QRectF(cell.left(), cell.top(), cell.width() * w.progress, cell.height()), ink);
            if (w.kind == WidgetKind::Image && !w.image.empty()) {
                auto [it, added] = images.try_emplace(w.image);
                if (added) {
                    try {
                        it->second.load(showPath(AssetIdentity::resolve(folder, w.image)));
                    } catch (const std::exception &) {
                        // Draw the widget with its fallback tint if the texture is missing.
                    }
                }
                if (!it->second.isNull()) {
                    auto size = QSizeF(it->second.size()).scaled(cell.size(), Qt::KeepAspectRatio);
                    p.setOpacity(w.opacity);
                    p.drawPixmap(QRectF(cell.center() - QPointF(size.width() / 2, size.height() / 2), size),
                                 it->second, QRectF(it->second.rect()));
                    p.setOpacity(1);
                }
            }
            if (w.kind == WidgetKind::Text || w.kind == WidgetKind::Button) {
                auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
                font.setPixelSize(std::max(5, int(w.textHeight * scale * .72f)));
                p.setFont(font);
                p.setPen(ink);
                p.drawText(
                    cell, Qt::AlignCenter,
                    p.fontMetrics().elidedText(q(w.text).toUpper(), Qt::ElideRight, int(cell.width())));
            }
            if (int(i) == selection) {
                p.setPen(QPen(QColor("#ff9aab"), 1.5, Qt::DashLine));
                p.drawRect(cell);
            }
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton || !screen().contains(e->position()))
            return;
        for (int i = int(canvas.widgets.size()) - 1; i >= 0; --i) {
            if (!canvas.widgets[i].enabled || !box(canvas.widgets[i]).contains(e->position()))
                continue;
            if (select)
                select(i);
            previous = e->position();
            dragging = true;
            return;
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!dragging || selection < 0 || !(e->buttons() & Qt::LeftButton))
            return;
        auto area = screen();
        auto scale = area.height() * GameUI::scale(canvas, aspect);
        auto delta = (e->position() - previous) / scale;
        auto &offset = canvas.widgets[selection].offset;
        offset = glm::clamp(offset + glm::vec2(delta.x(), delta.y()), glm::vec2(-16384), glm::vec2(16384));
        previous = e->position();
        if (changed)
            changed();
        update();
    }
    void mouseReleaseEvent(QMouseEvent *) override { dragging = false; }
};
} // namespace
bool editCanvas(QWidget *parent, GameCanvas &canvas, const fs::path &folder) {
    auto draft = canvas;
    QDialog dialog(parent);
    dialog.setWindowTitle("Game UI");
    dialog.resize(1010, 690);
    auto layout = new QVBoxLayout(&dialog);
    auto columns = new QHBoxLayout;
    layout->addLayout(columns, 1);
    auto left = new QVBoxLayout;
    auto right = new QFormLayout;
    columns->addLayout(left, 2);
    columns->addLayout(right, 1);
    auto presets = new QComboBox;
    presets->addItems({"16:9", "4:3", "21:9", "9:16"});
    auto preview = new CanvasPreview(draft, folder);
    left->addWidget(presets);
    left->addWidget(preview, 1);
    QObject::connect(presets, &QComboBox::activated, &dialog, [=](int index) {
        static const float cases[]{16.f / 9, 4.f / 3, 21.f / 9, 9.f / 16};
        preview->aspect = cases[index];
        preview->update();
    });
    auto list = new QListWidget;
    list->setMinimumHeight(100);
    right->addRow(list);
    auto tools = new QHBoxLayout;
    auto kind = new QComboBox;
    kind->addItems(kinds);
    tools->addWidget(kind, 1);
    right->addRow(tools);
    auto id = new QLineEdit, group = new QLineEdit, text = new QLineEdit,
         modal = new QLineEdit(q(draft.modalGroup));
    group->setMaxLength(64);
    id->setMaxLength(64);
    text->setMaxLength(160);
    modal->setMaxLength(64);
    modal->setToolTip(
        "Buttons in this group receive focus and capture the mouse while the group is visible.");
    auto anchor = new QComboBox;
    anchor->addItems(anchors);
    auto image = new QComboBox;
    image->addItem("No image", QString{});
    if (fs::is_directory(folder))
        for (auto &entry : fs::recursive_directory_iterator(folder))
            if (entry.is_regular_file() && !entry.is_symlink() && entry.path().extension() != ".meta") {
                auto name = showPath(entry.path().lexically_relative(folder));
                image->addItem(name, name);
            }
    right->addRow("ID", id);
    right->addRow("Group", group);
    right->addRow("Text", text);
    right->addRow("Image", image);
    right->addRow("Anchor", anchor);
    right->addRow("Modal group", modal);
    auto *color = new QPushButton("Fill color"), *ink = new QPushButton("Text / fill color");
    auto colorRow = new QHBoxLayout;
    colorRow->addWidget(color);
    colorRow->addWidget(ink);
    right->addRow(colorRow);
    auto enabled = new QCheckBox("Visible");
    right->addRow(enabled);
    std::array<QDoubleSpinBox *, 9> numbers{};
    const QStringList names{"Offset X", "Offset Y", "Width",        "Height",       "Text height",
                            "Opacity",  "Progress", "Canvas width", "Canvas height"};
    auto dimensions = new QGridLayout;
    for (int i = 0; i < int(numbers.size()); ++i) {
        auto spin = numbers[i] = new QDoubleSpinBox;
        spin->setDecimals(i == 5 || i == 6 ? 2 : 1);
        spin->setRange(i < 2              ? -16384
                       : i > 6            ? 64
                       : i == 5 || i == 6 ? 0
                       : i == 4           ? 4
                                          : 1,
                       i < 2              ? 16384
                       : i == 5 || i == 6 ? 1
                       : i == 4           ? 256
                                          : 8192);
        spin->setSingleStep(i == 5 || i == 6 ? .05 : 1);
        spin->setKeyboardTracking(false);
        auto label = new QLabel(names[i]);
        label->setBuddy(spin);
        dimensions->addWidget(label, i / 3, (i % 3) * 2);
        dimensions->addWidget(spin, i / 3, (i % 3) * 2 + 1);
    }
    right->addRow(dimensions);
    auto portrait = new QCheckBox("Use separate portrait reference");
    portrait->setChecked(draft.portraitReference.x > 0);
    auto portraitSize = new QHBoxLayout;
    auto portraitWidth = new QSpinBox, portraitHeight = new QSpinBox;
    portraitWidth->setAccessibleName("Portrait width");
    portraitHeight->setAccessibleName("Portrait height");
    for (auto *spin : {portraitWidth, portraitHeight}) {
        spin->setRange(64, 8192);
        spin->setEnabled(portrait->isChecked());
        portraitSize->addWidget(spin);
    }
    portraitWidth->setValue(portrait->isChecked() ? int(draft.portraitReference.x) : 720);
    portraitHeight->setValue(portrait->isChecked() ? int(draft.portraitReference.y) : 1280);
    right->addRow(portrait);
    right->addRow(portraitSize);
    auto updatePortrait = [&] {
        bool enabled = portrait->isChecked();
        portraitWidth->setEnabled(enabled);
        portraitHeight->setEnabled(enabled);
        draft.portraitReference =
            enabled ? glm::vec2(portraitWidth->value(), portraitHeight->value()) : glm::vec2(0);
        preview->update();
    };
    QObject::connect(portrait, &QCheckBox::toggled, &dialog, updatePortrait);
    QObject::connect(portraitWidth, &QSpinBox::valueChanged, &dialog, updatePortrait);
    QObject::connect(portraitHeight, &QSpinBox::valueChanged, &dialog, updatePortrait);

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    auto current = [&]() -> GameWidget * {
        auto i = list->currentRow();
        return i >= 0 && size_t(i) < draft.widgets.size() ? &draft.widgets[i] : nullptr;
    };
    bool refreshing = false;
    auto details = [&] {
        refreshing = true;
        preview->selection = list->currentRow();
        auto w = current();
        for (auto field : std::array<QWidget *, 8>{id, group, text, image, anchor, color, ink, enabled})
            field->setEnabled(w);
        for (int i = 0; i < 7; ++i)
            numbers[i]->setEnabled(w);
        if (w) {
            id->setText(q(w->id));
            group->setText(q(w->group));
            text->setText(q(w->text));
            int item = 0;
            if (!w->image.empty()) {
                try {
                    const auto path = AssetIdentity::resolve(folder, w->image);
                    item = image->findData(showPath(path.lexically_relative(folder)));
                } catch (const std::exception &) {
                    item = -1;
                }
            }
            if (item < 0) {
                image->addItem("Missing / " + q(w->image), q(w->image));
                item = image->count() - 1;
            }
            image->setCurrentIndex(item);
            anchor->setCurrentIndex(int(std::round(w->anchor.y * 2)) * 3 + int(std::round(w->anchor.x * 2)));
            enabled->setChecked(w->enabled);
            const float values[]{w->offset.x,   w->offset.y, w->size.x,  w->size.y,
                                 w->textHeight, w->opacity,  w->progress};
            for (int i = 0; i < 7; ++i)
                numbers[i]->setValue(values[i]);
        } else {
            id->clear();
            group->clear();
            text->clear();
        }
        preview->update();
        refreshing = false;
    };
    auto reload = [&](int row) {
        QSignalBlocker block(list);
        list->clear();
        for (auto &w : draft.widgets)
            list->addItem(kinds[int(w.kind)] + "  /  " + q(w.id));
        list->setCurrentRow(row);
        details();
    };
    tools->addWidget(button("Add", [&] {
        if (draft.widgets.size() >= 256)
            return;
        GameWidget w;
        w.kind = WidgetKind(kind->currentIndex());
        w.text = kinds[int(w.kind)].toStdString();
        int n = 1;
        do {
            w.id = "widget" + std::to_string(n++);
        } while (std::ranges::any_of(draft.widgets, [&](auto &entry) { return entry.id == w.id; }));
        draft.widgets.push_back(std::move(w));
        reload(int(draft.widgets.size()) - 1);
    }));
    tools->addWidget(button("Remove", [&] {
        int row = list->currentRow();
        if (row < 0)
            return;
        draft.widgets.erase(draft.widgets.begin() + row);
        reload(std::min(row, int(draft.widgets.size()) - 1));
    }));
    for (int delta : {-1, 1})
        tools->addWidget(button(delta < 0 ? "Up" : "Down", [&, delta] {
            int row = list->currentRow(), next = row + delta;
            if (row < 0 || next < 0 || next >= int(draft.widgets.size()))
                return;
            std::swap(draft.widgets[row], draft.widgets[next]);
            reload(next);
        }));
    QObject::connect(list, &QListWidget::currentRowChanged, &dialog, [&] { details(); });
    preview->select = [&](int row) { list->setCurrentRow(row); };
    preview->changed = details;
    QObject::connect(id, &QLineEdit::editingFinished, &dialog, [&] {
        if (auto w = current()) {
            auto value = id->text().trimmed().toStdString();
            if (value.empty() || value.size() > 64 || std::ranges::any_of(draft.widgets, [&](auto &entry) {
                    return &entry != w && entry.id == value;
                })) {
                id->setText(q(w->id));
                QMessageBox::warning(&dialog, "Game UI", "Enter a unique widget ID of up to 64 bytes.");
                return;
            }
            w->id = value;
            list->currentItem()->setText(kinds[int(w->kind)] + "  /  " + q(w->id));
        }
    });
    QObject::connect(group, &QLineEdit::textEdited, &dialog, [&](const QString &value) {
        if (auto w = current())
            w->group = value.toStdString();
    });
    QObject::connect(text, &QLineEdit::textEdited, &dialog, [&](const QString &value) {
        if (auto w = current())
            w->text = value.toStdString();
        preview->update();
    });
    QObject::connect(modal, &QLineEdit::textEdited, &dialog,
                     [&](const QString &value) { draft.modalGroup = value.toStdString(); });
    QObject::connect(image, &QComboBox::activated, &dialog, [&](int) {
        guard(&dialog, [&] {
            if (auto w = current()) {
                const auto ref = image->currentData().toString().toStdString();
                w->image = ref.empty() ? "" : AssetIdentity::reference(folder, AssetIdentity::resolve(folder, ref));
            }
            preview->update();
        });
    });
    QObject::connect(anchor, &QComboBox::activated, &dialog, [&](int i) {
        if (auto w = current())
            w->anchor = {i % 3 * .5f, i / 3 * .5f};
        preview->update();
    });
    QObject::connect(enabled, &QCheckBox::toggled, &dialog, [&](bool on) {
        if (!refreshing)
            if (auto w = current())
                w->enabled = on;
        preview->update();
    });
    for (int i = 0; i < int(numbers.size()); ++i)
        QObject::connect(numbers[i], &QDoubleSpinBox::valueChanged, &dialog, [&, i](double value) {
            if (refreshing)
                return;
            if (i >= 7)
                draft.reference[i - 7] = float(value);
            else if (auto w = current()) {
                float *fields[]{&w->offset.x,   &w->offset.y, &w->size.x,  &w->size.y,
                                &w->textHeight, &w->opacity,  &w->progress};
                *fields[i] = float(value);
            }
            preview->update();
        });
    for (auto target : {color, ink})
        QObject::connect(target, &QPushButton::clicked, &dialog, [&, target] {
            if (auto w = current()) {
                auto &value = target == color ? w->color : w->ink;
                auto chosen = QColorDialog::getColor(QColor::fromRgbF(value.r, value.g, value.b), &dialog);
                if (chosen.isValid())
                    value = {chosen.redF(), chosen.greenF(), chosen.blueF()};
                preview->update();
            }
        });
    numbers[7]->setValue(draft.reference.x);
    numbers[8]->setValue(draft.reference.y);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        for (auto &w : draft.widgets)
            if (w.group.size() > 64 || w.text.size() > 160 || w.image.size() > 240) {
                QMessageBox::warning(&dialog, "Game UI", "A group, caption or image path is too long.");
                return;
            }
        if (draft.modalGroup.size() > 64) {
            QMessageBox::warning(&dialog, "Game UI", "The modal group must fit in 64 bytes.");
            return;
        }
        dialog.accept();
    });
    reload(draft.widgets.empty() ? -1 : 0);
    if (dialog.exec() != QDialog::Accepted)
        return false;
    canvas = std::move(draft);
    return true;
}
} // namespace Dov
