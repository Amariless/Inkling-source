#include "crashlog.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSysInfo>

#include <cstring>
#include <cwchar>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdio>
#include <ctime>
#elif defined(Q_OS_UNIX)
#include <csignal>
#include <ctime>
#include <fcntl.h>
#include <unistd.h>
#if __has_include(<execinfo.h>)
#include <execinfo.h>
#define INKLING_HAVE_BACKTRACE 1
#endif
#endif

namespace crashlog {

namespace {

QString g_folder;
// Everything the handler needs is prepared beforehand: after a crash only a
// few system calls are safe.
char g_header[1024];
size_t g_headerLen = 0;

QByteArray header()
{
    return QStringLiteral("Inkling %1 (Qt %2)\nSystem: %3, %4, %5\nStarted: %6\n")
        .arg(QStringLiteral(INKLING_VERSION), QString::fromLatin1(qVersion()), QSysInfo::prettyProductName(),
             QSysInfo::currentCpuArchitecture(), QGuiApplication::platformName(),
             QDateTime::currentDateTime().toString(Qt::ISODate))
        .toUtf8();
}

#ifdef Q_OS_WIN

wchar_t g_prefix[1024];

void put(HANDLE h, const char *s, size_t n)
{
    DWORD done = 0;
    WriteFile(h, s, DWORD(n), &done, nullptr);
}

void putModuleOffset(HANDLE h, const void *address)
{
    char line[400];
    HMODULE mod = nullptr;
    wchar_t wide[MAX_PATH] = L"?";
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCWSTR>(address), &mod)
        && mod)
        GetModuleFileNameW(mod, wide, MAX_PATH);
    const wchar_t *base = wcsrchr(wide, L'\\');
    base = base ? base + 1 : wide;
    char name[MAX_PATH * 3];
    if (!WideCharToMultiByte(CP_UTF8, 0, base, -1, name, int(sizeof(name)), nullptr, nullptr))
        memcpy(name, "?", 2);
    const unsigned long long offset = mod ? static_cast<unsigned long long>(
                                                reinterpret_cast<const char *>(address) - reinterpret_cast<const char *>(mod))
                                          : reinterpret_cast<unsigned long long>(address);
    const int n = snprintf(line, sizeof(line), "  %s+0x%llx\n", name, offset);
    if (n > 0)
        put(h, line, size_t(n));
}

LONG WINAPI onException(EXCEPTION_POINTERS *ep)
{
    wchar_t path[1100];
    _snwprintf(path, 1100, L"%ls%llu.txt", g_prefix, static_cast<unsigned long long>(time(nullptr)));
    path[1099] = 0;
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return EXCEPTION_CONTINUE_SEARCH;
    put(h, g_header, g_headerLen);
    char line[200];
    const int n = snprintf(line, sizeof(line), "Exception: 0x%08lX at\n", ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0UL);
    if (n > 0)
        put(h, line, size_t(n));
    if (ep && ep->ExceptionRecord)
        putModuleOffset(h, ep->ExceptionRecord->ExceptionAddress);
    put(h, "\nStack:\n", 8);
    void *frames[62];
    const USHORT count = CaptureStackBackTrace(0, 62, frames, nullptr);
    for (USHORT i = 0; i < count; ++i)
        putModuleOffset(h, frames[i]);
    CloseHandle(h);
    return EXCEPTION_CONTINUE_SEARCH;
}

#elif defined(Q_OS_UNIX)

char g_prefix[2048];
size_t g_prefixLen = 0;
char g_altStack[64 * 1024];

void put(int fd, const char *s)
{
    [[maybe_unused]] const auto n = ::write(fd, s, strlen(s));
}

const char *signalName(int sig)
{
    switch (sig) {
    case SIGSEGV: return "SIGSEGV (invalid memory access)";
    case SIGABRT: return "SIGABRT (aborted)";
    case SIGBUS: return "SIGBUS (bus error)";
    case SIGFPE: return "SIGFPE (arithmetic error)";
    case SIGILL: return "SIGILL (illegal instruction)";
    default: return "unknown signal";
    }
}

