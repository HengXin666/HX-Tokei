// Sends {host, path, title} of the focused tab to the native host on change; query strings and fragments never leave
const HOST = "hx_tokei_host";
let port = null;
let last = "";
let backoff = 2000;

function connect() {
    port = browser.runtime.connectNative(HOST);
    port.onDisconnect.addListener(() => {
        port = null;
        last = "";
        // host missing or crashed: retry with backoff up to 10 minutes, nothing runs while connected
        setTimeout(connect, backoff);
        backoff = Math.min(backoff * 2, 600000);
    });
    backoff = 2000;
    report();
}

function send(msg) {
    const key = JSON.stringify(msg);
    if (key === last || !port)
        return;
    last = key;
    port.postMessage(msg);
}

function describe(tab) {
    if (!tab || tab.incognito)
        return { type: "none" };
    let url;
    try {
        url = new URL(tab.url);
    } catch (e) {
        return { type: "tab", host: "", path: "/", title: tab.title || "" };
    }
    const web = url.protocol === "https:" || url.protocol === "http:";
    return { type: "tab", host: web ? url.hostname : "", path: web ? url.pathname : "/", title: tab.title || "" };
}

async function report() {
    try {
        const win = await browser.windows.getLastFocused();
        if (!win || !win.focused) {
            send({ type: "none" });
            return;
        }
        const [tab] = await browser.tabs.query({ active: true, windowId: win.id });
        send(describe(tab));
    } catch (e) {
        send({ type: "none" });
    }
}

browser.tabs.onActivated.addListener(report);
browser.tabs.onUpdated.addListener((id, change, tab) => {
    if (tab.active)
        report();
}, { properties: ["url", "title"] });
browser.windows.onFocusChanged.addListener(report);
browser.idle.onStateChanged.addListener((state) => {
    if (state === "active") {
        last = "";
        report();
    }
});

connect();
