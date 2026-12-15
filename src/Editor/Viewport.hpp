#pragma once
#include <DovEngine/RHI.hpp>
#include <DovEngine/Script.hpp>
#include <QWidget>
#include <QSet>
#include <QElapsedTimer>
#include <QPainter>
#include <array>
namespace Dov {
class Viewport final : public QWidget {
    std::unique_ptr<DovRHI> rhi;
    QImage overlay;
    bool retryPending = false;
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &type, void *message, qintptr *result) override;
#endif
    QPaintEngine *paintEngine() const override {
        return testAttribute(Qt::WA_PaintOnScreen) ? nullptr : QWidget::paintEngine();
    }
    Mat4 vp{1};
    Vec3 pivot{0, 1.3, 0};
    QSet<int> keys;
    glm::vec2 mouseDelta{0};
    bool mouseReady = false;
    Qt::MouseButtons mouseButtons{};
    QPointF last, origin, center;
    std::array<QPointF, 3> ends{};
    int dragging = -1;
    Transform before;
    bool handles = false;
    QElapsedTimer clock;
    int frames = 0, fps = 0;
    QPointF project(Vec3 p) const;
    void gizmo(QPainter &painter);
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void keyReleaseEvent(QKeyEvent *) override;
    void focusOutEvent(QFocusEvent *) override;
    void leaveEvent(QEvent *) override;
    bool focusNextPrevChild(bool next) override;

  public:
    Graphics graphics;
    int debugMode=0;
    Scene &scene;
    Camera camera;
    Transform eye{{5.7, 3.55, 8.15}, {-11.5, 35, 0}};
    Id selected;
    int tool = 0;
    bool captured = false;
    bool uiMouseHeld = false;
    bool game = false, grid = true, snap = false, local = false, wire = false;
    std::function<void(Id)> select;
    std::function<void()> changed;
    std::function<void(QString)> stats;
    explicit Viewport(Scene &scene);
    void initialize(const std::string &api, bool testing);
    QImage preview(const Mesh &, bool preserveShape = false);
    bool usesVulkan() const { return rhi->indexed(); }
    std::string device() const { return rhi->device(); }
    Script::Keys input() const;
    glm::vec2 takeMouseDelta();
    bool gameUiInput = false;
    void resetInput();
    void focusSelection();
    void moveKeys(float seconds);
};
} // namespace Dov
