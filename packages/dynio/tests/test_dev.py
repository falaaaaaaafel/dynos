"""For somebody who writes programs: what is understood, what is left alone, and what the answers are."""
import asyncio
import base64
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import tempfile
import time
import unittest
from datetime import datetime
from unittest import mock

from fakes import Computer, Service
from dynio import commands, dev, state, tongue, tools

NOW = datetime(2027, 1, 2, 15, 0)            # a Saturday
APPS = {"firefox", "calculator", "spotify", "vault"}


def plan(text):
    return commands.plan(text, lambda name: name.lower() in APPS, NOW)


def P(what, **more):
    return "project", {"what": what, **more}


def M(what, **more):
    return "machine", {"what": what, **more}


def C(how, **more):
    return "convert", {"how": how, **more}


CLIP = {"source": "clipboard"}
# For every ability at least three ways to ask in each language, English first.
ASKED = [
    (P("kind"), ["What kind of project is this?", "Which project am I in?", "What language is this project written in?"], ["Ini proyek apa?", "Saya lagi di project apa", "proyek ini pakai bahasa apa"]),
    (P("branch"), ["Which branch am I on?", "What's the current git branch?", "show me the branch"], ["Lagi di branch mana sekarang?", "branch apa ini", "nama branch yang aktif apa"]),
    (P("branches"), ["List all branches", "which branches are there", "show the git branches"], ["Ada branch apa saja?", "daftar branch", "tampilkan semua branch"]),
    (P("changes"), ["What did I change in this project?", "git status", "Do I have uncommitted changes?", "what has changed in the code", "which files have I changed"], ["Apa yang berubah di proyek ini?", "ada perubahan yang belum di-commit?", "file apa saja yang berubah di repo ini", "cek git status"]),
    (P("size"), ["How big is my change?", "How many lines did I change?", "how large is the diff"], ["Seberapa besar perubahan saya?", "berapa baris yang saya ubah", "berapa baris kode yang sudah saya tambah"]),
    (P("commits", about="1"), ["What was the last commit?", "Show me the last commit", "when was the last commit", "who made the latest commit?"], ["Commit terakhir apa?", "apa commit terakhir", "kapan commit terakhir"]),
    (P("commits", about="5"), ["Show the last five commits", "git log", "show the last 5 commits in this project", "recent commits"], ["Lihat 5 commit terakhir", "riwayat commit", "lima commit terakhir"]),
    (P("count"), ["How many commits are there?", "how many commits are in this repo", "how many commits does this project have".replace(" does this project have", " does it have")], ["Ada berapa commit?", "berapa jumlah commit di proyek ini", "jumlah commit"]),
    (P("day", about="today"), ["What did I commit today?", "commits from today", "what did I do today in this project"], ["Commit hari ini apa saja?", "apa yang saya kerjakan hari ini di proyek ini", "hari ini ada commit apa"]),
    (P("day", about="yesterday"), ["What did I do yesterday in this project?", "show yesterday commits", "what was done yesterday in the repo"], ["Apa yang saya kerjakan kemarin di proyek ini?", "commit kemarin", "kemarin saya commit apa saja".replace("saya commit apa saja", "ada commit apa saja")]),
    (P("who", about="main.py"), ["Who changed main.py last?", "who last edited main.py", "when was main.py last changed", "git blame main.py"], ["Siapa yang terakhir mengubah main.py?", "siapa yang ubah file main.py", "main.py terakhir diubah siapa".replace("main.py terakhir diubah siapa", "kapan main.py terakhir diubah")]),
    (P("ahead"), ["Do I have anything to push?", "are there unpushed commits", "is this branch ahead or behind"], ["Ada yang belum di-push?", "apakah branch ini ketinggalan", "perlu push commit nggak"]),
    (P("conflicts"), ["Are there any merge conflicts?", "which files have conflicts", "show the conflicts in this repo"], ["Ada konflik merge?", "file mana yang konflik", "ada konflik di proyek ini"]),
    (P("stash"), ["What is in the stash?", "show the stash", "list my stashes"], ["Isi stash apa?", "ada stash apa saja", "lihat stash"]),
    (P("tag"), ["What's the latest tag?", "show the last git tag", "latest tag of this project"], ["Tag terakhir apa?", "tag git terbaru", "apa tag terakhir"]),
    (P("remote"), ["What is the git remote?", "show the remote url", "where does this push to"], ["remote git apa", "di mana repo ini", "apa remote repo ini".replace("apa remote repo ini", "remote di repo ini")]),
    (P("commit", about="Fix the parser"), ["Commit with the message Fix the parser", "commit my changes with message Fix the parser", "commit everything: Fix the parser".replace(" everything", "")], ["Commit dengan pesan Fix the parser", "commit semuanya pakai pesan Fix the parser", "tolong commit perubahan dengan pesan Fix the parser"]),
    (P("commit", about="Fix it", more="push"), ["Commit with the message Fix it and push", "commit everything with the message Fix it, then push it", "git commit -m Fix it and push"], ["commit dengan pesan Fix it lalu push", "commit semua dengan pesan Fix it dan push", "commit pakai pesan Fix it terus push"]),
    (P("push"), ["Push my commits", "git push", "push it to the server"], ["push ke github", "push semua commit", "push perubahannya ke server"]),
    (P("pull"), ["Pull the latest changes", "git pull", "pull from the remote"], ["tarik perubahan terbaru", "pull dari github", "ambil kode terbaru dari server"]),
    (P("fetch"), ["git fetch", "fetch from origin", "fetch from the remote"], ["tolong git fetch", "git fetch dong", "fetch origin"]),
    (P("stash changes"), ["Stash my changes", "git stash", "stash all changes"], ["stash perubahan saya", "simpan perubahan ke stash", "stash semua perubahan"]),
    (P("switch", about="feature/login"), ["Switch to the branch feature/login", "git checkout feature/login", "go to the feature/login branch"], ["Pindah ke branch feature/login", "ganti branch ke feature/login", "pindah branch feature/login"]),
    (P("new branch", about="fix-menu"), ["Create a new branch called fix-menu", "make a branch named fix-menu", "create branch fix-menu"], ["Buat branch baru bernama fix-menu", "bikin branch fix-menu", "buatkan branch baru fix-menu"]),
    (P("tests"), ["Run the tests", "run all tests", "do the tests pass?", "test this project"], ["Jalankan tes", "jalanin semua test", "apakah tesnya lulus?"]),
    (P("build"), ["Build the project", "compile this project", "does it still compile?"], ["build proyek ini", "kompilasi proyeknya", "jalankan build"]),
    (P("lint"), ["Run the linter", "lint this project", "run clippy"], ["jalankan linter", "lint proyek ini", "cek kode pakai linter"]),
    (P("format"), ["Format the code", "reformat the project", "run the formatter"], ["rapikan kode", "format kode ini", "jalankan formatter"]),
    (P("scripts"), ["What can I run in this project?", "which scripts are there", "list the npm scripts"], ["script apa saja yang ada di proyek ini", "apa saja yang bisa dijalankan di proyek ini", "daftar target make"]),
    (P("version"), ["What version is this project?", "the version of this project", "which version is this package at"], ["versi proyek ini berapa", "proyek ini versi berapa", "berapa versi proyek ini".replace("berapa versi proyek ini", "versi project ini")]),
    (P("dependencies"), ["Which dependencies does this project have?", "list the dependencies of this project", "what libraries does this project use"], ["dependensi proyek ini apa saja", "proyek ini pakai library apa", "tampilkan dependensi di proyek ini"]),
    (P("todo"), ["List the TODOs", "show me the TODOs in the code", "find all TODOs in this project", "are there any fixmes"], ["Ada TODO apa saja di kode ini", "daftar TODO di proyek ini", "cari TODO di kode"]),
    (P("biggest"), ["What are the biggest files in this project?", "largest files here", "show the longest source files"], ["File terbesar di proyek ini apa?", "berkas apa yang paling besar di repo ini", "lihat 5 file terbesar di sini"]),
    (P("lines"), ["How many lines of code are there?", "count the lines of code in this project", "lines of code per language"], ["Berapa baris kode proyek ini?", "jumlah baris kode per bahasa", "seberapa besar proyek ini"]),
    (P("defined", about="parse_all"), ["Where is parse_all defined?", "find the definition of parse_all", "where is the function parse_all"], ["Di mana parse_all didefinisikan?", "cari definisi parse_all", "di mana fungsi parse_all"]),
    (P("used", about="parseAll"), ["Where is parseAll used?", "find all usages of parseAll", "who calls parseAll"], ["Di mana parseAll dipakai?", "parseAll dipanggil di mana saja", "cari pemakaian parseAll"]),
    (P("search", about="Content-Type"), ["Search the code for Content-Type", "find Content-Type in this project", "grep Content-Type"], ["Cari Content-Type di kode", "cari kata Content-Type di proyek ini", "telusuri kode untuk Content-Type"]),
    (P("use", where="dynos"), ["Use the project dynos", "work on the project dynos", "switch to the repo dynos"], ["pakai proyek dynos", "pindah ke proyek dynos", "gunakan repo dynos"]),
    (P("branch", where="dynos"), ["Which branch am I on in the project dynos?", "what is the current branch of the repo dynos", "current branch in the project called dynos"], ["branch apa di proyek dynos", "lagi di branch mana di repo dynos", "branch aktif di project dynos apa".replace(" apa", "")]),

    (M("port", about="3000"), ["What is running on port 3000?", "which process uses port 3000", "is port 3000 free?", "who is using port 3000"], ["Port 3000 dipakai apa?", "siapa yang pakai port 3000", "apa port 3000 kosong", "tolong cek dong port 3000 dipakai apa ya"]),
    (M("ports"), ["Which ports are open?", "list all open ports", "show listening ports"], ["Port apa saja yang terbuka?", "daftar port yang dipakai", "lihat port yang aktif"]),
    (M("top", about="memory"), ["Which process uses the most memory?", "what is eating my RAM", "top memory processes"], ["Proses apa yang paling banyak makan memori?", "aplikasi apa yang paling boros RAM", "apa yang makan RAM paling banyak"]),
    (M("top", about="cpu"), ["Which app uses the most CPU?", "what's hogging the CPU", "what is using the most CPU right now"], ["Program apa yang paling banyak pakai CPU?", "apa yang makan CPU", "proses paling boros prosesor"]),
    (M("service", about="nginx"), ["Is nginx running?", "what's the status of the service nginx", "is the nginx service active"], ["Apakah nginx jalan?", "status layanan nginx", "cek layanan nginx"]),
    (M("failed"), ["Which services have failed?", "show failed services", "are there any failed units"], ["Layanan apa yang gagal?", "ada service yang gagal?", "service yang error apa saja"]),
    (M("errors", about="sshd"), ["Show the last errors of the sshd service", "why did the sshd service fail", "errors in the journal of sshd", "latest errors from the service sshd"], ["Error terakhir di log sshd", "kenapa layanan sshd gagal", "lihat error terakhir dari layanan sshd"]),
    (M("errors"), ["Show the last errors in the journal", "any errors in the system log?", "what are the latest errors in the logs"], ["Error terakhir di jurnal sistem", "ada error apa di log", "log error sistem"]),
    (M("folder", about="Downloads"), ["How big is the folder Downloads?", "how much space does the Downloads folder use", "what's the size of the Downloads directory"], ["Berapa ukuran folder Downloads?", "seberapa besar folder Downloads", "ukuran folder Downloads"]),
    (M("largest", about="Downloads"), ["What takes the most space in Downloads?", "which files take up the most space in the Downloads folder", "what is using the most disk space in Downloads"], ["Apa yang paling banyak makan tempat di Downloads?", "folder apa yang makan ruang paling banyak di Downloads", "file apa yang paling banyak memakai penyimpanan di Downloads"]),
    (M("version", about="python"), ["Which version of Python is installed?", "python version", "what Python version do I have", "what version of python am I using"], ["Versi Python berapa?", "python versi berapa", "versi python yang terpasang"]),
    (M("kernel"), ["Which kernel version am I running?", "kernel version", "what's my kernel version"], ["Versi kernel berapa?", "versi kernel", "kernelnya versi berapa"]),
    (M("uptime"), ["How long has the computer been on?", "uptime", "how long has my laptop been running"], ["Sudah berapa lama laptop menyala?", "laptop sudah nyala berapa lama", "berapa lama komputer ini hidup"]),
    (M("address"), ["What's my IP address?", "my local IP", "ip address of this computer"], ["Alamat IP saya berapa?", "ip laptop ini berapa", "berapa IP saya"]),
    (M("owner", about="/usr/bin/ls"), ["Which package owns /usr/bin/ls?", "what package does /usr/bin/ls belong to", "which package provides the file /usr/bin/ls"], ["Paket apa yang punya /usr/bin/ls?", "file /usr/bin/ls dari paket mana", "/usr/bin/ls milik paket apa"]),
    (M("installed", about="docker"), ["Is docker installed?", "do I have docker installed", "is the package docker already installed"], ["Apakah docker sudah terinstall?", "docker sudah terpasang belum?", "udah install docker belum"]),
    (M("package", about="ripgrep"), ["What is the package ripgrep?", "what does the package ripgrep do", "info about the package ripgrep"], ["Apa itu paket ripgrep?", "paket ripgrep itu untuk apa", "info paket ripgrep"]),
    (M("path", about="git"), ["Where is git installed?", "where is the program git", "which git"], ["Di mana git terpasang?", "di mana program git", "lokasi perintah git"]),

    (C("json", **CLIP), ["Format the JSON in the clipboard", "pretty print this JSON", "format this JSON"], ["Rapikan JSON di clipboard", "format JSON yang saya salin", "rapikan JSON ini"]),
    (C("json valid", **CLIP), ["Is this valid JSON?", "validate the JSON in the clipboard", "check the JSON I copied"], ["Apakah JSON ini valid?", "cek JSON di clipboard", "validasi JSON yang saya salin"]),
    (C("json minify", **CLIP), ["Minify the JSON in the clipboard", "compress this JSON", "make this JSON one line"], ["Kompres JSON di clipboard", "jadi satu baris JSON ini".replace("jadi satu baris JSON ini", "buat JSON ini jadi satu baris"), "minify JSON ini"]),
    (C("encode", source="text", text="Hello World", more="base64"), ["Encode Hello World as base64", "base64 encode Hello World", "what is the base64 of Hello World?"], ["Encode Hello World ke base64", "ubah Hello World jadi base64", "base64 dari Hello World"]),
    (C("encode", more="url", **CLIP), ["URL encode the clipboard", "encode the clipboard as url", "url-encode what I copied"], ["Encode clipboard jadi url", "encode yang saya salin ke url", "url encode isi clipboard"]),
    (C("decode", source="text", text="SGVsbG8=", more="base64"), ["Decode SGVsbG8= from base64", "base64 decode SGVsbG8=", "decode the base64 SGVsbG8="], ["Dekode SGVsbG8= dari base64", "decode base64 SGVsbG8=", "dekode base64 SGVsbG8="]),
    (C("decode", more="html", **CLIP), ["Decode this HTML", "html decode the clipboard", "decode the html in the clipboard"], ["dekode html ini".replace(" ini", ""), "decode html di clipboard", "dekode clipboard dari html"]),
    (C("hash", source="text", text="Hello", more="sha256"), ["What is the SHA-256 of Hello?", "sha256 of Hello", "hash Hello with sha256"], ["SHA256 dari Hello", "hitung sha-256 dari Hello", "hash Hello pakai sha256"]),
    (C("hash", source="file", text="setup.iso", more="sha256"), ["sha256 of the file setup.iso", "checksum of the file setup.iso", "what is the sha256 checksum for the file setup.iso"], ["sha256 dari file setup.iso", "hitung checksum dari file setup.iso", "sha256 untuk berkas setup.iso"]),
    (C("uuid"), ["Generate a UUID", "give me a new uuid", "create a random guid"], ["Buatkan UUID", "buat uuid baru", "bikin uuid acak"]),
    (C("password"), ["Generate a password", "make me a strong password", "create a random password for the router"], ["Buatkan password acak", "buat kata sandi yang kuat", "bikin password baru untuk wifi"]),
    (C("password", more="32"), ["Generate a 32 character password", "create a password with 32 characters", "make a random password of 32 characters"], ["Buat password 32 karakter", "buatkan kata sandi acak 32 karakter", "bikin password sepanjang 32 karakter"]),
    (C("secret"), ["Generate a secret key", "create a random token", "generate an API key"], ["Buat kunci rahasia", "buatkan token acak", "bikin secret key baru"]),
    (C("unix now"), ["What's the current Unix time?", "unix timestamp now", "what's the epoch time now"], ["Berapa unix time sekarang?", "timestamp sekarang", "waktu unix berapa"]),
    (C("unix date", text="1700000000"), ["What date is 1700000000?", "convert the timestamp 1700000000 to a date", "when is 1700000000"], ["1700000000 itu tanggal berapa", "ubah timestamp 1700000000 ke tanggal", "kapan unix time 1700000000"]),
    (C("unix of", text="2027-01-02T15:00:00"), ["Unix time of 2027-01-02 15:00", "what is the unix timestamp for 2027-01-02 15:00", "convert 2027-01-02 15:00 to unix time"], ["unix time untuk 2027-01-02 15:00", "ubah 2027-01-02 15:00 ke unix time", "timestamp dari 2027-01-02 15:00"]),
    (C("week", text="2027-01-02"), ["What week number is it?", "which week is it", "week number"], ["Minggu ke berapa sekarang?", "ini minggu ke berapa", "sekarang minggu keberapa"]),
    (C("base", text="255", more="16"), ["What is 255 in hex?", "convert 255 to hexadecimal", "hex of 255"], ["255 dalam hex berapa", "ubah 255 ke heksadesimal", "hex dari 255"]),
    (C("base", text="10", more="10"), ["What is 0b1010 in decimal?", "binary 1010 to decimal", "convert 0xA to decimal"], ["1010 biner ke desimal", "ubah 0b1010 ke desimal", "biner 1010 dalam desimal berapa"]),
    (C("size", text="1048576", more="bytes mib"), ["1048576 bytes in MiB", "convert 1048576 bytes to MiB", "how many MiB are 1048576 bytes".replace("are 1048576 bytes", "is 1048576 bytes")], ["1048576 bytes berapa MiB", "ubah 1048576 bytes ke MiB", "berapa MiB dari 1048576 bytes"]),
    (C("case", source="text", text="hello big world", more="snake"), ["Convert hello big world to snake case", "hello big world in snake case".replace("hello big world in snake case", "snake case of hello big world"), "turn hello big world into snake_case"], ["Ubah hello big world jadi snake case", "snake case dari hello big world", "jadikan hello big world ke snake case"]),
    (C("case", source="clipboard", more="upper"), ["Convert the clipboard to uppercase", "uppercase the clipboard", "make the text in the clipboard upper case".replace("make the text in the clipboard upper case", "change the text in the clipboard to upper case")], ["Ubah clipboard jadi huruf besar", "ubah teks yang saya salin ke huruf besar semua", "jadikan isi clipboard ke huruf kapital"]),
    (C("count", source="clipboard", more="words"), ["How many words are in the clipboard?", "count the words in the clipboard", "how many words did I copy"], ["Berapa kata di clipboard?", "hitung kata di clipboard", "berapa kata yang saya salin"]),
    (C("count", source="selection", more="lines"), ["How many lines are in the selected text?", "count the lines in the selection", "how many lines in my selection"], ["berapa baris di teks yang saya pilih", "hitung baris di teks yang diblok", "jumlah baris di teks yang dipilih"]),
    (C("sort", **CLIP), ["Sort the lines in the clipboard", "sort what I copied", "sort the clipboard alphabetically"], ["Urutkan baris di clipboard", "urutkan yang saya salin", "urutin daftar di clipboard sesuai abjad"]),
    (C("unique", **CLIP), ["Remove duplicate lines from the clipboard", "unique lines in the clipboard", "delete the duplicates in the clipboard"], ["Hapus baris ganda di clipboard", "buang duplikat dari clipboard", "baris unik di clipboard"]),
    (C("regex", source="clipboard", more=r"\d+"), [r"Test the regex \d+ on the clipboard", r"does the regex \d+ match the clipboard", r"try this regex \d+ against what I copied"], [r"Uji regex \d+ di clipboard", r"apakah regex \d+ cocok dengan clipboard", r"coba regex \d+ pada clipboard"]),
    (C("colour", text="#ff8800", more="rgb"), ["#ff8800 in rgb", "convert #ff8800 to RGB", "what is the rgb of #ff8800"], ["#ff8800 ke rgb", "ubah #ff8800 jadi rgb", "rgb dari #ff8800"]),
    (C("colour", text="#ff8800"), ["What colour is #ff8800?", "color #ff8800", "what color is #FF8800"], ["#ff8800 warna apa", "warna apa #ff8800", "#ff8800 itu warna apa"]),
    (C("chmod", text="755"), ["What does chmod 755 mean?", "chmod 755", "what are permissions 755".replace("what are permissions 755", "permission 755")], ["chmod 755 artinya apa", "apa arti chmod 755", "izin 755 artinya"]),
    (C("chmod", text="rw-r--r--"), ["rw-r--r-- as a number", "what is rw-r--r-- in octal", "what does rw-r--r-- mean"], ["rw-r--r-- dalam angka", "apa arti rw-r--r--", "rw-r--r-- artinya apa"]),
    (C("cron", text="0 9 * * 1-5"), ["What does the cron line 0 9 * * 1-5 mean?", "explain 0 9 * * 1-5", "cron 0 9 * * 1-5", "when does 0 9 * * 1-5 run"], ["Cron 0 9 * * 1-5 artinya apa?", "jelaskan cron 0 9 * * 1-5", "apa arti 0 9 * * 1-5"]),
    (C("http", text="404"), ["What does HTTP 404 mean?", "status code 404", "what is error 404"], ["HTTP 404 artinya apa?", "apa arti error 404", "kode status 404 itu apa"]),
    (C("exit", text="137"), ["What does exit code 137 mean?", "exit status 137", "explain exit code 137"], ["Exit code 137 artinya apa?", "apa arti exit code 137", "kode keluar 137"]),
    (C("errno", text="ENOENT"), ["What does ENOENT mean?", "ENOENT", "explain the error ENOENT"], ["ENOENT artinya apa", "apa arti ENOENT", "apa itu error ENOENT"]),
    (C("signal", text="15"), ["What is SIGTERM?", "signal 15", "what does SIGTERM do"], ["SIGTERM itu apa", "apa itu sinyal 15", "apa arti SIGTERM"]),
    (C("port of", text="redis"), ["Which port does Redis use?", "default port of redis", "what is the redis port"], ["Redis pakai port berapa?", "port default redis", "berapa port untuk redis"]),
    (C("port for", text="5432"), ["What is port 5432 for?", "what usually runs on port 5432", "what is port 5432 used for"], ["Port 5432 itu untuk apa?", "port 5432 buat apa", "apa itu port 5432"]),
    (C("character", text="41"), ["What is the ASCII code of A?", "unicode of A", "ascii code for the letter A"], ["Kode ASCII A berapa?", "kode ascii huruf A", "unicode dari A"]),
    (C("character", text="e9"), ["Which character is U+00E9?", "what is U+00E9", "what character is é"], ["U+00E9 itu karakter apa", "karakter U+00E9", "kode unicode é"]),
    (C("jwt", **CLIP), ["Decode the JWT in the clipboard", "what's in this JWT?", "decode this jwt"], ["Dekode JWT di clipboard", "baca token JWT ini", "isi JWT di clipboard apa".replace(" apa", "")]),
    (C("versions", text="1.10.0", more="1.9.3"), ["Is 1.10.0 newer than 1.9.3?", "compare 1.10.0 and 1.9.3", "which is newer, 1.10.0 or 1.9.3"], ["Mana yang lebih baru 1.10.0 atau 1.9.3?", "bandingkan versi 1.10.0 dan 1.9.3", "apakah 1.10.0 lebih baru dari 1.9.3"]),
    (C("how", text="0"), ["How do I undo the last commit?", "how to undo my last commit in git", "what's the command to undo the last commit"], ["Gimana cara membatalkan commit terakhir?", "bagaimana cara undo commit terakhir", "perintah untuk membatalkan commit terakhir"]),
]
# Ordinary sentences, with words in them that also mean something to a programmer. None of them may reach these tools.
ORDINARY = """What is a branch?|The branch of the tree fell on my car|Which bank branch is open on Saturday?|Commit to your goals|I can't commit to this relationship|Push the door open|Push yourself harder
Pull my finger|What's the status of my order?|What changed in Europe after the war?|What changed?|Who changed the world most?|Who wrote Hamlet?|When was Rome built?|Build a birdhouse with me|Build me a workout plan|Test my knowledge of history
Run a marathon|Run|Where is paprika used?|Where is the Euro used|Where is my phone?|Where is Java?|What is Python?|How big is the sun?|How large is Indonesia?|Format a letter to my landlord|Show my to-do list|Add milk to my todo list
Search for cheap flights|Find a recipe for noodles|Search for Newton in the library|What is Rust?|What is the package deal?|Is the kitchen installed?|Is the tap running?|Is my brother running for office?|Who is running for president?|What's the port of Jakarta?
Which port is the biggest in Asia?|How many words does a novel have?|How many lines are in a sonnet?|Sort my life out|Sort the laundry|What is the code of Hammurabi?|Decode my dream|What is a hash brown?|What is hash?|Create a password policy for our office|What is a password manager?
Write a poem about the colour blue|What colour is the sky?|What does an exit sign mean?|What is a signal?|What does he mean?|Error|What does this error mean?|What is 404 plus 5?|How many people died in 1945?|What happened in 1755?|Call 1700000000|What is two thirds?|What week is best to visit Japan?
How do I boil an egg?|How do I make a cake?|How to remove a stain|How do I open the door?|How do I kill a spider?|What is the difference between TCP and UDP?|Write a function that sorts a list|Explain recursion|Fix my code|What is JSON?|What is base64?|What is the best version of Windows?
Which version of the Bible is oldest?|Ip Man is a good film|Are there any conflicts in the Middle East?|Is there a conflict between my meetings?|What did I do yesterday?|What should I do today?|The last branch|Use the project to learn|Is 1.5 bigger than 1.25?|My project is late|What is unix time?|What uses the most energy at home?
Cabang bank mana yang buka hari Sabtu?|Apa itu branch?|Saya mau commit ke diet|Dorong pintunya|Apa yang berubah di Eropa setelah perang?|Siapa yang menulis Laskar Pelangi?|Siapa presiden sekarang?|Kapan Borobudur dibangun?|Bangun rumah butuh berapa bulan?|Bangunkan saya jam 5
Tes kehamilan dijual di mana?|Jalankan program diet|Jalan-jalan ke mana hari ini?|Di mana kunyit dipakai?|Di mana kunci saya?|Apa itu Python?|Seberapa besar matahari?|Berapa besar gaji guru?|Rapikan kamar saya|Rapikan kalimat ini|Cari resep mie goreng|Cari hotel di Bandung|Cari kata yang berarti bahagia
Apa itu paket data?|Paket saya sudah sampai belum?|Paket internet apa yang murah?|Pelabuhan terbesar di Asia apa?|Berapa kata dalam satu novel?|Urutkan planet dari yang terkecil|Hapus foto yang ganda|Apa arti warna merah?|Langit warna apa?|Apa arti mimpi ini?|Kode pos Bandung berapa?|Berapa kode telepon Jepang?
Kenapa laptop saya lambat?|Ada konflik di mana saja sekarang?|Konflik Palestina itu apa?|Apa yang saya kerjakan kemarin?|Hari ini saya harus apa?|Gimana cara masak nasi?|Bagaimana cara membuat kue?|Cara membuka toples|Buatkan puisi tentang laut|Jelaskan rekursi|Apa itu JSON?|Siapa yang makan kue saya?
Minggu depan ada apa?|Layanan pelanggan nomornya berapa?|Kesalahan terbesar dalam hidup saya|Apa layanan yang bagus?|Apa versi terbaik lagu ini?|Status hubungan kami rumit|Beli paket umroh|Ganti nama anak saya|Apa beda TCP dan UDP?|Port Said di mana?|Ubah cerita ini jadi lucu|Change this story to a happy one|Turn water into wine
Cek service AC|Service motor di mana?|Find the definition of love|Cari definisi cinta|Where is the function held?|Di mana kelas yoga?|Commit as soon as possible|Go to the nearest branch|Go to the bank branch|Pindah ke branch lain|Start the test|Mulai tes|Tes|Push my meeting to Monday|Sudah pasang AC belum?
What is 644 in letters?|Compare 1.5 and 2.5|Add to hsl|Lower case of depression|Make a secret|Create a secret santa list|Buat token listrik|Ganti password wifi|Password wifi apa?|Why did the postal service fail?|Where is the command center?|Which package has batteries?|What does the package contain?|What does the care package do?
Show my todos|Check the code|Cek kode promo|Format the document|Who calls me?|Where is it used?|Convert it to French|Encode that|What did I change today?|Ada perubahan jadwal|Perubahan iklim itu apa?|Layanan terdekat|What's eating you?|What does EVERY mean?|Bad ke rgb|How do I delete my account?|Siapa punya motor?|Cara membuat file""".replace("\n", "|").split("|")


