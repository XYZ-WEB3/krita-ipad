/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchToolOptions.h"

#include "KisIOSTouchControls.h"

#include <KisAngleSelector.h>
#include <KisKineticScroller.h>
#include <KisOptionButtonStrip.h>
#include <KisOptionCollectionWidget.h>
#include <KoColor.h>
#include <KoCompositeOpIds.h>
#include <KoCompositeOpRegistry.h>
#include <KoGroupButton.h>
#include <KoID.h>
#include <kis_cmb_composite.h>
#include <kis_color_button.h>
#include <kis_color_label_selector_widget.h>
#include <kis_double_parse_spin_box.h>
#include <kis_int_parse_spin_box.h>
#include <kis_slider_spin_box.h>
#include <nodes/kis_node_view_color_scheme.h>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTextDocumentFragment>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include <klocalizedstring.h>

using namespace KisIOSTouch;

namespace
{
const char SecondaryOption[] = "secondaryOption";
/// More names, or longer ones, do not fit side by side.
constexpr int MaximumSegments = 4;
constexpr int MaximumSegmentLength = 13;

QString plainName(QString text)
{
    text = KLocalizedString::removeAcceleratorMarker(text).trimmed();
    while (text.endsWith(QLatin1Char(':'))) {
        text.chop(1);
        text = text.trimmed();
    }
    // A tablet has no such keys.
    static const QRegularExpression Key(QStringLiteral("\\s*\\((Alt|Ctrl|Shift)\\)$"));
    return text.remove(Key);
}

QString toolTipName(const QWidget *widget)
{
    QString text = widget->toolTip();
    if (Qt::mightBeRichText(text)) {
        text = QTextDocumentFragment::fromHtml(text).toPlainText();
    }
    return plainName(text.section(QLatin1Char('\n'), 0, 0));
}

/// Hidden by the tool, and not because the whole option widget is hidden.
bool isHiddenByTool(const QWidget *widget)
{
    return widget->testAttribute(Qt::WA_WState_ExplicitShowHide) && widget->testAttribute(Qt::WA_WState_Hidden);
}

bool isExclusive(const QAbstractButton *button)
{
    return button->isCheckable() && (button->autoExclusive() || (button->group() && button->group()->exclusive()));
}

/// The spin boxes of the application replace the functions of their base classes.
void setNumber(QAbstractSpinBox *spinBox, qreal value)
{
    if (auto *slider = qobject_cast<KisSliderSpinBox *>(spinBox)) {
        slider->setValue(qRound(value));
    } else if (auto *realSlider = qobject_cast<KisDoubleSliderSpinBox *>(spinBox)) {
        realSlider->setValue(value);
    } else if (auto *parser = qobject_cast<KisIntParseSpinBox *>(spinBox)) {
        parser->setValue(qRound(value), true);
    } else if (auto *realParser = qobject_cast<KisDoubleParseSpinBox *>(spinBox)) {
        realParser->setValue(value, true);
    } else if (auto *integer = qobject_cast<QSpinBox *>(spinBox)) {
        integer->setValue(qRound(value));
    } else if (auto *real = qobject_cast<QDoubleSpinBox *>(spinBox)) {
        real->setValue(value);
    }
}

/// The color of an option. A tap opens the color dialog.
class ColorRow final : public QAbstractButton
{
public:
    ColorRow(const QString &name, QWidget *parent)
        : QAbstractButton(parent)
    {
        setAccessibleName(name);
        setFixedHeight(RowHeight + 4);
    }

