// Adapted from mirante-core src/core/FileWriter.cpp.
#include "core/FileWriter.h"

// T0 stubs. Task T1 implements these.

namespace mirantepages {

struct FileWriter::Private {
};

FileWriter::FileWriter(const QString &, QObject *parent) : QObject(parent), d(std::make_unique<Private>()) {}
FileWriter::~FileWriter() = default;

void FileWriter::setDelay(int) {}
void FileWriter::schedule(const QString &, std::optional<QByteArray>) {}
void FileWriter::flush() {}
bool FileWriter::pending() const { return false; }
bool FileWriter::isOwnWrite(const QString &, const QByteArray &) const { return false; }

} // namespace mirantepages
