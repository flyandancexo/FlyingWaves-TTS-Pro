// ============================================================================
//  FLYINGWAVES TTS PRO
//  Flyandance JZ @ 2026
//  Copyright (C) 2026 Flyandance JZ
//  ----------------------------------------------------------------------------
//  This file is part of FlyingWaves TTS Pro.
//  Licensed under the GNU General Public License v3.0 or later.
//  SPDX-License-Identifier: GPL-3.0-or-later
//  Full license: licenses/GPL-3.0.txt
// ============================================================================

#include "RuntimeLog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QSysInfo>
#include <QThread>
#include <QtLogging>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdarg>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <exception>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>

namespace {

QMutex g_logMutex;
QString g_logPath;
QString g_nativeStderrPath;
std::array<char, 512> g_lastStage{};
std::array<wchar_t, 4096> g_logPathWide{};
std::array<wchar_t, 4096> g_dumpDirectoryWide{};
std::array<wchar_t, 4096> g_nativeStderrPathWide{};
QtMessageHandler g_previousMessageHandler = nullptr;

void appendBytes(const QByteArray &bytes) {
  QMutexLocker<QMutex> locker(&g_logMutex);
  if (g_logPath.isEmpty()) return;

  QFile file(g_logPath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Append)) return;
  file.write(bytes);
  file.flush();
}

void qtMessageHandler(QtMsgType type,
                      const QMessageLogContext &context,
                      const QString &message) {
  QString level;
  switch (type) {
    case QtDebugMsg: level = "Qt Debug"; break;
    case QtInfoMsg: level = "Qt Info"; break;
    case QtWarningMsg: level = "Qt Warning"; break;
    case QtCriticalMsg: level = "Qt Critical"; break;
    case QtFatalMsg: level = "Qt Fatal"; break;
  }

  RuntimeLog::write(QString("%1: %2").arg(level, message));
  if (g_previousMessageHandler != nullptr) {
    g_previousMessageHandler(type, context, message);
  }
}

size_t appendFormat(char *buffer, size_t capacity, size_t offset,
                    const char *format, ...) {
  if (buffer == nullptr || capacity == 0 || offset >= capacity) return offset;

  va_list args;
  va_start(args, format);
  const int written = std::vsnprintf(buffer + offset, capacity - offset, format, args);
  va_end(args);
  if (written <= 0) return offset;

  const size_t available = capacity - offset;
  const size_t added = std::min<size_t>(static_cast<size_t>(written), available - 1);
  return offset + added;
}

bool moduleForAddress(const void *address,
                      char *path,
                      size_t pathCapacity,
                      std::uintptr_t &baseAddress) {
  if (path != nullptr && pathCapacity > 0) path[0] = '\0';
  baseAddress = 0;
  if (address == nullptr) return false;

  HMODULE module = nullptr;
  if (!GetModuleHandleExW(
          GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
          reinterpret_cast<LPCWSTR>(address),
          &module) || module == nullptr) {
    return false;
  }

  baseAddress = reinterpret_cast<std::uintptr_t>(module);
  wchar_t widePath[1024]{};
  const DWORD length = GetModuleFileNameW(
      module, widePath, static_cast<DWORD>(sizeof(widePath) / sizeof(widePath[0])));
  if (length == 0 || path == nullptr || pathCapacity == 0) return true;

  const int converted = WideCharToMultiByte(
      CP_UTF8, 0, widePath, static_cast<int>(length), path,
      static_cast<int>(pathCapacity - 1), nullptr, nullptr);
  if (converted > 0) {
    path[converted] = '\0';
  }
  return true;
}

bool writeMiniDump(EXCEPTION_POINTERS *info,
                   wchar_t *dumpPath,
                   size_t dumpPathCapacity,
                   DWORD &errorCode) {
  errorCode = ERROR_SUCCESS;
  if (dumpPath == nullptr || dumpPathCapacity == 0 ||
      g_dumpDirectoryWide[0] == L'\0') {
    errorCode = ERROR_INVALID_PARAMETER;
    return false;
  }

  SYSTEMTIME now{};
  GetLocalTime(&now);
  const int length = std::swprintf(
      dumpPath,
      dumpPathCapacity,
      L"%ls\\CRASH_%04u%02u%02u_%02u%02u%02u_%03u_pid%lu.dmp",
      g_dumpDirectoryWide.data(),
      now.wYear,
      now.wMonth,
      now.wDay,
      now.wHour,
      now.wMinute,
      now.wSecond,
      now.wMilliseconds,
      static_cast<unsigned long>(GetCurrentProcessId()));
  if (length <= 0 || static_cast<size_t>(length) >= dumpPathCapacity) {
    errorCode = ERROR_INSUFFICIENT_BUFFER;
    return false;
  }

  HANDLE file = CreateFileW(
      dumpPath,
      GENERIC_WRITE,
      FILE_SHARE_READ,
      nullptr,
      CREATE_ALWAYS,
      FILE_ATTRIBUTE_NORMAL,
      nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    errorCode = GetLastError();
    return false;
  }

  MINIDUMP_EXCEPTION_INFORMATION exceptionInfo{};
  MINIDUMP_EXCEPTION_INFORMATION *exceptionInfoPtr = nullptr;
  if (info != nullptr) {
    exceptionInfo.ThreadId = GetCurrentThreadId();
    exceptionInfo.ExceptionPointers = info;
    exceptionInfo.ClientPointers = FALSE;
    exceptionInfoPtr = &exceptionInfo;
  }

  const MINIDUMP_TYPE dumpType = static_cast<MINIDUMP_TYPE>(
      MiniDumpNormal | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);
  const BOOL ok = MiniDumpWriteDump(
      GetCurrentProcess(),
      GetCurrentProcessId(),
      file,
      dumpType,
      exceptionInfoPtr,
      nullptr,
      nullptr);
  if (!ok) errorCode = GetLastError();
  FlushFileBuffers(file);
  CloseHandle(file);
  return ok != FALSE;
}