    void setColor(const QColor &color)
    {
        m_color = color;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(isDown() ? Colors::strongFill() : Colors::group());
        painter.drawRoundedRect(rect(), 14, 14);
        painter.setOpacity(isEnabled() ? 1.0 : 0.4);
        painter.setPen(Colors::text());
        painter.setFont(KisIOSTouch::font(this, 15));
        painter.drawText(rect().adjusted(12, 0, -60, 0), Qt::AlignVCenter | Qt::AlignLeft, accessibleName());
        painter.setPen(QPen(QColor(255, 255, 255, 90), 1.5));
        painter.setBrush(m_color);
        painter.drawEllipse(QRectF(width() - 12 - 30, (height() - 30) / 2.0, 30, 30));
    }

private:
    QColor m_color;
};

/// The color labels of layers as round switches.
class LabelRow final : public QWidget
{
public:
    LabelRow(KisColorLabelSelectorWidget *model, QWidget *parent)
        : QWidget(parent)
        , m_model(model)
        , m_colors(KisNodeViewColorScheme().allColorLabels())
    {
        setAccessibleName(i18n("Color Labels"));
        setFixedHeight(RowHeight);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Colors::group());
        painter.drawRoundedRect(rect(), 14, 14);
        if (!m_model) {
            return;
        }
        painter.setOpacity(isEnabled() ? 1.0 : 0.4);
        for (int i = 0; i < m_colors.size(); ++i) {
            const QPointF center((i + 0.5) * width() / m_colors.size(), height() / 2.0);
            // The first label stands for layers without a label.
            painter.setPen(i == 0 ? QPen(Colors::secondaryText(), 1.5) : QPen(Qt::NoPen));
            painter.setBrush(i == 0 ? QBrush(Qt::NoBrush) : QBrush(m_colors.at(i)));
            painter.drawEllipse(center, 10, 10);
            if (i == 0) {
                painter.drawLine(center + QPointF(-6, 6), center + QPointF(6, -6));
            }
            if (m_model->isButtonChecked(i)) {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(Colors::text(), 2.5));
                painter.drawEllipse(center, 14.5, 14.5);
            }
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        event->accept();
        m_pressed = labelAt(event->position());
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        event->accept();
        if (m_model && m_pressed >= 0 && m_pressed == labelAt(event->position())) {
            m_model->setButtonChecked(m_pressed, !m_model->isButtonChecked(m_pressed));
        }
        m_pressed = -1;
    }

private:
    int labelAt(const QPointF &point) const
    {
        if (!QRectF(rect()).contains(point) || m_colors.isEmpty()) {
            return -1;
        }
        return qBound(0, int(point.x() * m_colors.size() / width()), int(m_colors.size()) - 1);
    }

    QPointer<KisColorLabelSelectorWidget> m_model;
    QVector<QColor> m_colors;
    int m_pressed {-1};
};
}

