#include "Hitboxes.hpp"
#include "UI.hpp"
#include <DovEngine/Physics.hpp>
#include <DovEngine/RHI.hpp>
#include <algorithm>
namespace Dov {
namespace {
class Canvas final : public QWidget {
    Collision &collision;
    QListWidget &list;
    std::vector<Vertex> mesh;
    std::vector<QPainterPath> areas;
    Vec3 scale;
    float zoom = 1, pitch = 20, yaw = -30;
    QPointF start;

  public:
    Canvas(const Scene &scene, const Id &id, Collision &c, QListWidget &l) : collision(c), list(l) {
        setObjectName("hitboxCanvas");
        setMinimumSize(360, 340);
        scale = scene.at(id).transform.scale;
        scale /= std::max({.001f, std::abs(scale.x), std::abs(scale.y), std::abs(scale.z)});
        if (scene.meshes.contains(id)) {
            Scene isolated;
            auto obj = isolated.create("Object", "Cube");
            isolated.meshes[obj].shape = scene.meshes.at(id).shape;
            Camera camera;
            camera.skybox = false;
            mesh = compose(isolated, camera, glm::translate(Mat4(1), Vec3(0, 0, 3)), 1).vertices;
        }
    }
    void wheelEvent(QWheelEvent *e) override {
        zoom = std::clamp(zoom * std::pow(1.001f, float(e->angleDelta().y())), .001f, 100.f);
        update();
    }
    void mousePressEvent(QMouseEvent *e) override {
        start = e->position();
        if (e->button() != Qt::LeftButton)
            return;
        bool ctrl = e->modifiers().testFlag(Qt::ControlModifier);
        int hit = -1;
        for (int i = int(areas.size()) - 1; i >= 0; i--) {
            if (!areas[i].contains(start) || !list.item(i))
                continue;
            if (hit < 0)
                hit = i;
            if (!ctrl || !list.item(i)->isSelected()) {
                hit = i;
                break;
            }
        }
        if (hit >= 0) {
            if (ctrl)
                list.item(hit)->setSelected(!list.item(hit)->isSelected());
            else
                list.setCurrentRow(hit, QItemSelectionModel::ClearAndSelect);
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!(e->buttons() & Qt::RightButton))
            return;
        auto delta = e->position() - start;
        start = e->position();
        yaw += delta.x() * .4;
        pitch += delta.y() * .4;
        update();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#101114"));
        p.setRenderHint(QPainter::Antialiasing);
        auto view = glm::rotate(Mat4(1), glm::radians(pitch), Vec3(1, 0, 0)) *
                    glm::rotate(Mat4(1), glm::radians(yaw), Vec3(0, 1, 0)) * glm::scale(Mat4(1), scale);
        auto screen = [&](Vec3 v) {
            return QPointF(width() * .5, height() * .5) +
                   QPointF(v.x, -v.y) * (.53 * zoom * std::min(width(), height()));
        };
        struct Face {
            float depth;
            QPolygonF poly;
            QColor color;
        };
        std::vector<Face> faces;
        faces.reserve(mesh.size() / 3);
        for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
            Vec3 v[3];
            for (int j = 0; j < 3; j++)
                v[j] = Vec3(view * glm::vec4(mesh[i + j].position, 1));
            auto n = glm::cross(v[1] - v[0], v[2] - v[0]);
            if (glm::length(n) < 1e-10f)
                continue;
            int light = 60 + 100 * std::abs(glm::dot(glm::normalize(n), Vec3(.3, .8, .5)));
            faces.push_back({v[0].z + v[1].z + v[2].z,
                             {screen(v[0]), screen(v[1]), screen(v[2])},
                             QColor(light, light + 10, light + 24)});
        }
        std::sort(faces.begin(), faces.end(), [](auto &a, auto &b) { return a.depth < b.depth; });
        for (auto &f : faces) {
            p.setPen(QPen(f.color, .65));
            p.setBrush(f.color);
            p.drawPolygon(f.poly);
        }
        areas.clear();
        p.setBrush(Qt::NoBrush);
        for (size_t i = 0; i < collision.boxes.size(); i++) {
            auto &box = collision.boxes[i];
            auto &area = areas.emplace_back();
            area.setFillRule(Qt::WindingFill);
            bool selected = list.item(i) && list.item(i)->isSelected();
            p.setPen(QPen(selected ? QColor("#ff565d") : QColor("#69edcf"), selected ? 2 : 1));
            for (auto &part : box.parts) {
                auto model = view * box.pose.matrix() * part.basis;
                auto &h = Physics::hull(part.shape);
                for (auto &face : h.faces) {
                    QPolygonF poly;
                    for (auto k : face)
                        poly << screen(Vec3(model * glm::vec4(h.points[k], 1)));
                    p.drawPolygon(poly);
                    auto a = poly[1] - poly[0], b = poly[2] - poly[0];
                    if (a.x() * b.y() < a.y() * b.x())
                        std::reverse(poly.begin(), poly.end());
                    area.addPolygon(poly);
                    area.closeSubpath();
                }
            }
        }
    }
};
} // namespace
bool editHitboxes(QWidget *parent, const Scene &scene, const Id &id, Collision &result) {
    Collision c = result;
    QDialog d(parent);
    d.setWindowTitle("Hitbox Editor  /  " + q(scene.at(id).name));
    d.resize(970, 610);
    auto layout = new QHBoxLayout(&d);
    auto side = new QVBoxLayout;
    auto list = new QListWidget;
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    auto canvas = new Canvas(scene, id, c, *list);
    layout->addWidget(canvas, 1);
    layout->addLayout(side);
    side->addWidget(label("HITBOXES   /   Ctrl + click to select multiple"));
    side->addWidget(list, 1);
    auto combo = new QComboBox;
    combo->addItems({"Box", "Cylinder", "Pyramid", "Sphere"});
    auto tools = new QHBoxLayout;
    side->addLayout(tools);
    tools->addWidget(combo);
    auto selected = [&] {
        std::vector<size_t> rows;
        for (int i = 0; i < list->count(); i++)
            if (list->item(i)->isSelected())
                rows.push_back(i);
        return rows;
    };
    auto reload = [&](int row) {
        {
            QSignalBlocker block(list);
            list->clear();
            for (auto &box : c.boxes) {
                auto name = box.parts.size() == 1 ? combo->itemText(int(box.parts[0].shape))
                                                  : QString("Custom (%1)").arg(int(box.parts.size()));
                list->addItem(QString::number(list->count() + 1) + "    " + name);
            }
        }
        list->setCurrentRow(row);
        canvas->update();
    };
    tools->addWidget(button(
        "Add",
        [&] {
            c.boxes.emplace_back().parts.front().shape = Shape(combo->currentIndex());
            reload(int(c.boxes.size()) - 1);
        },
        "addBox"));
    auto change = button(
        "Change shape",
        [&] {
            auto rows = selected();
            if (rows.size() != 1)
                return;
            auto &parts = c.boxes[rows.front()].parts;
            if (parts.size() != 1)
                return;
            parts.front().shape = Shape(combo->currentIndex());
            reload(int(rows.front()));
        },
        "changeBox");
    tools->addWidget(change);
    tools = new QHBoxLayout;
    side->addLayout(tools);
    auto remove = button("Remove", [&] {
        auto rows = selected();
        if (rows.size() == c.boxes.size())
            return;
        for (auto it = rows.rbegin(); it != rows.rend(); ++it)
            c.boxes.erase(c.boxes.begin() + *it);
        reload(0);
    });
    tools->addWidget(remove);
    auto merge = button(
        "Merge",
        [&] {
            Physics::merge(c, selected());
            reload(int(c.boxes.size()) - 1);
        },
        "mergeBoxes");
    tools->addWidget(merge);
    QDoubleSpinBox *fields[9];
    auto component = [](Hitbox &box, int k) -> float & {
        auto &t = box.pose;
        return (k < 3 ? t.position : k < 6 ? t.rotation : t.scale)[k % 3];
    };
    for (int k = 0; k < 9; k++) {
        if (k % 3 == 0) {
            side->addWidget(label(k == 0 ? "Local position" : k == 3 ? "Rotation (°)" : "Scale", "muted"));
            tools = new QHBoxLayout;
            side->addLayout(tools);
        }
        auto field = fields[k] = new QDoubleSpinBox;
        field->setObjectName("field" + QString::number(k));
        field->setDecimals(3);
        field->setRange(k < 6 ? -100000 : .001, 100000);
        field->setSingleStep(k >= 3 && k < 6 ? 5 : .05);
        field->setPrefix(QString("XYZ").mid(k % 3, 1) + "  ");
        field->setMinimumWidth(90);
        field->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        tools->addWidget(field, 1);
        QObject::connect(field, &QDoubleSpinBox::valueChanged, &d, [&, k](double value) {
            auto rows = selected();
            if (rows.size() != 1)
                return;
            component(c.boxes[rows.front()], k) = float(value);
            canvas->update();
        });
    }
    QObject::connect(list, &QListWidget::itemSelectionChanged, &d, [&] {
        auto rows = selected();
        change->setEnabled(rows.size() == 1 && c.boxes[rows.front()].parts.size() == 1);
        merge->setEnabled(rows.size() > 1);
        remove->setEnabled(!rows.empty() && rows.size() < c.boxes.size());
        for (int k = 0; k < 9; k++) {
            QSignalBlocker block(fields[k]);
            fields[k]->setEnabled(rows.size() == 1);
            if (rows.size() == 1)
                fields[k]->setValue(component(c.boxes[rows.front()], k));
        }
        canvas->update();
    });
    side->addWidget(label("Right drag to orbit  •  Wheel to zoom", "muted"));
    auto actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    side->addWidget(actions);
    QObject::connect(actions, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(actions, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    reload(0);
    bool accepted = d.exec() == QDialog::Accepted;
    QObject::disconnect(list, nullptr, &d, nullptr);
    if (accepted)
        result = std::move(c);
    return accepted;
}
} // namespace Dov
