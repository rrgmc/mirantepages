#pragma once

// The part of HostRegistration that differs between systems. Each system
// defines these functions in HostRegistration_<system>.cpp; mp_add_library
// builds only the files of the system it builds for.

#include <QCoreApplication>
#include <QString>

namespace mirantepages::platform::hostregistration {

inline QString translate(const char *text) { return QCoreApplication::translate("HostRegistration", text); }

inline void setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}

// Whether the system's file names ignore case, so two spellings of the host's
// path name the same file.
bool pathsIgnoreCase();

// The registry key that names the manifest: the one set, else Chrome's key for
// the host. Empty on systems without a registry.
QString registryKey(const QString &setKey, const QString &hostName);

// The manifest that Chrome would read: on Windows the file the registry key
// names, elsewhere the file in the manifest folder.
QString foundManifestPath(const QString &registryKey, const QString &manifestPath);

// Points the registry key at the manifest. Does nothing where Chrome reads
// the manifest folder instead.
bool writeRegistryKey(const QString &registryKey, const QString &manifestPath, QString *error);

// Deletes the registry key; a missing key is a success. Does nothing where
// Chrome reads the manifest folder instead.
bool deleteRegistryKey(const QString &registryKey, QString *error);

// The folder where Chrome looks for the manifests of the user's hosts.
QString defaultManifestFolder();

} // namespace mirantepages::platform::hostregistration
