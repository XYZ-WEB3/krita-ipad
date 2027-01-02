/* This file is part of the KDE project
   SPDX-FileCopyrightText: 2012 Boudewijn Rempt <boud@valdyas.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "KoDialog.h"
#include "kis_document_autosave_files.h"
#include <qalgorithms.h>
#include <qcontainerfwd.h>
#include <QtGlobal>
#include <qhashfunctions.h>
#include <qlist.h>
#include <qnamespace.h>
#include <qobject.h>
#include <qobjectdefs.h>
#include <qscroller.h>
#include <qsize.h>
#include <qwidget.h>
#include <recovery/KisAutoSaveRecoveryDialog.h>

#include <kwidgetitemdelegate.h>
#include <klocalizedstring.h>
#include <KisKineticScroller.h>

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListView>
#include <QAbstractTableModel>
#include <QLabel>
#include <QImage>
#include <QPixmap>
#include <QHeaderView>
#include <QPainter>
#include <QCheckBox>
#include <QMessageBox>
#include <QRegularExpression>


namespace
{
constexpr int ThumbnailSize = 112;
constexpr int RowHeight = 136;
constexpr int RowWidth = 560;

/// A picture that was never saved has no name of its own, only a technical one.
QString pictureTitle(const QString &fileName)
{
    static const QRegularExpression unnamed(QStringLiteral("^\\.?(librepaint|krita)-\\d+-.+-autosave\\.kra$"));
    if (unnamed.match(fileName).hasMatch()) {
        return i18n("Unsaved picture");
    }
    QString title = fileName;
    if (title.startsWith(QLatin1Char('.'))) {
        title.remove(0, 1);
    }
    const QString suffix = QStringLiteral("-autosave.kra");
    if (title.endsWith(suffix)) {
        title.chop(suffix.size());
    }
    return title;
}
}

struct FileItem {

    FileItem() : checked(true) {}

    QImage thumbnail;
    QString name;
    QString title;
    QString date;
    bool checked;
};

class FileItemDelegate : public KWidgetItemDelegate
{
public:

    FileItemDelegate(QAbstractItemView *itemView, KisAutoSaveRecoveryDialog *dlg)
        : KWidgetItemDelegate(itemView, dlg)
        , m_parent(dlg)
    {
    }

    QList<QWidget*> createItemWidgets(const QModelIndex& index) const override
    {
        // a lump of coal and a piece of elastic will get you through the world
        QWidget *page = new QWidget;
        QHBoxLayout *layout = new QHBoxLayout(page);

        QCheckBox *checkBox = new QCheckBox;
        checkBox->setProperty("fileitem", index.data());

        connect(checkBox, SIGNAL(toggled(bool)), m_parent, SLOT(toggleFileItem(bool)));
        QLabel *thumbnail = new QLabel;
        QLabel *filename = new QLabel;
        QLabel *dateModified = new QLabel;

        layout->setContentsMargins(12, 12, 12, 12);
        layout->setSpacing(14);
        thumbnail->setFixedSize(ThumbnailSize, ThumbnailSize);
        thumbnail->setAlignment(Qt::AlignCenter);
        dateModified->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        layout->addWidget(checkBox);
        layout->addWidget(thumbnail);
        layout->addWidget(filename, 1);
        layout->addWidget(dateModified);

        page->setFixedSize(RowWidth, RowHeight);

        return QList<QWidget*>() << page;
    }

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    void updateItemWidgets(const QList<QWidget*> widgets,
                           const QStyleOptionViewItem &option,
                           const QPersistentModelIndex &index) const override
#else
    void updateItemWidgets(const QList<QWidget *> &widgets,
                           const QStyleOptionViewItem &option,
                           const QPersistentModelIndex &index) const override
#endif


    {
        FileItem *fileItem = (FileItem*)index.data().value<void*>();

        QWidget* page= widgets[0];
        QHBoxLayout* layout = qobject_cast<QHBoxLayout*>(page->layout());
        QCheckBox *checkBox = qobject_cast<QCheckBox*>(layout->itemAt(0)->widget());
        QLabel *thumbnail = qobject_cast<QLabel*>(layout->itemAt(1)->widget());
        QLabel *filename = qobject_cast<QLabel*>(layout->itemAt(2)->widget());
        QLabel *modified = qobject_cast<QLabel*>(layout->itemAt(3)->widget());

        checkBox->setChecked(fileItem->checked);
        thumbnail->setPixmap(QPixmap::fromImage(fileItem->thumbnail));
        filename->setText(fileItem->title);
        modified->setText(fileItem->date);

        // move the page _up_ otherwise it will draw relative to the actual position
        page->setGeometry(option.rect.translated(0, -option.rect.y()));
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &/*index*/) const override
    {
        //paint background for selected or hovered item
        QStyleOptionViewItem opt = option;
        itemView()->style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, 0);
    }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return QSize(RowWidth, RowHeight);
    }


    KisAutoSaveRecoveryDialog *m_parent;
};

class KisAutoSaveRecoveryDialog::FileItemModel : public QAbstractListModel
{
public:
    FileItemModel(QList<FileItem*> fileItems, QObject *parent)
        : QAbstractListModel(parent)
        , m_fileItems(fileItems){}

    ~FileItemModel() override
    {
        qDeleteAll(m_fileItems);
        m_fileItems.clear();
    }

