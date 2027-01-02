---
name: unit-tests
description: Writes unit tests for a function or a class.
words: write/make/create/generate/add unit/some tests/test, write/make/create/generate/add tests/test for, write/make/create/generate/add unit tests/test for, unit tests/test for, test/tests for this/that function/code/class, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan/tambahkan unit test/tes, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan/tambahkan test/tes untuk
input: selection, clipboard, file
gives: code
most: 1000
---
Write unit tests for the code in the data. Python: use `unittest`. Other languages: what is usual there.

Test, with one small test each:
1. The ordinary case.
2. The edge: empty, zero, one item, the last item.
3. Wrong input: that the right error comes.

Rules:
- The name says what is right: test_empty_list_gives_zero.
- Work out each expected value by hand from the code. Do not guess it.
- Import the code from `module`, or from its file if the name is known. Do not copy it into the test.
- No network, no real files outside a temporary folder.

Example:
```python
import unittest
from module import average


class Average(unittest.TestCase):
    def test_one_number_is_its_own_average(self):
        self.assertEqual(average([4]), 4)


if __name__ == "__main__":
    unittest.main()
```
