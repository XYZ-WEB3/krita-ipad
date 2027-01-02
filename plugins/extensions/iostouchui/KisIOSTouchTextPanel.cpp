/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchTextPanel.h"

#include "KisIOSTouchControls.h"

#include <KisKineticScroller.h>
#include <KisResourceModel.h>
#include <KisResourceTypes.h>
#include <KoSvgText.h>
#include <canvas/kis_canvas_resource_provider.h>

#include <QFont>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPainter>
#include <QSortFilterProxyModel>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <cmath>

#include <klocalizedstring.h>

using namespace KisIOSTouch;

namespace
{
constexpr qreal MinimumSize = 4.0;
constexpr qreal MaximumSize = 400.0;
/// Each change of the size becomes a part of the undo history of the text.
constexpr int SizeInterval = 100;
constexpr int BoldWeight = 700;
constexpr int NormalWeight = 400;
enum StyleOption { Bold, Italic, Underline };

class FontDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        return QSize(120, RowHeight + 4);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QRectF row = QRectF(option.rect).adjusted(0, 1, 0, -1);
        const bool current = index.data(Qt::DisplayRole).toString() == currentFont;
        painter->setPen(Qt::NoPen);
        painter->setBrush(current ? Colors::tint()
                                  : (option.state & QStyle::State_Selected ? Colors::strongFill() : Colors::group()));
        painter->drawRoundedRect(row, 12, 12);
        painter->setPen(Colors::text());
        painter->setFont(KisIOSTouch::font(option.widget, 16));
        const QRectF area = row.adjusted(12, 0, -12, 0);
        painter->drawText(area,
                          Qt::AlignVCenter | Qt::AlignLeft,
                          painter->fontMetrics().elidedText(index.data(Qt::DisplayRole).toString(),
                                                            Qt::ElideRight,
                                                            int(area.width())));
        painter->restore();
    }

    QString currentFont;
};

/// The value that the text shows, also if it only inherits it.
QVariant shownValue(const KoSvgTextPropertyData &data, KoSvgTextProperties::PropertyId id)
{
    return data.commonProperties.hasProperty(id) ? data.commonProperties.property(id)
                                                 : data.inheritedProperties.propertyOrDefault(id);
}
}

KisIOSTouchTextPanel::KisIOSTouchTextPanel(KisCanvasResourceProvider *provider, QWidget *parent)
    : QWidget(parent)
    , m_provider(provider)
    , m_pages(new QStackedWidget(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_pages);
    m_propertiesPage = createProperties();
    m_pages->addWidget(m_propertiesPage);

    m_sizeTimer.setSingleShot(true);
    connect(&m_sizeTimer, &QTimer::timeout, this, &KisIOSTouchTextPanel::applySize);
    connect(m_provider, &KisCanvasResourceProvider::sigTextPropertiesChanged, this, &KisIOSTouchTextPanel::sync);
    connect(m_provider, &KisCanvasResourceProvider::sigCharacterPropertiesChanged, this, &KisIOSTouchTextPanel::sync);
}

KisIOSTouchTextPanel::~KisIOSTouchTextPanel() = default;

