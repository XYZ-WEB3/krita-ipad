/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_TOUCH_NEW_PICTURE_DIALOG_H
#define KIS_TOUCH_NEW_PICTURE_DIALOG_H

#include <QDialog>
#include <QList>
#include <QSize>

class QAbstractButton;
class QLabel;
class QLineEdit;

/**
 * Asks for the size and the background of a new picture on a touch screen. The
 * common sizes are cards. Templates and color spaces stay in the full dialog,
 * which the user can ask for.
 */
class KisTouchNewPictureDialog : public QDialog
{
    Q_OBJECT
public:
    struct Picture {
        QSize size;
        qreal pixelsPerInch {300.0};
        bool transparent {false};
    };

    /**
     * @param initial the picture that the dialog offers at first
     * @param screenSize the size of the screen in pixels
     * @param memoryLimit the memory for all layers in bytes
     */
    KisTouchNewPictureDialog(const Picture &initial, const QSize &screenSize, qint64 memoryLimit, QWidget *parent = nullptr);

    Picture picture() const;
    /// The user closed the dialog to open the one with all settings.
    bool allSettingsRequested() const;

private:
    struct Preset {
        QAbstractButton *card;
        QSize size;
        qreal pixelsPerInch;
    };

    void addPreset(const QString &id, const QString &name, const QSize &size, qreal pixelsPerInch);
    QLineEdit *createSizeEdit(const QString &id, const QString &name, int value);
    void setSize(const QSize &size);
    void updateState();

    QList<Preset> m_presets;
    QLineEdit *m_width {nullptr};
    QLineEdit *m_height {nullptr};
    QLabel *m_information {nullptr};
    QAbstractButton *m_transparent {nullptr};
    QAbstractButton *m_create {nullptr};
    qreal m_pixelsPerInch;
    qint64 m_memoryLimit;
    bool m_allSettingsRequested {false};
};

#endif // KIS_TOUCH_NEW_PICTURE_DIALOG_H
