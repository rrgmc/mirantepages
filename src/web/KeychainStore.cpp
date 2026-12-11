#include "web/KeychainStore.h"

#include <qtkeychain/keychain.h>

namespace mirantepages {

// Skeleton: part B of docs/plans/m8-plugins-network.md implements this. The
// include proves that QtKeychain builds and links.

KeychainStore::KeychainStore(QString service) : m_service(std::move(service)) {}

void KeychainStore::read(const QString &key, Done done)
{
    (void)key;
    (void)done;
    (void)&QKeychain::isAvailable;
}

void KeychainStore::write(const QString &key, const QString &value, Done done)
{
    (void)key;
    (void)value;
    (void)done;
}

void KeychainStore::remove(const QString &key, Done done)
{
    (void)key;
    (void)done;
}

} // namespace mirantepages