void appendCrashRecord(const char *kind,
                       unsigned long code,
                       const void *address,
                       EXCEPTION_POINTERS *info) {
  SYSTEMTIME now{};
  GetLocalTime(&now);

  void *frames[20]{};
  const USHORT frameCount = CaptureStackBackTrace(
      0, static_cast<DWORD>(sizeof(frames) / sizeof(frames[0])), frames, nullptr);
  const void *bestAddress = address;
  if (bestAddress == nullptr && frameCount > 4) {
    bestAddress = frames[4];
  } else if (bestAddress == nullptr && frameCount > 0) {
    bestAddress = frames[0];
  }

  char modulePath[1024]{};
  std::uintptr_t moduleBase = 0;
  moduleForAddress(bestAddress, modulePath, sizeof(modulePath), moduleBase);

  wchar_t dumpPath[4096]{};
  DWORD dumpError = ERROR_SUCCESS;
  const bool dumpWritten = writeMiniDump(
      info, dumpPath, sizeof(dumpPath) / sizeof(dumpPath[0]), dumpError);
  char dumpPathUtf8[4096]{};
  if (dumpPath[0] != L'\0') {
    const int wideLength = static_cast<int>(std::wcslen(dumpPath));
    const int converted = WideCharToMultiByte(
        CP_UTF8, 0, dumpPath, wideLength, dumpPathUtf8,
        static_cast<int>(sizeof(dumpPathUtf8) - 1), nullptr, nullptr);
    if (converted > 0) dumpPathUtf8[converted] = '\0';
  }

  char buffer[16384]{};
  size_t offset = 0;
  offset = appendFormat(
      buffer, sizeof(buffer), offset,
      "[%04u-%02u-%02u %02u:%02u:%02u.%03u] CRASH: kind=%s code=0x%08lX address=%p thread=%lu process=%lu stage=%s\r\n",
      now.wYear,
      now.wMonth,
      now.wDay,
      now.wHour,
      now.wMinute,
      now.wSecond,
      now.wMilliseconds,
      kind != nullptr ? kind : "unknown",
      code,
      bestAddress,
      static_cast<unsigned long>(GetCurrentThreadId()),
      static_cast<unsigned long>(GetCurrentProcessId()),
      g_lastStage.data());

  if (modulePath[0] != '\0') {
    const std::uintptr_t addressValue = reinterpret_cast<std::uintptr_t>(bestAddress);
    const std::uintptr_t moduleOffset = addressValue >= moduleBase
        ? addressValue - moduleBase
        : 0;
    offset = appendFormat(
        buffer, sizeof(buffer), offset,
        "  module=%s base=%p offset=0x%llX\r\n",
        modulePath,
        reinterpret_cast<void *>(moduleBase),
        static_cast<unsigned long long>(moduleOffset));
  }

  offset = appendFormat(
      buffer, sizeof(buffer), offset,
      "  minidump=%s result=%s error=%lu\r\n",
      dumpPathUtf8[0] != '\0' ? dumpPathUtf8 : "(unavailable)",
      dumpWritten ? "written" : "failed",
      static_cast<unsigned long>(dumpError));

  offset = appendFormat(buffer, sizeof(buffer), offset, "  stack:");
  for (USHORT i = 0; i < frameCount; ++i) {
    char frameModule[512]{};
    std::uintptr_t frameBase = 0;
    moduleForAddress(frames[i], frameModule, sizeof(frameModule), frameBase);
    const std::uintptr_t frameValue = reinterpret_cast<std::uintptr_t>(frames[i]);
    const std::uintptr_t frameOffset = frameValue >= frameBase
        ? frameValue - frameBase
        : 0;
    if (frameModule[0] != '\0') {
      offset = appendFormat(
          buffer, sizeof(buffer), offset,
          "\r\n    #%u %p %s+0x%llX",
          static_cast<unsigned int>(i),
          frames[i],
          frameModule,
          static_cast<unsigned long long>(frameOffset));
    } else {
      offset = appendFormat(
          buffer, sizeof(buffer), offset,
          "\r\n    #%u %p",
          static_cast<unsigned int>(i),
          frames[i]);
    }
  }
  offset = appendFormat(buffer, sizeof(buffer), offset, "\r\n");

  HANDLE handle = CreateFileW(
      g_logPathWide.data(),
      FILE_APPEND_DATA,
      FILE_SHARE_READ | FILE_SHARE_WRITE,
      nullptr,
      OPEN_ALWAYS,
      FILE_ATTRIBUTE_NORMAL,
      nullptr);
  if (handle == INVALID_HANDLE_VALUE) return;

  DWORD written = 0;
  const DWORD byteCount = static_cast<DWORD>(
      std::min<size_t>(offset, sizeof(buffer) - 1));
  if (byteCount > 0) {
    WriteFile(handle, buffer, byteCount, &written, nullptr);
    FlushFileBuffers(handle);
  }
  CloseHandle(handle);
}

