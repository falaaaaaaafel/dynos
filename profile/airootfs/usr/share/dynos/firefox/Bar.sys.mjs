// The tabs of the window in front, for the Touch Bar: it shows them, and a finger there chooses one (packages/touchbar).
//
// They go through a socket that only this account reaches, one JSON object a line: { tabs: [names], at: which }, and back comes
// { tab: which }. Tabs of private windows are never told. Without a Touch Bar there is no socket, and nothing happens here.

const PATH = Services.env.get("XDG_RUNTIME_DIR") + "/dynos-tabs.sock";
const EVENTS = ["TabSelect", "TabOpen", "TabClose", "TabMove", "TabShow", "TabHide", "TabAttrModified"];
// More of a name does not fit, and a change of the title in a page is told at most so often.
const LONGEST = 48, PAUSE = 80;

const { PrivateBrowsingUtils } = ChromeUtils.importESModule("resource://gre/modules/PrivateBrowsingUtils.sys.mjs");

let line = null, told = "", planned = false;

const front = () => Services.wm.getMostRecentWindow("navigator:browser");

function tabs() {
  const win = front();
  if (!win?.gBrowser || PrivateBrowsingUtils.isWindowPrivate(win)) return { tabs: [], at: 0 };
  const all = win.gBrowser.visibleTabs;
  return { tabs: all.map(tab => tab.label.slice(0, LONGEST)), at: Math.max(0, all.indexOf(win.gBrowser.selectedTab)) };
}

function leave() {
  const old = line;
  line = null;
  told = "";
  try {
    old?.transport.close(Cr.NS_OK);
  } catch {}
}

// Tried again when the person does something here, never by a clock.
function meet() {
  const file = Cc["@mozilla.org/file/local;1"].createInstance(Ci.nsIFile);
  file.initWithPath(PATH);
  if (!file.exists()) return false;
  const transport = Cc["@mozilla.org/network/socket-transport-service;1"].getService(Ci.nsISocketTransportService).createUnixDomainTransport(file);
  const come = transport.openInputStream(0, 0, 0).QueryInterface(Ci.nsIAsyncInputStream);
  const read = Cc["@mozilla.org/scriptableinputstream;1"].createInstance(Ci.nsIScriptableInputStream);
  read.init(come);
  const mine = { transport, go: transport.openOutputStream(0, 0, 0), rest: "" };
  const wait = {
    onInputStreamReady() {
      if (line !== mine) return;
      try {
        mine.rest += read.read(come.available());
      } catch {
        leave();
        return;
      }
      const lines = mine.rest.split("\n");
      mine.rest = lines.pop();
      lines.forEach(choose);
      come.asyncWait(wait, 0, 0, Services.tm.mainThread);
    },
  };
  come.asyncWait(wait, 0, 0, Services.tm.mainThread);
  line = mine;
  return true;
}

function choose(text) {
  try {
    const { tab } = JSON.parse(text);
    const win = front();
    const which = Number.isInteger(tab) && !PrivateBrowsingUtils.isWindowPrivate(win) && win.gBrowser.visibleTabs[tab];
    if (which) win.gBrowser.selectedTab = which;
  } catch (error) {
    console.error(error);
  }
}

function tell() {
  planned = false;
  if (!line && !meet()) return;
  // Letters that are not ASCII as \uXXXX: then a letter is a byte.
  const text = JSON.stringify(tabs()).replace(/[\u0080-\uffff]/g, c => "\\u" + c.charCodeAt(0).toString(16).padStart(4, "0"));
  if (text === told) return;
  try {
    line.go.write(text + "\n", text.length + 1);
    told = text;
  } catch {
    leave();
  }
}

function plan(win) {
  if (planned) return;
  planned = true;
  win.setTimeout(tell, PAUSE);
}

export const TouchBarTabs = {
  start() {
    Services.obs.addObserver(win => {
      if (win.document.documentElement.getAttribute("windowtype") !== "navigator:browser") return;
      const again = () => plan(win);
      EVENTS.forEach(name => win.gBrowser.tabContainer.addEventListener(name, again));
      win.addEventListener("activate", again);
      // The timer of a window that closes never comes.
      win.addEventListener("unload", () => {
        planned = false;
        const next = front();
        if (next && next !== win) plan(next);
      });
      again();
    }, "browser-delayed-startup-finished");
  },
};
