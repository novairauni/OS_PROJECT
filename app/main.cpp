#include "main_window.h"
#include <QApplication>
#include <signal.h>

int main(int argc, char *argv[])
{
    struct sigaction pipeAction{};
    pipeAction.sa_handler = SIG_IGN;
    sigemptyset(&pipeAction.sa_mask);
    sigaction(SIGPIPE, &pipeAction, nullptr);

    QApplication app(argc, argv);
    QApplication::setApplicationName("Deadlock Studio");
    QApplication::setOrganizationName("Air University - G4");
    MainWindow window;
    window.show();
    return app.exec();
}
