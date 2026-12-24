#include "pinnote/core/AppPaths.h"
#include "pinnote/database/DatabaseError.h"
#include "pinnote/ipc/ChangeNotifier.h"
#include "pinnote/services/NoteService.h"
#include "pinnote/ui/HubWindow.h"
#include "pinnote/ui/ThemeManager.h"

#include <QApplication>
#include <QIcon>
#include <QMessageBox>

#include <exception>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("pinnote"));
    QApplication::setApplicationDisplayName(QStringLiteral("PinNote"));
    QApplication::setApplicationVersion(QStringLiteral(PINNOTE_VERSION));
    QApplication::setOrganizationName(QStringLiteral("PinNote"));
    QGuiApplication::setDesktopFileName(QStringLiteral("pinnote"));
    QApplication::setWindowIcon(pinnote::ThemeManager::appIcon());
    QApplication::setQuitOnLastWindowClosed(true);

    try {
        pinnote::paths::ensureDataDirectory();
    } catch (const std::exception& error) {
        QMessageBox::critical(nullptr, QObject::tr("PinNote"),
                              QObject::tr("PinNote cannot start.\n\n%1").arg(error.what()));
        return 1;
    }

    try {
        pinnote::ThemeManager::instance().apply();

        pinnote::NoteService service(pinnote::paths::databaseFile());
        pinnote::HubWindow hub(service);

        // Command line tools announce their changes on a local socket, so the
        // list and open note windows stay current without polling.
        pinnote::ipc::ChangeServer changes(service.databasePath());
        if (changes.listen()) {
            QObject::connect(&changes, &pinnote::ipc::ChangeServer::notesChanged, &hub,
                             &pinnote::HubWindow::reloadFromStorage);
        }

        hub.show();

        return app.exec();
    } catch (const pinnote::DatabaseError& error) {
        QMessageBox::critical(
            nullptr, QObject::tr("PinNote"),
            QObject::tr("PinNote cannot open its database.\n\n%1").arg(error.message()));
        return 1;
    } catch (const std::exception& error) {
        QMessageBox::critical(nullptr, QObject::tr("PinNote"),
                              QObject::tr("PinNote cannot start.\n\n%1").arg(error.what()));
        return 1;
    }
}
