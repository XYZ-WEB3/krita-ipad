/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_TEXT_PANEL_H
#define KIS_IOS_TOUCH_TEXT_PANEL_H

#include <KoSvgTextPropertyData.h>

#include <QTimer>
#include <QWidget>

class KisCanvasResourceProvider;
class QLineEdit;
class QListView;
class QSortFilterProxyModel;
class QStackedWidget;

namespace KisIOSTouch
{
class OptionStrip;
class SegmentedControl;
class TrackSlider;
class WideButton;
}

/// The most used properties of text: the font, its size, the style and the alignment.
class KisIOSTouchTextPanel final : public QWidget
{
    Q_OBJECT
public:
    explicit KisIOSTouchTextPanel(KisCanvasResourceProvider *provider, QWidget *parent = nullptr);
    ~KisIOSTouchTextPanel() override;

    void showProperties();
    /// The list of fonts needs a high panel.
    bool showsFonts() const;

    QSize sizeHint() const override;
    /// The captions wrap, so the height depends on the width.
    int heightForWidth(int width) const override;

    /// The size of the text in points for a position of the slider, and back.
    static qreal positionToSize(qreal position);
    static qreal sizeToPosition(qreal size);

Q_SIGNALS:
    /// The panel with every property of the text was requested.
    void everyPropertyRequested();
    /// The options of the text tool were requested.
    void toolOptionsRequested();
    void contentChanged();

protected:
    void showEvent(QShowEvent *event) override;

private:
    QWidget *createProperties();
    QWidget *createFonts();
    void showFonts();
    void sync();
    bool editsSelection() const;
    KoSvgTextPropertyData data() const;
    void change(KoSvgTextProperties::PropertyId id, const QVariant &value);
    void applySize();

    KisCanvasResourceProvider *m_provider;
    QStackedWidget *m_pages;
    QWidget *m_propertiesPage {nullptr};
    KisIOSTouch::WideButton *m_font {nullptr};
    KisIOSTouch::TrackSlider *m_size {nullptr};
    KisIOSTouch::OptionStrip *m_style {nullptr};
    KisIOSTouch::SegmentedControl *m_alignment {nullptr};
    QLineEdit *m_search {nullptr};
    QListView *m_fonts {nullptr};
    QSortFilterProxyModel *m_fontModel {nullptr};
    QTimer m_sizeTimer;
};

#endif // KIS_IOS_TOUCH_TEXT_PANEL_H
