#include <DovEngine/Physics.hpp>
#include <algorithm>
namespace Dov::Physics {
static Hull makeHull(Shape shape) {
    Hull h;
    if (shape == Shape::Box || shape == Shape::Pyramid) {
        for (float y : {-.5f, .5f})
            for (auto v : {Vec3(-.5f, y, -.5f), Vec3(.5f, y, -.5f), Vec3(.5f, y, .5f), Vec3(-.5f, y, .5f)})
                h.points.push_back(v);
        h.faces = {{0, 1, 2, 3}};
        if (shape == Shape::Pyramid) {
            h.points.resize(5);
            h.points[4] = {0, .5f, 0};
            for (unsigned i = 0; i < 4; i++)
                h.faces.push_back({i, (i + 1) % 4, 4});
        } else {
            h.faces.push_back({4, 5, 6, 7});
            for (unsigned i = 0; i < 4; i++)
                h.faces.push_back({i, (i + 1) % 4, 4 + (i + 1) % 4, 4 + i});
        }
        return h;
    }
    bool round = shape == Shape::Sphere;
    unsigned n = round ? 16 : 24, rings = round ? 7 : 2;
    for (unsigned j = 0; j < rings; j++) {
        float a = glm::pi<float>() * ((j + 1) / 8.f - .5f);
        float y = round ? .5f * std::sin(a) : float(j) - .5f, r = round ? .5f * std::cos(a) : .5f;
        for (unsigned i = 0; i < n; i++) {
            float b = glm::two_pi<float>() * i / n;
            h.points.emplace_back(r * std::cos(b), y, r * std::sin(b));
            unsigned k = j * n + i, l = j * n + (i + 1) % n;
            if (j)
                h.faces.push_back({k - n, l - n, l, k});
        }
    }
    for (unsigned j : {0u, rings - 1}) {
        unsigned pole = h.points.size();
        if (round)
            h.points.emplace_back(0, j ? .5f : -.5f, 0);
        else
            h.faces.emplace_back();
        for (unsigned i = 0; i < n; i++) {
            if (round)
                h.faces.push_back({j * n + i, j * n + (i + 1) % n, pole});
            else
                h.faces.back().push_back(j * n + i);
        }
    }
    return h;
}
const Hull &hull(Shape shape) {
    static const Hull shapes[] = {makeHull(Shape::Box), makeHull(Shape::Cylinder), makeHull(Shape::Pyramid),
                                  makeHull(Shape::Sphere)};
    return shapes[int(shape)];
}
void merge(Collision &c, std::vector<size_t> selection) {
    std::sort(selection.begin(), selection.end());
    selection.erase(std::unique(selection.begin(), selection.end()), selection.end());
    if (selection.size() < 2 || selection.back() >= c.boxes.size())
        return;
    Hitbox combined;
    combined.parts.clear();
    for (auto i : selection) {
        const auto &box = c.boxes[i];
        for (auto part : box.parts) {
            part.basis = box.pose.matrix() * part.basis;
            combined.parts.push_back(part);
        }
    }
    for (auto it = selection.rbegin(); it != selection.rend(); ++it)
        c.boxes.erase(c.boxes.begin() + *it);
    c.boxes.push_back(std::move(combined));
}
} // namespace Dov::Physics
