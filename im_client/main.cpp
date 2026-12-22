#include "widget.h"
#include"tcp_client.h"
#include"logindialog.h"

#include <QApplication>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "im_client_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }
    TcpClient client;
    LoginDialog login(&client);
    if(login.exec() == QDialog::Accepted){
        Widget w(&client,login.get_username());
        w.show();
        return QApplication::exec();
    }

    return 0;
}
