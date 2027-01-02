/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisTouchNewPictureDialog.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

#include <klocalizedstring.h>

namespace
{
constexpr int MaximumExtent = 16384;
constexpr int ControlHeight = 44;
constexpr int ControlRadius = 12;
constexpr int CardHeight = 122;
constexpr int CardRadius = 16;
constexpr int WideWindow = 700;
constexpr int HalfWindow = 500;
constexpr int BytesPerPixel = 4;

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
    layout->addWidget(createLabel(windowTitle(), 26, QFont::Bold, this));

    // The fields are at the top, where the screen keyboard does not cover them.
    auto *sizeRow = new QHBoxLayout;
    sizeRow->setSpacing(10);
    m_width = createSizeEdit(QStringLiteral("new-picture-width"), i18nc("Size of a picture", "Width"), initial.size.width());
    m_height = createSizeEdit(QStringLiteral("new-picture-height"), i18nc("Size of a picture", "Height"), initial.size.height());
    sizeRow->addWidget(createLabel(m_width->accessibleName(), 15, QFont::Normal, this));
    sizeRow->addWidget(m_width, 1);
    sizeRow->addSpacing(6);
    sizeRow->addWidget(createLabel(m_height->accessibleName(), 15, QFont::Normal, this));
    sizeRow->addWidget(m_height, 1);
    auto *turn = new Pill(i18nc("Swap the width and the height of the picture", "Turn"), Pill::NoSample, this);
    turn->setObjectName(QStringLiteral("new-picture-turn"));
    connect(turn, &QAbstractButton::clicked, this, [this] {
        setSize(picture().size.transposed());
    });
    sizeRow->addSpacing(6);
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
    auto *grid = new QGridLayout;
    grid->setSpacing(10);
    const int windowWidth = parent ? parent->window()->width() : WideWindow;
    const int columns = windowWidth >= WideWindow ? 4 : windowWidth >= HalfWindow ? 3 : 2;
    for (int i = 0; i < m_presets.size(); ++i) {
        grid->addWidget(m_presets.at(i).card, i / columns, i % columns);
        grid->setColumnStretch(i % columns, 1);
    }
    layout->addLayout(grid);

    auto *backgroundRow = new QHBoxLayout;
    backgroundRow->setSpacing(10);
    backgroundRow->addWidget(createLabel(i18nc("Background of a new picture", "Background"), 15, QFont::Normal, this));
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
    // Room for the warning, so that the dialog does not change its size.
    m_information->setMinimumHeight(3 * QFontMetrics(m_information->font()).height());
    m_information->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    layout->addWidget(m_information);

    auto *answers = new QDialogButtonBox(this);
    QPushButton *create = answers->addButton(i18nc("Create a new picture", "Create"), QDialogButtonBox::AcceptRole);
    create->setObjectName(QStringLiteral("new-picture-create"));
    create->setDefault(true);
    m_create = create;
    QPushButton *cancel = answers->addButton(i18nc("Close the window without a new picture", "Cancel"), QDialogButtonBox::RejectRole);
    cancel->setAutoDefault(false);
    QPushButton *all = answers->addButton(i18nc("Open the window with templates and color spaces", "Templates and Color…"),
                                          QDialogButtonBox::ResetRole);
    all->setObjectName(QStringLiteral("new-picture-all-settings"));
    all->setAutoDefault(false);
    connect(answers, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(answers, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(all, &QAbstractButton::clicked, this, [this] {
        m_allSettingsRequested = true;
        reject();
    });
    layout->addWidget(answers);

    for (QLineEdit *edit : {m_width, m_height}) {
        connect(edit, &QLineEdit::textChanged, this, &KisTouchNewPictureDialog::updateState);
    }
    updateState();
    // Without this the keyboard would open together with the dialog.
    create->setFocus();

    const int available = parent ? parent->window()->width() - 32 : 760;
    setFixedWidth(qMin(available, 760));
}

KisTouchNewPictureDialog::Picture KisTouchNewPictureDialog::picture() const
{
    return {QSize(m_width->text().toInt(), m_height->text().toInt()), m_pixelsPerInch, m_transparent->isChecked()};
}

bool KisTouchNewPictureDialog::allSettingsRequested() const
{
    return m_allSettingsRequested;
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
    edit->setMinimumWidth(72);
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
    for (const Preset &preset : std::as_const(m_presets)) {
        preset.card->setChecked(preset.size == size);
    }

    const bool valid = !size.isEmpty() && size.width() <= MaximumExtent && size.height() <= MaximumExtent;
    m_create->setEnabled(valid);
    if (!valid) {
        m_information->setText(i18n("The width and the height can be from 1 to %1 pixels.", MaximumExtent));
        return;
    }

    const qint64 layer = qint64(size.width()) * size.height() * BytesPerPixel;
    QString text = i18n("One layer takes up to %1 of memory.",
                        QLocale().formattedDataSize(layer, 0, QLocale::DataSizeTraditionalFormat));
    if (layer * 3 > m_memoryLimit) {
        text += QLatin1Char(' ')
            + i18n("This size is too large for smooth work on this device. Choose fewer pixels, or expect delays and gigabytes of temporary files.");
    }
    m_information->setText(text);
}
