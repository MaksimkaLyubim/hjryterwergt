#include "AppContextMenuFilter.h"
#include "app/Theme.h"

#include <QWidget>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QLineEdit>
#include <QContextMenuEvent>
#include <QMenu>
#include <QAction>
#include <QKeySequence>
#include <QTextCursor>

AppContextMenuFilter::AppContextMenuFilter(QObject *parent) : QObject(parent) {}

bool AppContextMenuFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::ContextMenu)
        return QObject::eventFilter(watched, event);

    QObject *target = watched;
    if (auto *w = qobject_cast<QWidget *>(watched))
    {
        if (auto *p = qobject_cast<QPlainTextEdit *>(w->parentWidget()))
            target = p;
        else if (auto *t = qobject_cast<QTextEdit *>(w->parentWidget()))
            target = t;
    }

    auto *plain = qobject_cast<QPlainTextEdit *>(target);
    auto *rich = qobject_cast<QTextEdit *>(target);
    auto *line = qobject_cast<QLineEdit *>(target);
    if (!plain && !rich && !line)
        return QObject::eventFilter(watched, event);

    auto *ce = static_cast<QContextMenuEvent *>(event);
    QWidget *menuParent = qobject_cast<QWidget *>(target);
    if (!menuParent)
        menuParent = qobject_cast<QWidget *>(watched);
    QMenu menu(menuParent);
    menu.setAttribute(Qt::WA_TranslucentBackground, true);
    menu.setStyleSheet(Theme::contextMenuStyle());

    auto addAction = [&](const QString &text, const QKeySequence &seq, bool enabled,
                         const std::function<void()> &fn)
    {
        QAction *a = menu.addAction(text);
        if (!seq.isEmpty())
            a->setShortcut(seq);
        a->setEnabled(enabled);
        QObject::connect(a, &QAction::triggered, target, [fn]()
                         {
            if (fn) fn(); });
    };

    if (plain)
    {
        const bool ro = plain->isReadOnly();
        const bool hasSel = plain->textCursor().hasSelection();
        addAction(QStringLiteral("Отменить"), QKeySequence::Undo,
                  !ro && plain->document()->isUndoAvailable(),
                  [plain]()
                  { plain->undo(); });
        addAction(QStringLiteral("Повторить"), QKeySequence::Redo,
                  !ro && plain->document()->isRedoAvailable(),
                  [plain]()
                  { plain->redo(); });
        menu.addSeparator();
        addAction(QStringLiteral("Вырезать"), QKeySequence::Cut, !ro && hasSel, [plain]()
                  { plain->cut(); });
        addAction(QStringLiteral("Копировать"), QKeySequence::Copy, hasSel, [plain]()
                  { plain->copy(); });
        addAction(QStringLiteral("Вставить"), QKeySequence::Paste, !ro && plain->canPaste(),
                  [plain]()
                  { plain->paste(); });
        addAction(QStringLiteral("Удалить"), QKeySequence::Delete, !ro && hasSel, [plain]()
                  {
            QTextCursor c = plain->textCursor();
            c.removeSelectedText();
            plain->setTextCursor(c); });
        menu.addSeparator();
        addAction(QStringLiteral("Выделить всё"), QKeySequence::SelectAll, !plain->document()->isEmpty(),
                  [plain]()
                  { plain->selectAll(); });
    }
    else if (rich)
    {
        const bool ro = rich->isReadOnly();
        const bool hasSel = rich->textCursor().hasSelection();
        addAction(QStringLiteral("Отменить"), QKeySequence::Undo,
                  !ro && rich->document()->isUndoAvailable(),
                  [rich]()
                  { rich->undo(); });
        addAction(QStringLiteral("Повторить"), QKeySequence::Redo,
                  !ro && rich->document()->isRedoAvailable(),
                  [rich]()
                  { rich->redo(); });
        menu.addSeparator();
        addAction(QStringLiteral("Вырезать"), QKeySequence::Cut, !ro && hasSel, [rich]()
                  { rich->cut(); });
        addAction(QStringLiteral("Копировать"), QKeySequence::Copy, hasSel, [rich]()
                  { rich->copy(); });
        addAction(QStringLiteral("Вставить"), QKeySequence::Paste, !ro && rich->canPaste(),
                  [rich]()
                  { rich->paste(); });
        addAction(QStringLiteral("Удалить"), QKeySequence::Delete, !ro && hasSel, [rich]()
                  {
            QTextCursor c = rich->textCursor();
            c.removeSelectedText();
            rich->setTextCursor(c); });
        menu.addSeparator();
        addAction(QStringLiteral("Выделить всё"), QKeySequence::SelectAll, !rich->document()->isEmpty(),
                  [rich]()
                  { rich->selectAll(); });
    }
    else if (line)
    {
        const bool ro = line->isReadOnly();
        const bool hasSel = line->hasSelectedText();
        addAction(QStringLiteral("Отменить"), QKeySequence::Undo, !ro, [line]()
                  { line->undo(); });
        addAction(QStringLiteral("Повторить"), QKeySequence::Redo, !ro, [line]()
                  { line->redo(); });
        menu.addSeparator();
        addAction(QStringLiteral("Вырезать"), QKeySequence::Cut, !ro && hasSel, [line]()
                  { line->cut(); });
        addAction(QStringLiteral("Копировать"), QKeySequence::Copy, hasSel, [line]()
                  { line->copy(); });
        addAction(QStringLiteral("Вставить"), QKeySequence::Paste, !ro, [line]()
                  { line->paste(); });
        addAction(QStringLiteral("Удалить"), QKeySequence::Delete, !ro && hasSel, [line]()
                  { line->del(); });
        menu.addSeparator();
        addAction(QStringLiteral("Выделить всё"), QKeySequence::SelectAll, !line->text().isEmpty(),
                  [line]()
                  { line->selectAll(); });
    }

    menu.exec(ce->globalPos());
    ce->accept();
    return true;
}
