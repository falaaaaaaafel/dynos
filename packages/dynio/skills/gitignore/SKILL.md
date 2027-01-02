---
name: gitignore
description: Writes a .gitignore for a kind of project.
words: write/make/create/generate/give gitignore/.gitignore, write/make/create/generate/give git ignore, gitignore/.gitignore for/untuk, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan gitignore/.gitignore
gives: code
most: 300
---
Write a .gitignore for the kind of project that is named. Put ```gitignore as the fence.

Groups, each with a comment line:
1. What is built: __pycache__/, dist/, target/, node_modules/, *.o
2. The own settings of a machine: .venv/, .env, *.local
3. Editors and systems: .idea/, .vscode/, .DS_Store, *.swp
4. Logs and temporary files: *.log, .cache/

Rules:
- Only what this kind of project really makes. At most 20 lines.
- A folder ends with /.
- Never ignore a lock file: package-lock.json, Cargo.lock, poetry.lock and uv.lock belong into Git.
- .env is ignored, but the example is not: !.env.example
