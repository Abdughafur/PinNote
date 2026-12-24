#include "pinnote/cli/CliRunner.h"

#include <QCoreApplication>

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("pinnote"));
    QCoreApplication::setApplicationVersion(QStringLiteral(PINNOTE_VERSION));
    return pinnote::cli::runHelp(QCoreApplication::arguments().mid(1));
}