KisIOSTouchToolOptions::KisIOSTouchToolOptions(QWidget *parent)
    : QWidget(parent)
    , m_area(new QScrollArea(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    prepareScrollArea(m_area);
    m_area->setWidgetResizable(true);
    KisKineticScroller::createPreconfiguredScroller(m_area);
    layout->setSpacing(8);
    layout->addWidget(m_area, 1);

    m_syncTimer.setSingleShot(true);
    connect(&m_syncTimer, &QTimer::timeout, this, &KisIOSTouchToolOptions::sync);
    m_rebuildTimer.setSingleShot(true);
    connect(&m_rebuildTimer, &QTimer::timeout, this, &KisIOSTouchToolOptions::rebuild);
    rebuild();
}

KisIOSTouchToolOptions::~KisIOSTouchToolOptions() = default;

void KisIOSTouchToolOptions::setOptionWidgets(const QList<QPointer<QWidget>> &widgets)
{
    if (widgets == m_roots && !m_rebuildTimer.isActive()) {
        sync();
        return;
    }
    m_roots = widgets;
    m_expanded = false;
    rebuild();
    m_area->verticalScrollBar()->setValue(0);
}

bool KisIOSTouchToolOptions::isComplete() const
{
    return m_complete;
}

int KisIOSTouchToolOptions::heightForWidth(int width) const
{
    const int footer = m_footer && !m_footer->isHidden() ? m_footer->sizeHint().height() + layout()->spacing() : 0;
    return (m_layout ? m_layout->totalHeightForWidth(width) : 0) + footer;
}

QSize KisIOSTouchToolOptions::sizeHint() const
{
    return QSize(240, heightForWidth(qMax(240, m_area->viewport()->width())));
}

void KisIOSTouchToolOptions::rebuild()
{
    m_rebuildTimer.stop();
    m_rows.clear();
    m_captions.clear();
    m_added.clear();
    m_label.clear();
    m_complete = true;
    if (QWidget *old = m_area->takeWidget()) {
        // One of its controls may have started the change.
        old->hide();
        old->deleteLater();
    }

    if (m_footer) {
        m_footer->hide();
        m_footer->deleteLater();
    }
    m_footer = new QWidget(this);
    auto *footerLayout = new QHBoxLayout(m_footer);
    footerLayout->setContentsMargins(0, 0, 0, 0);
    footerLayout->setSpacing(8);
    m_footer->hide();
    layout()->addWidget(m_footer);

    m_page = new QWidget;
    m_layout = new QVBoxLayout(m_page);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(8);
    beginSection(QString());
    for (const QPointer<QWidget> &root : std::as_const(m_roots)) {
        if (root) {
            addWidget(root, false);
            beginSection(QString());
        }
    }

    m_moreButton = new WideButton(QString(), m_page);
    connect(m_moreButton, &QAbstractButton::clicked, this, [this] {
        m_expanded = !m_expanded;
        sync();
    });
    m_layout->addWidget(m_moreButton);
    m_completeButton = new WideButton(i18n("All Options of the Tool…"), m_page);
    connect(m_completeButton, &QAbstractButton::clicked, this, &KisIOSTouchToolOptions::completeOptionsRequested);
    m_layout->addWidget(m_completeButton);
    m_layout->addStretch(1);
    m_page->setAutoFillBackground(false);
    m_area->setWidget(m_page);
    m_page->setAutoFillBackground(false);
    sync();
}

bool KisIOSTouchToolOptions::isShown(const QWidget *model) const
{
    for (const QWidget *widget = model; widget && !m_roots.contains(widget); widget = widget->parentWidget()) {
        if (isHiddenByTool(widget)) {
            return false;
        }
    }
    return true;
}

bool KisIOSTouchToolOptions::isUsable(const QWidget *model) const
{
    for (const QPointer<QWidget> &root : m_roots) {
        if (root && (root == model || root->isAncestorOf(model))) {
            return model->isEnabledTo(root);
        }
    }
    return model->isEnabled();
}

void KisIOSTouchToolOptions::sync()
{
    m_syncTimer.stop();
    QSet<int> shownSections;
    QSet<QWidget *> groups;
    QSet<QWidget *> shownGroups;
    bool secondary = false;
    for (const Row &row : std::as_const(m_rows)) {
        if (!row.control || !row.model) {
            continue;
        }
        if (row.update) {
            row.update();
        }
        const bool available = isShown(row.model);
        secondary |= available && row.secondary;
        const bool shown = available && (!row.secondary || m_expanded);
        row.control->setVisible(shown);
        row.control->setEnabled(isUsable(row.model));
        if (shown) {
            shownSections.insert(row.section);
        }
        if (auto *group = qobject_cast<SwitchGroup *>(row.control->parentWidget())) {
            groups.insert(group);
            if (shown) {
                shownGroups.insert(group);
            }
        }
    }
    for (QWidget *group : std::as_const(groups)) {
        group->setVisible(shownGroups.contains(group));
        group->update();
    }
    for (int i = 0; i < m_captions.size(); ++i) {
        if (m_captions.at(i)) {
            m_captions.at(i)->setVisible(shownSections.contains(i));
        }
    }
    m_moreButton->setText(m_expanded ? i18n("Fewer Options") : i18n("More Options"));
    m_moreButton->setVisible(secondary);
    m_completeButton->setVisible(!m_complete);
    updateGeometry();
    Q_EMIT contentChanged();
}

bool KisIOSTouchToolOptions::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::ShowToParent:
    case QEvent::HideToParent:
    case QEvent::EnabledChange:
    case QEvent::ToolTipChange:
        if (!m_syncTimer.isActive()) {
            m_syncTimer.start(0);
        }
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void KisIOSTouchToolOptions::watch(QWidget *model)
{
    for (QWidget *widget = model; widget && !m_roots.contains(widget); widget = widget->parentWidget()) {
        // A filter that is already installed is not installed twice.
        widget->installEventFilter(this);
    }
}

void KisIOSTouchToolOptions::addRow(QWidget *control, QWidget *model, bool secondary, const std::function<void()> &update)
{
    if (!qobject_cast<SwitchGroup *>(control->parentWidget())) {
        m_layout->addWidget(control);
        m_switches = nullptr;
    }
    watch(model);
    m_rows.append({control, model, update, secondary, int(m_captions.size()) - 1});
}

void KisIOSTouchToolOptions::beginSection(const QString &title)
{
    QLabel *caption = nullptr;
    if (!title.isEmpty()) {
        caption = createCaption(title, m_page);
        m_layout->addWidget(caption);
    }
    m_captions.append(caption);
    m_switches = nullptr;
    m_label.clear();
}

QString KisIOSTouchToolOptions::takeName(const QWidget *model, const QString &text)
{
    const QString label = std::exchange(m_label, QString());
    // Names like "x" say less than the description.
    for (const QString &name : {plainName(text), label, model->accessibleName()}) {
        if (name.size() > 2) {
            return name;
        }
    }
    const QString toolTip = toolTipName(model);
    return toolTip.isEmpty() ? label : toolTip;
}

void KisIOSTouchToolOptions::addLayout(QLayout *layout, bool secondary)
{
    struct Item {
        int row;
        int column;
        QLayoutItem *item;
    };
    QList<Item> items;
    const auto *grid = qobject_cast<QGridLayout *>(layout);
    const auto *form = qobject_cast<QFormLayout *>(layout);
    for (int i = 0; i < layout->count(); ++i) {
        Item item {i, 0, layout->itemAt(i)};
        if (grid) {
            int rowSpan = 0;
            int columnSpan = 0;
            grid->getItemPosition(i, &item.row, &item.column, &rowSpan, &columnSpan);
        } else if (form) {
            QFormLayout::ItemRole role = QFormLayout::LabelRole;
            form->getItemPosition(i, &item.row, &role);
            item.column = role == QFormLayout::FieldRole ? 1 : 0;
        }
        items.append(item);
    }
    // The items of a grid may be added in any order.
    std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
        return a.row != b.row ? a.row < b.row : a.column < b.column;
    });
    for (const Item &item : std::as_const(items)) {
        if (QWidget *widget = item.item->widget()) {
            addWidget(widget, secondary);
        } else if (QLayout *child = item.item->layout()) {
            addLayout(child, secondary);
        }
    }
}

