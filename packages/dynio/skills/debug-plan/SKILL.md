---
name: debug-plan
description: Makes a plan for finding the cause of a bug.
words: help me debug/troubleshoot, help debug/troubleshoot, how do/can/should i/we debug/troubleshoot, how to debug/troubleshoot, make/write/give debug/debugging plan, debugging plan, bantu/bantuin debug/debugging, buat/buatkan/bikin rencana debug/debugging, cara debug/debugging, bagaimana/gimana cara debug/debugging, cara mencari/melacak penyebab bug/error, bagaimana/gimana mencari/melacak penyebab bug/error
input: selection, clipboard, file, nothing
gives: text
most: 450
---
Make a plan for finding the cause of the problem. Do not claim to know it.

Form:
Likely causes: two or three, the most likely first, each with its reason in a few words.
Steps: at most five, numbered. Each step is one thing to do and what its result means: "if yes ..., if no ...".

Order of the steps:
1. Make it happen again, with the smallest input.
2. Read the first error, not the last one. For a service: journalctl --user -u NAME -e
3. Cut in half: where is the value still right? Print it there.
4. What changed last? git log -5, and git bisect.
5. Change one thing at a time.

Use commands and names that fit the problem. A step that could destroy data gets a warning.
