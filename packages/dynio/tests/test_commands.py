"""The offline commands, in English and Indonesian."""
import unittest
from datetime import datetime

from dynio import commands

APPS = {"firefox", "files", "calculator", "spotify", "text editor"}
NOW = datetime(2026, 12, 30, 15, 0)
UNDERSTOOD = {
    ("open_app", "firefox"): ["Open Firefox.", "Hey Dynio, please open Firefox", "Could you launch the Firefox app?", "Buka Firefox", "Tolong bukakan aplikasi Firefox dong",
                              "switch to Firefox", "pindah ke Firefox"],
    ("open_app", "text editor"): ["open the text editor", "buka text editor"],
    ("close_app", "spotify"): ["Quit Spotify", "close the Spotify app", "Tutup Spotify", "tolong tutup aplikasi Spotify"],
    ("open_page", "bbc.co.uk"): ["Open bbc.co.uk", "buka bbc.co.uk"],
    ("setting", "volume", "40"): ["Set the volume to 40 percent", "Volume 40%", "turn the volume up to forty", "Atur volume ke 40 persen", "volume jadi empat puluh"],
    ("setting", "volume", "up"): ["Turn up the volume", "turn the volume up", "Turn the volume up a little.", "make it a bit louder", "increase the volume slightly", "louder", "Volume up a bit".replace(" a bit", ""), "Naikkan volume", "besarkan suara sedikit"],
    ("setting", "volume", "down"): ["Turn down the volume", "quieter", "Kecilkan suara", "pelankan suaranya", "Tolong pelankan musiknya", "Turn the music down"],
    ("setting", "mute", "on"): ["Mute", "mute the sound", "Matikan suara", "bisukan"],
    ("setting", "mute", "off"): ["Unmute", "nyalakan suara"],
    ("setting", "brightness", "70"): ["Brightness 70", "Set the screen brightness to seventy percent", "Kecerahan layar 70 persen", "atur kecerahan jadi tujuh puluh persen"],
    ("setting", "brightness", "down"): ["Dim the screen", "Dim the screen a little bit", "turn the brightness down a bit", "Redupkan layar"],
    ("setting", "wifi", "off"): ["Turn off the Wi-Fi", "turn Wi-Fi off", "Matikan Wi-Fi", "tolong matikan wifi"],
    ("setting", "bluetooth", "on"): ["Turn on Bluetooth", "Bluetooth on", "Nyalakan Bluetooth"],
    ("setting", "dark mode", "on"): ["Turn on dark mode", "dark mode on", "Nyalakan mode gelap"],
    ("setting", "dark mode", "off"): ["Light mode", "switch to light mode", "Mode terang", "matikan mode gelap"],
    ("setting", "do not disturb", "on"): ["Turn on do not disturb", "Aktifkan jangan ganggu"],
    ("now", "time"): ["What time is it?", "What's the time", "Jam berapa sekarang?", "Sekarang jam berapa ya?"],
    ("now", "date"): ["What's the date?", "What day is it today?", "Tanggal berapa hari ini?", "Hari apa ini?"],
    ("now", "battery"): ["How much battery is left?", "battery", "Baterai tinggal berapa persen?", "Berapa sisa baterai?"],
    ("control", "next"): ["Next song", "skip this song", "Lagu berikutnya", "putar lagu selanjutnya"],
    ("control", "pause"): ["Pause the music", "stop the music", "Hentikan musik"],
    ("control", "play"): ["Play music", "resume the music", "Lanjutkan musiknya"],
    ("control", "screenshot"): ["Take a screenshot", "Ambil tangkapan layar", "screenshot"],
    ("control", "lock"): ["Lock the screen", "lock my Mac", "Kunci layar", "tolong kunci laptopnya"],
    ("control", "shut down"): ["Shut down the computer", "Matikan laptop"],
    ("control", "restart"): ["Restart", "restart my Mac", "Mulai ulang laptop"],
    ("calculate", "17 * 23"): ["What is 17 times 23?", "Berapa 17 kali 23?", "17 x 23", "berapa tujuh belas kali dua puluh tiga"],
    ("calculate", "15 % of 80"): ["What's 15 percent of 80", "Berapa 15 persen dari 80?"],
    ("voice", "Meitna"): ["Change your voice to Meitna", "use Meitna's voice", "Ganti suara jadi Meitna"],
    ("remember", "my sister's name is Dewi"): ["Remember that my sister's name is Dewi."],
    ("remember", "Dewi ulang tahun 3 Maret"): ["Ingat bahwa Dewi ulang tahun 3 Maret", "tolong ingat kalau Dewi ulang tahun 3 Maret"],
    ("reminders", "cancel"): ["Cancel the timer", "Batalkan timer"],
    ("reminders", "list"): ["How long is left on the timer?", "berapa lama lagi timernya?"],
    ("time_in", "tokyo"): ["What time is it in Tokyo?", "Jam berapa di Tokyo sekarang?"],
    ("weather", "", "now"): ["What's the weather like?", "How is the weather now?", "Bagaimana cuaca sekarang?"],
    ("weather", "", "tomorrow"): ["What will the weather be like tomorrow?", "What's the weather going to be like tomorrow afternoon?", "Cuaca besok gimana?"],
    ("weather", "", "tomorrow", "rain"): ["Will it rain tomorrow?", "Apakah besok hujan?", "Besok hujan nggak?"],
    ("weather", "london", "today", "rain"): ["Will it rain in London today?"],
    ("weather", "london", "today"): ["What's the weather in London today?", "Cuaca hari ini di London"],
    ("dates", "2026-12-30", "2027-08-17"): ["How many days until 17 August?", "How long until the 17th of August 2027?", "Berapa hari lagi sampai tanggal 17 Agustus?", "Berapa hari lagi sampai tanggal 17 Augustus", "Berapa hari lagi sampai tujuh belas Agustus 2027?"],
    ("dates", "2026-12-30", "2027-12-25"): ["How many days until Christmas?", "Berapa hari lagi menuju Natal?"],
    ("calculate", "5 miles in km"): ["What is 5 miles in km?", "Convert five miles to km"],
    ("calculate", "100 dollars in rupiah"): ["How much is 100 dollars in rupiah?"],
    ("calculate", "100 dolar in rupiah"): ["Berapa 100 dolar dalam rupiah?"],
    ("desk", "left"): ["Put this window on the left", "move the window to the left half", "Window left", "left half", "snap it to the left side of the screen", "Taruh jendela ini di kiri",
                       "geser jendela ke sebelah kiri", "setengah kiri"],
    ("desk", "right", "firefox"): ["Put Firefox on the right", "move the Firefox window to the right half", "Pindahkan Firefox ke kanan"],
    ("desk", "center"): ["Center this window", "put it in the middle", "Taruh jendela di tengah"],
    ("desk", "full"): ["Full screen", "make this window full screen", "exit full screen", "Layar penuh", "jadikan jendela ini layar penuh"],
    ("desk", "minimize"): ["Minimize this window", "minimise the window", "Kecilkan jendela ini"],
    ("desk", "minimize", "spotify"): ["Minimize Spotify"],
    ("desk", "zoom"): ["Maximize the window", "zoom this window", "Perbesar jendela"],
    ("desk", "back"): ["Put the window back", "restore this window", "Kembalikan jendela"],
    ("desk", "hide-others"): ["Hide others", "hide the other windows", "Sembunyikan jendela lain", "sembunyikan semua aplikasi lainnya"],
    ("desk", "show-all"): ["Show all windows", "Tampilkan semua jendela"],
    ("desk", "desktop"): ["Show the desktop", "hide all windows", "Tampilkan desktop"],
    ("desk", "mission"): ["Mission Control", "open mission control", "Lihat semua jendela"],
    ("desk", "desktop 2"): ["Desktop two", "switch to desktop 2", "Pindah ke desktop dua"],
    ("desk", "desktop after"): ["Next desktop", "go to the next desktop", "Desktop berikutnya"],
    ("desk", "desktop before"): ["Previous desktop", "Desktop sebelumnya"],
    ("desk", "to desktop 3"): ["Move this window to desktop three", "Pindahkan jendela ini ke desktop tiga"],
    ("desk", "to desktop 3", "firefox"): ["Send Firefox to desktop 3"],
    ("desk", "capture-area"): ["Take a screenshot of a part of the screen", "Tangkapan layar sebagian"],
    ("desk", "capture-text"): ["Copy text from the screen", "Salin teks dari layar"],
    ("desk", "color"): ["Pick a color", "open the color picker", "Ambil warna dari layar"],
    ("desk", "record"): ["Record the screen", "start recording", "Rekam layar"],
    ("desk", "stop"): ["Stop recording", "stop the recording", "Hentikan rekaman"],
    ("desk", "mirror"): ["Open the camera mirror", "How do I look?", "Buka cermin"],
    ("desk", "prompter"): ["Start the teleprompter"],
    ("desk", "note"): ["Show my notes", "Buka catatan"],
    ("desk", "jot", "call Budi about the Report"): ["Note: call Budi about the Report", "make a note to call Budi about the Report", "Please take a note, call Budi about the Report",
                                                    "Write this down: call Budi about the Report"],
    ("desk", "jot", "beli susu"): ["Catat beli susu", "Tolong buat catatan untuk beli susu", "catatan: beli susu"],
    ("remember", "Dewi suka teh"): ["Catat bahwa Dewi suka teh"],
    ("setting", "do not disturb", "off"): ["Turn off focus mode", "Matikan mode fokus"],
    ("nothing",): ["Never mind", "stop", "batal", "sudah"],
}
TIMES = {
    ("", "2026-12-30T15:05:00"): ["Set a timer for five minutes", "5 minute timer", "Pasang timer 5 menit", "timer lima menit", "start a 5-minute timer".replace("-", " ")],
    ("", "2026-12-30T16:30:00"): ["Timer for 1 hour and 30 minutes", "Pasang timer satu jam tiga puluh menit"],
    ("", "2026-12-30T15:30:00"): ["timer for half an hour", "timer setengah jam"],
    ("the pasta", "2026-12-30T15:10:00"): ["Set a 10 minute timer for the pasta"],
    ("call Budi", "2026-12-30T15:20:00"): ["Remind me in 20 minutes to call Budi", "Remind me in twenty minutes to call Budi."],
    ("telepon Ibu", "2026-12-30T15:10:00"): ["Ingatkan saya 10 menit lagi untuk telepon Ibu"],
    ("", "2026-12-30T17:00:00"): ["Remind me at 5", "remind me at 5 pm", "Ingatkan saya jam 5 sore"],
    ("buy milk", "2026-12-31T08:30:00"): ["Remind me tomorrow at 8:30 am to buy milk", "remind me at 8:30 am tomorrow to buy milk"],
    ("beli susu", "2026-12-31T07:00:00"): ["Ingatkan saya besok jam 7 pagi untuk beli susu"],
}
LEFT_TO_THE_MODEL = ["Why is the sky blue?", "Open the door in this story", "What is the capital of France?", "Write an email about the timer", "Turn off the lights in my novel",
                     "Kenapa langit biru?", "Ceritakan tentang volume kubus", "What do you think about dark mode?", "remember when we met", "open source is great",
                     "What is 5?", "What is 7 bananas in a basket?", "How long until dinner?", "How many days until 31 February?", "What is the weather balloon in Roswell about?",
                     "What is 2 in a row?", "translate good morning into Indonesian", "", "Remind me to breathe",
                     "Move the meeting to the right day", "Put the vase on the left", "Center of the universe", "Zoom in on the history of Rome", "Note the difference between affect and effect",
                     "Minimize my taxes", "What is a teleprompter?", "Kecilkan risiko", "Who is left?", "Take notes on the French Revolution", "Restore my faith in people"]