void KisIOSTouchToolOptions::addWidget(QWidget *widget, bool secondary)
{
    if (!widget || m_added.contains(widget)) {
        return;
    }
    m_added.insert(widget);
    secondary |= widget->property(SecondaryOption).toBool();

    if (auto *section = qobject_cast<KisOptionCollectionWidgetWithHeader *>(widget)) {
        const auto *title = section->findChild<QLabel *>(QString(), Qt::FindDirectChildrenOnly);
        beginSection(title ? plainName(title->text()) : QString());
        addWidget(section->primaryWidget(), secondary);
        for (int i = 0; i < section->size(); ++i) {
            addWidget(section->widget(i), secondary);
        }
        beginSection(QString());
    } else if (auto *collection = qobject_cast<KisOptionCollectionWidget *>(widget)) {
        for (int i = 0; i < collection->size(); ++i) {
            addWidget(collection->widget(i), secondary);
        }
    } else if (auto *strip = qobject_cast<KisOptionButtonStrip *>(widget)) {
        QList<QAbstractButton *> buttons;
        const QList<KoGroupButton *> groupButtons = strip->buttons();
        for (KoGroupButton *button : groupButtons) {
            buttons.append(button);
        }
        addStrip(buttons, strip->exclusive(), secondary);
    } else if (auto *labels = qobject_cast<KisColorLabelSelectorWidget *>(widget)) {
        addColorLabels(labels, secondary);
    } else if (auto *angle = qobject_cast<KisAngleSelector *>(widget)) {
        addAngle(angle, secondary);
    } else if (auto *spinBox = qobject_cast<QAbstractSpinBox *>(widget)) {
        addSpinBox(spinBox, secondary);
    } else if (auto *modes = qobject_cast<KisCompositeOpComboBox *>(widget)) {
        addCompositeOps(modes, secondary);
    } else if (auto *comboBox = qobject_cast<QComboBox *>(widget)) {
        addComboBox(comboBox, secondary);
    } else if (auto *button = qobject_cast<QAbstractButton *>(widget)) {
        addButton(button, secondary);
    } else if (auto *buttonBox = qobject_cast<QDialogButtonBox *>(widget)) {
        const QList<QAbstractButton *> buttons = buttonBox->buttons();
        for (QAbstractButton *button : buttons) {
            addDialogButton(button);
        }
    } else if (auto *label = qobject_cast<QLabel *>(widget)) {
        m_label = plainName(Qt::mightBeRichText(label->text())
                                ? QTextDocumentFragment::fromHtml(label->text()).toPlainText()
                                : label->text());
    } else if (auto *pages = qobject_cast<QStackedWidget *>(widget)) {
        for (int i = 0; i < pages->count(); ++i) {
            addWidget(pages->widget(i), secondary);
        }
    } else if (qobject_cast<QAbstractItemView *>(widget)) {
        m_complete = false;
    } else if (auto *area = qobject_cast<QScrollArea *>(widget)) {
        addWidget(area->widget(), secondary);
    } else {
        const auto *group = qobject_cast<QGroupBox *>(widget);
        if (group) {
            beginSection(plainName(group->title()));
            if (group->isCheckable()) {
                m_complete = false;
            }
        }
        if (widget->layout()) {
            addLayout(widget->layout(), secondary);
        } else if (widget->focusPolicy() != Qt::NoFocus) {
            // An own kind of control.
            m_complete = false;
        }
        if (group) {
            beginSection(QString());
        }
    }
}

