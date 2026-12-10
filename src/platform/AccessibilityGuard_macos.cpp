// The macOS implementation of AccessibilityGuard.h. It replaces the class
// method +[QMacAccessibilityElement elementWithId:] of Qt's Cocoa plugin with
// one that first checks the element's interface, and otherwise calls Qt's.
//
// Qt's -initWithId:role:, which elementWithId: calls, does this for a table
// cell (qcocoaaccessibilityelement.mm, Qt 6.10.3):
//
//     QAccessibleInterface *table = cell->table();
//     Q_ASSERT(table);
//     QAccessibleTableInterface *tableInterface = table->tableInterface();
//
// Q_ASSERT does nothing in a release build. Qt WebEngine's cell can return a
// null table(), and the last line then reads address 0. The code after it
// indexes arrays with the cell's row and column, also checked only by
// Q_ASSERT. All of Qt's own callers create an element through elementWithId:,
// except the rows and cells that a table element makes for itself, which have
// a role and skip that code.
#include "platform/AccessibilityGuard.h"

#include <QAccessible>
#include <QtGlobal>

#include <objc/runtime.h>

#include <cstdlib>
#include <cstring>
#include <type_traits>

namespace mirantepages::platform {

namespace {

using ElementWithId = id (*)(id, SEL, QAccessible::Id);

// Qt's own implementation, once the guard is installed.
ElementWithId qtElementWithId = nullptr;

// Whether Qt's -initWithId:role: would crash on the interface. It checks what
// that code checks, in the same order, and no more. For a table cell, Qt uses
// the cell's table without checking it, then indexes the table's rows and the
// row's cells with the cell's position; a position outside the table, such as
// the -1 of a collapsed cell or a pending relayout, throws NSRangeException.
bool qtWouldCrash(QAccessible::Id axid)
{
    QAccessibleInterface *iface = QAccessible::accessibleInterface(axid);
    if (!iface || iface->tableInterface())
        return false;
    QAccessibleTableCellInterface *cell = iface->tableCellInterface();
    if (!cell)
        return false;
    QAccessibleInterface *table = cell->table();
    if (!table)
        return true;
    QAccessibleTableInterface *tableInterface = table->tableInterface();
    if (!tableInterface)
        return false;
    const int row = cell->rowIndex();
    const int column = cell->columnIndex();
    return row < 0 || column < 0 || row >= tableInterface->rowCount() || column >= tableInterface->columnCount();
}

id guardedElementWithId(id self, SEL command, QAccessible::Id axid)
{
    // No element, as Qt returns for an id of 0. Qt's callers, and AppKit,
    // take a missing element as the end of the hierarchy. An element Qt has
    // already made for the cell is not returned either until the cell is
    // whole again, since Qt's cache of elements is private.
    if (axid && qtWouldCrash(axid))
        return nullptr;
    return qtElementWithId(self, command, axid);
}

// Whether the method takes the arguments that guardedElementWithId expects:
// self, the selector and an unsigned int, QAccessible::Id.
bool hasExpectedArguments(Method method)
{
    if (method_getNumberOfArguments(method) != 3)
        return false;
    char *type = method_copyArgumentType(method, 2);
    const bool isUnsigned = type && std::strcmp(type, "I") == 0;
    std::free(type);
    char *result = method_copyReturnType(method);
    const bool returnsObject = result && std::strcmp(result, "@") == 0;
    std::free(result);
    return isUnsigned && returnsObject;
}

} // namespace

bool installAccessibilityGuard()
{
    static_assert(std::is_same_v<QAccessible::Id, unsigned int>);
    if (qtElementWithId)
        return true;
    // The class is in Qt's Cocoa plugin, which only the cocoa platform loads.
    Class elementClass = objc_getClass("QMacAccessibilityElement");
    if (!elementClass)
        return false;
    Method method = class_getClassMethod(elementClass, sel_registerName("elementWithId:"));
    if (!method || !hasExpectedArguments(method)) {
        qWarning("Qt's QMacAccessibilityElement has changed; the accessibility guard is not installed. "
                 "See docs/external-bugs.md.");
        return false;
    }
    qtElementWithId = reinterpret_cast<ElementWithId>(
        method_setImplementation(method, reinterpret_cast<IMP>(&guardedElementWithId)));
    return qtElementWithId != nullptr;
}

} // namespace mirantepages::platform
