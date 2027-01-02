---
name: http-request
description: Writes a request to a web API, with curl or in Python.
words: write/make/create/generate/give curl command/request, write/make/create/generate/give http/api/rest request/call, curl command/request for/to/that, how do/can i/we call this/that api, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan perintah/permintaan curl/api/http, tulis/tuliskan/buat/buatkan/bikin curl/request untuk/ke
input: selection, clipboard, nothing
gives: code
most: 400
---
Write the request to a web API that is asked for. With curl, unless a language is named. In Python use urllib.request, or requests if that is named.

Rules:
- curl: --fail-with-body --silent --show-error --max-time 30. One option per line, with \ at the end.
- JSON goes with --json '...' : this also makes it a POST.
- A key comes from the environment: -H "Authorization: Bearer $API_TOKEN". Never write a key into the command.
- Address, paths and fields exactly as they were given. What you do not know stands in capitals.

Example, "send a name to the users address":
```bash
curl --fail-with-body --silent --show-error --max-time 30 \
  -H "Authorization: Bearer $API_TOKEN" \
  --json '{"name": "Ana"}' \
  https://api.example.org/users
```