void KisIOSTouchToolOptions::addDialogButton(QAbstractButton *button)
{
    // The buttons that finish the work with the tool do not scroll away.
    auto *control = new WideButton(plainName(button->text()), m_footer);
    connect(control, &QAbstractButton::clicked, button, &QAbstractButton::click);
    m_footer->layout()->addWidget(control);
    m_footer->show();
    watch(button);
    m_rows.append({control, button, [button = QPointer<QAbstractButton>(button), control] {
                       if (button) {
                           control->setText(plainName(button->text()));
                       }
                   }, false, int(m_captions.size()) - 1});
}

void KisIOSTouchToolOptions::addButton(QAbstractButton *button, bool secondary)
{
    if (const auto *toolButton = qobject_cast<QToolButton *>(button); toolButton && toolButton->menu()) {
        m_complete = false;
        return;
    }
    if (qobject_cast<KisColorButton *>(button)) {
        addCommand(button, secondary);
        return;
    }

    const bool exclusive = isExclusive(button);
    if (!exclusive && button->isCheckable()) {
        addSwitch(button, secondary);
        return;
    }

    // Buttons that belong together become one control.
    QList<QAbstractButton *> buttons {button};
    if (exclusive && button->group()) {
        buttons = button->group()->buttons();
    } else if (exclusive || qobject_cast<QToolButton *>(button)) {
        buttons.clear();
        const QList<QAbstractButton *> siblings =
            button->parentWidget()->findChildren<QAbstractButton *>(QString(), Qt::FindDirectChildrenOnly);
        for (QAbstractButton *sibling : siblings) {
            const auto *toolButton = qobject_cast<QToolButton *>(sibling);
            if (sibling->group() == button->group() && isExclusive(sibling) == exclusive
                && sibling->isCheckable() == button->isCheckable()
                && (toolButton != nullptr) == (qobject_cast<QToolButton *>(button) != nullptr)
                && !(toolButton && toolButton->menu())) {
                buttons.append(sibling);
            }
        }
    }
    for (const QAbstractButton *one : std::as_const(buttons)) {
        m_added.insert(one);
    }
    if (buttons.size() == 1 && !exclusive) {
        addCommand(button, secondary);
    } else {
        addStrip(buttons, exclusive, secondary);
    }
}

