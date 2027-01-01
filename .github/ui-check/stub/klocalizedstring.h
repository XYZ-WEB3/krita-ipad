// Stands in for KI18n: reads the Russian texts from the source of the translation.
#pragma once
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QString>
inline QString russian(const char *context, const char *text)
{
    static const QHash<QString, QString> texts = [] {
        QHash<QString, QString> result;
        QFile file(QStringLiteral(PO_FILE));
        if (!file.open(QIODevice::ReadOnly)) return result;
        const QString all = QString::fromUtf8(file.readAll());
        static const QRegularExpression entry("(?:^msgctxt \"(.*)\"\\n)?^msgid \"(.+)\"\\nmsgstr \"(.+)\"$", QRegularExpression::MultilineOption);
        for (auto it = entry.globalMatch(all); it.hasNext();) { const auto m = it.next(); result.insert(m.captured(1) + "|" + m.captured(2), m.captured(3)); }
        return result;
    }();
    return texts.value(QString::fromUtf8(context) + "|" + QString::fromUtf8(text), QString::fromUtf8(text));
}
template<typename... A> QString i18nc(const char *context, const char *text, const A &...a)
{
    QString result = russian(context, text);
    ((result = result.arg(a)), ...);
    return result;
}
template<typename... A> QString i18n(const char *text, const A &...a) { return i18nc("", text, a...); }
