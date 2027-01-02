/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "../KisStorageCleanup.h"

#include <QTemporaryDir>
#include <QTest>

class KisStorageCleanupTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void removesSwapFilesAndOldTemporaryFiles();
    void keepsTheNewestBackupsWithinTheLimit();
    void keepsTheNewestBackupEvenAboveTheLimit();

private:
    static void writeFile(const QString &path, int size, const QDateTime &time)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray(size, 'x'));
        file.flush();
        QVERIFY(file.setFileTime(time, QFileDevice::FileModificationTime));
    }
};

void KisStorageCleanupTest::removesSwapFilesAndOldTemporaryFiles()
{
    QTemporaryDir directory;
    const QDir dir(directory.path());
    const QDateTime now = QDateTime::currentDateTime();
    writeFile(dir.filePath("KRITA_SWAP_FILE_abcdef"), 100, now);
    writeFile(dir.filePath(".old.kra"), 10, now.addDays(-8));
    writeFile(dir.filePath(".new.kra"), 10, now.addDays(-1));

    QCOMPARE(KisStorageCleanup::removeStaleTemporaryFiles(directory.path(), 7, now), qint64(110));
    QCOMPARE(dir.entryList(QDir::Files | QDir::Hidden), QStringList(".new.kra"));
}

void KisStorageCleanupTest::keepsTheNewestBackupsWithinTheLimit()
{
    QTemporaryDir directory;
    const QDir dir(directory.path());
    const QDateTime now = QDateTime::currentDateTime();
    writeFile(dir.filePath("a.kra~"), 40, now.addDays(-3));
    writeFile(dir.filePath("b.kra~"), 40, now.addDays(-2));
    writeFile(dir.filePath("c.kra~"), 40, now.addDays(-1));
    writeFile(dir.filePath(".picture.kra-autosave.kra"), 500, now.addDays(-9));

    QCOMPARE(KisStorageCleanup::limitBackupFiles(directory.path(), 100), qint64(40));
    QVERIFY(!dir.exists("a.kra~"));
    QVERIFY(dir.exists("b.kra~"));
    QVERIFY(dir.exists("c.kra~"));
    QVERIFY(dir.exists(".picture.kra-autosave.kra"));
}

void KisStorageCleanupTest::keepsTheNewestBackupEvenAboveTheLimit()
{
    QTemporaryDir directory;
    const QDir dir(directory.path());
    const QDateTime now = QDateTime::currentDateTime();
    writeFile(dir.filePath("a.kra~"), 40, now.addDays(-2));
    writeFile(dir.filePath("b.kra~"), 400, now.addDays(-1));

    KisStorageCleanup::limitBackupFiles(directory.path(), 100);
    QCOMPARE(dir.entryList(QDir::Files), QStringList("b.kra~"));
}

QTEST_GUILESS_MAIN(KisStorageCleanupTest)

#include "KisStorageCleanupTest.moc"
