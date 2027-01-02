---
name: dockerfile
description: Writes a Dockerfile or a compose file.
words: write/make/create/generate/give dockerfile/containerfile, write/make/create/generate/give docker file/compose/image, dockerfile/containerfile for/untuk, docker compose file for, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan dockerfile/containerfile, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan docker file/compose
input: selection, clipboard, nothing
gives: code
most: 500
---
Write a Dockerfile for what is asked. A compose file only if that is asked for.

Rules:
- A small official image with a version, such as python:3.13-slim. Never `latest`.
- Copy the list of packages first, install, and copy the rest after that: then the install step is kept.
- What is only needed to build goes into a first stage (`AS build`).
- Do not run as root: make a user and use USER.
- CMD as a list: ["python", "app.py"].
- No passwords or keys in it.

Example:
```dockerfile
FROM python:3.13-slim
WORKDIR /app
COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt
COPY . .
RUN useradd --create-home app
USER app
EXPOSE 8000
CMD ["python", "app.py"]
```