void onCrash(int sig)
{
    char path[2100];
    memcpy(path, g_prefix, g_prefixLen);
    size_t len = g_prefixLen;
    char digits[24];
    int d = 0;
    unsigned long long t = static_cast<unsigned long long>(time(nullptr));
    do {
        digits[d++] = char('0' + t % 10);
        t /= 10;
    } while (t && d < 23);
    while (d)
        path[len++] = digits[--d];
    memcpy(path + len, ".txt", 5);
    const int fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) {
        [[maybe_unused]] const auto n = ::write(fd, g_header, g_headerLen);
        put(fd, "Signal: ");
        put(fd, signalName(sig));
        put(fd, "\n\nStack:\n");
#ifdef INKLING_HAVE_BACKTRACE
        void *frames[64];
        backtrace_symbols_fd(frames, backtrace(frames, 64), fd);
#endif
        ::close(fd);
    }
    // SA_RESETHAND put the default action back: this ends the process the
    // usual way (and leaves a core dump where the system keeps them).
    raise(sig);
}

#endif

} // namespace

void install(const QString &dir)
{
    g_folder = dir;
    QDir().mkpath(dir);
    QDir d(dir);
    const QFileInfoList old = d.entryInfoList({QStringLiteral("crash-*.txt")}, QDir::Files, QDir::Time);
    for (int i = 10; i < old.size(); ++i)
        QFile::remove(old[i].absoluteFilePath());

    const QByteArray h = header();
    g_headerLen = size_t(qMin<qsizetype>(h.size(), qsizetype(sizeof(g_header))));
    memcpy(g_header, h.constData(), g_headerLen);

#ifdef Q_OS_WIN
    const std::wstring prefix = QDir::toNativeSeparators(d.absoluteFilePath(QStringLiteral("crash-"))).toStdWString();
    if (prefix.size() >= 1024)
        return;
    memcpy(g_prefix, prefix.c_str(), (prefix.size() + 1) * sizeof(wchar_t));
    SetUnhandledExceptionFilter(onException);
#elif defined(Q_OS_UNIX)
    const QByteArray prefix = QFile::encodeName(d.absoluteFilePath(QStringLiteral("crash-")));
    if (size_t(prefix.size()) >= sizeof(g_prefix) - 32)
        return;
    memcpy(g_prefix, prefix.constData(), size_t(prefix.size()));
    g_prefixLen = size_t(prefix.size());
#ifdef INKLING_HAVE_BACKTRACE
    void *warm[1];
    backtrace(warm, 1); // loads libgcc now, not inside the handler
#endif
    // A stack of its own, so a stack overflow can still be reported.
    stack_t ss = {};
    ss.ss_sp = g_altStack;
    ss.ss_size = sizeof(g_altStack);
    sigaltstack(&ss, nullptr);
    struct sigaction sa = {};
    sa.sa_handler = onCrash;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_ONSTACK | SA_RESETHAND | SA_NODEFER;
    for (int sig : {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL})
        sigaction(sig, &sa, nullptr);
#endif
}

QString folder()
{
    return g_folder;
}

QStringList fresh()
{
    QStringList out;
    if (g_folder.isEmpty())
        return out;
    const QDir d(g_folder);
    for (const QString &name : d.entryList({QStringLiteral("crash-*.txt")}, QDir::Files, QDir::Time))
        if (!name.endsWith(QStringLiteral("-seen.txt")))
            out << d.absoluteFilePath(name);
    return out;
}

void acknowledge()
{
    for (const QString &path : fresh()) {
        QString seen = path;
        seen.insert(seen.size() - 4, QStringLiteral("-seen"));
        QFile::rename(path, seen);
    }
}

} // namespace crashlog
