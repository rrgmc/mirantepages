#include "ui/DragData.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaEnum>
#include <QMimeData>
#include <QSet>

// Both formats are compact JSON: a row is {"kind": "Task", "id": "<id>"},
// with the kind's enum key, "more": ["<id>", ...] when several rows are
// dragged, and "parent": "<id>" for the focus tab group of FocusItem rows; Inbox entries are an array of ids. The data
// may come from another app instance, so reading checks every field.

namespace mirantepages::dragdata {

namespace {

const QString kKind = QStringLiteral("kind");
const QString kId = QStringLiteral("id");
const QString kMore = QStringLiteral("more");
const QString kParent = QStringLiteral("parent");

QMetaEnum kindEnum() { return QMetaEnum::fromType<SidebarModel::Kind>(); }

// The JSON in data under mimeType; a null document when there is none or it
// does not parse.
QJsonDocument readJson(const QMimeData *data, const QString &mimeType)
{
    if (data == nullptr || !data->hasFormat(mimeType))
        return {};
    return QJsonDocument::fromJson(data->data(mimeType));
}

} // namespace

QString rowMimeType() { return QStringLiteral("application/x-mirantepages-row"); }
QString inboxMimeType() { return QStringLiteral("application/x-mirantepages-inbox"); }

QMimeData *makeRow(const Row &row)
{
    QJsonObject json{
        {kKind, QString::fromLatin1(kindEnum().valueToKey(static_cast<int>(row.kind)))},
        {kId, row.id},
    };
    if (!row.more.isEmpty())
        json.insert(kMore, QJsonArray::fromStringList(row.more));
    if (!row.parentId.isEmpty())
        json.insert(kParent, row.parentId);
    auto *data = new QMimeData;
    data->setData(rowMimeType(), QJsonDocument(json).toJson(QJsonDocument::Compact));
    return data;
}

QMimeData *makeInbox(const QStringList &entryIds)
{
    auto *data = new QMimeData;
    data->setData(inboxMimeType(), QJsonDocument(QJsonArray::fromStringList(entryIds)).toJson(QJsonDocument::Compact));
    return data;
}

std::optional<Row> readRow(const QMimeData *data)
{
    const QJsonDocument json = readJson(data, rowMimeType());
    if (!json.isObject())
        return std::nullopt;
    const QJsonObject object = json.object();
    const QJsonValue kind = object.value(kKind);
    const QJsonValue id = object.value(kId);
    if (!kind.isString() || !id.isString() || id.toString().isEmpty())
        return std::nullopt;
    bool known = false;
    const int value = kindEnum().keyToValue(kind.toString().toLatin1().constData(), &known);
    if (!known)
        return std::nullopt;
    Row row(static_cast<SidebarModel::Kind>(value), id.toString());
    const QJsonValue parent = object.value(kParent);
    if (!parent.isUndefined()) {
        if (!parent.isString())
            return std::nullopt;
        row.parentId = parent.toString();
    }
    // The other rows, without repeats; any that is not an id makes the whole
    // drag damaged.
    const QJsonValue more = object.value(kMore);
    if (!more.isUndefined()) {
        if (!more.isArray())
            return std::nullopt;
        QSet<QString> seen{row.id};
        for (const QJsonValue &other : more.toArray()) {
            if (!other.isString() || other.toString().isEmpty())
                return std::nullopt;
            if (!seen.contains(other.toString())) {
                seen.insert(other.toString());
                row.more.append(other.toString());
            }
        }
    }
    return row;
}

QStringList readInbox(const QMimeData *data)
{
    const QJsonDocument json = readJson(data, inboxMimeType());
    if (!json.isArray())
        return {};
    QStringList ids;
    QSet<QString> seen;
    for (const QJsonValue &value : json.array()) {
        // Any entry that is not an id makes the whole drag damaged.
        if (!value.isString() || value.toString().isEmpty())
            return {};
        const QString id = value.toString();
        if (!seen.contains(id)) {
            seen.insert(id);
            ids.append(id);
        }
    }
    return ids;
}

} // namespace mirantepages::dragdata