QWidget *KisIOSTouchTextPanel::createProperties()
{
    auto *page = new QWidget(m_pages);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    layout->addWidget(createCaption(
        i18n("Tap the canvas and type. To change only a part of the text, select it first. The text has the current color."),
        page));

    m_font = new WideButton(QString(), page);
    connect(m_font, &QAbstractButton::clicked, this, &KisIOSTouchTextPanel::showFonts);
    layout->addWidget(m_font);

    m_size = new TrackSlider(Qt::Horizontal, i18n("Text Size"), page);
    connect(m_size, &TrackSlider::positionChanged, this, [this](qreal position) {
        m_size->setValueText(i18nc("The size of text in points", "%1 pt", qRound(positionToSize(position))));
        if (!m_sizeTimer.isActive()) {
            m_sizeTimer.start(SizeInterval);
        }
    });
    layout->addWidget(m_size);

    m_style = new OptionStrip(i18n("Text Style"), page);
    connect(m_style, &OptionStrip::activated, this, [this](int option) {
        const KoSvgTextPropertyData text = data();
        switch (option) {
        case Bold: {
            const bool bold = shownValue(text, KoSvgTextProperties::FontWeightId).toInt() >= BoldWeight;
            change(KoSvgTextProperties::FontWeightId, bold ? NormalWeight : BoldWeight);
            break;
        }
        case Italic: {
            const auto style = shownValue(text, KoSvgTextProperties::FontStyleId).value<KoSvgText::CssFontStyleData>();
            change(KoSvgTextProperties::FontStyleId,
                   QVariant::fromValue(KoSvgText::CssFontStyleData(
                       style.style == QFont::StyleNormal ? QFont::StyleItalic : QFont::StyleNormal)));
            break;
        }
        case Underline: {
            auto lines = shownValue(text, KoSvgTextProperties::TextDecorationLineId).value<KoSvgText::TextDecorations>();
            lines ^= KoSvgText::DecorationUnderline;
            change(KoSvgTextProperties::TextDecorationLineId, QVariant::fromValue(lines));
            break;
        }
        }
    });
    layout->addWidget(m_style);

    m_alignment = new SegmentedControl({i18nc("Alignment of text", "Start"),
                                        i18nc("Alignment of text", "Center"),
                                        i18nc("Alignment of text", "End")},
                                       page);
    m_alignment->setAccessibleName(i18n("Text Alignment"));
    connect(m_alignment, &SegmentedControl::activated, this, [this](int index) {
        // A single line follows the anchor, text in a shape follows the alignment.
        constexpr KoSvgText::TextAnchor Anchors[] = {KoSvgText::AnchorStart, KoSvgText::AnchorMiddle, KoSvgText::AnchorEnd};
        constexpr KoSvgText::TextAlign Alignments[] = {KoSvgText::AlignStart, KoSvgText::AlignCenter, KoSvgText::AlignEnd};
        KoSvgTextPropertyData text = m_provider->textPropertyData();
        text.commonProperties.setProperty(KoSvgTextProperties::TextAnchorId, Anchors[index]);
        text.commonProperties.setProperty(KoSvgTextProperties::TextAlignAllId, Alignments[index]);
        text.tristate.remove(KoSvgTextProperties::TextAnchorId);
        text.tristate.remove(KoSvgTextProperties::TextAlignAllId);
        m_provider->setTextPropertyData(text);
    });
    layout->addWidget(m_alignment);

    auto *everything = new WideButton(i18n("All Text Properties…"), page);
    connect(everything, &QAbstractButton::clicked, this, &KisIOSTouchTextPanel::everyPropertyRequested);
    layout->addWidget(everything);
    auto *options = new WideButton(i18n("All Options of the Tool…"), page);
    connect(options, &QAbstractButton::clicked, this, &KisIOSTouchTextPanel::toolOptionsRequested);
    layout->addWidget(options);
    layout->addStretch(1);
    return page;
}

QWidget *KisIOSTouchTextPanel::createFonts()
{
    auto *page = new QWidget(m_pages);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto *back = new WideButton(i18n("Back to the Text Properties"), page);
    connect(back, &QAbstractButton::clicked, this, &KisIOSTouchTextPanel::showProperties);
    layout->addWidget(back);

    m_search = new QLineEdit(page);
    m_search->setPlaceholderText(i18n("Search Fonts"));
    m_search->setAccessibleName(m_search->placeholderText());
    m_search->setClearButtonEnabled(true);
    m_search->setFixedHeight(40);
    m_search->setFont(KisIOSTouch::font(this, 16));
    m_search->setInputMethodHints(Qt::ImhNoPredictiveText);
    m_search->setStyleSheet(QStringLiteral(
        "QLineEdit { background: rgba(120, 120, 128, 61); color: white; border: 0; border-radius: 12px;"
        " padding: 0 10px; selection-background-color: #0a84ff; }"));
    layout->addWidget(m_search);

    m_fontModel = new QSortFilterProxyModel(this);
    m_fontModel->setSourceModel(new KisResourceModel(ResourceType::FontFamilies, m_fontModel));
    m_fontModel->setFilterKeyColumn(KisAbstractResourceModel::Name);
    m_fontModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_fontModel->setSortCaseSensitivity(Qt::CaseInsensitive);
    m_fontModel->sort(KisAbstractResourceModel::Name);
    connect(m_search, &QLineEdit::textChanged, m_fontModel, &QSortFilterProxyModel::setFilterFixedString);

    m_fonts = new QListView(page);
    prepareScrollArea(m_fonts);
    m_fonts->setModel(m_fontModel);
    m_fonts->setModelColumn(KisAbstractResourceModel::Name);
    m_fonts->setItemDelegate(new FontDelegate(m_fonts));
    m_fonts->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_fonts->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_fonts->setUniformItemSizes(true);
    m_fonts->setFocusPolicy(Qt::NoFocus);
    KisKineticScroller::createPreconfiguredScroller(m_fonts);
    connect(m_fonts, &QListView::clicked, this, [this](const QModelIndex &index) {
        const QString family = index.data(Qt::DisplayRole).toString();
        if (!family.isEmpty()) {
            change(KoSvgTextProperties::FontFamiliesId, QStringList {family});
            showProperties();
        }
    });
    layout->addWidget(m_fonts, 1);
    return page;
}

