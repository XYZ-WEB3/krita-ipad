/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisTouchNewPictureDialog.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QScroller>
#include <QVBoxLayout>

#include <klocalizedstring.h>

namespace
{
constexpr int MaximumExtent = 16384;
constexpr int ControlHeight = 44;
constexpr int ControlRadius = 12;
constexpr int CardHeight = 122;
constexpr int CardRadius = 16;
constexpr int CardSpacing = 10;
constexpr int WindowMargin = 32;
constexpr int MaximumWidth = 760;
constexpr int WideWindow = 700;
constexpr int HalfWindow = 500;
constexpr qreal PrintResolution = 300.0;

QColor tint()
{
    return QColor(10, 132, 255);
}

QColor withOpacity(QColor color, qreal opacity)
{
    color.setAlphaF(float(opacity));
    return color;
}

QFont sizedFont(const QWidget *widget, int pixelSize, QFont::Weight weight = QFont::Normal)
{
    QFont font = widget->font();
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    return font;
}

QString sizeText(const QSize &size)
{
    return QStringLiteral("%1 × %2").arg(size.width()).arg(size.height());
}

/// A rounded background that shows the state of a button.
void paintBackground(QPainter &painter, const QAbstractButton *button, qreal radius)
{
    const QColor text = button->palette().color(QPalette::WindowText);
    const bool chosen = button->isChecked();
    const qreal opacity = (chosen ? 0.24 : 0.09) + (button->isDown() ? 0.1 : 0.0);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(chosen ? QPen(tint(), 2) : button->hasFocus() ? QPen(withOpacity(text, 0.5), 1) : QPen(Qt::NoPen));
    painter.setBrush(withOpacity(chosen ? tint() : text, opacity));
    painter.drawRoundedRect(QRectF(button->rect()).adjusted(1, 1, -1, -1), radius, radius);
}

/// A common size: the shape of the picture, its name and its pixels.
class SizeCard final : public QAbstractButton
{
public:
    SizeCard(const QString &name, const QSize &size, QWidget *parent)
        : QAbstractButton(parent)
        , m_name(name)
        , m_size(size)
    {
        setAccessibleName(name + QStringLiteral(", ") + sizeText(size));
        setCheckable(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override
    {
        return QSize(150, CardHeight);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        paintBackground(painter, this, CardRadius);

        const QColor color = palette().color(QPalette::WindowText);
        const QRect shapeArea(0, 14, width(), 48);
        const QSizeF shape = QSizeF(m_size).scaled(QSizeF(64, shapeArea.height()), Qt::KeepAspectRatio);
        QRectF picture(QPointF(), shape);
        picture.moveCenter(QRectF(shapeArea).center());
        painter.setPen(QPen(withOpacity(color, 0.85), 1.5));
        painter.setBrush(withOpacity(color, 0.12));
        painter.drawRoundedRect(picture, 3, 3);

        const QRect name(8, 70, width() - 16, 20);
        const QFont nameFont = sizedFont(this, 15, QFont::DemiBold);
        painter.setFont(nameFont);
        painter.setPen(color);
        painter.drawText(name, Qt::AlignCenter, QFontMetrics(nameFont).elidedText(m_name, Qt::ElideRight, name.width()));
        painter.setFont(sizedFont(this, 13));
        painter.setPen(withOpacity(color, 0.65));
        painter.drawText(name.translated(0, 20), Qt::AlignCenter, sizeText(m_size));
    }

private:
    // Not the text of the button, where KDE would mark a shortcut with "&".
    QString m_name;
    QSize m_size;
};

/// A small button with a text, and a sample of the background before it.
class Pill final : public QAbstractButton
{
public:
    enum Sample { NoSample, White, Transparent };

    Pill(const QString &text, Sample sample, QWidget *parent)
        : QAbstractButton(parent)
        , m_label(text)
        , m_sample(sample)
    {
        setAccessibleName(text);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }

    void setLabel(const QString &label)
    {
        m_label = label;
        updateGeometry();
        update();
    }

    QSize sizeHint() const override
    {
        const int text = QFontMetrics(sizedFont(this, 15, QFont::Medium)).horizontalAdvance(m_label);
        return QSize(text + 32 + sampleWidth(), ControlHeight);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        paintBackground(painter, this, ControlRadius);

        const QRectF sample(16, (height() - 20) / 2.0, 20, 20);
        if (m_sample != NoSample) {
            painter.setPen(QPen(withOpacity(palette().color(QPalette::WindowText), 0.5), 1));
            painter.setBrush(Qt::white);
            painter.drawEllipse(sample);
        }
        if (m_sample == Transparent) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QBrush(QColor(120, 120, 120), Qt::Dense4Pattern));
            painter.drawEllipse(sample.adjusted(1, 1, -1, -1));
        }

        painter.setFont(sizedFont(this, 15, QFont::Medium));
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(rect().adjusted(16 + sampleWidth(), 0, -16, 0), Qt::AlignCenter, m_label);
    }

private:
    int sampleWidth() const
    {
        return m_sample == NoSample ? 0 : 28;
    }

