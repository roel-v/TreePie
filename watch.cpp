// Copyright (c) 2001/2009, Marco Borgna (mailto:borgna.marco@gmail.com)
#include "Watcher.h"
#include "CacheIdentity.h"

#include <windows.h>

#include <algorithm>
#include <iterator>
#include <memory>
#include <mutex>
#include <vector>

namespace {
const DWORD kWatcherBufferSize = 64 * 1024;
const size_t kMaxEventsPerBatch = 256;
const DWORD kWatcherNotifyFilter =
    FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE;

struct WatcherInbox {
    std::mutex mutex;
    std::unique_ptr<WatcherEventBatch> pending;
};

struct WatcherThreadContext {
    std::shared_ptr<WatcherInbox> inbox;
    std::wstring rootPath;
    unsigned long generation;
    HANDLE stopEvent;
    std::promise<void> ready;
    std::wstring ignored;
    bool ignoreFilesOnly = false;
};

HANDLE g_watcherThread = 0;
HANDLE g_watcherStopEvent = 0;
HWND g_timerWindow = nullptr;
UINT_PTR g_timerId = 0;
std::shared_ptr<WatcherInbox> g_inbox;
std::shared_future<void> g_ready;

std::unique_ptr<WatcherEventBatch> NewBatch(const WatcherThreadContext& context)
{
    auto batch = std::make_unique<WatcherEventBatch>();
    batch->generation = context.generation;
    batch->rootPath = context.rootPath;
    batch->overflow = false;
    batch->malformed = false;
    batch->runtimeFailure = false;
    batch->errorCode = ERROR_SUCCESS;
    return batch;
}

void QueueBatch(const WatcherThreadContext& context, std::unique_ptr<WatcherEventBatch> batch)
{
    std::lock_guard<std::mutex> lock(context.inbox->mutex);
    auto& pending = context.inbox->pending;
    if (!pending) {
        pending = std::move(batch);
        return;
    }

    if (batch->runtimeFailure) {
        pending->runtimeFailure = true;
        pending->errorCode = batch->errorCode;
    }
    pending->malformed |= batch->malformed;
    const size_t available = kMaxEventsPerBatch - pending->events.size();
    const size_t count = (std::min)(available, batch->events.size());
    pending->overflow |= batch->overflow || count < batch->events.size();
    pending->events.insert(pending->events.end(), std::make_move_iterator(batch->events.begin()),
                           std::make_move_iterator(batch->events.begin() + count));
}

void PostFailureBatch(const WatcherThreadContext& context, DWORD errorCode)
{
    auto batch = NewBatch(context);
    batch->runtimeFailure = true;
    batch->errorCode = errorCode;
    QueueBatch(context, std::move(batch));
}

void PostOverflowBatch(const WatcherThreadContext& context)
{
    auto batch = NewBatch(context);
    batch->overflow = true;
    QueueBatch(context, std::move(batch));
}

void ParseAndPostBatch(const WatcherThreadContext& context, const BYTE* buffer, DWORD byteCount)
{
    auto batch = NewBatch(context);
    size_t offset = 0;

    while (offset < byteCount) {
        if (byteCount - offset < FIELD_OFFSET(FILE_NOTIFY_INFORMATION, FileName)) {
            batch->malformed = true;
            break;
        }

        const FILE_NOTIFY_INFORMATION* info = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(buffer + offset);
        const size_t nameLength = info->FileNameLength;
        const size_t entryHeaderLength = FIELD_OFFSET(FILE_NOTIFY_INFORMATION, FileName);
        const size_t entryLength = entryHeaderLength + nameLength;
        if (nameLength % sizeof(wchar_t) != 0 || entryLength > byteCount - offset) {
            batch->malformed = true;
            break;
        }

        if (batch->events.size() >= kMaxEventsPerBatch) {
            batch->overflow = true;
            break;
        }

        WatcherEventRecord record = {};
        record.action = info->Action;
        record.relativePath.assign(info->FileName, nameLength / sizeof(wchar_t));
        const auto& ignored = context.ignored;
        const auto& name = record.relativePath;
        bool internal = !ignored.empty() && name.size() >= ignored.size() &&
            _wcsnicmp(name.data(), ignored.data(), ignored.size()) == 0 &&
            (name.size() == ignored.size() || name[ignored.size()] == L'\\');
        if (context.ignoreFilesOnly) {
            internal = ignored.empty() ? IsTreePieDataFile(name.c_str()) :
                internal && name.size() > ignored.size() && IsTreePieDataFile(name.c_str() + ignored.size() + 1);
        }
        if (!internal) batch->events.push_back(std::move(record));

        if (info->NextEntryOffset == 0) {
            break;
        }
        if (info->NextEntryOffset < entryLength || info->NextEntryOffset > byteCount - offset) {
            batch->malformed = true;
            break;
        }
        offset += info->NextEntryOffset;
    }

    if (!batch->events.empty() || batch->overflow || batch->malformed) QueueBatch(context, std::move(batch));
}

DWORD WINAPI WatcherThreadProc(LPVOID lpParam)
{
    std::unique_ptr<WatcherThreadContext> context(static_cast<WatcherThreadContext*>(lpParam));

    HANDLE directoryHandle = CreateFileW(context->rootPath.c_str(),
                                         FILE_LIST_DIRECTORY,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                         NULL,
                                         OPEN_EXISTING,
                                         FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
                                         NULL);
    if (directoryHandle == INVALID_HANDLE_VALUE) {
        PostFailureBatch(*context, GetLastError());
        CloseHandle(context->stopEvent);
        return 0;
    }

    HANDLE completionEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!completionEvent) {
        PostFailureBatch(*context, GetLastError());
        CloseHandle(directoryHandle);
        CloseHandle(context->stopEvent);
        return 0;
    }

