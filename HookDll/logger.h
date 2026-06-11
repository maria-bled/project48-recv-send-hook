#pragma once
#include <windows.h>
#include <string>
#include <fstream>
#include <sstream>

// Thread-safe logger. Uses CRITICAL_SECTION so it's safe to call from
// multiple Winsock hook interceptors running on different threads.
class Logger {
public:
    static Logger& instance();

    // Open log file (call once from DLL_PROCESS_ATTACH)
    bool open(const wchar_t* path);

    // Write a pre-formatted line (adds newline automatically)
    void write(const std::string& line);
    void write(const std::ostringstream& oss);

    void close();
    ~Logger();

private:
    Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    std::ofstream  m_file;
    CRITICAL_SECTION m_cs;
    bool m_open = false;
};

// Helper: returns current timestamp string "YYYY-MM-DD HH:MM:SS.mmm"
std::string timestamp_now();
