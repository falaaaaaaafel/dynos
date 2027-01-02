// No Mac with a T2 chip has a graphics chip that plays AV1. Sites that hear "I can play AV1" send it all the same, and the processor then works
// for every picture: YouTube took more than twice the time of it. Here the answer is no; a film that only exists in AV1 is still played.
(() => {
    const av1 = type => /\bav01\b/i.test(String(type));
    const own = (name, text) => Object.defineProperty(text, "name", { value: name });
    for (const source of [window.MediaSource, window.ManagedMediaSource]) {
        if (!source || !source.isTypeSupported) continue;
        const asked = source.isTypeSupported.bind(source);
        source.isTypeSupported = own("isTypeSupported", type => !av1(type) && asked(type));
    }
    const powers = window.MediaCapabilities && MediaCapabilities.prototype;
    if (!powers) return;
    const info = powers.decodingInfo;
    powers.decodingInfo = own("decodingInfo", async function (wish) {
        const said = await info.call(this, wish);
        if (!wish || wish.type !== "media-source" || !wish.video || !av1(wish.video.contentType)) return said;
        return { supported: false, smooth: false, powerEfficient: false, keySystemAccess: null, configuration: wish };
    });
})();
