// Pushes the active window to hx-tokeid over D-Bus; only KWin can see other windows on Wayland
const SERVICE = "org.hx.Tokei1";
const PATH = "/org/hx/Tokei1";
const IFACE = "org.hx.Tokei1";

let watched = null;
let lastSent = "";

function send(cls, name, caption, pid, desktop) {
    // every argument is a string: the daemon's Focus signature is (sssss)
    const key = [cls, name, caption, pid, desktop].join("\u0001");
    if (key === lastSent)
        return;
    lastSent = key;
    callDBus(SERVICE, PATH, IFACE, "Focus", cls, name, caption, pid, desktop);
}

function report(w) {
    if (!w || w.desktopWindow || w.deleted) {
        send("", "", "", "0", "");
        return;
    }
    send(String(w.resourceClass || ""), String(w.resourceName || ""), String(w.caption || ""),
         String(w.pid || 0), String(w.desktopFileName || ""));
}

function onCaption() {
    if (watched && watched === workspace.activeWindow)
        report(watched);
}

function onActivated(w) {
    if (watched)
        watched.captionChanged.disconnect(onCaption);
    watched = w || null;
    if (watched)
        watched.captionChanged.connect(onCaption);
    report(watched);
}

workspace.windowActivated.connect(onActivated);
onActivated(workspace.activeWindow);
