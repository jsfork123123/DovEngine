#include "Studio.hpp"
#include "DebugRun.hpp"
#include <QJsonDocument>
#include <DovEngine/Script.hpp>
#include <QCryptographicHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QTemporaryDir>
#include <iostream>
using namespace Dov;
static bool forward(const QString &key, const QString &file) {
    QLocalSocket client;
    client.connectToServer(key);
    if (!client.waitForConnected(160))
        return false;
    auto payload = file.toUtf8() + '\0';
    if (client.write(payload) != payload.size())
        return false;
    return client.bytesToWrite() == 0 || client.waitForBytesWritten(1000);
}
int main(int argc, char **argv) {
    if (argc == 5 && std::string_view(argv[1]) == "--debug-check") {
        QCoreApplication app(argc, argv);
        const auto args = app.arguments();
        try {
            auto input = QJsonDocument::fromJson(QByteArray::fromStdString(read(pathOf(args[3])))).object();
            Script::SourceOverrides overrides;
            for (auto it = input.begin(); it != input.end(); ++it)
                overrides.emplace(it.key().toStdString(), it.value().toString().toStdString());
            auto report = debugRun(Project::open(pathOf(args[2])), overrides);
            write(pathOf(args[4]), QJsonDocument(report).toJson(QJsonDocument::Compact).toStdString());
            return 0;
        } catch (const std::exception &error) {
            write(pathOf(args[4]), QJsonDocument(QJsonObject{{"fatal", QString::fromUtf8(error.what())}})
                                       .toJson(QJsonDocument::Compact)
                                       .toStdString());
            return 1;
        }
    }
    QApplication app(argc, argv);
    app.setApplicationName("DovStudio");
    app.setOrganizationName("DovEngine");
    theme();
    const auto args = app.arguments();
    try {
        if (args.value(1) == "--verify-tabs") {
            QTemporaryDir root;
            if (!root.isValid())
                throw std::runtime_error("Cannot create test folder");
            auto project = Project::create(pathOf(root.path()), "Tab test", "Empty 3D");
            auto directory = project.root() / "Assets/Scripts";
            write(directory / "A.dovscript", Script::starter("A"));
            write(directory / "B.dovscript", "class Broken:");
            Studio studio(project);
            studio.verify();
            if (args.value(2) == "--capture" && !args.value(3).isEmpty()) {
                studio.open("A.dovscript");
                studio.resize(1150, 750);
                studio.show();
                app.processEvents();
                if (!studio.grab().save(args[3]))
                    throw std::runtime_error("DovStudio screenshot failed");
            }
            verifyDebugRun(project);
            return 0;
        }
        auto filename = args.value(1);
        if (filename.isEmpty())
            filename = QFileDialog::getOpenFileName(nullptr, "Open DovEngine project", {},
                                                    "Dov projects (*.dovproject)");
        if (filename.isEmpty())
            return 0;
        auto project = Project::open(fs::canonical(pathOf(filename)));
        auto track = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (!QDir().mkpath(track))
            throw std::runtime_error("Cannot create DovStudio data folder");
        auto identity = showPath(project.file);
#ifdef _WIN32
        identity = identity.toCaseFolded();
#endif
        auto key = QString("dovstudio-v1-") +
                   QString::fromLatin1(
                       QCryptographicHash::hash((track + identity).toUtf8(), QCryptographicHash::Sha256)
                           .toHex()
                           .left(32));
#ifndef _WIN32
        auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        if (runtime.isEmpty())
            throw std::runtime_error("No private runtime directory for DovStudio");
        auto endpoint = QDir(runtime).filePath(key);
#else
        auto endpoint = key;
#endif
        QLockFile lock(track + "/" + key + ".lock");
        lock.setStaleLockTime(0);
        if (!lock.tryLock(0)) {
            for (int attempt = 0; attempt < 12; ++attempt) {
                if (forward(endpoint, args.value(2)))
                    return 0;
                QThread::msleep(100);
            }
            throw std::runtime_error("DovStudio is open but could not receive the script");
        }
        Studio studio(project);
        QLocalServer server;
#ifdef _WIN32
        server.setSocketOptions(QLocalServer::UserAccessOption);
#endif
        QLocalServer::removeServer(endpoint);
        if (!server.listen(endpoint)) {
            const auto message = "Editor integration unavailable / " + server.errorString();
            std::cerr << message.toStdString() << '\n';
            studio.statusBar()->showMessage(message);
        }
        QObject::connect(&server, &QLocalServer::newConnection, &studio, [&] {
            while (auto peer = server.nextPendingConnection()) {
                peer->setReadBufferSize(4096);
                QTimer::singleShot(2000, peer, &QLocalSocket::abort);
                QObject::connect(peer, &QLocalSocket::disconnected, peer, &QObject::deleteLater);
                auto receive = [&studio, peer] {
                    auto payload = peer->peek(4096);
                    if (!payload.contains('\0') && payload.size() < 4096)
                        return;
                    peer->readAll();
                    if (payload.size() > 1024 || !payload.endsWith('\0') || payload.count('\0') != 1) {
                        peer->abort();
                        return;
                    }
                    payload.chop(1);
                    guard(&studio, [&] {
                        if (!payload.isEmpty())
                            studio.open(QString::fromUtf8(payload));
                        studio.showNormal();
                        studio.raise();
                        studio.activateWindow();
                    });
                    peer->disconnectFromServer();
                };
                QObject::connect(peer, &QLocalSocket::readyRead, &studio, receive);
                receive();
            }
        });
        studio.show();
        if (!args.value(2).isEmpty())
            guard(&studio, [&] { studio.open(args[2]); });
        return app.exec();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        if (args.value(1) != "--verify-tabs")
            QMessageBox::warning(nullptr, "DovStudio", QString::fromUtf8(error.what()));
        return 1;
    }
}