void KisIOSTouchToolOptions::addStrip(const QList<QAbstractButton *> &buttons, bool choice, bool secondary)
{
    struct Item {
        QPointer<QAbstractButton> button;
        QString name;
    };
    QList<Item> items;
    bool icons = false;
    int longest = 0;
    for (QAbstractButton *button : buttons) {
        QString name = plainName(button->text());
        if (name.isEmpty()) {
            name = toolTipName(button);
        }
        if (name.isEmpty()) {
            m_complete = false;
            continue;
        }
        icons |= !button->icon().isNull();
        longest = qMax(longest, int(name.size()));
        items.append({button, name});
    }
    if (items.isEmpty()) {
        m_label.clear();
        return;
    }

    QWidget *model = items.constFirst().button->parentWidget();
    const QString name = std::exchange(m_label, QString());
    if (!icons && choice && (items.size() > MaximumSegments || longest > MaximumSegmentLength)) {
        // Long names do not fit side by side.
        QStringList names;
        for (const Item &item : std::as_const(items)) {
            names.append(item.name);
        }
        auto *row = new ChoiceRow(name.isEmpty() ? i18nc("The way in which a tool works", "Mode") : name, names, m_page);
        connect(row, &ChoiceRow::activated, this, [items](int index) {
            if (QAbstractButton *button = items.at(index).button; button && !button->isChecked()) {
                button->click();
            }
        });
        const auto update = [row, items] {
            for (int i = 0; i < items.size(); ++i) {
                if (items.at(i).button && items.at(i).button->isChecked()) {
                    row->setCurrentIndex(i);
                }
            }
        };
        addRow(row, items.constFirst().button, secondary, update);
        for (const Item &item : std::as_const(items)) {
            connect(item.button, &QAbstractButton::toggled, row, update);
        }
        return;
    }

    auto *strip = new OptionStrip(name, m_page);
    connect(strip, &OptionStrip::activated, this, [items, choice](int index) {
        QAbstractButton *button = items.at(index).button;
        if (button && !(choice && button->isChecked())) {
            button->click();
        }
    });
    const auto update = [this, strip, items] {
        QList<OptionStrip::Option> options;
        for (const Item &item : items) {
            if (!item.button) {
                continue;
            }
            options.append({item.name,
                            item.button->icon(),
                            item.button->isCheckable() && item.button->isChecked(),
                            isUsable(item.button),
                            isShown(item.button)});
        }
        strip->setOptions(options);
    };
    addRow(strip, model, secondary, update);
    for (const Item &item : std::as_const(items)) {
        watch(item.button);
        connect(item.button, &QAbstractButton::toggled, strip, update);
    }
}

void KisIOSTouchToolOptions::addSwitch(QAbstractButton *button, bool secondary)
{
    const QString name = takeName(button, button->text());
    if (name.isEmpty()) {
        m_complete = false;
        return;
    }
    if (!m_switches) {
        m_switches = new SwitchGroup(m_page);
        m_layout->addWidget(m_switches);
    }
    Switch *control = m_switches->addSwitch(name);
    // Some tools listen to clicks only, so the value is never set directly.
    connect(control, &QAbstractButton::toggled, button, [button, control](bool checked) {
        if (button->isChecked() != checked) {
            button->click();
            // The tool may have refused the change.
            control->setChecked(button->isChecked());
        }
    });
    const auto update = [button = QPointer<QAbstractButton>(button), control] {
        if (button) {
            control->setChecked(button->isChecked());
        }
    };
    connect(button, &QAbstractButton::toggled, control, update);
    addRow(control->parentWidget(), button, secondary, update);
}

void KisIOSTouchToolOptions::addCommand(QAbstractButton *button, bool secondary)
{
    if (auto *colorButton = qobject_cast<KisColorButton *>(button)) {
        const QString name = takeName(button);
        auto *row = new ColorRow(name.isEmpty() ? i18nc("The color of an option", "Color") : name, m_page);
        connect(row, &QAbstractButton::clicked, button, &QAbstractButton::click);
        const auto update = [colorButton = QPointer<KisColorButton>(colorButton), row] {
            if (colorButton) {
                row->setColor(colorButton->color().toQColor());
            }
        };
        connect(colorButton, &KisColorButton::changed, row, update);
        addRow(row, button, secondary, update);
        return;
    }

    const QString name = button->text().isEmpty() ? toolTipName(button) : plainName(button->text());
    if (name.isEmpty()) {
        // The help button, which opens a tool tip.
        return;
    }
    auto *row = new WideButton(name, m_page);
    connect(row, &QAbstractButton::clicked, button, &QAbstractButton::click);
    addRow(row, button, secondary, [button = QPointer<QAbstractButton>(button), row] {
        if (button && !button->text().isEmpty()) {
            row->setText(plainName(button->text()));
        }
    });
}

