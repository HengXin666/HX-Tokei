// Plain records shared by the tracker, store, rules and reports
#pragma once

#include <QString>

namespace tokei {

// What KWin reports for the active window; an empty cls means no window (desktop, nothing focused)
struct WindowInfo {
    QString cls;
    QString name;
    QString caption;
    QString desktop;
    qint64 pid = 0;
    bool empty() const { return cls.isEmpty() && caption.isEmpty(); }
};

// Process snapshot taken when the window gains focus; fg is the terminal foreground job label (claude, nvim)
struct ProcSnap {
    QString exe;
    QString cmdline;
    QString fg;
};

// Active tab as the browser extension sees it; title is only used to match the window caption, never stored
struct BrowserState {
    QString site;
    QString kind;
    QString title;
    qint64 atMs = 0;
};

struct Span {
    qint64 id = 0;
    qint64 startMs = 0;
    qint64 endMs = 0;
    QString cls;
    QString name;
    QString desktop;
    QString title;
    qint64 pid = 0;
    QString exe;
    QString cmdline;
    QString fg;
    QString category;
    QString site;
    QString siteKind;
    QString siteSrc; // ext, title or empty
    bool isPrivate = false;
    qint64 durationMs() const { return endMs > startMs ? endMs - startMs : 0; }
};

} // namespace tokei
