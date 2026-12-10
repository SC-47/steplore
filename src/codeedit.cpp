#include "codeedit.h"

#include <algorithm>

#include <QQuickTextDocument>
#include <QRegularExpression>
#include <QTextCursor>

#include "backend.h"

namespace {

int lineStart(const QString &text, int position) {
    return position > 0 ? text.lastIndexOf('\n', position - 1) + 1 : 0;
}

int lineEnd(const QString &text, int position) {
    const int end = text.indexOf('\n', position);
    return end < 0 ? text.size() : end;
}

int leadingLength(QStringView line) {
    int length = 0;
    while (length < line.size() && line[length] != '\n' && line[length].isSpace())
        ++length;
    return length;
}

int columns(QStringView text, int unit, int width = 0) {
    for (QChar c : text)
        width += c == '\t' ? unit - width % unit : 1;
    return width;
}

int previousStop(int column, int unit) {
    return column > 0 ? (column - 1) / unit * unit : 0;
}

QChar closerFor(QChar open) {
    switch (open.unicode()) {
    case '(': return ')';
    case '[': return ']';
    case '{': return '}';
    default: return {};
    }
}

bool isCloser(QChar c) {
    return c == ')' || c == ']' || c == '}';
}

bool csharpHeader(QStringView line) {
    line = line.trimmed();
    if (line == u"else")
        return true;
    if (!line.endsWith(')'))
        return false;
    static const QRegularExpression control(R"(^(?:if|for|foreach|while|else\s+if|using|lock)\b)");
    static const QRegularExpression method(
        R"(^(?!(?:return|throw|await|new|yield)\b))"
        R"((?:(?:[\w.@]+(?:\s*<[^;=()]+>)?|\([^;=()]+,[^;=()]+\))(?:\[\s*,*\s*\])*\??\s+)+)"
        R"([\w.@]+(?:\s*<[^;=()]+>)?\s*\()");
    return control.matchView(line).hasMatch() || method.matchView(line).hasMatch();
}

QStringView pythonStatement(QStringView line) {
    QChar quote;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line[i];
        if (!quote.isNull()) {
            if (c == '\\')
                ++i;
            else if (c == quote)
                quote = {};
        } else if (c == '\'' || c == '"') {
            quote = c;
        } else if (c == '#') {
            return line.left(i).trimmed();
        }
    }
    return line.trimmed();
}

int previousNonBlankLine(const QString &text, int start) {
    while (start > 0) {
        const int end = start - 1;
        start = lineStart(text, end);
        if (!QStringView(text).mid(start, end - start).trimmed().isEmpty())
            return start;
    }
    return -1;
}

bool hasFollowingBlock(const QString &text, int afterLine, int indent, int unit) {
    for (int start = afterLine + 1; start < text.size(); start = lineEnd(text, start) + 1) {
        const auto line = QStringView(text).mid(start, lineEnd(text, start) - start);
        const int leading = leadingLength(line);
        if (leading == line.size())
            continue;
        const int width = columns(line.left(leading), unit);
        return width > indent || (width == indent && line[leading] == '}');
    }
    return false;
}

CodeEdit::Edit insert(int from, int to, const QString &replacement) {
    const int cursor = from + replacement.size();
    return {from, to, replacement, cursor, cursor};
}

CodeEdit::Edit indentLines(const QString &text, int anchor, int cursor, int unit, bool dedent) {
    const int low = std::min(anchor, cursor);
    const int high = std::max(anchor, cursor);
    const int first = lineStart(text, low);
    // A selection ending at column zero leaves that last line alone.
    const int last = lineStart(text, high > low ? high - 1 : high);
    int newLow = low;
    int newHigh = high;
    QString replacement;
    int end = first;
    for (int start = first; start <= last; start = end + 1) {
        end = lineEnd(text, start);
        const auto line = QStringView(text).mid(start, end - start);
        if (start != first)
            replacement += '\n';
        const int leading = dedent ? leadingLength(line) : 0;
        const int width = columns(line.left(leading), unit);
        const int spaces = dedent ? previousStop(width, unit) : unit;
        replacement += QString(spaces, ' ');
        replacement += line.mid(leading);
        if (start == first && low != start)
            newLow += std::max(spaces - leading, start - low);
        if (high > start)
            newHigh += std::max(spaces - leading, start - high);
    }
    if (low == high)
        newLow = newHigh;
    return {first, end, replacement, anchor <= cursor ? newLow : newHigh,
                                     anchor <= cursor ? newHigh : newLow};
}