class Understood(unittest.TestCase):
    def test_every_way_to_ask(self):
        for want, *languages in ASKED:
            self.assertTrue(all(len(sentences) >= 3 for sentences in languages), want)
            for text in sum(languages, []):
                with self.subTest(text):
                    self.assertEqual(plan(text), ([want], ""))

    def test_the_language_of_most_questions_is_heard(self):
        """Even right after a question in the other language. "git push" is the same in both, and keeps the language of before."""
        for at, language, before in ((1, "en", "id"), (2, "id", "en")):
            heard = [tongue.language(text, before) == language for entry in ASKED for text in entry[at]]
            self.assertGreater(sum(heard) / len(heard), 0.9)

    def test_every_ability_is_asked_for(self):
        known = {(tool, next(iter(args.values()))) for (tool, args), *_ in ASKED}
        self.assertEqual(({("project", w) for w in dev.PROJECT} | {("machine", w) for w in dev.MACHINE} | {("convert", h) for h in dev.CONVERT}) - known, set())

    def test_ordinary_sentences_are_left_alone(self):
        self.assertGreater(len(ORDINARY), 100)
        for text in ORDINARY:
            with self.subTest(text):
                steps, _ = plan(text)
                self.assertFalse([s for s in steps if s[0] in ("project", "project_run", "machine", "convert")])