    int rowCount(const QModelIndex &/*parent*/) const override { return m_fileItems.size(); }

    Qt::ItemFlags flags(const QModelIndex& /*index*/) const override
    {
        Qt::ItemFlags flags = Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable;
        return flags;
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (index.isValid() && index.row() < m_fileItems.size()) {

            FileItem *item = m_fileItems.at(index.row());

            switch (role) {
            case Qt::DisplayRole:
            {
                return QVariant::fromValue<void*>((void*)item);
            }
            case Qt::SizeHintRole:
                return QSize(RowWidth, RowHeight);
            }
        }
        return QVariant();
    }

    bool setData(const QModelIndex& index, const QVariant& /*value*/, int role) override
    {
        if (index.isValid() && index.row() < m_fileItems.size()) {
            if (role == Qt::CheckStateRole) {
                m_fileItems.at(index.row())->checked = !m_fileItems.at(index.row())->checked;
                return true;
            }
        }
        return false;
    }
    QList<FileItem *> m_fileItems;
};

KisAutoSaveRecoveryDialog::KisAutoSaveRecoveryDialog(
    const QList<Krita::Document::KisDocumentAutoSaveFile> &files,
    QWidget *parent) :
    KoDialog(parent)
{
    setCaption(i18nc("@title:window", "Recover Files"));
    setButtons( KoDialog::Ok | KoDialog::Cancel | KoDialog::User1 );
    setButtonText(KoDialog::Ok, i18nc("Open the pictures that were not saved", "Recover"));
    setButtonText(KoDialog::Cancel, i18nc("Decide about the unsaved pictures at the next start", "Later"));
    setButtonText(KoDialog::User1, i18nc("Delete the unsaved pictures", "Delete All"));
    setMinimumSize(620, 420);
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setSpacing(12);
    QLabel *title = new QLabel(files.size() == 1 ? i18n("Recover the unsaved picture?") : i18n("Recover the unsaved pictures?"));
    QFont titleFont = title->font();
    titleFont.setBold(true);
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.3);
    title->setFont(titleFont);
    layout->addWidget(title);

    m_listView = new QListView();
    m_listView->setAcceptDrops(false);
    m_listView->setFrameShape(QFrame::NoFrame);
    KWidgetItemDelegate *delegate = new FileItemDelegate(m_listView, this);
    m_listView->setItemDelegate(delegate);

    QList<FileItem*> fileItems;
    for (const Krita::Document::KisDocumentAutoSaveFile &recoveryFile : files) {

        FileItem *file = new FileItem();
        file->name = recoveryFile.fileName;
        file->title = pictureTitle(recoveryFile.fileName);

        QImage preview;
        if (preview.loadFromData(recoveryFile.previewData)) {
            file->thumbnail = preview.scaled(
                QSize(ThumbnailSize, ThumbnailSize), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }

        file->date = QLocale::system().toString(recoveryFile.lastModified, QLocale::ShortFormat);

        fileItems.append(file);
    }

    m_model = new FileItemModel(fileItems, m_listView);
    m_listView->setModel(m_model);
    QScroller *scroller = KisKineticScroller::createPreconfiguredScroller(m_listView);
    if (scroller) {
        connect(scroller, &QScroller::stateChanged, this, [&](QScroller::State state) {
            KisKineticScroller::updateCursor(this, state);
        });
    }

    layout->addWidget(m_listView);
    QLabel *explanation = new QLabel(i18n("Recover opens the selected pictures. The others stay until the next start."));
    explanation->setWordWrap(true);
    layout->addWidget(explanation);
    setMainWidget(page);
    
    setAttribute(Qt::WA_DeleteOnClose, false);
    connect(this, &KoDialog::user1Clicked, this, [this] {
        const auto answer = QMessageBox::warning(this,
                                                 i18nc("@title:window", "Delete the unsaved pictures?"),
                                                 i18n("All pictures of this list will be deleted. This cannot be undone."),
                                                 QMessageBox::Yes | QMessageBox::Cancel,
                                                 QMessageBox::Cancel);
        if (answer == QMessageBox::Yes) {
            slotDeleteAll();
        }
    });
}

KisAutoSaveRecoveryDialog::~KisAutoSaveRecoveryDialog()
{
    delete m_listView->itemDelegate();
    delete m_model;
    delete m_listView;
}

void KisAutoSaveRecoveryDialog::slotDeleteAll()
{
    foreach(FileItem* fileItem, m_model->m_fileItems) {
        fileItem->checked = false;
    }
    m_deleteAllRequested = true;
    accept();
}

bool KisAutoSaveRecoveryDialog::deleteAllRequested() const
{
    return m_deleteAllRequested;
}

QStringList KisAutoSaveRecoveryDialog::recoverableFiles()
{
    QStringList files;
    Q_FOREACH (FileItem* fileItem, m_model->m_fileItems) {
        if (fileItem->checked) {
            files << fileItem->name;
        }
    }
    return files;
}

void KisAutoSaveRecoveryDialog::toggleFileItem(bool toggle)
{
    // I've made better man from a piece of putty and matchstick!
    QVariant v = sender()->property("fileitem") ;
    if (v.isValid()) {
        FileItem *fileItem = (FileItem*)v.value<void*>();
        fileItem->checked = toggle;
    }
}