CodeEdit::Edit newline(const QString &text, int low, int high, int unit, int language) {
    const int start = lineStart(text, low);
    const auto prefix = QStringView(text).mid(start, low - start);
    const int indent = columns(prefix.left(leadingLength(prefix)), unit);
    const auto before = prefix.trimmed();
    const QChar open = before.isEmpty() ? QChar() : before.back();
    const QChar close = closerFor(open);
    const int suffixEnd = lineEnd(text, high);
    const auto suffix = QStringView(text).mid(high, suffixEnd - high);
    const bool betweenPair = !close.isNull() && suffix.startsWith(close);
    int nextIndent = indent;
    bool split = false;
    bool addBrace = false;
    if (language == Backend::CSharp) {
        if (open == '{') {
            nextIndent += unit;
            split = betweenPair;
            addBrace = suffix.trimmed().isEmpty() && !hasFollowingBlock(text, suffixEnd, indent, unit);
        } else if (csharpHeader(before)) {
            nextIndent += unit;
        }
    } else if (betweenPair) {
        nextIndent += unit;
        split = true;
    } else if (language == Backend::Python) {
        const auto statement = pythonStatement(prefix);
        static const QRegularExpression terminal(R"(^(?:return|pass|break|continue|raise)\b)");
        if (statement.endsWith(':'))
            nextIndent += unit;
        else if (terminal.matchView(statement).hasMatch())
            nextIndent = std::max(0, indent - unit);
    } else if (!close.isNull()) {
        nextIndent += unit;
    }

    auto edit = insert(low, high, "\n" + QString(nextIndent, ' '));
    if (split || addBrace)
        edit.replacement += "\n" + QString(indent, ' ');
    if (addBrace) {
        edit.to = suffixEnd;
        edit.replacement += '}';
    }
    return edit;
}

} // namespace

std::optional<CodeEdit::Edit> CodeEdit::edit(const QString &text, int anchor, int cursor,
                                            int key, const QString &typed, int language) {
    const int low = std::min(anchor, cursor);
    const int high = std::max(anchor, cursor);
    if (low < 0 || high > text.size() || language < 0 || language >= Backend::LanguageCount)
        return std::nullopt;

    const int unit = language == Backend::TypeScript || language == Backend::JavaScript ? 2 : 4;
    if (key == Qt::Key_Return || key == Qt::Key_Enter)
        return newline(text, low, high, unit, language);
    if (key == Qt::Key_Backtab || (key == Qt::Key_Tab && lineStart(text, low) != lineStart(text, high)))
        return indentLines(text, anchor, cursor, unit, key == Qt::Key_Backtab);

    const int start = lineStart(text, low);
    const auto prefix = QStringView(text).mid(start, low - start);
    const int column = columns(prefix, unit);
    if (key == Qt::Key_Tab)
        return insert(low, high, QString(unit - column % unit, ' '));

    const QChar next = high < text.size() ? text[high] : QChar();
    if (key == Qt::Key_Backspace) {
        if (low != high || low == 0)
            return std::nullopt;
        if (isCloser(next) && closerFor(text[low - 1]) == next)
            return insert(low - 1, low + 1, {});
        if (low > start && prefix.trimmed().isEmpty()) {
            const int target = previousStop(column, unit);
            int keep = prefix.size();
            int width = column;
            while (width > target)
                width = columns(prefix.left(--keep), unit);
            return insert(start + keep, low, QString(target - width, ' '));
        }
        return std::nullopt;
    }

    if (typed.size() != 1)
        return std::nullopt;
    const QChar character = typed[0];
    const QChar close = closerFor(character);
    if (close.isNull() && !isCloser(character))
        return std::nullopt;
    if (low == high && isCloser(character) && character == next)
        return insert(low + 1, low + 1, {});

    const int end = lineEnd(text, high);
    const auto suffix = QStringView(text).mid(high, end - high);
    const bool blank = prefix.trimmed().isEmpty() && suffix.trimmed().isEmpty();
    if (blank && isCloser(character)) {
        const int indent = columns(suffix, unit, column);
        return insert(start, end, QString(std::max(0, indent - unit), ' ') + character);
    }
    if (blank && character == '{' && language == Backend::CSharp) {
        const int previous = previousNonBlankLine(text, start);
        if (previous >= 0) {
            const auto line = QStringView(text).mid(previous, lineEnd(text, previous) - previous);
            if (csharpHeader(line)) {
                const int indent = columns(line.left(leadingLength(line)), unit);
                auto edit = insert(start, end, QString(indent, ' ') + "{}");
                edit.anchor = --edit.cursor;
                return edit;
            }
        }
    }
    if (!close.isNull() && (next.isNull() || next.isSpace() || isCloser(next))) {
        auto edit = insert(low, high, QString(character) + close);
        edit.anchor = --edit.cursor;
        return edit;
    }
    return std::nullopt;
}

QVariantMap CodeEdit::apply(QQuickTextDocument *document, const QString &text,
                            int anchor, int cursor, int key, const QString &typed, int language) {
    const auto change = edit(text, anchor, cursor, key, typed, language);
    if (!change || !document || !document->textDocument())
        return {};
    if (QStringView(text).mid(change->from, change->to - change->from) != change->replacement) {
        // Explicitly group the replacement and keep it separate from adjacent typing.
        QTextCursor range(document->textDocument());
        range.setPosition(change->from);
        range.setPosition(change->to, QTextCursor::KeepAnchor);
        range.beginEditBlock();
        range.insertText(change->replacement);
        range.endEditBlock();
    }
    return {{"anchor", change->anchor}, {"cursor", change->cursor}};
}
