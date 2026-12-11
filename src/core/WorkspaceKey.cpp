#include "core/WorkspaceKey.h"

#include <QCryptographicHash>
#include <QRegularExpression>

namespace mirantepages {

bool isPlainName(const QString &s)
{
    // anchoredPattern, not ^…$: "$" also matches before a final newline.
    static const QRegularExpression plain(QRegularExpression::anchoredPattern(QStringLiteral("[A-Za-z0-9_-]+")));
    return plain.match(s).hasMatch();
}

QString workspaceKey(const QString &workspaceId)
{
    if (workspaceId.isEmpty() || isPlainName(workspaceId))
        return workspaceId;
    const QByteArray hash = QCryptographicHash::hash(workspaceId.toUtf8(), QCryptographicHash::Sha1).toHex();
    return QStringLiteral("h-") + QString::fromLatin1(hash.left(16));
}

} // namespace mirantepages