    std::vector<BYTE> buffer(kWatcherBufferSize);

    bool armed = false;
    while (WaitForSingleObject(context->stopEvent, 0) == WAIT_TIMEOUT) {
        OVERLAPPED overlapped = {};
        overlapped.hEvent = completionEvent;
        ResetEvent(completionEvent);

        BOOL readStarted = ReadDirectoryChangesW(directoryHandle,
                                                 buffer.data(),
                                                 static_cast<DWORD>(buffer.size()),
                                                 TRUE,
                                                 kWatcherNotifyFilter,
                                                 NULL,
                                                 &overlapped,
                                                 NULL);
        if (!readStarted) {
            PostFailureBatch(*context, GetLastError());
            break;
        }

        if (!armed) {
            context->ready.set_value();
            armed = true;
        }
        HANDLE waitHandles[] = {context->stopEvent, completionEvent};
        const DWORD waitStatus = WaitForMultipleObjects(2, waitHandles, FALSE, INFINITE);
        if (waitStatus == WAIT_OBJECT_0) {
            DWORD ignoredBytes = 0;
            CancelIoEx(directoryHandle, &overlapped);
            GetOverlappedResult(directoryHandle, &overlapped, &ignoredBytes, TRUE);
            break;
        }
        if (waitStatus != WAIT_OBJECT_0 + 1) {
            DWORD ignoredBytes = 0;
            CancelIoEx(directoryHandle, &overlapped);
            GetOverlappedResult(directoryHandle, &overlapped, &ignoredBytes, TRUE);
            PostFailureBatch(*context, GetLastError());
            break;
        }

        DWORD bytesReturned = 0;
        if (!GetOverlappedResult(directoryHandle, &overlapped, &bytesReturned, FALSE)) {
            const DWORD errorCode = GetLastError();
            if (errorCode == ERROR_OPERATION_ABORTED) {
                break;
            }
            if (errorCode == ERROR_NOTIFY_ENUM_DIR) {
                PostOverflowBatch(*context);
                continue;
            }
            PostFailureBatch(*context, errorCode);
            break;
        }

        if (bytesReturned == 0) {
            PostOverflowBatch(*context);
            continue;
        }

        ParseAndPostBatch(*context, buffer.data(), bytesReturned);
    }

    CloseHandle(completionEvent);
    CloseHandle(directoryHandle);
    CloseHandle(context->stopEvent);
    return 0;
}
} // namespace

std::shared_future<void> WatcherReady()
{
    return g_ready;
}

std::unique_ptr<WatcherEventBatch> TakeWatcherBatch()
{
    if (!g_inbox) {
        return nullptr;
    }
    std::lock_guard<std::mutex> lock(g_inbox->mutex);
    return std::move(g_inbox->pending);
}

bool StartDirectoryWatcher(HWND notifyWindow, UINT_PTR timerId, const std::wstring& rootPath,
                           unsigned long generation)
{
    StopDirectoryWatcher();

    HANDLE stopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!stopEvent) {
        return false;
    }

    HANDLE threadStopEvent = 0;
    if (!DuplicateHandle(GetCurrentProcess(), stopEvent, GetCurrentProcess(), &threadStopEvent, 0, FALSE,
                         DUPLICATE_SAME_ACCESS)) {
        CloseHandle(stopEvent);
        return false;
    }

    std::unique_ptr<WatcherThreadContext> context(new WatcherThreadContext());
    auto inbox = std::make_shared<WatcherInbox>();
    context->inbox = inbox;
    context->rootPath = rootPath;
    context->generation = generation;
    const auto identity = ResolveCacheIdentity(rootPath);
    context->ignored = identity.excludedRelative;
    context->ignoreFilesOnly = identity.excludeFilesOnly;
    auto ready = context->ready.get_future().share();
    context->stopEvent = threadStopEvent;

    DWORD threadId = 0;
    if (!SetTimer(notifyWindow, timerId, 125, nullptr)) {
        CloseHandle(threadStopEvent);
        CloseHandle(stopEvent);
        return false;
    }
    HANDLE thread = CreateThread(NULL, 0, WatcherThreadProc, context.get(), 0, &threadId);
    if (!thread) {
        KillTimer(notifyWindow, timerId);
        CloseHandle(threadStopEvent);
        CloseHandle(stopEvent);
        return false;
    }

    g_ready = std::move(ready);
    g_inbox = std::move(inbox);
    g_timerWindow = notifyWindow;
    g_timerId = timerId;
    g_watcherStopEvent = stopEvent;
    g_watcherThread = thread;
    context.release();
    return true;
}

void StopDirectoryWatcher()
{
    if (g_timerWindow) {
        KillTimer(g_timerWindow, g_timerId);
        g_timerWindow = nullptr;
    }
    g_inbox.reset();
    g_ready = {};
    HANDLE thread = g_watcherThread;
    HANDLE stopEvent = g_watcherStopEvent;
    g_watcherThread = 0;
    g_watcherStopEvent = 0;

    if (stopEvent) {
        SetEvent(stopEvent);
    }
    if (thread) {
        const DWORD waitStatus = WaitForSingleObject(thread, 2000);
#ifdef _DEBUG
        if (waitStatus == WAIT_TIMEOUT) {
            OutputDebugStringW(L"TreePie watcher stop timed out; stale batches will be ignored by generation\n");
        }
#endif
        CloseHandle(thread);
    }
    if (stopEvent) {
        CloseHandle(stopEvent);
    }
}

bool IsDirectoryWatcherRunning()
{
    return g_watcherThread != 0;
}
