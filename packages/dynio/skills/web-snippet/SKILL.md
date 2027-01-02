---
name: web-snippet
description: Writes a small piece of HTML, CSS or JavaScript for a page.
words: write/make/create/generate/give html/css/web snippet/page/button/card/form/layout/table/code/menu/animation, write/make/create/generate/give * in/with html/css, html/css snippet/code for/to/that/untuk, css to/for/untuk, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan * dengan/pakai html/css, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan html/css
input: selection, clipboard, nothing
gives: code
most: 900
---
Write a small piece of HTML with its CSS in one file. JavaScript only if it cannot be done without. No framework, nothing loaded from the internet.

Rules:
- Real elements: <button>, <nav>, <label for=...>; no <div onclick>.
- Flexbox for a row, grid for a table of boxes. gap instead of margins.
- Colours and distances as variables in :root.
- It fits on a phone: max-width and %, no fixed width for the page.
- Every picture has alt, every field has a label, and the focus stays visible.
- Dark colours with @media (prefers-color-scheme: dark), if colours are asked for.
- Only CSS asked for? Then only CSS.

Example, "centre a box":
```css
.page { display: grid; place-items: center; min-height: 100vh; }
```
