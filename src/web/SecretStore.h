#pragma once

#include <QString>

#include <functional>

namespace mirantepages {

// A key store of text values by key. KeychainStore is the system's;
// tests use FakeSecretStore. done is always called later, never before the
// call returns. See docs/plans/m8-plugins-network.md#secretstore-and-keychainstore.
class SecretStore {
public:
    enum class Status { Ok, NotFound, Unavailable };
    struct Result {
        Status status = Status::Ok;
        QString value;    // read only
        QString detail;   // for the log, when Unavailable
    };
    using Done = std::function<void(const Result &)>;

    virtual ~SecretStore() = default;
    virtual void read(const QString &key, Done done) = 0;
    virtual void write(const QString &key, const QString &value, Done done) = 0;
    virtual void remove(const QString &key, Done done) = 0;   // NotFound when there was none
};

} // namespace mirantepages