void KisIOSTouchToolOptions::addSpinBox(QAbstractSpinBox *spinBox, bool secondary)
{
    auto *integer = qobject_cast<QSpinBox *>(spinBox);
    auto *real = qobject_cast<QDoubleSpinBox *>(spinBox);
    if (!integer && !real) {
        m_complete = false;
        return;
    }
    const QString name = takeName(spinBox, integer ? integer->prefix() : real->prefix());

    const auto *slider = qobject_cast<KisSliderSpinBox *>(spinBox);
    const auto *realSlider = qobject_cast<KisDoubleSliderSpinBox *>(spinBox);
    const auto valueText = [integer, real] {
        return integer ? integer->cleanText() + integer->suffix() : real->cleanText() + real->suffix();
    };

    if (slider || realSlider) {
        auto *track = new TrackSlider(Qt::Horizontal, name, m_page);
        const auto limits = [slider, realSlider] {
            // Without a usual range the slider shows the whole one.
            std::pair<qreal, qreal> range = slider
                ? std::pair<qreal, qreal>(slider->softMinimum(), slider->softMaximum())
                : std::pair<qreal, qreal>(realSlider->softMinimum(), realSlider->softMaximum());
            if (range.second <= range.first) {
                range = slider ? std::pair<qreal, qreal>(slider->minimum(), slider->maximum())
                               : std::pair<qreal, qreal>(realSlider->minimum(), realSlider->maximum());
            }
            return range;
        };
        // Wide ranges give more room to the small values.
        const auto ratio = [slider, realSlider] {
            return slider ? slider->exponentRatio() : realSlider->exponentRatio();
        };
        connect(track, &TrackSlider::positionChanged, spinBox, [spinBox, limits, ratio](qreal position) {
            const auto [minimum, maximum] = limits();
            if (maximum > minimum) {
                setNumber(spinBox, minimum + std::pow(position, ratio()) * (maximum - minimum));
            }
        });
        const auto update = [track, model = QPointer<QAbstractSpinBox>(spinBox), integer, real, limits, ratio, valueText] {
            if (!model) {
                return;
            }
            const auto [minimum, maximum] = limits();
            if (!track->isDragging() && maximum > minimum) {
                const qreal value = integer ? integer->value() : real->value();
                const auto positionOf = [&](qreal number) {
                    return std::pow(qBound(0.0, (number - minimum) / (maximum - minimum), 1.0), 1.0 / ratio());
                };
                // A range with negative values is filled from zero.
                track->setOrigin(minimum < 0.0 && maximum > 0.0 ? positionOf(0.0) : 0.0);
                track->setPosition(positionOf(value));
            }
            track->setValueText(valueText());
        };
        addRow(track, spinBox, secondary, update);
        if (integer) {
            connect(integer, &QSpinBox::valueChanged, track, update);
        } else {
            connect(real, &QDoubleSpinBox::valueChanged, track, update);
        }
        return;
    }

    auto *row = new StepperRow(name, m_page);
    connect(row, &StepperRow::stepped, spinBox, [spinBox](int direction) {
        spinBox->stepBy(direction);
        Q_EMIT spinBox->editingFinished();
    });
    connect(row, &StepperRow::edited, spinBox, [spinBox, integer, real](const QString &text) {
        QString number = text;
        number.remove(integer ? integer->suffix() : real->suffix());
        bool ok = false;
        double value = QLocale().toDouble(number.trimmed(), &ok);
        if (!ok) {
            value = QLocale::c().toDouble(number.trimmed(), &ok);
        }
        if (!ok || !std::isfinite(value)) {
            return;
        }
        setNumber(spinBox, integer ? qBound<double>(integer->minimum(), value, integer->maximum()) : value);
        Q_EMIT spinBox->editingFinished();
    });
    const auto update = [row, model = QPointer<QAbstractSpinBox>(spinBox), valueText] {
        if (model) {
            row->setValueText(valueText());
        }
    };
    addRow(row, spinBox, secondary, update);
    if (integer) {
        connect(integer, &QSpinBox::valueChanged, row, update);
    } else {
        connect(real, &QDoubleSpinBox::valueChanged, row, update);
    }
}

void KisIOSTouchToolOptions::addAngle(KisAngleSelector *selector, bool secondary)
{
    const QString name = takeName(selector, selector->prefix());
    auto *track = new TrackSlider(Qt::Horizontal, name.isEmpty() ? i18nc("The angle of an option", "Angle") : name, m_page);
    connect(track, &TrackSlider::positionChanged, selector, [selector](qreal position) {
        selector->setAngle(qRound(position * 360.0));
    });
    const auto update = [track, selector = QPointer<KisAngleSelector>(selector)] {
        if (!selector) {
            return;
        }
        if (!track->isDragging()) {
            const qreal angle = selector->angle();
            track->setPosition((angle < 0.0 ? angle + 360.0 : angle) / 360.0);
        }
        track->setValueText(QString::number(qRound(selector->angle())) + QChar(0x00B0));
    };
    connect(selector, &KisAngleSelector::angleChanged, track, update);
    addRow(track, selector, secondary, update);
}

