#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QTimer>

namespace {

QString resolveWorkspaceRoot(const QString& appDir) {
    QDir dir(appDir);
    for (int i = 0; i < 4; ++i) {
        if (QFileInfo::exists(dir.filePath(QStringLiteral("CMakeLists.txt")))
            || QFileInfo::exists(dir.filePath(QStringLiteral("runtime/sdcpp/sd-server.exe")))) {
            return dir.absolutePath();
        }
        if (!dir.cdUp()) break;
    }
    return QStringLiteral("C:/Imagine");
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Imagine Studio"));
    app.setOrganizationName(QStringLiteral("Imagine"));
    app.setStyleSheet(Imagine::Theme::studioStylesheet());

    const QString workspaceRoot = resolveWorkspaceRoot(QCoreApplication::applicationDirPath());
    Imagine::MainWindow window(workspaceRoot);
    window.show();

    // Optional smoke-test exit flag for automated GUI launch verification
    if (QCoreApplication::arguments().contains(QStringLiteral("--smoke-exit"))) {
        QTimer::singleShot(1200, &app, &QCoreApplication::quit);
    }

    return app.exec();
}
