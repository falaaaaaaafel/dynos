.pragma library

// What About This Mac says, from what the kernel says: model, processor, memory, version, kernel, storage.
const MODELS = { "MacBookPro15,4": "MacBook Pro, 13-inch, 2019" }

function model(raw) {
    if (MODELS[raw] || !/^[A-Za-z]+[0-9]+,[0-9]+$/.test(raw)) return MODELS[raw] || raw
    return raw.replace(/([a-z])([A-Z0-9])/g, "$1 $2").replace("Mac Book", "MacBook")
}
// "Intel(R) Core(TM) i5-8257U CPU @ 1.40GHz" is "Intel Core i5-8257U, 1.4 GHz".
function processor(raw) {
    const speed = /@ *([0-9.]+) *GHz/i.exec(raw)
    const name = raw.replace(/\((R|TM)\)/gi, "").replace(/ *@.*$/, "").replace(/ (CPU|Processor)\b/g, "").replace(/ [0-9]+-Core\b.*$/, "").replace(/ +/g, " ").trim()
    return name + (speed ? ", " + Number(speed[1]) + " GHz" : "")
}
// "7.3.11-arch1-2" is 7.3.11: who packed it says nothing to a person.
function of(lines) {
    const facts = { "Model": model(lines[0] || ""), "Processor": processor(lines[1] || ""), "Memory": lines[2], "Version": lines[3], "Kernel": (lines[4] || "").replace(/^([0-9]+(\.[0-9]+)+)\b.*$/, "$1"), "Storage": lines[5] }
    for (const key of Object.keys(facts)) if (!facts[key]) delete facts[key]
    return facts
}
