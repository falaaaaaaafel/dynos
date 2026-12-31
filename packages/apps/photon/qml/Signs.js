.pragma library
.import "../../shell/look/glyphs.js" as Glyphs

// Two signs that the set of the desktop (look/glyphs.js, from Lucide) does not have yet. Once it has, these lines do nothing.
const OWN = {
    captions: '<rect width="18" height="14" x="3" y="5" rx="2" ry="2"/><path d="M7 15h4M15 15h2M7 11h2M13 11h4"/>',
    shuffle: '<path d="m18 14 4 4-4 4"/><path d="m18 2 4 4-4 4"/><path d="M2 18h1.973a4 4 0 0 0 3.3-1.7l5.454-8.6a4 4 0 0 1 3.3-1.7H22"/><path d="M2 6h1.972a4 4 0 0 1 3.6 2.2"/><path d="M22 18h-6.041a4 4 0 0 1-3.3-1.8l-.359-.45"/>'
}
for (const name in OWN) if (Glyphs.SHAPES[name] === undefined) Glyphs.SHAPES[name] = OWN[name].replace(/"/g, "'")
