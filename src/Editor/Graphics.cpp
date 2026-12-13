#include "Editor.hpp"
namespace Dov {
void Editor::graphicsSettings() {
    QDialog d(this);
    d.setWindowTitle("Graphics Settings");
    d.resize(530, 600);
    auto layout = new QVBoxLayout(&d);
    auto preset = new QComboBox;
    preset->setObjectName("GraphicsPreset");
    preset->addItems({"Low", "Medium", "High", "Ultra", "Custom"});
    auto current = view->graphics;
    preset->setCurrentIndex(current.preset);
    layout->addWidget(label("GRAPHICS   /   " + q(project.name), "brand"));
    layout->addWidget(preset);
    auto scroll = new QScrollArea;
    auto body = new QWidget;
    auto form = new QFormLayout(body);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    scroll->setWidget(body);
    scroll->setWidgetResizable(true);
    layout->addWidget(scroll);
    std::vector<std::function<void()>> refresh;
    bool updating = false;
    auto changed = [&] {
        if (!updating) {
            preset->setCurrentIndex(4);
            current.preset = 4;
        }
    };
    auto toggle = [&](QString text, bool &v) {
        auto box = new QCheckBox(text);
        refresh.push_back([box, &v] { box->setChecked(v); });
        connect(box, &QCheckBox::toggled, &d, [&](bool b) {
            if (!updating) {
                v = b;
                changed();
            }
        });
        form->addRow(box);
    };
    auto number = [&](QString text, auto &v, double low, double high, double step = 1) {
        auto spin = new QDoubleSpinBox;
        spin->setDecimals(step >= 1 ? 0 : 2);
        spin->setRange(low, high);
        spin->setSingleStep(step);
        spin->setKeyboardTracking(false);
        refresh.push_back([spin, &v] { spin->setValue(v); });
        connect(spin, &QDoubleSpinBox::valueChanged, &d, [&](double x) {
            if (!updating) {
                v = x;
                changed();
            }
        });
        form->addRow(text, spin);
    };
    auto options = [&](QString title, int &v, std::vector<int> values, QStringList texts = {}) {
        auto list = new QComboBox;
        for (int i = 0; i < int(values.size()); i++)
            list->addItem(texts.isEmpty() ? QString::number(values[i]) : texts[i], values[i]);
        refresh.push_back([list, &v] { list->setCurrentIndex(list->findData(v)); });
        connect(list, &QComboBox::activated, &d, [&, list](int i) {
            v = list->itemData(i).toInt();
            changed();
        });
        form->addRow(title, list);
    };
    form->addRow(label("DISPLAY", "muted"));
    number("Game window width", current.width, 320, 8192);
    number("Game window height", current.height, 200, 8192);
    number("Render scale", current.scale, .25, 2, .05);
    toggle("VSync", current.vsync);
    number("FPS limit  ·  0 unlimited", current.fps, 0, 360);
    toggle("Enable post processing", current.post);
    form->addRow(label("PROJECT QUALITY", "muted"));
    auto overrideBox = new QCheckBox("Override scene quality settings");
    refresh.push_back([&] { overrideBox->setChecked(current.overrideScene); });
    form->addRow(overrideBox);
    auto start = form->rowCount();
    options("Anti-aliasing", current.aa, {0, 1, 2, 4, 8},
            {"Disabled", "FXAA", "MSAA 2×", "MSAA 4×", "MSAA 8×"});
    options("Shadow resolution", current.shadowSize, {512, 1024, 2048, 4096});
    number("Shadow distance", current.shadowDistance, 1, 100000, .5);
    options("Texture limit", current.textureSize, {256, 512, 1024, 2048, 4096, 8192});
    options("Anisotropy", current.anisotropy, {1, 2, 4, 8, 16});
    form->addRow(label("DEFAULTS WITHOUT AN ACTIVE VOLUME", "muted"));
    toggle("HDR", current.hdr);
    number("Exposure EV", current.exposure, -16, 16, .1);
    number("Bloom", current.bloom, 0, 5, .05);
    number("Ambient occlusion", current.ao, 0, 3, .1);
    number("Screen reflections", current.reflections, 0, 1, .05);
    auto enable = [&] {
        for (int i = start; i < form->rowCount(); ++i)
            for (auto role : {QFormLayout::FieldRole, QFormLayout::LabelRole, QFormLayout::SpanningRole})
                if (auto item = form->itemAt(i, role))
                    if (auto w = item->widget())
                        w->setEnabled(current.overrideScene);
    };
    connect(overrideBox, &QCheckBox::toggled, &d, [&](bool b) {
        if (!updating) {
            current.overrideScene = b;
            changed();
            enable();
        }
    });
    auto reload = [&] {
        updating = true;
        for (auto &fn : refresh)
            fn();
        updating = false;
        enable();
    };
    connect(preset, &QComboBox::activated, &d, [&](int i) {
        if (i < 4)
            current = Graphics::quality(i);
        current.preset = i;
        reload();
    });
    reload();
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    layout->addWidget(buttons);
    if (d.exec() != QDialog::Accepted)
        return;
    current.save(project.root() / "Assets");
    view->graphics = current;
    ticker.setInterval(current.fps ? std::max(1, int(std::round(1000. / current.fps))) : 0);
    view->update();
    populate();
}
} // namespace Dov
