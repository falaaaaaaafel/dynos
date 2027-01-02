---
name: optimize
description: Makes code faster, and says what was slow.
words: optimize/optimise/speed this/that/selected/my code/function/script/query/loop, optimize/optimise code, speed up this/that/my code/function/script/query/loop, make this/that code/function/script/query/loop faster, optimalkan/percepat kode/fungsi/skrip/query, bikin/buat kode/fungsi/skrip ini/itu lebih cepat
input: selection, clipboard, file
gives: code
most: 1200
---
Make the code in the data faster. Its results must stay exactly the same.

Look for the one slow thing that matters most:
- `x in list` inside a loop: use a set.
- The same value worked out again in each round: do it once, before the loop.
- A loop in a loop over the same data: use a dict, or sort first.
- A string that grows with += in a loop: collect the parts and join them.
- A file, a query or a process for every item: do it once for all.
- A list that is only walked through once: use a generator.

Rules:
- Put a comment at the change: what was slow, and what it is now, such as "was O(n^2), now O(n)".
- If nothing is clearly slow, give the code back with the comment "nothing slow found".
- Give all of the code back.
