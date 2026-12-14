#include "Package.hpp"
#include <DovEngine/Script.hpp>
#include <QCryptographicHash>
#include <QDataStream>
#include <QFile>
#include <QTemporaryDir>
#include <QSaveFile>
#include <QRegularExpression>
#include <algorithm>
namespace Dov {
namespace {
QString pathText(const fs::path &path) {
    return QString::fromStdU16String(path.generic_u16string());
}
void require(bool ok, const std::string &msg = "Invalid or truncated project package") {
    if (!ok)
        throw std::runtime_error(msg);
}
void validName(const QString &name) {
    static const QRegularExpression reserved(R"(^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])($|\.))",
                                             QRegularExpression::CaseInsensitiveOption);
    require(!name.isEmpty() && !name.endsWith('.') && !name.endsWith(' ') && !reserved.match(name).hasMatch(),
            "Unsupported file name");
    for (auto ch : name)
        require(ch.unicode() >= 32 && !QStringLiteral("/\\:*?\"<>|").contains(ch), "Invalid path");
}
fs::path relative(const QByteArray &bytes) {
    const auto path = QString::fromUtf8(bytes);
    require(path.toUtf8() == bytes && (path == "Project.dovproject" || path.startsWith("Assets/") ||
                                       path.startsWith("ProjectSettings/")));
    for (auto &name : path.split('/'))
        validName(name);
    return fs::path(path.toStdU16String());
}
std::vector<fs::path> files(const Project &p) {
    std::vector<fs::path> result;
    for (auto root : {"Assets", "ProjectSettings"}) {
        auto dir = p.root() / root;
        require(!fs::is_symlink(dir), "Linked folders cannot be packaged");
        if (!fs::exists(dir))
            continue;
        for (const auto &item : fs::recursive_directory_iterator(dir)) {
            require(!item.is_symlink() && (item.is_directory() || item.is_regular_file()),
                    "Remove links or special files before exporting");
            if (item.is_regular_file())
                result.push_back(item.path().lexically_relative(p.root()));
        }
    }
    return result;
}
struct Staging {
    fs::path dest;
    QTemporaryDir tmp;
    explicit Staging(const fs::path &destination)
        : dest(fs::absolute(destination)), tmp(pathText(dest.parent_path() / ".dov-XXXXXX")) {
        require(tmp.isValid(), "Choose a writable parent folder");
        require(!fs::exists(dest), "Destination exists. Choose a new folder name.");
    }
    fs::path root() const { return fs::path(tmp.path().toStdU16String()); }
    void publish() {
        require(!fs::exists(dest), "Destination already exists");
        fs::rename(root(), dest);
        tmp.setAutoRemove(false);
    }
};
// Stream each entry in bounded blocks, hashing its path and contents together.
QByteArray transfer(QIODevice &in, QIODevice &out, quint64 size, const QByteArray &name) {
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(name);
    while (size) {
        auto n = std::min<quint64>(size, 1024 * 1024);
        auto chunk = in.read(qint64(n));
        require(chunk.size() == qint64(n));
        require(out.write(chunk) == chunk.size(), "Cannot write package data");
        hash.addData(chunk);
        size -= n;
    }
    return hash.result();
}
void validate(const Project &p) {
    auto scene = p.load();
    require(scene.camera().has_value(), "Add an active camera before building");
    auto root = p.root() / "Assets";
    for (auto &[id, list] : scene.scripts)
        for (auto &script : list) {
            try {
                Script::compile(Script::source(root / "Scripts", script.file));
            } catch (const std::exception &e) {
                throw std::runtime_error(script.file + " / " + e.what());
            }
        }
    auto asset = [&](const char *dir, const std::string &file) {
        if (file.empty())
            return;
        validName(QString::fromStdString(file));
        require(fs::is_regular_file(root / dir / utf8Path(file)), "Missing asset " + file);
    };
    asset("Textures", scene.environment);
    for (const auto &widget : scene.canvas.widgets) if (widget.kind == WidgetKind::Image) asset("Textures", widget.image);
    for (auto &[id, source] : scene.audioSources)
        asset("Audio", source.clip);
    for (auto &[id, m] : scene.meshes) {
        if (m.shape.starts_with("model:"))
            asset("Models", m.shape.substr(6));
        asset("Textures", m.texture);
        for (auto &map : m.maps)
            asset("Textures", map);
    }
}
} // namespace
void packProject(const Project &p, const fs::path &archive) {
    require(archive.extension() == ".dovpack", "Expected .dovpack");
    auto rel = fs::weakly_canonical(archive).lexically_relative(fs::canonical(p.root()));
    require(rel.empty() || (*rel.begin() != "Assets" && *rel.begin() != "ProjectSettings"),
            "Choose a location outside Assets and ProjectSettings");
    auto entries = files(p);
    entries.emplace_back("Project.dovproject");
    require(entries.size() <= 100000, "Too many files");
    QSaveFile out(pathText(archive));
    require(out.open(QIODevice::WriteOnly), "Cannot create package");
    QDataStream stream(&out);
    stream << quint32(0x444f5601) << quint32(entries.size());
    for (auto &entry : entries) {
        auto name = pathText(entry).toUtf8();
        require(name.size() <= 4096, "Path too long");
        relative(name);
        QFile src(pathText(entry == "Project.dovproject" ? p.file : p.root() / entry));
        require(src.open(QIODevice::ReadOnly), "Cannot open " + name.toStdString());
        auto length = quint64(src.size());
        stream << quint32(name.size()) << length;
        require(out.write(name) == name.size());
        require(out.write(transfer(src, out, length, name)) == 32);
    }
    require(stream.status() == QDataStream::Ok && out.commit(), "Cannot save project package");
}
Project unpackProject(const fs::path &archive, const fs::path &destination) {
    QFile in(pathText(archive));
    require(in.open(QIODevice::ReadOnly), "Cannot open package");
    QDataStream stream(&in);
    quint32 magic, count;
    stream >> magic >> count;
    require(magic == 0x444f5601 && count <= 100000);
    Staging work(destination);
    for (quint32 i = 0; i < count; ++i) {
        quint32 n;
        quint64 size;
        stream >> n >> size;
        require(stream.status() == QDataStream::Ok && n > 0 && n <= 4096 &&
                size <= quint64(in.bytesAvailable()));
        auto name = in.read(n);
        require(name.size() == n);
        auto path = work.root() / relative(name);
        fs::create_directories(path.parent_path());
        QFile out(pathText(path));
        require(out.open(QIODevice::WriteOnly | QIODevice::NewOnly), "Duplicate or invalid project file");
        auto digest = transfer(in, out, size, name);
        require(out.flush() && in.read(32) == digest, "Damaged project file");
    }
    require(in.atEnd());
    auto project = Project::open(work.root() / "Project.dovproject");
    relative(QString::fromStdString(project.entry).replace('\\', '/').toUtf8());
    project.load();
    for (auto folder : {"Cache", "Builds", "ProjectSettings", "Assets/Scripts", "Assets/Scenes"})
        fs::create_directories(work.root() / folder);
    work.publish();
    return Project::open(work.dest / "Project.dovproject");
}
fs::path buildGame(const Project &p, const fs::path &binaries, const fs::path &destination, bool windows) {
    validName(QString::fromStdString(p.name));
    auto entries = files(p);
    validate(p);
    Staging work(destination);
    auto exe = utf8Path(p.name + (windows ? ".exe" : ""));
    auto copy = [&](fs::path from, fs::path to) {
        require(fs::is_regular_file(from), "Missing file " + pathText(from).toStdString());
        fs::create_directories(to.parent_path());
        fs::copy_file(from, to);
    };
    copy(binaries / (windows ? "DovRuntime.exe" : "DovRuntime"), work.root() / exe);
    if (windows) {
        for (auto file : {"SDL3.dll", "libassimp-6.dll", "libminizip-1.dll", "libz-1.dll", "libbz2-1.dll",
                          "libwinpthread-1.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll"})
            copy(binaries / file, work.root() / file);
    }
    auto data = work.root() / "GameData";
    for (auto &entry : entries)
        if (*entry.begin() == "Assets")
            copy(p.root() / entry, data / entry);
    copy(p.mainScene(), data / "Main.dovscene");
    write(data / "title.txt", p.name);
    if (fs::exists(binaries / "third_party/notices"))
        fs::copy(binaries / "third_party/notices", work.root() / "Notices", fs::copy_options::recursive);
    if (fs::exists(binaries / "LICENSE"))
        copy(binaries / "LICENSE", work.root() / "LICENSE");
    work.publish();
    return work.dest / exe;
}
} // namespace Dov
