// The processor is quick as soon as somebody does something, and saves power again right after it. On battery it is asked to save
// ("balance_power"), and then it takes its time to get going: the first picture of a menu or a panel came after 139 ms, and 54 of 590
// pictures of the animations came too late. Asked for more it is 54 ms and 28. To ask for more all the time costs battery with every page
// that moves, so it is asked only when something is about to appear, for as long as that moves.
#pragma once

#include <fcntl.h>
#include <filesystem>
#include <linux/input-event-codes.h>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>
#include <vector>

namespace Dynos {
    class CQuick {
      public:
        static constexpr int LASTS = 700; // ms after the last thing that was done: the longest animation takes 600

        // Is something about to appear when this key goes down? Not while somebody writes in a window; but every letter that is typed into a
        // panel of the desktop changes what it shows, and Command, Control and Option are held before the key that does something.
        static constexpr bool means(uint32_t code, bool held, bool panel) {
            const bool WRITES = (code >= KEY_1 && code <= KEY_BACKSPACE) || (code >= KEY_Q && code <= KEY_RIGHTBRACE) || (code >= KEY_A && code <= KEY_RIGHTSHIFT) || code == KEY_SPACE ||
                code == KEY_CAPSLOCK || code == KEY_102ND || (code >= KEY_HOME && code <= KEY_DELETE);
            return held || panel || !WRITES;
        }

        explicit CQuick(std::filesystem::path cpus = "/sys/devices/system/cpu") : m_cpus(std::move(cpus)) {
            open();
            end(); // what a compositor that crashed has left behind
        }
        ~CQuick() {
            end();
            close();
        }
        CQuick(const CQuick&)            = delete;
        CQuick& operator=(const CQuick&) = delete;

        // False: the processor is left as it is, because it is quick already, because its owner wants it to save ("power"), or because it
        // may not be asked here.
        bool begin() {
            if (m_files.empty())
                return false;
            const auto NOW = read(m_files.front());
            if (NOW == OURS)
                return true;
            if (NOW.empty()) { // processors came or went
                open();
                return false;
            }
            if (NOW != "balance_power" && NOW != "balance_performance")
                return false;
            m_before = NOW;
            for (const int FILE : m_files)
                write(FILE, OURS);
            return true;
        }

        // Gives back what was there, but not where somebody has asked for something else in the meantime.
        void end() {
            for (const int FILE : m_files) {
                if (read(FILE) == OURS)
                    write(FILE, m_before);
            }
        }

      private:
        // Of 255: work of 21 ms takes 24 ms then, and 47 ms from 96 on. Nobody else uses this number, so it is known again.
        static constexpr std::string_view OURS = "60";

        void open() {
            close();
            std::error_code error;
            for (const auto& cpu : std::filesystem::directory_iterator(m_cpus, error)) {
                if (const int FILE = ::open((cpu.path() / "cpufreq/energy_performance_preference").c_str(), O_RDWR | O_CLOEXEC); FILE >= 0)
                    m_files.push_back(FILE);
            }
        }
        void close() {
            for (const int FILE : std::exchange(m_files, {}))
                ::close(FILE);
        }
        static std::string read(int file) {
            char       text[32];
            const auto SIZE = pread(file, text, sizeof(text), 0);
            const auto SAID = std::string_view(text, SIZE > 0 ? SIZE : 0);
            return std::string(SAID.substr(0, SAID.find_last_not_of(" \n") + 1));
        }
        static void write(int file, std::string_view what) {
            [[maybe_unused]] const auto DONE = pwrite(file, what.data(), what.size(), 0);
        }

        std::filesystem::path m_cpus;
        std::vector<int>      m_files;
        std::string           m_before = "balance_power";
    };
}
