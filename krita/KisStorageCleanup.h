/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_STORAGE_CLEANUP_H
#define KIS_STORAGE_CLEANUP_H

/*
 * Removes what earlier runs left in the private directories of the iPadOS
 * application. The system can end the application at any time, and then no
 * destructor deletes the temporary files. The header uses no iOS type, so the
 * test of this contract runs on every platform.
 */

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace KisStorageCleanup
{

/// Deletes the swap files of earlier runs, and every other temporary file
/// that is older than the given number of days. Returns the freed bytes.
/// Only valid before this process creates a swap file of its own.
inline qint64 removeStaleTemporaryFiles(const QString &directory, int keepDays, const QDateTime &now)
{
    qint64 freed = 0;
    const QFileInfoList files = QDir(directory).entryInfoList(QDir::Files | QDir::Hidden | QDir::NoSymLinks);
    for (const QFileInfo &file : files) {
        const bool isSwap = file.fileName().startsWith(QLatin1String("KRITA_SWAP_FILE_"));
        if (!isSwap && file.lastModified().daysTo(now) < keepDays) {
            continue;
        }
        const qint64 size = file.size();
        if (QFile::remove(file.absoluteFilePath())) {
            freed += size;
        }
    }
    return freed;
}

/// Keeps the newest backup copies that fit into the limit together, and always
/// the newest one. Returns the freed bytes.
inline qint64 limitBackupFiles(const QString &directory, qint64 maximumBytes)
{
    qint64 freed = 0;
    qint64 kept = 0;
    bool isNewest = true;
    const QFileInfoList files = QDir(directory).entryInfoList({QStringLiteral("*~")},
                                                              QDir::Files | QDir::Hidden | QDir::NoSymLinks,
                                                              QDir::Time);
    for (const QFileInfo &file : files) {
        const qint64 size = file.size();
        if (isNewest || kept + size <= maximumBytes) {
            kept += size;
        } else if (QFile::remove(file.absoluteFilePath())) {
            freed += size;
        }
        isNewest = false;
    }
    return freed;
}

}

#endif // KIS_STORAGE_CLEANUP_H
