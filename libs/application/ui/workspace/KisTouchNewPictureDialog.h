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
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QScrollArea;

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

    /// The color space that the picture gets, for the information below the cards.
    void setColorSpace(const QString &name, int pixelSize);

    Picture picture() const;
    /// The user closed the dialog to open the one with all settings.
    bool allSettingsRequested() const;

    bool eventFilter(QObject *watched, QEvent *event) override;

protected:
    void mousePressEvent(QMouseEvent *event) override;

private:
    struct Preset {
        QAbstractButton *card;
        QSize size;
        qreal pixelsPerInch;
    };

    void addPreset(const QString &id, const QString &name, const QSize &size, qreal pixelsPerInch);
    QLineEdit *createSizeEdit(const QString &id, const QString &name, int value);
    void setSize(const QSize &size);
    /// Fits the dialog in the window below it, which the user can turn and resize.
    void fitWindow();
    const Preset *findPreset(const QSize &size) const;
    void updateState();

    QList<Preset> m_presets;
    QLabel *m_title {nullptr};
    QHBoxLayout *m_sizeRow {nullptr};
    QList<QLabel *> m_sizeLabels;
    QLabel *m_backgroundLabel {nullptr};
    QGridLayout *m_grid {nullptr};
    QScrollArea *m_cards {nullptr};
    QAbstractButton *m_turn {nullptr};
    QAbstractButton *m_allSettings {nullptr};
    QLineEdit *m_width {nullptr};
    QLineEdit *m_height {nullptr};
    QLabel *m_information {nullptr};
    QAbstractButton *m_transparent {nullptr};
    QAbstractButton *m_create {nullptr};
    qreal m_pixelsPerInch;
    qint64 m_memoryLimit;
    QString m_colorSpaceName {QStringLiteral("RGB")};
    int m_pixelSize {4};
    bool m_allSettingsRequested {false};
};

#endif // KIS_TOUCH_NEW_PICTURE_DIALOG_H
