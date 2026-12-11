#pragma once

#include "web/SecretStore.h"

#include <QString>

namespace mirantepages {

// The system's key store through QtKeychain, under one service name: macOS
// Keychain, Windows Credential Manager, Secret Service or KWallet on Linux.
// Its insecure fallback stays off. See decision 0074 and
// docs/plans/m8-plugins-network.md#secretstore-and-keychainstore.
class KeychainStore : public SecretStore {
public:
    explicit KeychainStore(QString service);   // main.cpp: "Mirante Pages plugins"

    void read(const QString &key, Done done) override;
    void write(const QString &key, const QString &value, Done done) override;
    void remove(const QString &key, Done done) override;

private:
    QString m_service;
};

} // namespace mirantepages
