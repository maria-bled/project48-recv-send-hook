#include "logger.h"
#include <iomanip>
#include <ctime>

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

Logger::Logger() {
    InitializeCriticalSection(&m_cs);
}

Logger::~Logger() {
    close();
    DeleteCriticalSection(&m_cs);
}

bool Logger::open(const wchar_t* path) {
    EnterCriticalSection(&m_cs);
    m_file.open(path, std::ios::out | std::ios::app);
    m_open = m_file.is_open();
    if (m_open) {
        m_file << "=== Hook session started: " << timestamp_now() << " ===\n\n";
        m_file.flush();
    }
    LeaveCriticalSection(&m_cs);
    return m_open;
}

void Logger::write(const std::string& line) {
    if (!m_open) return;
    EnterCriticalSection(&m_cs);
    m_file << line << "\n";
    m_file.flush();
    LeaveCriticalSection(&m_cs);
}

void Logger::write(const std::ostringstream& oss) {
    write(oss.str());
}

void Logger::close() {
    EnterCriticalSection(&m_cs);
    if (m_open) {
        m_file << "\n=== Hook session ended: " << timestamp_now() << " ===\n";
        m_file.close();
        m_open = false;
    }
    LeaveCriticalSection(&m_cs);
}

std::string timestamp_now() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[64];
    _snprintf_s(buf, sizeof(buf),
        "%04d-%02d-%02d %02d:%02d:%02d.%03d",
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return std::string(buf);
}
