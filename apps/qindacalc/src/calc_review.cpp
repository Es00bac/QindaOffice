// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_review.h"
#include "calc_accessibility.h"
#include "calc_host.h"
#include "standard_actions.h"
#include <QSettings>
#include <QUuid>
#include <algorithm>
#include <tuple>

namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
namespace ActionId = Quick::ActionId;
CalcReview::CalcReview(CalcHost *host) : QObject(host), m_host(host), m_accessibility(new CalcAccessibility(host, this)), m_editRanges(new CalcEditRanges(host, this))
{
    QSettings settings;
    const QString name = settings.value(QStringLiteral("calc/review/author"), QString::fromLocal8Bit(qgetenv("USER"))).toString();
    m_author = makeCommentPerson(name.isEmpty() ? tr("Author") : name);
    const QString id = settings.value(QStringLiteral("calc/review/personId")).toString();
    if (!QUuid(id).isNull()) m_author.id = QUuid(id).toString().toUpper();
    settings.setValue(QStringLiteral("calc/review/personId"), m_author.id);
    connect(host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, &CalcReview::changed);
    connect(host, &CalcHost::cursorChanged, this, &CalcReview::changed);
    connect(host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, &CalcReview::statisticsChanged);
    connect(host, &CalcHost::sheetsChanged, this, &CalcReview::statisticsChanged);
}
int CalcReview::sheetOf(const QString &id) const
{
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    for (int s = 0; s < book.sheetCount(); ++s) if (commentById(book.sheetAt(s).threadedComments(), id) != nullptr) return s;
    return -1;
}
QString CalcReview::currentRoot() const
{
    const auto &state = m_host->sheet().threadedComments();
    const auto *root = commentThreadAt(state, m_host->cursor());
    return root != nullptr ? root->id : QString();
}
QString CalcReview::refusal(int sheet) const
{
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    if (sheet < 0 || sheet >= book.sheetCount()) return tr("The comment thread no longer exists.");
    const auto &s = book.sheetAt(sheet);
    if (s.isChartSheet()) return tr("A chart sheet has no cells for comments.");
    if (s.protection().isProtected() && s.protection().objects) return tr("Unprotect the sheet before changing comments.");
    const auto &state = s.threadedComments();
    if (!state.managed && !state.sourcePart.isEmpty()) return tr("This worksheet contains comment data that cannot be edited.");
    return {};
}
CommentPerson CalcReview::authorFor(const QString &name)
{
    const QString wanted = name.trimmed();
    if (wanted != m_author.displayName && !wanted.isEmpty()) m_author = makeCommentPerson(wanted);
    QSettings settings;
    settings.setValue(QStringLiteral("calc/review/author"), m_author.displayName);
    settings.setValue(QStringLiteral("calc/review/personId"), m_author.id);
    return m_author;
}
QVariantList CalcReview::threads() const
{
    QVariantList out;
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    for (int s = 0; s < book.sheetCount(); ++s) {
        for (const auto &c : book.sheetAt(s).threadedComments().comments) {
            if (!c.parentId.isEmpty()) continue;
            out.append(QVariantMap{{QStringLiteral("id"), c.id}, {QStringLiteral("sheet"), s},
                {QStringLiteral("row"), c.cell.row}, {QStringLiteral("col"), c.cell.col},
                {QStringLiteral("cell"), addrText(c.cell)}, {QStringLiteral("label"), book.sheetName(s) + QLatin1Char('!') + addrText(c.cell)
                 + (c.done ? tr(" (resolved)") : QString())}, {QStringLiteral("done"), c.done}});
        }
    }
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        const auto left = a.toMap(), right = b.toMap();
        return std::make_tuple(left.value(QStringLiteral("sheet")).toInt(), left.value(QStringLiteral("row")).toInt(), left.value(QStringLiteral("col")).toInt())
            < std::make_tuple(right.value(QStringLiteral("sheet")).toInt(), right.value(QStringLiteral("row")).toInt(), right.value(QStringLiteral("col")).toInt());
    });
    return out;
}
QVariantMap CalcReview::threadState(const QString &rootId) const
{
    QVariantMap out{{QStringLiteral("author"), m_author.displayName}, {QStringLiteral("id"), rootId}};
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    const int s = rootId.isEmpty() ? m_host->spreadsheetDocument()->activeSheet() : sheetOf(rootId);
    if (s < 0 || s >= book.sheetCount()) { out.insert(QStringLiteral("missing"), true); return out; }
    const auto &state = book.sheetAt(s).threadedComments();
    const auto *root = commentById(state, rootId);
    out.insert(QStringLiteral("location"), book.sheetName(s) + (book.sheetAt(s).isHidden() ? tr(" (hidden)") : QString())
        + QLatin1Char('!') + addrText(root != nullptr ? root->cell : m_host->cursor()));
    out.insert(QStringLiteral("done"), root != nullptr && root->done);
    out.insert(QStringLiteral("error"), refusal(s));
    QVariantList messages;
    if (root != nullptr) {
        const auto roots = commentRoots(state);
        QHash<QString, QString> names;
        for (const auto &p : state.people) names.insert(p.id.toUpper(), p.displayName);
        for (const auto &c : state.comments) {
            if (roots.value(c.id.toUpper()).compare(rootId, Qt::CaseInsensitive) != 0) continue;
            messages.append(QVariantMap{{QStringLiteral("id"), c.id}, {QStringLiteral("author"), names.value(c.personId.toUpper())},
                                        {QStringLiteral("text"), c.text}, {QStringLiteral("time"), c.dateTime}, {QStringLiteral("reply"), !c.parentId.isEmpty()}});
        }
    }
    out.insert(QStringLiteral("messages"), messages);
    return out;
}
QVariantMap CalcReview::post(const QString &rootId, const QString &text, const QString &author)
{
    auto *doc = m_host->spreadsheetDocument();
    const int s = rootId.isEmpty() ? doc->activeSheet() : sheetOf(rootId);
    QString why = refusal(s), id = rootId;
    if (!why.isEmpty()) return {{QStringLiteral("error"), why}};
    const auto person = authorFor(author);
    const CellAddr cell = m_host->cursor();
    const bool ok = doc->editWorkbook(rootId.isEmpty() ? tr("New Comment") : tr("Reply to Comment"), [&](Workbook &book, qint32 *) {
        auto state = book.sheetAt(s).threadedComments();
        if (rootId.isEmpty()) {
            if (book.sheetAt(s).commentAt(cell) != nullptr) return tr("This cell has a note. Use Convert Notes to Comments first.");
            why = addCommentThread(&state, cell, person, text, &id);
        } else why = replyToComment(&state, rootId, person, text);
        if (!why.isEmpty()) return why;
        book.sheetAt(s).setThreadedComments(std::move(state));
        return QString();
    }, false, &why);
    m_host->refreshGrid();
    return {{QStringLiteral("error"), ok ? QString() : why}, {QStringLiteral("id"), id}};
}
QString CalcReview::editMessage(const QString &id, const QString &text)
{
    const int s = sheetOf(id);
    if (const auto why = refusal(s); !why.isEmpty()) return why;
    QString why;
    m_host->spreadsheetDocument()->editWorkbook(tr("Edit Comment"), [&](Workbook &book, qint32 *) {
        auto state = book.sheetAt(s).threadedComments();
        const auto *root = commentById(state, commentRootId(state, id));
        if (root == nullptr || root->done) return tr("Reopen this thread before editing.");
        why = editThreadComment(&state, id, text);
        if (!why.isEmpty()) return why;
        book.sheetAt(s).setThreadedComments(std::move(state));
        return QString();
    }, false, &why);
    m_host->refreshGrid();
    return why;
}
QString CalcReview::resolve(const QString &rootId, bool done)
{
    const int s = sheetOf(rootId);
    if (const auto why = refusal(s); !why.isEmpty()) return why;
    QString why;
    m_host->spreadsheetDocument()->editWorkbook(done ? tr("Resolve Comment") : tr("Reopen Comment"), [&](Workbook &book, qint32 *) {
        auto state = book.sheetAt(s).threadedComments();
        const auto error = resolveCommentThread(&state, rootId, done);
        if (!error.isEmpty()) return error;
        book.sheetAt(s).setThreadedComments(std::move(state));
        return QString();
    }, false, &why);
    m_host->refreshGrid();
    return why;
}
QString CalcReview::removeReply(const QString &id)
{
    const int s = sheetOf(id);
    if (const auto why = refusal(s); !why.isEmpty()) return why;
    QString why;
    m_host->spreadsheetDocument()->editWorkbook(tr("Delete Comment Reply"), [&](Workbook &book, qint32 *) {
        auto state = book.sheetAt(s).threadedComments();
        const auto *root = commentById(state, commentRootId(state, id));
        if (root == nullptr || root->done) return tr("Reopen this thread before deleting a reply.");
        if (const auto error = deleteCommentReply(&state, id); !error.isEmpty()) return error;
        book.sheetAt(s).setThreadedComments(std::move(state));
        return QString();
    }, false, &why);
    m_host->refreshGrid();
    return why;
}
QString CalcReview::runDeleteReply(const QString &id)
{
    m_commandReply = id;
    m_commandError.clear();
    sync(m_host->actions());
    const QString command = QString::fromLatin1(ActionId::kCalcDeleteCommentReply);
    const auto *entry = m_host->actions()->entry(command);
    if (!entry || !entry->isEnabled()) m_commandError = tr("This reply cannot be deleted.");
    else m_host->actions()->trigger(command);
    m_commandReply.clear();
    sync(m_host->actions());
    return m_commandError;
}
QString CalcReview::removeThread(const QString &rootId)
{
    const int s = sheetOf(rootId);
    if (const auto why = refusal(s); !why.isEmpty()) return why;
    QString why;
    m_host->spreadsheetDocument()->editWorkbook(tr("Delete Comment Thread"), [&](Workbook &book, qint32 *) {
        auto &sheet = book.sheetAt(s);
        auto state = sheet.threadedComments();
        const auto *root = commentById(state, rootId);
        if (root == nullptr) return tr("The comment thread no longer exists.");
        const CellAddr at = root->cell;
        const auto error = deleteCommentThread(&state, rootId);
        if (!error.isEmpty()) return error;
        sheet.setThreadedComments(std::move(state));
        sheet.clearCommentAt(at); // the imported legacy compatibility note
        return QString();
    }, false, &why);
    m_host->refreshGrid();
    return why;
}
QString CalcReview::runCommentCommand(const QString &command, const QString &rootId)
{
    if (command != QLatin1String(ActionId::kCalcResolveComment) && command != QLatin1String(ActionId::kCalcReopenComment)
        && command != QLatin1String(ActionId::kCalcDeleteThread)) return tr("Unknown comment command.");
    const QString previous = m_commandRoot;
    m_commandRoot = rootId;
    m_commandError.clear();
    sync(m_host->actions());
    const auto *entry = m_host->actions()->entry(command);
    if (!entry || !entry->isEnabled()) m_commandError = tr("This comment command is not available.");
    else m_host->actions()->trigger(command);
    m_commandRoot = previous;
    sync(m_host->actions());
    return m_commandError;
}
QString CalcReview::convertNotes()
{
    auto *doc = m_host->spreadsheetDocument();
    QString why;
    doc->editWorkbook(tr("Convert Notes to Comments"), [&](Workbook &book, qint32 *) {
        QHash<QString, CommentPerson> authors;
        authors.insert(m_author.displayName, m_author);
        for (int s = 0; s < book.sheetCount(); ++s) {
            auto &sheet = book.sheetAt(s);
            bool convertible = false;
            for (const auto &[cell, note] : sheet.comments().asKeyValueRange()) {
                Q_UNUSED(note);
                if (commentThreadAt(sheet.threadedComments(), {qint32(cell & 0xffffffffu), qint32(cell >> 32)}) == nullptr) { convertible = true; break; }
            }
            if (!convertible) continue;
            if (const auto error = refusal(s); !error.isEmpty()) return error;
            auto state = sheet.threadedComments();
            auto notes = sheet.comments();
            for (const auto &[cell, note] : sheet.comments().asKeyValueRange()) {
                const CellAddr at{qint32(cell & 0xffffffffu), qint32(cell >> 32)};
                if (commentThreadAt(state, at) != nullptr) continue; // an existing compatibility note
                const QString name = note.author.isEmpty() ? m_author.displayName : note.author;
                if (!authors.contains(name)) authors.insert(name, makeCommentPerson(name));
                const auto error = addCommentThread(&state, at, authors.value(name), note.text);
                if (!error.isEmpty()) return error;
                notes.remove(cell);
            }
            sheet.setComments(notes);
            sheet.setThreadedComments(std::move(state));
        }
        return QString();
    }, false, &why);
    m_host->refreshGrid();
    return why;
}
void CalcReview::showThread(const QString &id)
{
    const int s = sheetOf(id);
    if (s < 0) return;
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    if (book.sheetAt(s).isHidden()) {
        m_host->showStatusMessage(tr("This conversation is on a hidden worksheet. Unhide the sheet to navigate to its cell."));
        emit commentsRequested(id);
        return;
    }
    int view = 0;
    for (int before = 0; before < s; ++before) if (!book.sheetAt(before).isHidden()) ++view;
    m_host->setActiveSheet(view);
    const auto *root = commentById(m_host->sheet().threadedComments(), id);
    if (root != nullptr && m_host->grid() != nullptr) m_host->grid()->setCursorCell(root->cell);
    emit commentsRequested(id);
}
void CalcReview::navigate(int step)
{
    const auto list = threads();
    if (list.isEmpty()) return;
    int index = -1;
    const auto current = currentRoot();
    for (int i = 0; i < list.size(); ++i) if (list.at(i).toMap().value(QStringLiteral("id")).toString() == current) index = i;
    const int next = index < 0 ? (step < 0 ? int(list.size()) - 1 : 0)
                               : (index + step + int(list.size())) % int(list.size());
    showThread(list.at(next).toMap().value(QStringLiteral("id")).toString());
}
void CalcReview::createActions(Quick::ActionModel *model)
{
    m_accessibility->createActions(model);
    m_editRanges->createActions(model);
    const auto make = [&](const char *id, const QString &label, const char *icon, const std::function<void()> &run) {
        auto *action = model->add(QString::fromLatin1(id), label, {}, QString::fromLatin1(icon));
        connect(action, &Quick::ActionEntry::triggered, this, [this, run] { if (!m_host->m_syncing) run(); });
        return action;
    };
    auto *statistics = make(ActionId::kCalcWorkbookStatistics, tr("Workbook &Statistics…"), "list-ordered", [this] { emit statisticsRequested(); });
    statistics->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+G")));
    auto *add = make(ActionId::kCalcNewComment, tr("New &Comment…"), "message-square-plus", [this] { emit commentsRequested(currentRoot()); });
    add->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+M")));
    make(ActionId::kCalcShowComments, tr("Show Co&mments…"), "message-square", [this] {
        QString id = currentRoot();
        if (id.isEmpty() && !threads().isEmpty()) id = threads().first().toMap().value(QStringLiteral("id")).toString();
        if (!id.isEmpty()) showThread(id);
    });
    make(ActionId::kCalcPreviousComment, tr("&Previous Comment"), "message-square", [this] { navigate(-1); });
    make(ActionId::kCalcNextComment, tr("&Next Comment"), "message-square", [this] { navigate(1); });
    const auto contextCommand = [&](const char *id, const QString &label, const std::function<QString(const QString &)> &run) {
        make(id, label, "message-square", [this, run] {
            m_commandError = run(m_commandRoot.isEmpty() ? currentRoot() : m_commandRoot);
            if (!m_commandError.isEmpty()) m_host->showStatusMessage(m_commandError);
        });
    };
    contextCommand(ActionId::kCalcResolveComment, tr("&Resolve Thread"), [this](const QString &id) { return resolve(id, true); });
    contextCommand(ActionId::kCalcReopenComment, tr("Re&open Thread"), [this](const QString &id) { return resolve(id, false); });
    contextCommand(ActionId::kCalcDeleteThread, tr("&Delete Thread"), [this](const QString &id) { return removeThread(id); });
    make(ActionId::kCalcConvertNotes, tr("Convert Notes to Comments"), "message-square", [this] {
        const auto why = convertNotes();
        if (!why.isEmpty()) m_host->showStatusMessage(why);
    });
    // A reply is selected inside the conversation dialog; it has no cursor-only target.
    make(ActionId::kCalcDeleteCommentReply, tr("Delete Reply"), "trash-2", [this] { m_commandError = removeReply(m_commandReply); });
    sync(model);
}
void CalcReview::insertMenus(Quick::MenuTree *tree)
{
    m_accessibility->insertMenus(tree);
    m_editRanges->insertMenus(tree);
    using Quick::MenuNode;
    tree->appendTo(QStringLiteral("calcReviewMenu"), MenuNode::action(QString::fromLatin1(ActionId::kCalcWorkbookStatistics)));
    tree->appendTo(QStringLiteral("calcReviewMenu"), MenuNode::separator());
    for (const char *id : {ActionId::kCalcNewComment, ActionId::kCalcShowComments, ActionId::kCalcPreviousComment,
                           ActionId::kCalcNextComment, ActionId::kCalcConvertNotes, ActionId::kCalcResolveComment,
                           ActionId::kCalcReopenComment, ActionId::kCalcDeleteThread}) {
        tree->appendTo(QStringLiteral("calcReviewMenu"), MenuNode::action(QString::fromLatin1(id)));
    }
}
void CalcReview::sync(Quick::ActionModel *model)
{
    model->setEnabled(QString::fromLatin1(ActionId::kCalcNewComment), refusal(m_host->spreadsheetDocument()->activeSheet()).isEmpty());
    bool notes = false;
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    for (int s = 0; s < book.sheetCount(); ++s) {
        const auto &sheet = book.sheetAt(s);
        for (const auto &[key, note] : sheet.comments().asKeyValueRange()) {
            Q_UNUSED(note);
            if (commentThreadAt(sheet.threadedComments(), {qint32(key & 0xffffffffu), qint32(key >> 32)}) == nullptr) notes = true;
        }
    }
    model->setEnabled(QString::fromLatin1(ActionId::kCalcConvertNotes), notes);
    const QString context = m_commandRoot.isEmpty() ? currentRoot() : m_commandRoot;
    const int s = sheetOf(context);
    const auto *root = s >= 0 ? commentById(book.sheetAt(s).threadedComments(), context) : nullptr;
    const bool editable = root != nullptr && root->parentId.isEmpty() && refusal(s).isEmpty();
    model->setEnabled(QString::fromLatin1(ActionId::kCalcResolveComment), editable && !root->done);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcReopenComment), editable && root->done);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcDeleteThread), editable);
    const int replySheet = sheetOf(m_commandReply);
    const auto *reply = replySheet >= 0 ? commentById(book.sheetAt(replySheet).threadedComments(), m_commandReply) : nullptr;
    const auto *replyRoot = reply != nullptr ? commentById(book.sheetAt(replySheet).threadedComments(), commentRootId(book.sheetAt(replySheet).threadedComments(), reply->id)) : nullptr;
    model->setEnabled(QString::fromLatin1(ActionId::kCalcDeleteCommentReply), reply != nullptr && !reply->parentId.isEmpty()
        && replyRoot != nullptr && !replyRoot->done && refusal(replySheet).isEmpty());
    const bool any = !threads().isEmpty();
    for (const char *id : {ActionId::kCalcShowComments, ActionId::kCalcPreviousComment, ActionId::kCalcNextComment}) model->setEnabled(QString::fromLatin1(id), any);
}
} // namespace QindaOffice::Apps::QindaCalc