    QString m_label;
    Sample m_sample;
};

QLabel *createLabel(const QString &text, int pixelSize, QFont::Weight weight, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(sizedFont(label, pixelSize, weight));
    return label;
}
}

KisTouchNewPictureDialog::KisTouchNewPictureDialog(const Picture &initial,
                                                   const QSize &screenSize,
                                                   qint64 memoryLimit,
                                                   QWidget *parent)
    : QDialog(parent)
    , m_pixelsPerInch(initial.pixelsPerInch)
    , m_memoryLimit(memoryLimit)
{
    // The touch style paints the dialog as a rounded card.
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowTitle(i18nc("Title of the window that creates a picture", "New Picture"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(14);
    auto *all = new Pill(i18nc("Open the window with templates and color spaces", "Templates and Color Profile…"), Pill::NoSample, this);
    all->setObjectName(QStringLiteral("new-picture-all-settings"));
    connect(all, &QAbstractButton::clicked, this, [this] {
        m_allSettingsRequested = true;
        reject();
    });
    m_allSettings = all;
    auto *titleRow = new QHBoxLayout;
    m_title = createLabel(windowTitle(), 26, QFont::Bold, this);
    titleRow->addWidget(m_title);
    titleRow->addStretch();
    titleRow->addWidget(all);
    layout->addLayout(titleRow);

    // The fields are at the top, where the screen keyboard does not cover them.
    auto *sizeRow = new QHBoxLayout;
    m_sizeRow = sizeRow;
    m_width = createSizeEdit(QStringLiteral("new-picture-width"), i18nc("Size of a picture", "Width"), initial.size.width());
    m_height = createSizeEdit(QStringLiteral("new-picture-height"), i18nc("Size of a picture", "Height"), initial.size.height());
    m_sizeLabels = {createLabel(m_width->accessibleName(), 15, QFont::Normal, this),
                    createLabel(m_height->accessibleName(), 15, QFont::Normal, this)};
    sizeRow->addWidget(m_sizeLabels.constFirst());
    sizeRow->addWidget(m_width, 1);
    sizeRow->addWidget(m_sizeLabels.constLast());
    sizeRow->addWidget(m_height, 1);
    auto *turn = new Pill(i18nc("Swap the width and the height of the picture", "Swap"), Pill::NoSample, this);
    turn->setObjectName(QStringLiteral("new-picture-turn"));
    connect(turn, &QAbstractButton::clicked, this, [this] {
        setSize(picture().size.transposed());
    });
    m_turn = turn;
    sizeRow->addWidget(turn);
    layout->addLayout(sizeRow);

    addPreset(QStringLiteral("screen"), i18nc("Size of a new picture", "Screen"), screenSize, 264);
    addPreset(QStringLiteral("square"), i18nc("Size of a new picture", "Square"), QSize(2048, 2048), 300);
    addPreset(QStringLiteral("a4"), i18nc("Size of a new picture", "A4 Sheet"), QSize(2480, 3508), 300);
    addPreset(QStringLiteral("a3"), i18nc("Size of a new picture", "A3 Sheet"), QSize(3508, 4961), 300);
    addPreset(QStringLiteral("postcard"), i18nc("Size of a new picture", "Postcard"), QSize(1748, 1240), 300);
    addPreset(QStringLiteral("hd"), i18nc("Size of a new picture", "Full HD"), QSize(1920, 1080), 72);
    addPreset(QStringLiteral("uhd"), i18nc("Size of a new picture", "4K Video"), QSize(3840, 2160), 72);
    addPreset(QStringLiteral("story"), i18nc("Size of a new picture", "Phone Story"), QSize(1080, 1920), 72);
    // The cards scroll in a window that is too low for all of them.
    auto *cards = new QWidget;
    m_grid = new QGridLayout(cards);
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setSpacing(CardSpacing);
    m_cards = new QScrollArea(this);
    m_cards->setFrameShape(QFrame::NoFrame);
    m_cards->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_cards->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_cards->setWidgetResizable(true);
    m_cards->setFocusPolicy(Qt::NoFocus);
    m_cards->setWidget(cards);
    m_cards->viewport()->setAutoFillBackground(false);
    cards->setAutoFillBackground(false);
    layout->addWidget(m_cards);

    auto *backgroundRow = new QHBoxLayout;
    backgroundRow->setSpacing(10);
    m_backgroundLabel = createLabel(i18nc("Background of a new picture", "Background"), 15, QFont::Normal, this);
    backgroundRow->addWidget(m_backgroundLabel);
    auto *white = new Pill(i18nc("Background of a new picture", "White"), Pill::White, this);
    m_transparent = new Pill(i18nc("Background of a new picture", "Transparent"), Pill::Transparent, this);
    m_transparent->setObjectName(QStringLiteral("new-picture-transparent"));
    auto *backgrounds = new QButtonGroup(this);
    for (QAbstractButton *button : {static_cast<QAbstractButton *>(white), m_transparent}) {
        button->setCheckable(true);
        backgrounds->addButton(button);
        backgroundRow->addWidget(button);
    }
    (initial.transparent ? m_transparent : white)->setChecked(true);
    backgroundRow->addStretch();
    layout->addLayout(backgroundRow);

    m_information = createLabel(QString(), 13, QFont::Normal, this);
    m_information->setObjectName(QStringLiteral("new-picture-information"));
    m_information->setWordWrap(true);
    m_information->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    layout->addWidget(m_information);

    auto *answers = new QDialogButtonBox(this);
    QPushButton *create = answers->addButton(i18nc("Create a new picture", "Create"), QDialogButtonBox::AcceptRole);
    create->setObjectName(QStringLiteral("new-picture-create"));
    create->setDefault(true);
    m_create = create;
    QPushButton *cancel = answers->addButton(i18nc("Close the window without a new picture", "Cancel"), QDialogButtonBox::RejectRole);
    cancel->setAutoDefault(false);
    connect(answers, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(answers, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(answers);

    for (QLineEdit *edit : {m_width, m_height}) {
        connect(edit, &QLineEdit::textEdited, this, [this] {
            // The resolution of a video must not stay with another size.
            const Preset *preset = findPreset(picture().size);
            m_pixelsPerInch = preset ? preset->pixelsPerInch : PrintResolution;
        });
        connect(edit, &QLineEdit::textChanged, this, &KisTouchNewPictureDialog::updateState);
    }
    updateState();
    // Without this the keyboard would open together with the dialog.
    create->setFocus();

    if (parent) {
        parent->window()->installEventFilter(this);
    }
    fitWindow();
}

void KisTouchNewPictureDialog::setColorSpace(const QString &name, int pixelSize)
{
    m_colorSpaceName = name;
    m_pixelSize = qMax(1, pixelSize);
    updateState();
}

KisTouchNewPictureDialog::Picture KisTouchNewPictureDialog::picture() const
{
    return {QSize(m_width->text().toInt(), m_height->text().toInt()), m_pixelsPerInch, m_transparent->isChecked()};
}

bool KisTouchNewPictureDialog::allSettingsRequested() const
{
    return m_allSettingsRequested;
}

bool KisTouchNewPictureDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Resize && parentWidget() && watched == parentWidget()->window()) {
        fitWindow();
    }
    return QDialog::eventFilter(watched, event);
}

void KisTouchNewPictureDialog::mousePressEvent(QMouseEvent *event)
{
    // A tap beside the fields closes the screen keyboard.
    m_create->setFocus();
    QDialog::mousePressEvent(event);
}

void KisTouchNewPictureDialog::fitWindow()
{
    const QWidget *window = parentWidget() ? parentWidget()->window() : nullptr;
    const QSize available = window ? window->size() - QSize(WindowMargin, WindowMargin) : QSize(MaximumWidth, QWIDGETSIZE_MAX);
    const int windowWidth = available.width() + WindowMargin;
    const int columns = windowWidth >= WideWindow ? 4 : windowWidth >= HalfWindow ? 3 : 2;
    const bool narrow = windowWidth < HalfWindow;

    for (const Preset &preset : std::as_const(m_presets)) {
        m_grid->removeWidget(preset.card);
    }
    for (int i = 0; i < m_presets.size(); ++i) {
        m_grid->addWidget(m_presets.at(i).card, i / columns, i % columns);
    }
    for (int column = 0; column < 4; ++column) {
        m_grid->setColumnStretch(column, column < columns ? 1 : 0);
    }

    const int margin = narrow ? 16 : 24;
    layout()->setContentsMargins(margin, 22, margin, 22);
    m_title->setFont(sizedFont(m_title, narrow ? 20 : 26, QFont::Bold));
    m_sizeRow->setSpacing(narrow ? 5 : 12);
    for (QLabel *label : std::as_const(m_sizeLabels)) {
        label->setFont(sizedFont(label, narrow ? 13 : 15));
    }
    m_backgroundLabel->setVisible(!narrow);

    const QString arrows = QStringLiteral("⇄");
    static_cast<Pill *>(m_turn)->setLabel(narrow ? arrows : arrows + QLatin1Char(' ') + m_turn->accessibleName());
    static_cast<Pill *>(m_allSettings)->setLabel(windowWidth < WideWindow ? i18nc("Open the window with more settings", "Settings…") : m_allSettings->accessibleName());
    // Room for the warning, so that the dialog does not change its size.
    m_information->setFixedHeight((narrow ? 7 : windowWidth < WideWindow ? 5 : 4) * (QFontMetrics(m_information->font()).lineSpacing() + 1));

    const int width = qMin(available.width(), MaximumWidth);
    const int rows = (int(m_presets.size()) + columns - 1) / columns;
    const int cardsHeight = rows * CardHeight + (rows - 1) * CardSpacing;
    m_cards->setFixedHeight(cardsHeight);
    const auto neededHeight = [this, width] {
        layout()->invalidate();
        return layout()->hasHeightForWidth() ? layout()->totalHeightForWidth(width) : layout()->totalSizeHint().height();
    };
    int height = neededHeight();
    if (height > available.height()) {
        // Half of a card at the edge shows that there are more.
        constexpr int Row = CardHeight + CardSpacing;
        const int room = cardsHeight - (height - available.height());
        const int wholeRows = (room - CardHeight / 2) / Row;
        m_cards->setFixedHeight(qMax(CardHeight, wholeRows > 0 ? wholeRows * Row + CardHeight / 2 : room));
        height = neededHeight();
        QScroller::grabGesture(m_cards->viewport(), QScroller::LeftMouseButtonGesture);
    } else {
        QScroller::ungrabGesture(m_cards->viewport());
    }
    setFixedSize(width, height);
    if (window && isVisible()) {
        move(window->geometry().center() - rect().center());
    }
}

const KisTouchNewPictureDialog::Preset *KisTouchNewPictureDialog::findPreset(const QSize &size) const
{
    // A card keeps its choice when the picture is turned, unless another one has that size.
    for (const QSize &wanted : {size, size.transposed()}) {
        for (const Preset &preset : m_presets) {
            if (preset.size == wanted) {
                return &preset;
            }
        }
    }
    return nullptr;
}

void KisTouchNewPictureDialog::addPreset(const QString &id, const QString &name, const QSize &size, qreal pixelsPerInch)
{
    auto *card = new SizeCard(name, size, this);
    card->setObjectName(QStringLiteral("new-picture-size-") + id);
    m_presets.append({card, size, pixelsPerInch});
    connect(card, &QAbstractButton::clicked, this, [this, size, pixelsPerInch] {
        m_pixelsPerInch = pixelsPerInch;
        setSize(size);
    });
}

QLineEdit *KisTouchNewPictureDialog::createSizeEdit(const QString &id, const QString &name, int value)
{
    auto *edit = new QLineEdit(QString::number(value), this);
    edit->setObjectName(id);
    edit->setAccessibleName(name);
    edit->setInputMethodHints(Qt::ImhDigitsOnly);
    edit->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[1-9][0-9]{0,4}")), edit));
    edit->setAlignment(Qt::AlignCenter);
    edit->setFixedHeight(ControlHeight);
    edit->setMinimumWidth(54);
    const QColor text = palette().color(QPalette::WindowText);
    const auto rgba = [&text](int alpha) {
        return QStringLiteral("rgba(%1, %2, %3, %4)").arg(text.red()).arg(text.green()).arg(text.blue()).arg(alpha);
    };
    edit->setStyleSheet(QStringLiteral("QLineEdit { font-size: 17px; color: %1; background: %2; border: 1px solid transparent; border-radius: %3px; }"
                                       "QLineEdit:focus { border-color: %4; }")
                            .arg(rgba(255), rgba(24), QString::number(ControlRadius), tint().name()));
    return edit;
}

void KisTouchNewPictureDialog::setSize(const QSize &size)
{
    m_width->setText(QString::number(size.width()));
    m_height->setText(QString::number(size.height()));
    updateState();
}

void KisTouchNewPictureDialog::updateState()
{
    const QSize size = picture().size;
    const Preset *chosen = findPreset(size);
    for (const Preset &preset : std::as_const(m_presets)) {
        preset.card->setChecked(&preset == chosen);
    }

    const bool valid = !size.isEmpty() && size.width() <= MaximumExtent && size.height() <= MaximumExtent;
    m_create->setEnabled(valid);
    if (!valid) {
        m_information->setText(i18n("The width and the height can be from 1 to %1 pixels.", MaximumExtent));
        return;
    }

    const qint64 layer = qint64(size.width()) * size.height() * m_pixelSize;
    const qint64 layers = m_memoryLimit / layer;
    QString text = i18nc("Color space and resolution of a new picture", "%1 · %2 pixels per inch", m_colorSpaceName, qRound(m_pixelsPerInch))
        + QLatin1Char('\n') + (layers > 100 ? i18n("There is enough memory for more than 100 layers.")
                                          : i18n("There is enough memory for this many layers: %1.", qMax<qint64>(1, layers)));
    if (layer * 3 > m_memoryLimit) {
        text += QLatin1Char(' ')
            + i18n("This size is too large for smooth work on this device. Choose fewer pixels, or expect delays and gigabytes of temporary files.");
    }
    m_information->setText(text);
}