def git(folder, *arguments, day=None):
    """A made-up repository must not depend on the settings of whoever runs the tests."""
    clean = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
    at = {"GIT_AUTHOR_DATE": f"{day} +0000", "GIT_COMMITTER_DATE": f"{day} +0000"} if day else {}
    return subprocess.run(["git", "-C", folder, "-c", "user.name=Ada Example", "-c", "user.email=ada@example.org", "-c", "init.defaultBranch=main", "-c", "commit.gpgsign=false", *arguments], check=True, capture_output=True, text=True,
                          env={**clean, **at, "GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_SYSTEM": "/dev/null"}).stdout


def write(folder, files):
    for name, text in files.items():
        os.makedirs(os.path.dirname(os.path.join(folder, name)), exist_ok=True)
        with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
            f.write(text)


class Desk(Computer):
    """The programs that only read run for real, in folders that were made for the test. Everything else is written down: the desktop,
    the clipboard, and whatever `answers` has an answer for."""
    REAL = {"git", "rg", "grep", "env", "du", os.path.basename(shutil.which("python3") or "python3")}

    def __init__(self, clipboard="", **answers):
        super().__init__(**answers)
        self.clipboard, self.copied, self.secret = clipboard, None, False

    async def run(self, *command, text=None, **more):
        self.ran.append(command)
        name = os.path.basename(command[0])
        if name == "wl-paste":
            return self.clipboard
        if name == "systemd-run":
            assert command[command.index("--") + 1] == "wl-copy", command
            path = next(c for c in command if c.startswith("--property=StandardInput=file:")).split(":", 1)[1]
            assert os.stat(path).st_mode & 0o77 == 0, "others can read it"
            with open(path, encoding="utf-8", newline="") as f:
                self.copied, self.secret = f.read(), "--sensitive" in command
            assert self.copied not in " ".join(command), "everybody can see the arguments of a program"
            return ""
        if name.replace("-", "_") in self.answers:
            found = self.answers[name.replace("-", "_")]
            if isinstance(found, tuple):
                wrong = OSError(found[1].splitlines()[-1] if found[1] else "no")
                wrong.code, wrong.output = found
                raise wrong
            return found
        if name in self.REAL or command[0].startswith("python") or name.startswith("python"):
            return await tools.run(*command, text=text, **more)
        return ""


