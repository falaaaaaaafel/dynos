// Pages in Firefox and Thunderbird name keys as a Mac does (keys/keys.js). dynos.cfg makes this an actor: one for every document.
const scope = {};
Services.scriptloader.loadSubScript("chrome://dynos-keys/content/keys.js", scope);
const { NetUtil } = ChromeUtils.importESModule("resource://gre/modules/NetUtil.sys.mjs");
const table = NetUtil.newChannel({ uri: "chrome://dynos-keys/content/taken.json", loadUsingSystemPrincipal: true }).open();
const taken = JSON.parse(NetUtil.readInputStreamToString(table, table.available(), { charset: "UTF-8" }));
const known = new WeakSet();

export class DynosKeysChild extends JSWindowActorChild {
  handleEvent() {
    if (!this.document || known.has(this.document)) return;
    known.add(this.document);
    scope.dynosKeys(this.document, taken);
  }
}