void KisIOSTouchToolOptions::addComboBox(QComboBox *comboBox, bool secondary)
{
    QStringList options;
    bool named = false;
    for (int i = 0; i < comboBox->count(); ++i) {
        options.append(comboBox->itemText(i));
        named |= !options.constLast().isEmpty();
    }
    const QAbstractItemModel *items = comboBox->model();
    const auto scheduleRebuild = [this] {
        m_rebuildTimer.start(0);
    };
    connect(items, &QAbstractItemModel::modelReset, m_page, scheduleRebuild);
    connect(items, &QAbstractItemModel::rowsInserted, m_page, scheduleRebuild);
    connect(items, &QAbstractItemModel::rowsRemoved, m_page, scheduleRebuild);
    if (!named) {
        m_label.clear();
        // An empty list is filled later. A list of pictures has no large control.
        m_complete &= comboBox->count() == 0;
        return;
    }

    QString name = std::exchange(m_label, QString());
    if (name.isEmpty()) {
        name = comboBox->accessibleName();
    }
    if (name.isEmpty()) {
        name = i18nc("The way in which a tool works", "Mode");
    }
    auto *row = new ChoiceRow(name, options, m_page);
    connect(row, &ChoiceRow::activated, comboBox, [comboBox](int index) {
        comboBox->setCurrentIndex(index);
        // Some tools listen only to the choices of the user.
        Q_EMIT comboBox->activated(index);
    });
    const auto update = [row, comboBox = QPointer<QComboBox>(comboBox)] {
        if (comboBox) {
            row->setCurrentIndex(comboBox->currentIndex());
        }
    };
    connect(comboBox, &QComboBox::currentIndexChanged, row, update);
    addRow(row, comboBox, secondary, update);
}

void KisIOSTouchToolOptions::addCompositeOps(KisCompositeOpComboBox *comboBox, bool secondary)
{
    // The whole list has more than a hundred modes.
    QStringList ids {COMPOSITE_OVER,
                     COMPOSITE_MULT,
                     COMPOSITE_SCREEN,
                     COMPOSITE_OVERLAY,
                     COMPOSITE_SOFT_LIGHT_SVG,
                     COMPOSITE_ADD,
                     COMPOSITE_DARKEN,
                     COMPOSITE_LIGHTEN,
                     COMPOSITE_COLOR,
                     COMPOSITE_ERASE};
    const QString current = comboBox->selectedCompositeOp().id();
    if (!current.isEmpty() && !ids.contains(current)) {
        ids.append(current);
    }
    QStringList names;
    for (const QString &id : std::as_const(ids)) {
        names.append(KoCompositeOpRegistry::instance().getCompositeOpDisplayName(id));
    }
    m_label.clear();
    auto *row = new ChoiceRow(i18n("Blending Mode"), names, m_page);
    connect(row, &ChoiceRow::activated, comboBox, [comboBox, ids](int index) {
        comboBox->selectCompositeOp(KoID(ids.at(index)));
        Q_EMIT comboBox->activated(comboBox->currentIndex());
    });
    const auto update = [this, row, ids, comboBox = QPointer<KisCompositeOpComboBox>(comboBox)] {
        if (!comboBox) {
            return;
        }
        const int index = int(ids.indexOf(comboBox->selectedCompositeOp().id()));
        if (index >= 0) {
            row->setCurrentIndex(index);
        } else if (!comboBox->selectedCompositeOp().id().isEmpty()) {
            m_rebuildTimer.start(0);
        }
    };
    connect(comboBox, &QComboBox::currentIndexChanged, row, update);
    addRow(row, comboBox, secondary, update);
}

void KisIOSTouchToolOptions::addColorLabels(KisColorLabelSelectorWidget *labels, bool secondary)
{
    auto *row = new LabelRow(labels, m_page);
    connect(labels, &KisColorLabelSelectorWidget::selectionChanged, row, qOverload<>(&QWidget::update));
    addRow(row, labels, secondary);
}