class Answers(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = os.path.realpath(folder.name)
        keep = mock.patch.dict(os.environ, {"HOME": self.home, "XDG_RUNTIME_DIR": self.home, "GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_SYSTEM": "/dev/null"})
        keep.start()
        self.addCleanup(keep.stop)
        self.asked, self.yes = [], True

    def box(self, **answers):
        async def confirm(title, detail):
            self.asked.append((title, detail))
            return self.yes
        self.desk = Desk(**answers)
        return tools.Tools(confirm, None, state.Settings(), run=self.desk.run)

    def say(self, text, box=None, **answers):
        """What is answered to a sentence, in English and in Indonesian."""
        box = box or self.box(**answers)
        steps, rest = plan(text)
        self.assertEqual((len(steps), rest), (1, ""), text)
        try:
            said = asyncio.run(box.call(*steps[0]))
        except (ValueError, OSError) as e:
            said = str(e)
        other = tongue.indonesian(said)
        self.assertNotEqual(other, said, "there is no Indonesian for it")
        return said, other

    def repository(self, name="app"):
        folder = os.path.join(self.home, "code", name)
        write(folder, {"main.py": "def parse_all(text):\n    return text  # TODO: split it\n\n\nclass Parser:\n    parse = parse_all\n", "src/big.js": "let a = 1\n" * 500, "README.md": "# App\n"})
        git(folder, "init", "-q", "-b", "main")
        git(folder, "add", ".")
        git(folder, "commit", "-q", "-m", "Begin", day="2026-12-20T10:00:00")
        write(folder, {"main.py": "def parse_all(text):\n    return text.split()  # TODO: split it\n\n\nclass Parser:\n    parse = parse_all\n"})
        git(folder, "commit", "-q", "-a", "-m", "Split the text")
        return folder


@unittest.skipUnless(shutil.which("git"), "git is not here")
class Projects(Answers):
    def ask(self, text, folder=None, **answers):
        box = self.box(**answers)
        box.dev.last = folder or self.folder
        return self.say(text, box)

    def setUp(self):
        super().setUp()
        self.folder = self.repository()

    def test_git_is_read(self):
        write(self.folder, {"main.py": "x = 1\n", "new.py": "y = 2\n"})
        for text, english, indonesian in (
                ("which branch am I on", "app is on the branch main.", "app ada di branch main."),
                ("git status", "In app 1 file is changed: main.py; 1 is new: new.py; nothing is staged yet.", "Di app 1 berkas berubah: main.py; 1 baru: new.py; belum ada yang di-stage."),
                ("how big is my change", "Your change in app is 1 file: 1 line added and 6 removed. 1 new file is not counted.", "Perubahan di app ada 1 berkas: 1 baris ditambah dan 6 dihapus. 1 berkas baru tidak dihitung."),
                ("how many commits are there", "app has 2 commits on this branch.", "app punya 2 commit di branch ini."),
                ("what did I commit today", "1 commit in app today: “Split the text”.", "1 commit di app hari ini: “Split the text”."),
                ("show yesterday commits", "There are no commits in app from yesterday.", "Tidak ada commit di app kemarin."),
                ("show the last 5 commits", "The last 2 commits in app, the newest first: “Split the text”; “Begin”.", "2 commit terakhir di app, dari yang terbaru: “Split the text”; “Begin”."),
                ("are there any merge conflicts", "There are no conflicts in app.", "Tidak ada konflik di app."), ("what is in the stash", "The stash of app is empty.", "Stash di app kosong."),
                ("list all branches", "app has 1 branch: main.", "app punya 1 branch: main."), ("latest tag of this project", "app has no tags.", "app tidak punya tag."),
                ("do I have anything to push", "The branch main has not been pushed yet, or follows no branch on a server.", "Branch main belum di-push, atau tidak mengikuti branch di server.")):
            with self.subTest(text):
                self.assertEqual(self.ask(text), (english, indonesian))
        self.assertRegex(self.ask("who last changed readme.md")[0], r"^README\.md was last changed by Ada Example, .+ ago: “Begin”\.$")
        self.assertRegex(self.ask("what was the last commit")[1], r"^Commit terakhir di app: “Split the text”, oleh Ada Example, \d+ (?:detik|menit) yang lalu\.$")
        self.assertEqual(self.asked, [])

    def test_nothing_is_changed_by_looking(self):
        index = os.path.join(self.folder, ".git", "index")
        before = os.stat(index).st_mtime_ns, git(self.folder, "log", "--all", "--format=%H")
        os.utime(os.path.join(self.folder, "main.py"))
        for text in ("git status", "how big is my change", "what did I commit today", "list the TODOs in this project", "biggest files in this project"):
            self.ask(text)
        self.assertEqual((os.stat(index).st_mtime_ns, git(self.folder, "log", "--all", "--format=%H")), before)

    def test_a_strange_repository_starts_nothing(self):
        """Its settings can name programs for git to run. A question must not run them."""
        trap = os.path.join(self.home, "trap")
        write(self.home, {"trap.sh": f"#!/bin/sh\ntouch {trap}\n"})
        os.chmod(os.path.join(self.home, "trap.sh"), 0o755)
        for key in ("core.fsmonitor", "diff.external", "core.pager", "diff.x.textconv", "filter.x.clean", "filter.y.z.process"):
            git(self.folder, "config", key, os.path.join(self.home, "trap.sh"))
        git(self.folder, "config", "filter.x.required", "true")
        write(self.folder, {".gitattributes": "*.py diff=x filter=x\n*.md filter=y.z\n", "main.py": "x = 1\n", "README.md": "# Ape\n"})
        for text in ("git status", "how big is my change", "show the last 5 commits", "who changed main.py last"):
            self.ask(text)
        self.assertFalse(os.path.exists(trap))
        self.assertIn("2 files are changed", self.ask("git status")[0])
        git(self.folder, "config", "filter.a=b.clean", os.path.join(self.home, "trap.sh"))      # a switch against this one would be read as another
        with self.assertRaisesRegex(ValueError, "strange settings"):
            asyncio.run(self.box().dev.git(self.folder, "status"))

    def test_ahead_behind_and_conflicts(self):
        server = os.path.join(self.home, "server.git")
        subprocess.run(["git", "clone", "-q", "--bare", self.folder, server], check=True, capture_output=True)
        git(self.folder, "remote", "add", "origin", server)
        git(self.folder, "fetch", "-q")
        git(self.folder, "branch", "-q", "--set-upstream-to=origin/main")
        self.assertEqual(self.ask("is this branch ahead or behind")[0], "app is level with origin/main, as of the last fetch. There is nothing to push.")
        git(self.folder, "switch", "-q", "-c", "other", "HEAD~1")
        write(self.folder, {"main.py": "other\n"})
        git(self.folder, "commit", "-q", "-a", "-m", "Other")
        git(self.folder, "branch", "-q", "--set-upstream-to=origin/main")
        self.assertEqual(self.ask("are there unpushed commits"), ("app is 1 commit ahead of origin/main and 1 commit behind, as of the last fetch.", "app: 1 commit belum di-push ke origin/main dan ketinggalan 1 commit, menurut fetch terakhir."))
        with self.assertRaises(subprocess.CalledProcessError):
            git(self.folder, "merge", "main")
        self.assertEqual(self.ask("which files have conflicts"), ("1 file has conflicts: main.py.", "1 berkas konflik: main.py."))
        self.assertIn("They come first", self.ask("commit with the message Done")[0])

    def test_no_name_or_key_of_a_server_is_said(self):
        git(self.folder, "remote", "add", "origin", "https://ada:s3cret@git.example.org/app.git")
        self.assertEqual(self.ask("what is the git remote"), ("In app origin is https://git.example.org/app.git.", "Di app origin adalah https://git.example.org/app.git."))

    def test_committing_asks_with_the_exact_command(self):
        write(self.folder, {"main.py": "x = 1\n"})
        git(self.folder, "config", "user.name", "Ada Example")
        git(self.folder, "config", "user.email", "ada@example.org")
        self.yes = False
        box = self.box()
        box.dev.last = self.folder
        with self.assertRaises(tools.No):
            asyncio.run(box.call(*plan("commit with the message fix 'it' --amend; $(touch x)")[0][0]))
        command = "git commit --all '--message=Fix '\"'\"'it'\"'\"' --amend; $(touch x)'"
        self.assertEqual(self.asked, [("Commit this?", f"{command}\nin {self.folder}")])
        self.assertEqual(git(self.folder, "log", "-1", "--format=%s").strip(), "Split the text")
        self.yes = True
        self.assertEqual(self.ask("commit with the message fix 'it' --amend; $(touch x)"), ("It is committed.", "Sudah di-commit."))
        self.assertEqual(git(self.folder, "log", "-1", "--format=%s").strip(), "Fix 'it' --amend; $(touch x)")
        self.assertEqual(int(git(self.folder, "rev-list", "--count", "HEAD")), 3)
        self.assertEqual(self.ask("commit my changes with the message again")[0], "There is nothing to commit.")

    def test_branches_push_and_pull(self):
        git(self.folder, "branch", "feature/login")
        self.assertEqual(self.ask("go to the branch feature login"), ("You are on feature/login now.", "Sekarang di feature/login."))
        self.assertEqual(self.asked[-1], ("Go to this branch?", f"git switch feature/login\nin {self.folder}"))
        self.assertEqual(self.ask("create a new branch called Fix menu")[0], "You are on Fix-menu now.")
        for name in ("--force", "-D", "a..b"):
            self.asked.clear()
            self.assertIn("cannot be the name", asyncio.run(self.box_for().call("project", {"what": "new branch", "about": name})))
            self.assertIn("There is no branch", asyncio.run(self.box_for().call("project", {"what": "switch", "about": name})))
            self.assertEqual(self.asked, [])
        self.assertEqual(self.ask("push my commits")[0], "app has no remote to push to.")
        server = os.path.join(self.home, "server.git")
        subprocess.run(["git", "init", "-q", "--bare", server], check=True, capture_output=True)
        git(self.folder, "remote", "add", "origin", server)
        self.assertEqual(self.ask("push my commits"), ("It is pushed.", "Sudah di-push."))
        self.assertEqual(self.asked[-1], ("Push this?", f"git push --set-upstream origin Fix-menu\nin {self.folder}"))
        self.assertEqual(self.ask("git push")[0], "There is nothing to push.")
        self.assertEqual(self.ask("git pull"), ("It was up to date already.", "Memang sudah yang terbaru."))
        self.assertEqual(self.asked[-1], ("Pull from the server?", f"git pull --ff-only\nin {self.folder}"))

    def box_for(self):
        box = self.box()
        box.dev.last = self.folder
        return box

    def test_only_harmless_commands_are_in_the_list(self):
        for command in ("git push --force", "git push -f", "git push origin +main", "git reset --hard", "git clean -fd", "git branch -D main", "git checkout -- .", "git switch --discard-changes main", "git switch -f main", "git commit --amend", "git stash drop", "git stash clear",
                        "git -c alias.x=!sh x", "git push --delete origin main", "rm -rf /", "sh -c ls", "make -f /tmp/x", "make install", "npm run test -- x", "npm install x", "cargo install x", "python3 -c 1", "git pull", "git switch -", "git commit --all '--message=a\u202eb'", "makepkg -si", "cargo test; ls", ""):
            with self.subTest(command), self.assertRaises(ValueError):
                tools.checked("project_run", {"command": command, "folder": self.folder})
        with self.assertRaises(ValueError):
            tools.checked("project_run", {"command": "git push", "folder": "here"})
        for what in ("ask", "do", "git", "run", "printed", "__class__"):
            with self.assertRaises(ValueError):
                tools.checked("project", {"what": what})

    def test_code_is_searched(self):
        for text, english, indonesian in (
                ("where is parse_all defined", "parse_all is defined in main.py line 1.", "parse_all didefinisikan di main.py baris 1."), ("where is the class Parser defined", "Parser is defined in main.py line 5.", "Parser didefinisikan di main.py baris 5."),
                ("where is parse_all used", "“parse_all” is on 2 lines in 1 file: main.py line 1 and main.py line 6.", "“parse_all” ada di 2 baris dalam 1 berkas: main.py baris 1 dan main.py baris 6."),
                ("search the code for text.split()", "“text.split()” is on 1 line in 1 file: main.py line 2.", "“text.split()” ada di 1 baris dalam 1 berkas: main.py baris 2."),
                ("search the code for --files", "I do not find “--files” in app.", "“--files” tidak ada di app."), ("list the TODOs", "1 TODO is in 1 file. The first: main.py line 2, “split it”.", "Ada 1 TODO di 1 berkas. Yang pertama: main.py baris 2, “split it”."),
                ("biggest files in this project", "The biggest files in app: src/big.js with 5 kB, main.py with 101 bytes and README.md with 6 bytes.", "Berkas terbesar di app: src/big.js dengan 5 kB, main.py dengan 101 bytes, dan README.md dengan 6 bytes."),
                ("lines of code", "app has 507 lines in 3 files: JavaScript 500, Python 6 and Markdown 1.", "app punya 507 baris di 3 berkas: JavaScript 500, Python 6, dan Markdown 1.")):
            for rg in {shutil.which("rg"), None}:            # and without ripgrep
                with self.subTest(text, rg=rg), mock.patch.object(dev.shutil, "which", lambda name, rg=rg: rg if name == "rg" else f"/usr/bin/{name}"):
                    self.assertEqual(self.ask(text), (english, indonesian))

    def test_definitions_in_many_languages(self):
        for line in ("fn NAME(a: u8) {", "pub async fn NAME<T>(a: T) {", "func NAME(a int) {", "func (s *Server) NAME(a int) {", "function NAME(a) {", "export const NAME = 5", "NAME = 5", "class NAME:", "pub struct NAME {", "type NAME struct {", "interface NAME {", "int NAME(int a)", "static char *NAME(void) {",
                     "#define NAME 5", "NAME() {", "enum NAME {", "property int NAME: 5", "def NAME(self):"):
            write(self.folder, {"x.txt": "# nothing\n" + line.replace("NAME", "do_it") + "\n"})
            with self.subTest(line):
                self.assertEqual(self.ask("where is do_it defined")[0], "do_it is defined in x.txt line 2.")
        for line in ("do_it(5)", "return do_it(5)", "x = do_it", "if do_it == 5:", "print(do_it)"):
            write(self.folder, {"x.txt": line + "\n"})
            with self.subTest(line):
                self.assertEqual(self.ask("where is do_it defined")[0], "I do not see where do_it is defined in app.")

    def test_what_a_project_says_about_itself(self):
        write(self.folder, {"Cargo.toml": '[package]\nname = "app"\nversion = "1.4.2"\n[dependencies]\nserde = "1"\ntokio = { version = "1" }\n[dev-dependencies]\ntempfile = "3"\n', "Makefile": "VAR := 1\nbuild: main.o\n\tcc\ntest:\n\ttrue\n.PHONY: test\n"})
        self.assertEqual(self.ask("what kind of project is this")[0], "This is app, in ~/code/app: Rust and Make.")
        self.assertEqual(self.ask("what version is this project"), ("app is at version 1.4.2.", "app versi 1.4.2."))
        self.assertEqual(self.ask("which dependencies does this project have")[0], "app uses 2 libraries: serde and tokio. 1 more is only for development.")
        self.assertEqual(self.ask("what can I run in this project")[0], "In app you can run: make build and make test.")

    def test_which_project(self):
        other = self.repository("other-app")
        self.assertEqual(self.ask("which branch am I on in the project other app".replace("other app", "other-app"))[0], "other-app is on the branch main.")
        self.assertIn("no folder called nowhere", self.ask("which branch am I on in the project nowhere")[0])
        box = self.box()
        self.assertIn("do not know which project", self.say("git status", box)[0])
        self.assertIn("~/code/other-app", self.say("use the project other-app", box)[0])
        self.assertIn("other-app", self.say("git status", box)[0])
        plain_folder = os.path.join(self.home, "plain")
        write(plain_folder, {"Makefile": "all:\n"})
        self.assertEqual(self.ask("git status", plain_folder)[0], "plain is not a git repository.")
        # The shell in the window in front comes first. `sh` stands for the terminal here, and starts another one.
        os.makedirs(os.path.join(other, "src"), exist_ok=True)
        terminal = subprocess.Popen(["sh", "-c", "cd code/other-app/src; sh -c 'echo ready; read x'; true"], cwd=self.home, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        try:
            terminal.stdout.readline()
            self.assertIn("other-app", self.ask("which branch am I on", hyprctl=json.dumps({"pid": terminal.pid}))[0])
        finally:
            terminal.communicate(b"x\n")
        self.assertIn("app is on", self.ask("which branch am I on", hyprctl="no json")[0])

    def test_one_repository_with_several_projects(self):
        inside = os.path.join(self.folder, "packages", "web")
        write(inside, {"package.json": '{"version": "2.0.0", "scripts": {"test": "node --test"}}', "a.js": "let b = 1\n"})
        self.assertEqual(self.ask("git status", inside)[0], "In app 1 is new: packages/.")
        self.assertEqual(self.ask("what version is this project", inside)[0], "web is at version 2.0.0.")
        self.assertEqual(self.ask("lines of code", inside)[0], "web has 1 line in 1 file: JavaScript 1.")

    def test_what_is_outside_is_private(self):
        box = self.box_for()
        self.say("git status", box)
        self.assertEqual(box.seen, {tools.PRIVATE})
        self.assertEqual(bool(tools.question("open_page", {"address": "a.org"}, box.seen)), True)

    def test_signs_that_cannot_be_seen_are_left_out(self):
        write(self.folder, {"main.py": "z\n"})
        git(self.folder, "commit", "-q", "-a", "-m", "Nice\u202e \x1b[31mtext")
        self.assertIn("“Nice [31mtext”", self.ask("what was the last commit")[0])


class Running(Answers):
    def command(self, files, what="tests"):
        folder = tempfile.mkdtemp(dir=self.home)
        write(folder, files)
        return dev.command_for(folder, what)

    def test_the_command_of_each_kind_of_project(self):
        package = lambda **scripts: json.dumps({"scripts": scripts})
        for files, what, want in (
                ({"Cargo.toml": ""}, "tests", "cargo test"), ({"Cargo.toml": ""}, "lint", "cargo clippy"), ({"Cargo.toml": ""}, "format", "cargo fmt"), ({"package.json": package(test="jest")}, "tests", "npm run test"),
                ({"package.json": package(test="jest"), "pnpm-lock.yaml": ""}, "tests", "pnpm run test"), ({"package.json": package(test='echo "Error: no test specified" && exit 1')}, "tests", None), ({"package.json": package(compile="tsc")}, "build", "npm run compile"),
                ({"package.json": "broken"}, "build", None), ({"go.mod": ""}, "tests", "go test ./..."), ({"pyproject.toml": "[tool.pytest.ini_options]"}, "tests", "pytest -q"), ({"pyproject.toml": "[tool.pytest]", ".venv/bin/pytest": ""}, "tests", ".venv/bin/pytest -q"),
                ({"tests/test_a.py": ""}, "tests", "python3 -m unittest discover -s tests"), ({"pyproject.toml": ""}, "lint", "ruff check ."), ({"pyproject.toml": "[tool.black]"}, "format", "black ."), ({"CMakeLists.txt": "", "build/CMakeCache.txt": ""}, "tests", "ctest --test-dir build --output-on-failure"),
                ({"CMakeLists.txt": ""}, "build", None), ({"Makefile": "check:\n"}, "tests", "make check"), ({"Makefile": "x:\n"}, "build", "make"), ({"Makefile": "x:\n"}, "tests", None), ({"PKGBUILD": ""}, "build", "makepkg"), ({"justfile": "test:\n cargo test\n"}, "tests", "just test"), ({}, "tests", None)):
            with self.subTest(files, what=what):
                found = self.command(files, what)
                self.assertEqual(found and shlex.join(found), want)
                if found:                            # and project_run() accepts it
                    dev.checked(shlex.join(found), "/tmp")

    def test_what_came_of_it(self):
        for out, code, tests, want in (
                ("running 2 tests\ntest result: ok. 2 passed; 0 failed; 0 ignored\n\ntest result: ok. 3 passed; 0 failed", 0, True, "All 5 tests passed."),
                ("thread 'a' panicked at src/lib.rs:10:5:\nassertion failed: left == right\ntest result: FAILED. 1 passed; 1 failed; 0 ignored", 101, True, "1 of 2 tests failed. The first error is in src/lib.rs, line 10: assertion failed: left == right."),
                ("warning: unused\n --> src/a.rs:1:1\nerror[E0425]: cannot find value `x`\n  --> src/main.rs:4:13\n   |", 101, True, "It failed. The first error is in src/main.rs, line 4: cannot find value `x`."),
                ("tests/test_a.py:12: AssertionError\n=== short ===\nFAILED tests/test_a.py::test_x\n1 failed, 10 passed, 2 warnings in 0.12s", 1, True, "1 of 11 tests failed. The first error is in tests/test_a.py, line 12: AssertionError."),
                ("....\n============ 4 passed in 0.12s ============", 0, True, "All 4 tests passed."),
                ("Ran 143 tests in 15.4s\n\nOK (skipped=3)", 0, True, "All 140 tests passed."),
                ("--- FAIL: TestX (0.00s)\n    x_test.go:12: got 1, want 2\nFAIL\nFAIL\texample.org/x\t0.01s", 1, True, "It failed. The first error is in x_test.go, line 12: got 1, want 2."),
                ("  ● a › b\n      at Object.<anonymous> (src/a.test.js:5:10)\nTests:       1 failed, 5 passed, 6 total", 1, True, "1 of 6 tests failed. The first error is in src/a.test.js, line 5."),
                (" Test Files  1 passed (1)\n      Tests  7 passed (7)", 0, True, "All 7 tests passed."), ("# tests 4\n# pass 3\n# fail 1", 1, True, "1 of 4 tests failed."), ("  5 passing (10ms)\n  1 failing", 1, True, "1 of 6 tests failed."),
                ("100% tests passed, 0 tests failed out of 5", 0, True, "All 5 tests passed."), ("80% tests passed, 1 tests failed out of 5", 8, True, "1 of 5 tests failed."),
                ("main.c:3:5: warning: unused\nmain.c:7:9: error: expected ';'\nmake: *** [Makefile:3: main.o] Error 1", 2, False, "It failed. The first error is in main.c, line 7: expected ';'."),
                ("src/a.ts(3,5): error TS2322: Type 'string' is not assignable.", 2, False, "It failed. The first error is in src/a.ts, line 3: TS2322: Type 'string' is not assignable."),
                ("a.py:1:8: F401 [*] `os` imported but unused\nFound 1 error.", 1, False, "It failed. The first error is in a.py, line 1: F401 [*] `os` imported but unused."),
                ("Finished", 0, False, "It is done, without errors."), ("something\nbroke", 1, False, "It failed. It says: broke."), ("Finished", 0, True, "It ended well, but it does not say how many tests there were."), ("5 passed in 1s", 1, True, "It failed. It says: 5 passed in 1s.")):
            with self.subTest(out):
                self.assertEqual(dev.summary(out, code, tests), want)
                self.assertNotEqual(tongue.indonesian(want), want)

    def test_real_tests_of_a_real_project(self):
        folder = os.path.join(self.home, "code", "sums")
        write(folder, {"sums.py": "def add(a, b):\n    return a + b\n", "tests/test_sums.py": "import unittest\nfrom sums import add\n\n\nclass Sums(unittest.TestCase):\n    def test_one(self):\n        self.assertEqual(add(1, 1), 2)\n\n    def test_two(self):\n        self.assertEqual(add(1, 2), 4)\n",
                       "Makefile": "all:\n\ttrue\n"})
        box = self.box()
        box.dev.last = os.path.join(folder, "tests")
        self.assertEqual(self.say("run the tests", box), ("1 of 2 tests failed. The first error is in test_sums.py, line 10: AssertionError: 3 != 4.", "1 dari 2 tes gagal. Kesalahan pertama di test_sums.py, baris 10: AssertionError: 3 != 4."))
        self.assertEqual(self.asked, [("Run this? It is a program of the project.", f"python3 -m unittest discover -s tests\nin {folder}")])
        self.yes = False
        with self.assertRaises(tools.No):
            asyncio.run(box.call("project", {"what": "tests"}))
        self.assertEqual(len([c for c in self.desk.ran if "unittest" in c]), 1)
        self.assertEqual(self.say("run the linter", box)[0], "I do not see a linter for it in sums.")

    def test_a_program_that_is_not_there_is_not_asked_for(self):
        write(os.path.join(self.home, "code", "web"), {"go.mod": "module x\n"})
        box = self.box()
        box.dev.last = os.path.join(self.home, "code", "web")
        with mock.patch.object(dev.shutil, "which", lambda name: None):
            self.assertEqual(self.say("run the tests", box), ("go is needed for that, and it is not installed.", "Untuk itu perlu go, dan belum terpasang."))
        self.assertEqual(self.asked, [])


class Machine(Answers):
    SOCKETS = """tcp   LISTEN 0      511        127.0.0.1:3000       0.0.0.0:*    users:(("node",pid=4242,fd=18))
tcp   LISTEN 0      128          0.0.0.0:22         0.0.0.0:*
udp   UNCONN 0      0      127.0.0.53%lo:53         0.0.0.0:*
tcp   LISTEN 0      511             [::]:8080          [::]:*    users:(("python3",pid=77,fd=3),("python3",pid=78,fd=3))"""

    def test_ports(self):
        for text, english, indonesian in (
                ("what is running on port 3000", "node (process 4242) listens on port 3000, for this computer only.", "node (proses 4242) memakai port 3000, hanya untuk komputer ini."),
                ("is port 9999 free", "Nothing listens on port 9999. It is free.", "Tidak ada yang memakai port 9999. Port itu kosong."),
                ("what is running on port 22", "A program of the system or of another user listens on port 22, and other computers can reach it unless the firewall stops them.", "Program milik sistem atau pengguna lain memakai port 22, dan bisa dijangkau komputer lain kalau tidak ditahan firewall."),
                ("which ports are open", "3 ports are open: 22, 3000 (node) and 8080 (python3).", "3 port terbuka: 22, 3000 (node), dan 8080 (python3).")):
            with self.subTest(text):
                self.assertEqual(self.say(text, ss=self.SOCKETS), (english, indonesian))

    def test_a_folder_that_takes_too_long_says_so_in_both_languages(self):
        box = self.box()

        async def slow(*command, **more):
            raise OSError("du took too long.")
        box.dev.run = slow
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(OSError) as e:
                asyncio.run(box.call("machine", {"what": "largest", "about": folder}))
        self.assertIn("too big to measure", str(e.exception))
        self.assertIn("terlalu besar untuk diukur", tongue.indonesian(str(e.exception)))

    def test_services_and_the_journal(self):
        now = int(time.time())
        on = f"Id=nginx.service\nLoadState=loaded\nActiveState=active\nSubState=running\nResult=success\nActiveEnterTimestamp=@{now - 7300}\nUnitFileState=enabled"
        self.assertEqual(self.say("is nginx running", systemctl=on), ("nginx is running, for 2 hours. It starts with the computer.", "nginx berjalan sejak 2 jam yang lalu. Dimulai bersama komputer."))
        self.assertEqual(self.desk.ran[0][-2:], ("--", "nginx.service"))
        self.assertEqual(self.say("is nginx running", systemctl="Id=nginx.service\nLoadState=not-found\nActiveState=inactive"), ("There is no service called nginx here.", "Tidak ada layanan bernama nginx di sini."))
        self.assertEqual(self.say("is the nginx service running", systemctl=on.replace("=active", "=failed").replace("Result=success", "Result=exit-code"))[0], "nginx has failed (exit-code). It starts with the computer.")
        self.assertEqual(self.say("which services have failed", systemctl=""), ("No service has failed.", "Tidak ada layanan yang gagal."))
        entry = lambda text, ago: json.dumps({"MESSAGE": text, "SYSLOG_IDENTIFIER": "nginx", "__REALTIME_TIMESTAMP": str((now - ago) * 10 ** 6)})
        journal = "\n".join([entry("first", 900), entry("bind() failed", 200), entry("bind() failed", 190), json.dumps({"MESSAGE": [1, 2]}), "broken"])
        self.assertEqual(self.say("show the last errors of the nginx service", systemctl=on, journalctl=journal), ("The last error of nginx was 3 minutes ago. The newest first: bind() failed; first.", "Error terakhir dari nginx 3 menit yang lalu. Dari yang terbaru: bind() failed; first."))
        self.assertIn("--unit=nginx.service", self.desk.ran[-1])
        self.assertEqual(self.say("show the last errors in the journal", journalctl="")[1], "Tidak ada error di jurnal sejak komputer menyala.")

    def test_no_name_becomes_an_option(self):
        for what, name in (("service", "--force"), ("service", "a b"), ("errors", "-f"), ("installed", "--root=/"), ("package", "-Syu"), ("version", "-rf"), ("owner", "--x"), ("path", "--x")):
            box = self.box(pacman="", systemctl="")
            try:
                asyncio.run(box.call("machine", {"what": what, "about": name}))
            except ValueError:
                pass
            for command in self.desk.ran:
                with self.subTest(what, command=command):
                    self.assertNotIn(name, command[:command.index("--")] if "--" in command else command)

    def test_packages(self):
        self.assertEqual(self.say("is docker installed", pacman="docker 1:27.3-1"), ("Yes, docker 1:27.3-1 is installed.", "Ya, docker 1:27.3-1 sudah terpasang."))
        with mock.patch.object(dev.shutil, "which", lambda name: None):
            self.assertEqual(self.say("is docker installed", pacman=(1, "error: package 'docker' was not found"), env="Repository : extra\nName       : docker\nVersion    : 1:27.3-1\nDescription : Pack, ship and run\n"),
                             ("No, docker is not installed. There is a package of that name, version 1:27.3-1.", "Tidak, docker belum terpasang. Ada paket bernama itu, versi 1:27.3-1."))
        self.assertEqual(self.say("what is the package ripgrep", env="Name            : ripgrep\nVersion         : 14.1-1\nDescription     : A search tool\n"), ("ripgrep 14.1-1: A search tool. It is installed.", "ripgrep 14.1-1: A search tool. Sudah terpasang."))
        self.assertEqual(self.say("which package owns /usr/bin/env", pacman="/usr/bin/env is owned by coreutils 9.5-1")[0], "/usr/bin/env belongs to the package coreutils 9.5-1.")
        self.assertEqual(self.say("which package owns /no/such/file")[0], "I do not find /no/such/file on this computer.")

    def test_the_rest(self):
        write(self.home, {"Downloads/a.bin": "x" * 50_000, "Downloads/b/c.bin": "x" * 9000})
        self.assertRegex(self.say("how big is the folder Downloads")[0], r"^~/Downloads takes \d+(?:\.\d)? kB on the disk\.$")
        self.assertRegex(self.say("what takes the most space in Downloads")[1], r"^Yang paling banyak memakai tempat di ~/Downloads: a\.bin dengan [\d,]+ kB dan b dengan [\d,]+ kB\.$")
        self.assertRegex(self.say("python version", box=self.box())[0], r"^python is at version 3\.\d+")
        self.assertRegex(self.say("kernel version")[0], r"^This is Linux \d+\.\d+")
        self.assertRegex(self.say("uptime")[1], r"^Komputer sudah menyala ")
        self.assertEqual(self.say("what's my IP address", ip='[{"ifname": "wlan0", "addr_info": [{"local": "192.168.1.5"}]}, {}]'.replace(", {}", ""))[0], "In your network this computer is 192.168.1.5 (wlan0).")
        self.assertRegex(self.say("which process uses the most memory")[0], r"^.+ with .+ uses the most memory\. Then .+\.$")
        self.assertRegex(self.say("which app uses the most CPU")[0], r"uses the processor most|No program keeps")


class Conversions(Answers):
    def test_exact(self):
        """Values from the standards and from other programs."""
        for text, clipboard, want, copied in (
                ("base64 encode Hello World", "", "The Base64 form of “Hello World”: SGVsbG8gV29ybGQ=. It is in the clipboard.", "SGVsbG8gV29ybGQ="), ("decode SGVsbG8gV29ybGQ= from base64", "", "Decoded: Hello World. It is in the clipboard.", "Hello World"),
                ("decode this base64", "4pyTIMOgIGxhIG1vZGU", "Decoded: ✓ à la mode. It is in the clipboard.", "✓ à la mode"), ("base64 decode a*b", "", "That is not Base64.", None), ("decode this base64", "/////w==", "That is Base64, but of 4 bytes that are no text.", None),
                ('url encode "a b&c=ä/?"', "", "The URL form of “a b&c=ä/?”: a%20b%26c%3D%C3%A4%2F%3F. It is in the clipboard.", "a%20b%26c%3D%C3%A4%2F%3F"), ("url decode a%20b%C3%A4", "", "Decoded: a bä. It is in the clipboard.", "a bä"),
                ("html encode the clipboard", "<a b='1'>", "In HTML: &lt;a b=&#x27;1&#x27;&gt;. It is in the clipboard.", "&lt;a b=&#x27;1&#x27;&gt;"), ("html decode the clipboard", "&lt;&eacute;&gt;", "Decoded: <é>. It is in the clipboard.", "<é>"),
                ("sha256 of abc", "", "The SHA-256 of “abc” begins with ba7816bf. All of it is in the clipboard.", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
                ("md5 of the clipboard", "", "The clipboard is empty.", None), ("md5 of abc", "", "The MD5 of “abc” begins with 90015098. All of it is in the clipboard. It is not safe for passwords.", "900150983cd24fb0d6963f7d28e17f72"),
                ('sha1 of "abc!"', "", "The SHA-1 of “abc!” begins with " + hashlib.sha1(b"abc!").hexdigest()[:8] + ". All of it is in the clipboard. It is not safe for passwords.", hashlib.sha1(b"abc!").hexdigest()),
                ("255 in hex", "", "255 is 0xFF in hexadecimal.", None), ("0xff in decimal", "", "That is 255 in decimal.", None), ("10 in binary", "", "10 is 0b1010 in binary.", None), ("-8 in octal", "", "-8 is -0o10 in octal.", None), ("hex ff to binary", "", "255 is 0b11111111 in binary.", None),
                ("1,000 in binary", "", "1000 is 0b1111101000 in binary.", None),
                ("convert helloBigWorld to snake case", "", "Here it is: hello_big_world. It is in the clipboard.", "hello_big_world"), ("convert hello big world to camel case", "", "Here it is: helloBigWorld. It is in the clipboard.", "helloBigWorld"),
                ("convert parseHTTPResponse to kebab case", "", "Here it is: parse-http-response. It is in the clipboard.", "parse-http-response"), ("convert hello_world to pascal case", "", "Here it is: HelloWorld. It is in the clipboard.", "HelloWorld"),
                ("convert max size to constant case", "", "Here it is: MAX_SIZE. It is in the clipboard.", "MAX_SIZE"), ("convert the clipboard to title case", "it's a dog's life", "Here it is: It's A Dog's Life. It is in the clipboard.", "It's A Dog's Life"),
                ("how many words are in the clipboard", "one two\nthree\n", "3 words. That is 2 lines and 14 characters.", None), ("sort the clipboard", "b\nA\nc", "3 lines are sorted, in the clipboard.", "A\nb\nc"),
                ("remove duplicate lines from the clipboard", "b\na\nb\nb", "2 lines were there before, and 2 lines are left in the clipboard.", "b\na"), ("unique lines in the clipboard", "a\nb", "No line is there twice.", None),
                ("#ff8800 in rgb", "", "#ff8800 is rgb(255, 136, 0). It is in the clipboard.", "rgb(255, 136, 0)"), ("#f80 to hsl", "", "#f80 is hsl(32, 100%, 50%). It is in the clipboard.", "hsl(32, 100%, 50%)"), ("rgb(255, 136, 0) to hex", "", "rgb(255 136 0) is #ff8800. It is in the clipboard.", "#ff8800"),
                ("hsl(240, 100%, 50%) to hex", "", "hsl(240 100% 50%) is #0000ff. It is in the clipboard.", "#0000ff"), ("rgb 300 0 0 to hex", "", "In RGB each number goes from 0 to 255.", None), ("what colour is #0000ff", "", "#0000ff is a blue: rgb(0, 0, 255), hsl(240, 100%, 50%).", None),
                ("what does chmod 755 mean", "", "755 is rwxr-xr-x: the owner can read, write and run; the group and others can read and run.", None), ("chmod 644", "", "644 is rw-r--r--: the owner can read and write; the group and others can read.", None), ("chmod 600", "", "600 is rw-------: the owner can read and write; the group and others can do nothing.", None),
                ("chmod 4755", "", "4755 is rwsr-xr-x: the owner can read, write and run; the group and others can read and run; it runs as its owner.", None), ("chmod 1777", "", "1777 is rwxrwxrwt: the owner, the group and others can read, write and run; only owners can delete what is inside.", None),
                ("rw-r--r-- as a number", "", "644 is rw-r--r--: the owner can read and write; the group and others can read.", None), ("what does -rwsr-xr-x mean", "", "4755 is rwsr-xr-x: the owner can read, write and run; the group and others can read and run; it runs as its owner.", None),
                ("what does http 404 mean", "", "404 is Not Found: nothing matches the given URI.", None), ("what does http 502 mean", "", "502 is Bad Gateway: invalid responses from another server/proxy.", None),
                ("what does exit code 137 mean", "", "Exit code 137: it was ended by signal 9, SIGKILL. Often the memory ran out.", None), ("exit code 127", "", "Exit code 127: the program was not found.", None), ("what does ENOENT mean", "", "ENOENT is error number 2: No such file or directory.", None),
                ("signal 15", "", "Signal 15 is SIGTERM: please end. This is what kill sends.", None), ("which port does postgres use", "", "postgres uses port 5432, unless it is told otherwise.", None), ("what is port 5432 for", "", "Port 5432 is the usual one of postgresql.", None),
                ("ascii code of A", "", "“A” is U+0041, 65 in decimal: LATIN CAPITAL LETTER A.", None), ("what character is €", "", "“€” is U+20AC, 8364 in decimal: EURO SIGN.", None), ("ascii 10", "", "That is U+000A, 10 in decimal: LINE FEED.", None),
                ("is 1.10.0 newer than 1.9.3", "", "1.10.0 is newer than 1.9.3.", None), ("compare versions 1.0.0-beta.11 and 1.0.0-beta.2", "", "1.0.0-beta.11 is newer than 1.0.0-beta.2.", None), ("compare 1.0.0-rc.1 and 1.0.0", "", "1.0.0 is newer than 1.0.0-rc.1.", None),
                ("compare versions 1.0.0+5 and v1.0.0", "", "1.0.0+5 and v1.0.0 count as the same version.", None), ("1048576 bytes in MiB", "", "1,048,576 bytes is 1 MiB.", None), ("5 GiB in bytes", "", "5 GiB is 5,368,709,120 bytes.", None), ("how big is 1500000 bytes", "", "1,500,000 bytes is 1.5 MB, or 1.431 MiB.", None),
                ("1000 bytes in KiB", "", "1,000 bytes is about 0.976562 KiB.", None), ("what week number is it", "", "This is week 53 of 2026, as ISO 8601 counts them.", None)):
            with self.subTest(text):
                said, other = self.say(text, clipboard=clipboard)
                self.assertEqual((said, self.desk.copied), (want, copied))

    def test_unix_time(self):
        with mock.patch.dict(os.environ, {"TZ": "Asia/Jakarta"}):
            time.tzset()
            try:
                self.assertEqual(self.say("what date is 1700000000"), ("1700000000 is Wednesday 15 November 2023 at 05:13:20, or 22:13:20 in UTC.", "1700000000 adalah Rabu 15 November 2023 pukul 05:13:20, atau 22:13:20 UTC."))
                self.assertIn("counted in milliseconds", self.say("what date is 1700000000000")[0])
                self.say("unix time of 2023-11-15 05:13:20")
                self.assertEqual(self.desk.copied, "1700000000")
                self.say("unix time of 2023-11-14 22:13:20 utc")
                self.assertEqual(self.desk.copied, "1700000000")
            finally:
                os.environ.pop("TZ")
                time.tzset()
        time.tzset()

    def test_cron(self):
        for line, english, indonesian in (
                ("0 9 * * 1-5", "at 09:00, on Monday to Friday", "pukul 09:00, hari Senin sampai Jumat"), ("*/5 * * * *", "every 5 minutes", "setiap 5 menit"), ("0 * * * *", "every hour, on the hour", "setiap jam, tepat di awal jam"), ("30 8,20 * * *", "at 08:30 and 20:30, every day", "pukul 08:30 dan 20:30, setiap hari"),
                ("0 0 1 * *", "at 00:00, on day 1 of the month", "pukul 00:00, tanggal 1"), ("0 0 * * 0", "at 00:00, on Sunday", "pukul 00:00, hari Minggu"), ("0 0 * * 7", "at 00:00, on Sunday", "pukul 00:00, hari Minggu"), ("* * * * *", "every minute", "setiap menit"),
                ("0 0 13 * 5", "at 00:00, on day 13 of the month and also on every Friday", "pukul 00:00, tanggal 13 dan juga setiap hari Jumat"), ("0 */6 * * *", "every 6 hours, on the hour, counted from midnight", "setiap 6 jam, tepat di awal jam, dihitung dari tengah malam"),
                ("*/15 9-17 * * mon-fri", "every 15 minutes, in the hours 9 to 17, on Monday to Friday", "setiap 15 menit, pada jam 9 sampai 17, hari Senin sampai Jumat"), ("5 4 1 jan,jul *", "at 04:05, on day 1 of the month, in January and July", "pukul 04:05, tanggal 1, bulan Januari dan Juli"),
                ("15 * * * *", "at minute 15 of every hour", "pada menit 15 setiap jam"), ("@weekly", "at 00:00, on Sunday", "pukul 00:00, hari Minggu"), ("@reboot", "once, when the computer starts", "sekali, saat komputer menyala"), ("*/7 * * * *", "at minutes 0, 7, 14, 21, 28, 35, 42, 49 and 56 of every hour", None)):
            with self.subTest(line):
                found = dev.cron(line)
                self.assertEqual(found[0], english)
                self.assertEqual(found[1], indonesian or found[1])
        for line in ("60 * * * *", "0 24 * * *", "0 0 0 * *", "0 0 * 13 *", "0 0 * * 8", "*/0 * * * *", "5-1 * * * *", "* * * *"):
            with self.subTest(line), self.assertRaises(ValueError):
                dev.cron(line)
        self.assertEqual(self.say("cron 0 9 * * 1-5"), ("It runs at 09:00, on Monday to Friday.", "Berjalan pukul 09:00, hari Senin sampai Jumat."))

    def test_json(self):
        said, other = self.say("format this JSON", clipboard='{"b":1.10,"a":[1,12345678901234567890123],"c":{},"d":"é"}')
        self.assertEqual((said, other), ("The JSON is valid, an object with 4 keys. It is formatted in the clipboard.", "JSON-nya benar, objek dengan 4 kunci. Sudah dirapikan di papan klip."))
        self.assertEqual(self.desk.copied, '{\n  "b": 1.10,\n  "a": [\n    1,\n    12345678901234567890123\n  ],\n  "c": {},\n  "d": "é"\n}')
        self.say("minify this JSON", clipboard='{ "b" : 1e5 , "a" : [ 1, 2 ] }')
        self.assertEqual(self.desk.copied, '{"b":1e5,"a":[1,2]}')
        self.assertEqual(self.say("is this valid JSON", clipboard='{"a": 1,}')[0][:37], "That is not valid JSON. Line 1, colum")
        self.assertIsNone(self.desk.copied)
        self.assertIn("NaN", self.say("is this valid JSON", clipboard='{"a": NaN}')[0])
        said = self.say("format this JSON", clipboard='{"a": 1, "a": 2}')[0]
        self.assertIn("The key a is there twice", said)
        self.assertIsNone(self.desk.copied)          # or a key would be lost

    def test_secrets_are_neither_said_nor_kept(self):
        for text, pattern in (("generate a password", r"[\w.!@#%+=-]{20}"), ("generate a 32 character password", r"[\w.!@#%+=-]{32}"), ("generate a secret key", r"[0-9a-f]{64}")):
            box = self.box()
            said, other = self.say(text, box)
            self.assertRegex(self.desk.copied, f"^{pattern}$")
            self.assertTrue(self.desk.secret)
            self.assertFalse(any(self.desk.copied in t for t in (said, other, str(box.last), *map(str, self.desk.ran))))
        self.assertEqual(self.say("generate a 5 character password")[0], "A password should have 8 to 128 characters.")
        self.assertEqual([f for f in os.listdir(self.home) if f.startswith("dynio-copy-")], [])

    def test_uuid(self):
        self.say("generate a uuid")
        self.assertRegex(self.desk.copied, r"^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$")

    def test_a_token_is_read_and_not_trusted(self):
        part = lambda value: base64.urlsafe_b64encode(json.dumps(value).encode()).decode().rstrip("=")
        token = f"{part({'alg': 'HS256'})}.{part({'sub': 'ada', 'exp': 1700000000})}.c2ln"
        said, other = self.say("decode this JWT", clipboard=token)
        self.assertRegex(said, r"^The token uses HS256 and says: sub and exp\. It expired on \w+ 1[45] November 2023 at \d\d:\d\d\. Its content is in the clipboard\. I did not check the signature, so it may be forged\.$")
        self.assertEqual(json.loads(self.desk.copied), {"sub": "ada", "exp": 1700000000})
        self.assertEqual(self.say("decode the JWT " + token)[0], said)
        self.assertEqual(self.say("decode this JWT", clipboard="a.b.c")[0], "That is not a JWT.")

    def test_a_pattern_is_tried(self):
        for pattern, text, want in ((r"\d+", "a 12 b 345", "It matches 2 times. The first is “12”."), (r"(\w)(\d)", "a1", "It matches once. The first is “a1”, with the groups a and 1."), ("x", "abc", "It matches nothing in the clipboard."), ("(", "abc", "That is not a regular expression: missing ), unterminated subpattern at position 0.")):
            self.assertEqual(self.say(f"test the regex {pattern} on the clipboard", clipboard=text)[0], want)
        started = time.monotonic()
        self.assertIn("takes forever", self.say("test the regex (a+)+$ on the clipboard", clipboard="a" * 40 + "b")[0])
        self.assertLess(time.monotonic() - started, 10)

    def test_hash_of_a_file(self):
        write(self.home, {"Downloads/setup.iso": "abc"})
        self.assertIn("The SHA-256 of setup.iso begins with ba7816bf", self.say("sha256 of the file setup.iso")[0])
        self.assertIn("The MD5 of setup.iso begins with 90015098", self.say("md5 of ~/Downloads/setup.iso")[0])

    def test_the_clipboard_is_private_and_own_words_are_not(self):
        box = self.box(clipboard="[]")
        self.say("255 in hex", box)
        self.assertEqual(box.seen, set())
        self.say("is this valid JSON", box)
        self.assertEqual(box.seen, {tools.PRIVATE})

    def test_every_piece_of_advice_can_be_asked_for(self):
        for i, (pattern, command, english, indonesian) in enumerate(dev.HOW):
            re.compile(pattern)
            with self.subTest(command):
                self.assertTrue(english and indonesian and not english.endswith(".") and not indonesian.endswith("."))
                self.assertNotRegex(command, r"--force|reset --hard|clean|rm -r")
        for text, command in (("how do I unstage a file", "git restore --staged"), ("how do I delete a branch", "git branch --delete"), ("how do I make a script executable", "chmod +x"), ("how do I find what is using port 3000", "ss -ltnp"), ("how do I exit vim", "Escape, then :q!"), ("how do I create a virtual environment", "python -m venv"),
                              ("how do I extract a tar.gz", "tar -xf"), ("gimana cara keluar dari vim", "Escape, then :q!"), ("cara membuat branch baru", "git switch --create"), ("bagaimana cara membuat kunci ssh", "ssh-keygen"), ("cara mengekstrak file tar.gz", "tar -xf"), ("gimana cara mematikan proses", "kill PID")):
            with self.subTest(text):
                self.assertTrue(self.say(text)[0].startswith(command), self.say(text)[0])


class Spoken(unittest.TestCase):
    def test_in_the_language_of_the_question(self):
        async def go():
            async with Service() as s:
                s.send(do="ask", text="255 dalam hex berapa", speak=True)
                answer = (await s.until("answer", done=True))[-1]["text"]
                await s.until("state", state="idle")
                return answer, [t for _, t in s.mouth.said]
        answer, aloud = asyncio.run(go())
        self.assertEqual(answer, "255 adalah 0xFF dalam heksadesimal.")
        self.assertEqual(" ".join(aloud), "dua ratus lima puluh lima adalah 0xFF dalam heksadesimal.")


if __name__ == "__main__":
    unittest.main()