class Commands(unittest.TestCase):
    def parse(self, text):
        return commands.parse(text, APPS.__contains__, NOW)

    def test_understood(self):
        for (tool, *values), sentences in UNDERSTOOD.items():
            for text in sentences:
                with self.subTest(text):
                    found = self.parse(text)
                    self.assertIsNotNone(found)
                    self.assertEqual((found[0], [str(v).lower() for v in found[1].values()]), (tool, [v.lower() for v in values]))

    def test_times(self):
        for (what, at), sentences in TIMES.items():
            for text in sentences:
                with self.subTest(text):
                    self.assertEqual(self.parse(text), ("remind", {"text": what, "at": at}))

    def test_left_to_the_model(self):
        for text in LEFT_TO_THE_MODEL:
            with self.subTest(text):
                self.assertIsNone(self.parse(text))

    def test_several_at_once(self):
        both = [("open_app", {"name": "calculator"}), ("setting", {"name": "volume", "value": "30"})]
        for text in ("Open the calculator and set the volume to thirty percent.", "Buka calculator lalu atur volume ke 30 persen"):
            self.assertEqual(commands.parse_all(text, APPS.__contains__, NOW), both)
        self.assertEqual(commands.parse_all("Open Firefox and tell me a joke", APPS.__contains__, NOW), [])
        self.assertEqual(commands.parse_all("Why is the sky blue and the sea green?", APPS.__contains__, NOW), [])

    def test_an_app_that_is_not_there(self):
        self.assertIsNone(self.parse("Open Photoshop"))

    def test_yes_or_no(self):
        for text in ("Yes.", "yes please", "Go ahead!", "Ya", "iya", "Boleh", "Oke", "はい"):
            self.assertIs(commands.yes_or_no(text), True, text)
        for text in ("No", "no, don't", "Stop!", "Tidak", "jangan", "batal", "yes, no, wait, stop"):
            self.assertIs(commands.yes_or_no(text), False, text)
        for text in ("", "Maybe", "What will it do?", "yes but first open the file", "yesterday"):
            self.assertIsNone(commands.yes_or_no(text), text)


if __name__ == "__main__":
    unittest.main()