void signalHandler(int signalNumber) {
  appendCrashRecord(
      "signal", static_cast<unsigned long>(signalNumber), nullptr, nullptr);
  TerminateProcess(GetCurrentProcess(), static_cast<UINT>(128 + signalNumber));
}

void terminateHandler() {
  appendCrashRecord("std::terminate", 0, nullptr, nullptr);
  TerminateProcess(GetCurrentProcess(), 250);
}

LONG WINAPI unhandledExceptionFilter(EXCEPTION_POINTERS *info) {
  const DWORD code = info != nullptr && info->ExceptionRecord != nullptr
      ? info->ExceptionRecord->ExceptionCode
      : 0;
  const void *address = info != nullptr && info->ExceptionRecord != nullptr
      ? info->ExceptionRecord->ExceptionAddress
      : nullptr;

  appendCrashRecord("SEH", static_cast<unsigned long>(code), address, info);
  return EXCEPTION_EXECUTE_HANDLER;
}

void copyWidePath(const QString &path, std::array<wchar_t, 4096> &destination) {
  const std::wstring widePath = path.toStdWString();
  const size_t copyLength = std::min(widePath.size(), destination.size() - 1);
  std::wmemcpy(destination.data(), widePath.data(), copyLength);
  destination[copyLength] = L'\0';
}

}  // namespace

namespace RuntimeLog {

void initialize() {
  // Runtime diagnostics always live beside the running executable.
  // Development build: build/app/. Release build: the release binary folder.
  QDir logDirectory(QCoreApplication::applicationDirPath());
  g_logPath = logDirectory.filePath("LOG_RUNTIME.txt");
  g_nativeStderrPath = logDirectory.filePath("LOG_NATIVE_STDERR.txt");

  copyWidePath(g_logPath, g_logPathWide);
  copyWidePath(logDirectory.absolutePath(), g_dumpDirectoryWide);
  copyWidePath(g_nativeStderrPath, g_nativeStderrPathWide);

  FILE *nativeStderr = _wfreopen(g_nativeStderrPathWide.data(), L"a", stderr);
  if (nativeStderr != nullptr) {
    std::setvbuf(stderr, nullptr, _IONBF, 0);
  }

  appendBytes("\r\n============================================================\r\n");
  SetUnhandledExceptionFilter(unhandledExceptionFilter);
  std::set_terminate(terminateHandler);
  std::signal(SIGABRT, signalHandler);
  std::signal(SIGFPE, signalHandler);
  std::signal(SIGILL, signalHandler);
  std::signal(SIGSEGV, signalHandler);
  std::signal(SIGTERM, signalHandler);
  g_previousMessageHandler = qInstallMessageHandler(qtMessageHandler);

  write(QString("FlyingWaves TTS Pro %1 runtime session")
            .arg(QCoreApplication::applicationVersion()));
  write(QString("OS: %1").arg(QSysInfo::prettyProductName()));
  write(QString("Qt: %1").arg(qVersion()));
  write(QString("CPU architecture: %1").arg(QSysInfo::currentCpuArchitecture()));
  write(QString("Logical threads detected: %1").arg(std::max(1, QThread::idealThreadCount())));
  write(QString("Process ID: %1, thread ID: %2")
            .arg(static_cast<qulonglong>(GetCurrentProcessId()))
            .arg(static_cast<qulonglong>(GetCurrentThreadId())));
  write(QString("Runtime log: %1").arg(QDir::toNativeSeparators(g_logPath)));
  write(QString("Native stderr: %1").arg(QDir::toNativeSeparators(g_nativeStderrPath)));
  write("Crash diagnostics: minidump, thread/module address, and stack addresses enabled.");
  setStage("Application startup");
}

void write(const QString &message) {
  const QString line = QString("[%1] %2\r\n")
      .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz"), message);
  appendBytes(line.toUtf8());
}

void setStage(const QString &stage) {
  const QByteArray utf8 = stage.toUtf8();
  const size_t copyLength = std::min<size_t>(
      static_cast<size_t>(utf8.size()), g_lastStage.size() - 1);
  std::memcpy(g_lastStage.data(), utf8.constData(), copyLength);
  g_lastStage[copyLength] = '\0';
  write(QString("Stage: %1").arg(stage));
}

QString filePath() {
  return g_logPath;
}

}  // namespace RuntimeLog