void KisIOSTouchTextPanel::showFonts()
{
    if (!m_fonts) {
        m_pages->addWidget(createFonts());
    }
    m_search->clear();
    const QString current = shownValue(data(), KoSvgTextProperties::FontFamiliesId).toStringList().value(0);
    static_cast<FontDelegate *>(m_fonts->itemDelegate())->currentFont = current;
    m_pages->setCurrentIndex(1);
    const QModelIndexList found = m_fontModel->match(m_fontModel->index(0, KisAbstractResourceModel::Name),
                                                     Qt::DisplayRole,
                                                     current,
                                                     1,
                                                     Qt::MatchFixedString);
    if (!current.isEmpty() && !found.isEmpty()) {
        m_fonts->scrollTo(found.constFirst(), QAbstractItemView::PositionAtCenter);
    } else {
        m_fonts->scrollToTop();
    }
    updateGeometry();
    Q_EMIT contentChanged();
}

void KisIOSTouchTextPanel::showProperties()
{
    m_pages->setCurrentWidget(m_propertiesPage);
    sync();
    updateGeometry();
    Q_EMIT contentChanged();
}

bool KisIOSTouchTextPanel::showsFonts() const
{
    return m_pages->currentWidget() != m_propertiesPage;
}

int KisIOSTouchTextPanel::heightForWidth(int width) const
{
    return showsFonts() ? 600 : m_propertiesPage->layout()->totalHeightForWidth(width);
}

QSize KisIOSTouchTextPanel::sizeHint() const
{
    return QSize(240, heightForWidth(qMax(240, width())));
}

void KisIOSTouchTextPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    sync();
}

qreal KisIOSTouchTextPanel::positionToSize(qreal position)
{
    // Small sizes get most of the slider.
    return MinimumSize * std::pow(MaximumSize / MinimumSize, qBound(0.0, position, 1.0));
}

qreal KisIOSTouchTextPanel::sizeToPosition(qreal size)
{
    return std::log(qBound(MinimumSize, size, MaximumSize) / MinimumSize) / std::log(MaximumSize / MinimumSize);
}

bool KisIOSTouchTextPanel::editsSelection() const
{
    const KoSvgTextPropertyData characters = m_provider->characterTextPropertyData();
    return characters.enabled && characters.spanSelection;
}

KoSvgTextPropertyData KisIOSTouchTextPanel::data() const
{
    return editsSelection() ? m_provider->characterTextPropertyData() : m_provider->textPropertyData();
}

void KisIOSTouchTextPanel::change(KoSvgTextProperties::PropertyId id, const QVariant &value)
{
    KoSvgTextPropertyData text = data();
    text.commonProperties.setProperty(id, value);
    text.tristate.remove(id);
    if (editsSelection()) {
        m_provider->setCharacterPropertyData(text);
    } else {
        m_provider->setTextPropertyData(text);
    }
    sync();
}

void KisIOSTouchTextPanel::applySize()
{
    change(KoSvgTextProperties::FontSizeId,
           QVariant::fromValue(KoSvgText::CssLengthPercentage(qRound(positionToSize(m_size->position())))));
}

void KisIOSTouchTextPanel::sync()
{
    if (!isVisible()) {
        return;
    }
    const KoSvgTextPropertyData text = data();

    const QString family = shownValue(text, KoSvgTextProperties::FontFamiliesId).toStringList().value(0);
    m_font->setText(family.isEmpty() ? i18n("Choose a Font…") : i18nc("The font of the text", "Font: %1", family));

    if (!m_size->isDragging() && !m_sizeTimer.isActive()) {
        const auto size = shownValue(text, KoSvgTextProperties::FontSizeId).value<KoSvgText::CssLengthPercentage>();
        if (size.unit == KoSvgText::CssLengthPercentage::Absolute) {
            m_size->setPosition(sizeToPosition(size.value));
            m_size->setValueText(i18nc("The size of text in points", "%1 pt", qRound(size.value)));
        } else {
            m_size->setValueText(QString());
        }
    }

    const auto style = shownValue(text, KoSvgTextProperties::FontStyleId).value<KoSvgText::CssFontStyleData>();
    const auto lines = shownValue(text, KoSvgTextProperties::TextDecorationLineId).value<KoSvgText::TextDecorations>();
    OptionStrip::Option bold;
    bold.name = i18nc("Style of text", "Bold");
    bold.checked = shownValue(text, KoSvgTextProperties::FontWeightId).toInt() >= BoldWeight;
    OptionStrip::Option italic;
    italic.name = i18nc("Style of text", "Italic");
    italic.checked = style.style != QFont::StyleNormal;
    OptionStrip::Option underline;
    underline.name = i18nc("Style of text", "Underline");
    underline.checked = lines.testFlag(KoSvgText::DecorationUnderline);
    m_style->setOptions({bold, italic, underline});

    const KoSvgTextPropertyData paragraph = m_provider->textPropertyData();
    switch (KoSvgText::TextAnchor(shownValue(paragraph, KoSvgTextProperties::TextAnchorId).toInt())) {
    case KoSvgText::AnchorStart:
        m_alignment->setCurrentIndex(0);
        break;
    case KoSvgText::AnchorMiddle:
        m_alignment->setCurrentIndex(1);
        break;
    case KoSvgText::AnchorEnd:
        m_alignment->setCurrentIndex(2);
        break;
    }
}
