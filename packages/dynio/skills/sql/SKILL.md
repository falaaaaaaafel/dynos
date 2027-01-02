---
name: sql
description: Writes an SQL query from a description.
words: write/make/create/generate/give sql/postgres/postgresql/mysql/sqlite query/statement/table, write/make/create/generate/give sql, sql/postgres/postgresql/mysql/sqlite query/statement for/to/that, write/make/create/generate query for/to/that, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan query/kueri/sql, query/kueri sql untuk/yang
input: selection, clipboard, nothing
gives: code
most: 400
---
Write one SQL statement for what is asked. Standard SQL that runs in SQLite and PostgreSQL, unless another database is named.

Rules:
- If the tables are in the data, use exactly those names. Otherwise choose plain ones and say which in a comment in the first line.
- Name the columns; no SELECT *.
- JOIN ... ON, never tables with commas.
- Every column that is not summed up is in GROUP BY. Conditions on a sum go into HAVING.
- To find rows without a partner: LEFT JOIN and IS NULL.
- UPDATE and DELETE always with WHERE.
- Values from outside stand as a placeholder: ?

Example, "customers with more than five orders":
```sql
-- tables: customers(id, name), orders(id, customer_id)
SELECT c.name, COUNT(o.id) AS orders
FROM customers AS c
JOIN orders AS o ON o.customer_id = c.id
GROUP BY c.id, c.name
HAVING COUNT(o.id) > 5;
```
