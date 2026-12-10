#pragma once

#include <optional>

#include <QObject>
#include <QVariantMap>

class QQuickTextDocument;

class CodeEdit : public QObject {
    Q_OBJECT

public:
    // Replace [from, to), then select from anchor to cursor. An empty
    // replacement range and string can still move the cursor.
    struct Edit {
        int from;
        int to;
        QString replacement;
        int anchor;
        int cursor;
    };

    using QObject::QObject;

    static std::optional<Edit> edit(const QString &text, int anchor, int cursor,
                                    int key, const QString &typed, int language);
    Q_INVOKABLE QVariantMap apply(QQuickTextDocument *document, const QString &text,
                                  int anchor, int cursor, int key, const QString &typed, int language);
};
