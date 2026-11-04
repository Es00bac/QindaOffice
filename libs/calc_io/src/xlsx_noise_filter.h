// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Silences the one message QXlsx prints for every ordinary workbook while the importer reads
// (split out of xlsx_read.cpp, M107).

#include <QByteArray>
#include <QDebug>
#include <QLoggingCategory>

#include <cstdio>

namespace QindaOffice::Calc::IO {

// AGENT-NOTE: QXlsx's worksheet reader calls qWarning("no count") for every
// <mergeCells> element that omits the optional `count` attribute — which is
// normal (Open XML SDK writers omit it) and printed eleven times for one
// real workbook, so it was the only thing a user saw on the console when
// opening a file. The vendored library stays pristine: third_party/QXlsx is
// upstream at a pinned commit, and a local commit there would not survive a
// fresh `git submodule update`. So the importer silences exactly that one
// message for the duration of its own read and forwards everything else.
class QXlsxNoiseFilter {
public:
    QXlsxNoiseFilter() { s_previous = qInstallMessageHandler(&handle); }
    ~QXlsxNoiseFilter() { qInstallMessageHandler(s_previous); }
    QXlsxNoiseFilter(const QXlsxNoiseFilter &) = delete;
    QXlsxNoiseFilter &operator=(const QXlsxNoiseFilter &) = delete;

private:
    static void handle(QtMsgType type, const QMessageLogContext &context, const QString &message)
    {
        if (type == QtWarningMsg && message == QLatin1String("no count")) {
            return;
        }
        if (s_previous != nullptr) {
            s_previous(type, context, message);
            return;
        }
        // AGENT-GUARD: never re-emit through qWarning() here — this handler
        // IS the installed one, so that would recurse forever. Format the
        // line the way the default handler does and write it out.
        const QByteArray line = qFormatLogMessage(type, context, message).toLocal8Bit();
        fprintf(stderr, "%s\n", line.constData());
    }

    inline static QtMessageHandler s_previous = nullptr;
};

} // namespace QindaOffice::Calc::IO
