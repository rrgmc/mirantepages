// mirantepages-host: the native messaging host that Chrome starts for the
// extension. It relays messages between Chrome and the app. See
// docs/browser-extension.md#native-messaging-host.
//
// Chrome passes the extension's origin, and on Windows a parent window, as
// arguments; the host needs neither. Its log goes to standard error, which
// Chrome keeps, since standard output carries the messages.

#include "host/ExtensionNames.h"
#include "host/HostRelay.h"
#include "host/StdioChannel.h"

#include <QCoreApplication>
#include <QObject>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("mirantepages-host"));

    mirantepages::StdioChannel channel;
    mirantepages::HostRelay relay(mirantepages::extension::serverName());

    QObject::connect(&channel, &mirantepages::StdioChannel::message, &relay,
                     &mirantepages::HostRelay::fromChrome);
    QObject::connect(&relay, &mirantepages::HostRelay::toChrome, &channel,
                     &mirantepages::StdioChannel::write);
    // Chrome closed the port.
    QObject::connect(&channel, &mirantepages::StdioChannel::closed, &app, &QCoreApplication::quit);

    relay.start();
    channel.start();
    return QCoreApplication::exec();
}
