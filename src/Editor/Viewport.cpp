#include <DovEngine/Assets.hpp>
#include <DovEngine/GameUI.hpp>
#include "Viewport.hpp"
#include <QMouseEvent>
#include <QTimer>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
#include <QGuiApplication>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QPainterPath>
#include <algorithm>
#include <limits>
namespace Dov {
Viewport::Viewport(Scene &s) : scene(s) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(250, 220);
    clock.start();
    camera.background = {.108f, .143f, .196f};
    if (auto c = s.camera(); c && !s.scripts.empty() && s.at(*c).parent.empty()) {
        eye = s.at(*c).transform;
        camera = s.cameras.at(*c);
        pivot = eye.position + eye.forward() * 7.f;
        grid = false;
    }
    if (auto c = s.camera(); c && s.cameras[*c].orthographic && s.meshes.empty()) {
        camera.orthographic = true;
        eye = {{0, 0, 10}};
        pivot = {};
    }
}
QImage Viewport::preview(const Mesh &material, bool preserveShape) {
    Scene preview;
    auto id = preview.create("Preview", "Sphere");
    preview.meshes[id] = material;
    if (!preserveShape) {
        preview.meshes[id].shape = "Sphere";
    } else if (material.shape.starts_with("model:")) {
        const auto &model = Assets::model(material.shape.substr(6));
        Vec3 low(std::numeric_limits<float>::max()), high(std::numeric_limits<float>::lowest());
        for (const auto &triangle : model.triangles)
            for (const auto &vertex : triangle) {
                low = glm::min(low, vertex);
                high = glm::max(high, vertex);
            }
        if (!model.triangles.empty()) {
            const auto extent = high - low;
            const float size = std::max({extent.x, extent.y, extent.z});
            if (size > .00001f) {
                auto &pose = preview.at(id).transform;
                pose.scale = Vec3(1.f / size);
                pose.position = -(high + low) * (.5f / size);
            }
        }
    }
    auto light = preview.create("Softbox", "Light");
    preview.at(light).transform.rotation = {-35, -30, 0};
    preview.lights[light].intensity = 1.6f;
    Camera camera;
    camera.background = {.104f, .105f, .116f};
    camera.skybox = false;
    const Transform viewpoint = preserveShape ? Transform{{1.15f, .8f, 1.7f}, {-21, 33, 0}} :
                                                Transform{{0, 0, 1.22f}};
    auto frame = compose(preview, camera, viewpoint.matrix(), 1, false, rhi->indexed());
    auto &im = rhi->render(frame, 156, 156);
    return QImage(im.pixels.data(), im.width, im.height, QImage::Format_RGBA8888).copy();
}
QPointF Viewport::project(Vec3 p) const {
    auto h = vp * glm::vec4(p, 1);
    return {(h.x / h.w + 1) * width() * .5, (1 - h.y / h.w) * height() * .5};
}
void Viewport::gizmo(QPainter &p) {
    auto world = scene.world(selected);
    auto pos = Vec3(world[3]);
    auto clip = vp * glm::vec4(pos, 1);
    if (clip.w <= 0 || std::abs(clip.z) > clip.w)
        return;
    center = project(pos);
    handles = true;
    if (scene.meshes.contains(selected)) {
        p.setPen(QPen(QColor(255, 201, 105, 185), 1.2));
        auto corner = [&](int i) {
            return project(
                Vec3(world * glm::vec4(i & 1 ? .5f : -.5f, i & 2 ? .5f : -.5f, i & 4 ? .5f : -.5f, 1)));
        };
        for (int i = 0; i < 8; i++)
            for (int j : {1, 2, 4})
                if (!(i & j))
                    p.drawLine(corner(i), corner(i | j));
    }
    const QColor colors[]{"#ff766b", "#78de96", "#63acff"};
    for (int k = 0; k < 3; k++) {
        Vec3 axis{};
        axis[k] = 1;
        if (local || tool == 2)
            axis = glm::normalize(Vec3(world[k]));
        QPointF delta = project(pos + axis * .05f) - center;
        auto len = std::hypot(delta.x(), delta.y());
        if (len < .001) {
            ends[k] = center;
            continue;
        }
        QPointF unit = delta / len, right(-unit.y(), unit.x());
        auto tip = ends[k] = center + unit * 67;
        p.setPen(QPen(colors[k], 2.5));
        p.drawLine(center, tip);
        p.setBrush(colors[k]);
        if (tool == 0)
            p.drawPolygon(QPolygonF{tip + unit * 4, tip - unit * 7 + right * 4, tip - unit * 7 - right * 4});
        else if (tool == 1) {
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(tip, 6, 6);
        } else
            p.drawRect(QRectF(tip - QPointF(4, 4), QSizeF(8, 8)));
        p.drawText(QRectF(tip + unit * 18 - QPointF(10, 10), QSizeF(20, 20)), Qt::AlignCenter,
                   QString("XYZ").mid(k, 1));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawEllipse(center, 4, 4);
}
#ifdef Q_OS_WIN
bool Viewport::nativeEvent(const QByteArray &type, void *message, qintptr *result) {
    // The swapchain clears and presents the entire child window. An intervening
    // GDI erase exposes the background before the next Vulkan frame is ready.
    if (rhi && rhi->presenting() && static_cast<MSG *>(message)->message == WM_ERASEBKGND) {
        *result = 1;
        return true;
    }
    return QWidget::nativeEvent(type, message, result);
}
#endif
void Viewport::initialize(const std::string &api, bool testing) {
    if (!testing && api != "OpenGL" && !std::getenv("DOV_OFFSCREEN")) {
        Surface surface;
#ifdef Q_OS_WIN
        if (QGuiApplication::platformName() == "windows")
            surface.native = winId();
#elif QT_CONFIG(xcb)
        if (auto *x = qGuiApp->nativeInterface<QNativeInterface::QX11Application>()) {
            surface.connection = x->connection();
            surface.native = winId();
        }
#endif
        if (surface.native) {
            try {
                rhi = renderer(api, surface);
                setAttribute(Qt::WA_NoSystemBackground);
                setAttribute(Qt::WA_PaintOnScreen);
                setAttribute(Qt::WA_OpaquePaintEvent);
                return;
            } catch (std::exception &e) {
                log(std::string("Using offscreen viewport: ") + e.what());
            }
        }
    }
    rhi = renderer(api);
}
// Only transfer occupied editor overlay tiles. No scene pixels are copied to the CPU.
static void addOverlay(Frame &f, const QImage &overlay) {
    constexpr int tile = 64;
    int width = overlay.width(), height = overlay.height();
    for (int y = 0; y < height; y += tile)
        for (int x = 0; x < width; x += tile) {
            int w = std::min(tile, width - x), h = std::min(tile, height - y);
            auto row = [&](int i) {
                return reinterpret_cast<const uint32_t *>(overlay.constScanLine(y + i)) + x;
            };
            bool occupied = false;
            for (int i = 0; i < h && !occupied; i++)
                occupied = std::any_of(row(i), row(i) + w, [](uint32_t v) { return v != 0; });
            if (!occupied)
                continue;
            glm::uvec3 range{uint32_t(f.texels.size()), uint32_t(w), uint32_t(h)};
            if (f.texels.size() + w * h > 32u * 1024 * 1024)
                throw std::runtime_error("Editor overlay exceeds storage limit");
            for (int i = 0; i < h; i++)
                f.texels.insert(f.texels.end(), row(i), row(i) + w);
            for (int k : {0, 1, 3, 3, 2, 0}) {
                glm::vec2 uv{float(k & 1), float(k >> 1)};
                Vec3 pos{2.f * (x + w * uv.x) / width - 1.f, 1.f - 2.f * (y + h * uv.y) / height, 0};
                f.vertices.push_back({pos, Vec3(1), uv, range, {}, {-3, 0}});
            }
        }
}
void Viewport::paintEvent(QPaintEvent *) {
    if (!rhi || width() < 1 || height() < 1)
        return;
    const bool native = rhi->presenting();
    const auto pixels = native ? size() * devicePixelRatioF() : size();
    QPainter p;
    auto painter = [&] {
        if (p.isActive())
            return;
        if (native) {
            if (overlay.size() != size())
                overlay = QImage(size(), QImage::Format_RGBA8888);
            overlay.fill(Qt::transparent);
            p.begin(&overlay);
        } else
            p.begin(this);
        p.setRenderHint(QPainter::Antialiasing);
    };
    auto submit = [&](Frame &f) {
        if (!native)
            return;
        if (p.isActive()) {
            p.end();
            addOverlay(f, overlay);
        }
        auto before = rhi->counters().frames;
        rhi->present(f, pixels.width(), pixels.height());
        // A static Scene view has no continuous repaint loop. Retry an acquire
        // skipped during a resize even if the user has stopped dragging.
        if (rhi->counters().frames == before && !retryPending && !window()->isMinimized()) {
            retryPending = true;
            QTimer::singleShot(16, this, [this] {
                retryPending = false;
                if (isVisible() && !window()->isMinimized())
                    update();
            });
        }
    };
    handles = false;
    try {
        Camera cam = camera;
        Mat4 transform = eye.matrix();
        if (game) {
            auto c = scene.camera();
            if (!c) {
                painter();
                p.fillRect(rect(), QColor("#101010"));
                p.setPen(Qt::white);
                p.drawText(rect(), Qt::AlignCenter, "No active camera");
                Frame blank;
                submit(blank);
                return;
            }
            cam = scene.cameras.at(*c);
            transform = scene.world(*c);
        } else if (auto c = scene.camera()) {
            auto &active = scene.cameras.at(*c);
            cam.skybox = active.skybox;
            cam.hour = active.hour;
            cam.clouds = active.clouds;
            cam.background = active.background;
        }
        QElapsedTimer cpu;cpu.start();
        auto f = compose(scene, cam, transform, float(width()) / height(), !game && grid,
                         rhi->indexed() && (game || !wire),graphics,game||wire?0:debugMode,game);
        vp = f.vp;
        auto tris = f.triangles();
        if (!native || !game)
            painter();
        if (!native) {
            auto &im = rhi->render(f, width(), height());
            p.drawImage(0, 0, QImage(im.pixels.data(), im.width, im.height, QImage::Format_RGBA8888));
        }
        if (!game && wire) {
            p.setPen(QPen(QColor(222, 239, 250, 100), .8));
            for (size_t i = grid ? 98 * 6 : 0; i + 2 < f.vertices.size(); i += 3) {
                if (f.vertices[i].surface.x < -1.5f)
                    continue;
                QPolygonF poly;
                for (int j = 0; j < 3; j++) {
                    auto v = f.vertices[i + j].position;
                    if ((vp * glm::vec4(v, 1)).w > 0)
                        poly << project(v);
                }
                if (poly.size() == 3)
                    p.drawPolygon(poly);
            }
        }
        if (!game && scene.contains(selected))
            gizmo(p);
        if (!game) {
            p.setBrush(QColor(13, 13, 13, 200));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRect(8, height() - 36, 427, 30), 6, 6);
            p.setPen(QColor("#f2f2f2"));
            p.drawText(16, height() - 15,
                       "RMB + WASD   Fly      Alt + LMB   Orbit      MMB   Pan      F   Focus");
        }
        submit(f);
        frames++;
        if (clock.elapsed() >= 500) {
            fps = int(1000.f * frames / clock.restart());
            frames = 0;
        }
        if(stats){
            auto info=rhi->counters();
            QString msg=QString("%1 fps   %2 tris   %3 draws   %4 culled   CPU %5 ms")
                    .arg(fps).arg(tris).arg(info.drawCalls).arg(f.culled).arg(cpu.nsecsElapsed()/1.e6,0,'f',1);
            if(info.gpuMs>=0)msg+=QString("   GPU %1 ms").arg(info.gpuMs,0,'f',1);
            if(info.localBytes)msg+=QString("   %1 MiB allocated").arg(info.localBytes>>20);
            stats(msg);
        }
    } catch (std::exception &e) {
        if (native) {
            log(e.what());
            if (stats)
                stats(QString::fromUtf8(e.what()));
            return;
        }
        painter();
        p.setPen(QColor("#ffb198"));
        p.drawText(rect(), Qt::AlignCenter | Qt::TextWordWrap, QString::fromUtf8(e.what()));
    }
}
void Viewport::mousePressEvent(QMouseEvent *e) {
    setFocus();
    last = origin = e->position();
    mouseReady = true;
    mouseButtons = e->buttons();
    if (game && gameUiInput && !captured && e->button()==Qt::LeftButton && width()>0 && height()>0 &&
        (!scene.captureMouse || GameUI::modal(scene))) {
        uiMouseHeld=GameUI::pointer(scene,GameUI::Pointer::Press,
            {float(last.x()/width()),float(last.y()/height())},float(width())/height());
        if (uiMouseHeld) return;
    }
    if (game && scene.captureMouse && !GameUI::modal(scene) && !captured) {
        captured = true;
        setCursor(Qt::BlankCursor);
        last = rect().center();
        QCursor::setPos(mapToGlobal(last.toPoint()));
        mouseButtons = {};
        return;
    }
    if (game || e->button() != Qt::LeftButton || e->modifiers().testFlag(Qt::AltModifier))
        return;
    if (handles && scene.contains(selected)) {
        for (int k = 0; k < 3; k++) {
            QPointF d = ends[k] - center;
            if (QPointF::dotProduct(d, d) < 20)
                continue;
            double f =
                std::clamp(QPointF::dotProduct(d, last - center) / QPointF::dotProduct(d, d), .16, 1.0);
            if (QLineF(last, center + d * f).length() < 11) {
                dragging = k;
                before = scene.at(selected).transform;
                return;
            }
        }
    }
    try {
        auto hit = pick(scene, vp, {float(2 * last.x() / width() - 1), float(1 - 2 * last.y() / height())}, eye.position);
        if (select)
            select(hit.value_or(""));
    } catch (const std::exception &e) {
        log(e.what());
    }
}
void Viewport::mouseMoveEvent(QMouseEvent *e) {
    if (game) {
        if (gameUiInput && !captured && width()>0 && height()>0 &&
            (!scene.captureMouse || GameUI::modal(scene)) &&
            GameUI::pointer(scene,GameUI::Pointer::Move,
                {float(e->position().x()/width()),float(e->position().y()/height())},float(width())/height())) {
            last=e->position();
            mouseReady=true;
            return;
        }
        if (scene.captureMouse && !captured && !GameUI::modal(scene)) return;
        if (hasFocus() && mouseReady) {
            auto delta = e->position() - last;
            mouseDelta += glm::vec2(float(delta.x()), float(delta.y()));
        }
        last = e->position();
        if (captured && last.toPoint() != rect().center()) {
            last = rect().center();
            QCursor::setPos(mapToGlobal(last.toPoint()));
        }
        mouseReady = hasFocus();
        mouseButtons = e->buttons();
        return;
    }
    auto delta = e->position() - last;
    last = e->position();
    auto b = e->buttons();
    if (dragging >= 0 && scene.contains(selected)) {
        auto &o = scene.at(selected);
        auto &t = o.transform;
        int k = dragging;
        auto axis = ends[k] - center;
        float px = float(QPointF::dotProduct(last - origin, axis) / 67);
        auto quantize = [&](float v, float step) {
            return snap || e->modifiers().testFlag(Qt::ControlModifier) ? std::round(v / step) * step : v;
        };
        t = before;
        Mat4 parent = o.parent.empty() ? Mat4(1) : scene.world(o.parent);
        if (tool == 0) {
            Vec3 dir{};
            dir[k] = 1;
            if (local)
                dir = glm::normalize(glm::mat3(parent * before.orientation()) * dir);
            t.position += glm::inverse(glm::mat3(parent)) * dir * quantize(px * .018f, .25f);
        } else if (tool == 1) {
            float angle = glm::radians(quantize(px, 15));
            Vec3 dir{};
            dir[k] = 1;
            if (local)
                dir = glm::mat3(before.orientation()) * dir;
            else
                dir = glm::normalize(glm::inverse(glm::mat3(parent)) * dir);
            t.rotation = glm::degrees(
                glm::eulerAngles(glm::angleAxis(angle, dir) * glm::quat(glm::radians(before.rotation))));
        } else
            t.scale[k] = std::max(.01f, t.scale[k] + quantize(px * .012f, .1f));
    } else if (b.testFlag(Qt::RightButton) ||
               (b.testFlag(Qt::LeftButton) && e->modifiers().testFlag(Qt::AltModifier))) {
        float distance = glm::length(pivot - eye.position);
        eye.rotation.y -= float(delta.x() * .26);
        eye.rotation.x = glm::clamp(eye.rotation.x - float(delta.y() * .26), -89.f, 89.f);
        if (b.testFlag(Qt::LeftButton))
            eye.position = pivot - eye.forward() * distance;
        else
            pivot = eye.position + eye.forward() * distance;
    } else if (b.testFlag(Qt::MiddleButton)) {
        auto shift = glm::mat3(eye.orientation()) * Vec3(-delta.x(), delta.y(), 0) * .013f;
        eye.position += shift;
        pivot += shift;
    }
    update();
}
void Viewport::mouseReleaseEvent(QMouseEvent *e) {
    mouseButtons = e->buttons();
    if (game && gameUiInput && !captured && e->button()==Qt::LeftButton && width()>0 && height()>0) {
        GameUI::pointer(scene,GameUI::Pointer::Release,
            {float(e->position().x()/width()),float(e->position().y()/height())},float(width())/height());
        uiMouseHeld=false;
    }
    if (dragging >= 0) {
        dragging = -1;
        if (changed)
            changed();
    }
}
void Viewport::wheelEvent(QWheelEvent *e) {
    if (game)
        return;
    float ticks = e->angleDelta().y() / 120.f;
    if (camera.orthographic)
        camera.orthoSize = glm::clamp(camera.orthoSize * std::pow(.85f, ticks), .1f, 400.f);
    else
        eye.position += eye.forward() * ticks * .72f;
    update();
}
void Viewport::focusSelection() {
    if (!scene.contains(selected))
        return;
    auto m = scene.world(selected);
    pivot = Vec3(m[3]);
    float size = std::max({1.f, glm::length(Vec3(m[0])), glm::length(Vec3(m[1])), glm::length(Vec3(m[2]))});
    eye.position = pivot - eye.forward() * size * 3.3f;
    camera.orthoSize = size * 1.5f;
    update();
}
void Viewport::keyPressEvent(QKeyEvent *e) {
    if (game && gameUiInput && (e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter) &&
        GameUI::modal(scene)) {
        if (!e->isAutoRepeat()) GameUI::keyboard(scene,true);
        return;
    }
    if (captured && e->key() == Qt::Key_Escape) {
        resetInput();
        return;
    }
    if (!game && e->key() == Qt::Key_F)
        focusSelection();
    else if (!e->isAutoRepeat())
        keys.insert(e->key());
}
void Viewport::keyReleaseEvent(QKeyEvent *e) {
    if (!e->isAutoRepeat())
        keys.remove(e->key());
}
void Viewport::resetInput() {
    if (captured) unsetCursor();
    captured = false;
    uiMouseHeld=false;
    GameUI::pointer(scene,GameUI::Pointer::Cancel,{},1);
    keys.clear();
    mouseDelta = glm::vec2(0);
    mouseReady = false;
    mouseButtons = {};
}
void Viewport::focusOutEvent(QFocusEvent *) {
    resetInput();
}
void Viewport::leaveEvent(QEvent *e) {
    mouseReady = false;
    scene.ui.hovered.clear();
    QWidget::leaveEvent(e);
}
bool Viewport::focusNextPrevChild(bool next) {
    if (game && gameUiInput && hasFocus() && GameUI::keyboard(scene,false,!next)) return true;
    return game && hasFocus() ? false : QWidget::focusNextPrevChild(next);
}
glm::vec2 Viewport::takeMouseDelta() {
    if (captured && (!scene.captureMouse || GameUI::modal(scene))) resetInput();
    auto delta = mouseDelta;
    mouseDelta = glm::vec2(0);
    return game && hasFocus() ? delta : glm::vec2(0);
}
Script::Keys Viewport::input() const {
    Script::Keys result;
    if (!game)
        return result;
    for (int i = 0; i < 26; i++)
        if (keys.contains(Qt::Key_A + i))
            result.insert(std::string(1, char('A' + i)));
    for (int i = 0; i < 10; ++i)
        if (keys.contains(Qt::Key_0 + i))
            result.insert(std::string(1, char('0' + i)));
    if (keys.contains(Qt::Key_Control))
        result.insert("CTRL");
    if (keys.contains(Qt::Key_Alt))
        result.insert("ALT");
    if (keys.contains(Qt::Key_Tab))
        result.insert("TAB");
    if (keys.contains(Qt::Key_Backspace))
        result.insert("BACKSPACE");
    if (mouseButtons.testFlag(Qt::LeftButton) && !uiMouseHeld && !GameUI::modal(scene))
        result.insert("MOUSELEFT");
    if (mouseButtons.testFlag(Qt::RightButton))
        result.insert("MOUSERIGHT");
    if (mouseButtons.testFlag(Qt::MiddleButton))
        result.insert("MOUSEMIDDLE");
    if (keys.contains(Qt::Key_Space))
        result.insert("SPACE");
    if (keys.contains(Qt::Key_Return) || keys.contains(Qt::Key_Enter))
        result.insert("ENTER");
    if (keys.contains(Qt::Key_Shift))
        result.insert("SHIFT");
    if (keys.contains(Qt::Key_Left))
        result.insert("LEFT");
    if (keys.contains(Qt::Key_Right))
        result.insert("RIGHT");
    if (keys.contains(Qt::Key_Up))
        result.insert("UP");
    if (keys.contains(Qt::Key_Down))
        result.insert("DOWN");
    return result;
}
void Viewport::moveKeys(float dt) {
    if (keys.empty() || game)
        return;
    auto on = [&](int k) { return keys.contains(k) ? 1.f : 0.f; };
    Vec3 localMove{on(Qt::Key_D) - on(Qt::Key_A), on(Qt::Key_E) - on(Qt::Key_Q),
                   on(Qt::Key_S) - on(Qt::Key_W)};
    Vec3 shift = glm::mat3(eye.orientation()) * localMove * dt * (on(Qt::Key_Shift) ? 14.f : 5.f);
    eye.position += shift;
    pivot += shift;
    update();
}
} // namespace Dov
