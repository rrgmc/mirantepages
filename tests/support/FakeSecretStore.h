#pragma once

#include "web/SecretStore.h"

#include <QHash>
#include <QString>
#include <QTimer>

namespace mirantepages {

// A SecretStore in memory, so tests need no system key store. Every answer
// comes on a later turn of the event loop, as the real store's do. Header
// only: tests/support/*.cpp build with Qt Core alone. See
// docs/plans/m8-plugins-network.md#tests-and-the-key-store.
class FakeSecretStore : public SecretStore {
public:
    QHash<QString, QString> values;
    bool unavailable = false;   // every call answers Unavailable
    int calls = 0;              // read, write and remove

    void read(const QString &key, Done done) override
    {
        ++calls;
        Result result;
        if (unavailable)
            result.status = Status::Unavailable;
        else if (!values.contains(key))
            result.status = Status::NotFound;
        else
            result.value = values.value(key);
        answer(result, std::move(done));
    }

    void write(const QString &key, const QString &value, Done done) override
    {
        ++calls;
        Result result;
        if (unavailable)
            result.status = Status::Unavailable;
        else
            values.insert(key, value);
        answer(result, std::move(done));
    }

    void remove(const QString &key, Done done) override
    {
        ++calls;
        Result result;
        if (unavailable)
            result.status = Status::Unavailable;
        else if (!values.remove(key))
            result.status = Status::NotFound;
        answer(result, std::move(done));
    }

private:
    static void answer(Result result, Done done)
    {
        if (result.status == Status::Unavailable)
            result.detail = QStringLiteral("FakeSecretStore is unavailable.");
        QTimer::singleShot(0, [result, done = std::move(done)] {
            if (done)
                done(result);
        });
    }
};

} // namespace mirantepages
