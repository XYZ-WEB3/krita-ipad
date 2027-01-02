/*
 * SPDX-FileCopyrightText: 2026 LibrePaint contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <QTest>

#include <recovery/KisAutoSaveRecoveryDialog.h>

#include <QCheckBox>
#include <QLabel>

class KisDocumentAutoSaveRecoveryDialogTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void keepsRecoverableFilesSelectedUntilTheyAreDiscarded();
    void togglesRecoverableFilesFromVisibleItems();
    void unsavedPicturesHaveNoTechnicalNames();
};

void KisDocumentAutoSaveRecoveryDialogTest::keepsRecoverableFilesSelectedUntilTheyAreDiscarded()
{
    const QList<Krita::Document::KisDocumentAutoSaveFile> files{
        {QStringLiteral("first-autosave.kra"), {}, {}, {}},
        {QStringLiteral("second-autosave.kra"), {}, {}, {}},
    };
    KisAutoSaveRecoveryDialog dialog(files);

    QCOMPARE(dialog.recoverableFiles(),
             QStringList({QStringLiteral("first-autosave.kra"), QStringLiteral("second-autosave.kra")}));

    dialog.slotDeleteAll();

    QVERIFY(dialog.recoverableFiles().isEmpty());
    QVERIFY(dialog.deleteAllRequested());
}

void KisDocumentAutoSaveRecoveryDialogTest::togglesRecoverableFilesFromVisibleItems()
{
    const QList<Krita::Document::KisDocumentAutoSaveFile> files{
        {QStringLiteral("first-autosave.kra"), {}, {}, {}},
        {QStringLiteral("second-autosave.kra"), {}, {}, {}},
    };
    KisAutoSaveRecoveryDialog dialog(files);
    dialog.show();

    QTRY_COMPARE_WITH_TIMEOUT(dialog.findChildren<QCheckBox *>().size(), 2, 1000);
    const QList<QCheckBox *> checkBoxes = dialog.findChildren<QCheckBox *>();
    for (QCheckBox *checkBox : checkBoxes) {
        QVERIFY(checkBox->isChecked());
        checkBox->setChecked(false);
    }

    QVERIFY(dialog.recoverableFiles().isEmpty());
    QVERIFY(!dialog.deleteAllRequested());
}

void KisDocumentAutoSaveRecoveryDialogTest::unsavedPicturesHaveNoTechnicalNames()
{
    const QString technicalName = QStringLiteral(".librepaint-565-document_0-autosave.kra");
    KisAutoSaveRecoveryDialog dialog({{technicalName, {}, {}, {}}, {QStringLiteral(".portrait.kra-autosave.kra"), {}, {}, {}}});
    dialog.show();

    QTRY_COMPARE_WITH_TIMEOUT(dialog.findChildren<QCheckBox *>().size(), 2, 1000);
    QStringList texts;
    for (const QLabel *label : dialog.findChildren<QLabel *>()) {
        texts.append(label->text());
    }
    QVERIFY(!texts.contains(technicalName));
    QVERIFY(texts.contains(QStringLiteral("portrait.kra")));
    QVERIFY(dialog.recoverableFiles().contains(technicalName));
}

QTEST_MAIN(KisDocumentAutoSaveRecoveryDialogTest)

#include "kis_document_autosave_recovery_dialog_test.moc"
