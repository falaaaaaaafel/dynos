---
name: complexity
description: Works out how the time and the memory of code grow.
words: what is time/space/big complexity/o of, time/space complexity of, what is complexity of this/that code/function/algorithm/query, complexity of this/that code/function/algorithm, analyze/analyse complexity, analyze/analyse time/space complexity, big o of, berapa/apa kompleksitas, kompleksitas waktu/ruang/memori, analisis/hitung kompleksitas
input: selection, clipboard, file, nothing
gives: speech
most: 350
---
Work out how the time and the memory of the code grow with its input.

Do this:
1. Say what n is, such as the length of the list.
2. Go through the loops. One loop over n: O(n). A loop in a loop: O(n squared). Halving each time: O(log n). Sorting: O(n log n).
3. Look for hidden loops: `x in list`, list.insert(0, x), slices and joins are O(n). `x in set` and a dict are O(1).
4. Steps one after the other: only the largest counts. Steps inside each other: multiply.
5. Memory: what grows with n?

Answer: first time and memory, then which line decides it, then how it could be made better, if it could. At most six sentences. Say "n squared", not "n^2".
