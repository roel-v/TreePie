// Copyright (c) 2001/2009, Marco Borgna (mailto:borgna.marco@gmail.com)
#include "Watcher.h"

#include <windows.h>

#include <memory>
#include <vector>

namespace {
const DWORD kWatcherBufferSize = 64 * 1024;
const size_t kMaxEventsPerBatch = 256;
const DWORD kWatcherNotifyFilter =
    FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE;

struct WatcherThreadContext {
    HWND notifyWindow;
    UINT notifyMessage;
    std::wstring rootPath;
    unsigned long generation;
    HANDLE stopEvent;
};

HANDLE g_watcherThread = 0;
HANDLE g_watcherStopEvent = 0;

WatcherEventBatch* NewBatch(const WatcherThreadContext& context)
{
    WatcherEventBatch* batch = new WatcherEventBatch();
    batch->generation = context.generation;
    batch->rootPath = context.rootPath;
    batch->overflow = false;
    batch->malformed = false;
    batch->runtimeFailure = false;
    batch->errorCode = ERROR_SUCCESS;
    return batch;
}

void PostBatch(const WatcherThreadContext& context, WatcherEventBatch* batch)
{
    if (!batch) {
        return;
    }

    if (!PostMessageW(context.notifyWindow, context.notifyMessage, 0, reinterpret_cast<LPARAM>(batch))) {
        delete batch;
    }
}

void PostFailureBatch(const WatcherThreadContext& context, DWORD errorCode)
{
    WatcherEventBatch* batch = NewBatch(context);
    batch->runtimeFailure = true;
    batch->errorCode = errorCode;
    PostBatch(context, batch);
}

void PostOverflowBatch(const WatcherThreadContext& context)
{
    WatcherEventBatch* batch = NewBatch(context);
    batch->overflow = true;
    PostBatch(context, batch);
}

void ParseAndPostBatch(const WatcherThreadContext& context, const BYTE* buffer, DWORD byteCount)
{
    WatcherEventBatch* batch = NewBatch(context);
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
        batch->events.push_back(record);

        if (info->NextEntryOffset == 0) {
            break;
        }
        if (info->NextEntryOffset < entryLength || info->NextEntryOffset > byteCount - offset) {
            batch->malformed = true;
            break;
        }
        offset += info->NextEntryOffset;
    }

    PostBatch(context, batch);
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

bool StartDirectoryWatcher(HWND notifyWindow, UINT notifyMessage, const std::wstring& rootPath,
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
    context->notifyWindow = notifyWindow;
    context->notifyMessage = notifyMessage;
    context->rootPath = rootPath;
    context->generation = generation;
    context->stopEvent = threadStopEvent;

    DWORD threadId = 0;
    HANDLE thread = CreateThread(NULL, 0, WatcherThreadProc, context.get(), 0, &threadId);
    if (!thread) {
        CloseHandle(threadStopEvent);
        CloseHandle(stopEvent);
        return false;
    }

    g_watcherStopEvent = stopEvent;
    g_watcherThread = thread;
    context.release();
    return true;
}

void StopDirectoryWatcher()
{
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
