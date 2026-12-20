// Minimal melonDS Platform layer for a headless, single-instance, offline runner:
// stdio files, std threads, no network, camera, mic or add-ons.
#include "Platform.h"
#include "SPI_Firmware.h"

#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <thread>

namespace melonDS::Platform
{

int g_log_level = Warn; // set by capture.cpp (--verbose)

void SignalStop(StopReason reason, void*)
{
    std::fprintf(stderr, "[melonDS] stop requested (reason %d)\n", static_cast<int>(reason));
}

static const char* ModeString(FileMode mode)
{
    bool read = mode & Read, write = mode & Write;
    bool append = mode & Append, preserve = mode & Preserve;
    if (append) return read ? "a+b" : "ab";
    if (read && write) return preserve ? "r+b" : "w+b";
    if (write) return "wb";
    return "rb";
}

std::string GetLocalFilePath(const std::string& filename) { return filename; }

FileHandle* OpenFile(const std::string& path, FileMode mode)
{
    if ((mode & NoCreate) && !std::filesystem::exists(path))
        return nullptr;
    return reinterpret_cast<FileHandle*>(std::fopen(path.c_str(), ModeString(mode)));
}

FileHandle* OpenLocalFile(const std::string& path, FileMode mode) { return OpenFile(path, mode); }
bool FileExists(const std::string& name) { return std::filesystem::is_regular_file(name); }
bool LocalFileExists(const std::string& name) { return FileExists(name); }
bool CheckFileWritable(const std::string&) { return false; }
bool CheckLocalFileWritable(const std::string&) { return false; }

static FILE* F(FileHandle* file) { return reinterpret_cast<FILE*>(file); }

bool CloseFile(FileHandle* file) { return std::fclose(F(file)) == 0; }
bool IsEndOfFile(FileHandle* file) { return std::feof(F(file)) != 0; }
bool FileReadLine(char* str, int count, FileHandle* file) { return std::fgets(str, count, F(file)) != nullptr; }
u64 FilePosition(FileHandle* file) { return static_cast<u64>(std::ftell(F(file))); }

bool FileSeek(FileHandle* file, s64 offset, FileSeekOrigin origin)
{
    int whence = origin == FileSeekOrigin::Start ? SEEK_SET : origin == FileSeekOrigin::Current ? SEEK_CUR : SEEK_END;
    return std::fseek(F(file), static_cast<long>(offset), whence) == 0;
}

void FileRewind(FileHandle* file) { std::rewind(F(file)); }
u64 FileRead(void* data, u64 size, u64 count, FileHandle* file) { return std::fread(data, size, count, F(file)); }
bool FileFlush(FileHandle* file) { return std::fflush(F(file)) == 0; }
u64 FileWrite(const void* data, u64 size, u64 count, FileHandle* file) { return std::fwrite(data, size, count, F(file)); }

u64 FileWriteFormatted(FileHandle* file, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = std::vfprintf(F(file), fmt, args);
    va_end(args);
    return n < 0 ? 0 : static_cast<u64>(n);
}

u64 FileLength(FileHandle* file)
{
    long pos = std::ftell(F(file));
    std::fseek(F(file), 0, SEEK_END);
    long len = std::ftell(F(file));
    std::fseek(F(file), pos, SEEK_SET);
    return static_cast<u64>(len);
}

void Log(LogLevel level, const char* fmt, ...)
{
    if (level < g_log_level)
        return;
    va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    va_end(args);
}

struct Thread { std::thread t; };
Thread* Thread_Create(std::function<void()> func) { return new Thread{std::thread(std::move(func))}; }
void Thread_Free(Thread* thread) { if (thread->t.joinable()) thread->t.detach(); delete thread; }
void Thread_Wait(Thread* thread) { if (thread->t.joinable()) thread->t.join(); }

struct Semaphore
{
    std::mutex m;
    std::condition_variable cv;
    int count = 0;
};
Semaphore* Semaphore_Create() { return new Semaphore; }
void Semaphore_Free(Semaphore* sema) { delete sema; }
void Semaphore_Reset(Semaphore* sema) { std::lock_guard l(sema->m); sema->count = 0; }

void Semaphore_Wait(Semaphore* sema)
{
    std::unique_lock l(sema->m);
    sema->cv.wait(l, [&] { return sema->count > 0; });
    sema->count--;
}

bool Semaphore_TryWait(Semaphore* sema, int timeout_ms)
{
    std::unique_lock l(sema->m);
    if (!sema->cv.wait_for(l, std::chrono::milliseconds(timeout_ms), [&] { return sema->count > 0; }))
        return false;
    sema->count--;
    return true;
}

void Semaphore_Post(Semaphore* sema, int count)
{
    { std::lock_guard l(sema->m); sema->count += count; }
    sema->cv.notify_all();
}

struct Mutex { std::mutex m; };
Mutex* Mutex_Create() { return new Mutex; }
void Mutex_Free(Mutex* mutex) { delete mutex; }
void Mutex_Lock(Mutex* mutex) { mutex->m.lock(); }
void Mutex_Unlock(Mutex* mutex) { mutex->m.unlock(); }
bool Mutex_TryLock(Mutex* mutex) { return mutex->m.try_lock(); }

void Sleep(u64 usecs) { std::this_thread::sleep_for(std::chrono::microseconds(usecs)); }

static u64 Now(auto unit)
{
    using namespace std::chrono;
    return static_cast<u64>(duration_cast<decltype(unit)>(steady_clock::now().time_since_epoch()).count());
}
u64 GetMSCount() { return Now(std::chrono::milliseconds{}); }
u64 GetUSCount() { return Now(std::chrono::microseconds{}); }

// Save writes are collected by capture.cpp (it reads the cart's SRAM at exit).
void WriteNDSSave(const u8*, u32, u32, u32, void*) {}
void WriteGBASave(const u8*, u32, u32, u32, void*) {}
void WriteFirmware(const Firmware&, u32, u32, void*) {}
void WriteDateTime(int, int, int, int, int, int, void*) {}

void MP_Begin(void*) {}
void MP_End(void*) {}
int MP_SendPacket(u8*, int, u64, void*) { return 0; }
int MP_RecvPacket(u8*, u64*, void*) { return 0; }
int MP_SendCmd(u8*, int, u64, void*) { return 0; }
int MP_SendReply(u8*, int, u64, u16, void*) { return 0; }
int MP_SendAck(u8*, int, u64, void*) { return 0; }
int MP_RecvHostPacket(u8*, u64*, void*) { return 0; }
u16 MP_RecvReplies(u8*, u64, u16, void*) { return 0; }
int Net_SendPacket(u8*, int, void*) { return 0; }
int Net_RecvPacket(u8*, void*) { return 0; }

void Camera_Start(int, void*) {}
void Camera_Stop(int, void*) {}
void Camera_CaptureFrame(int, u32*, int, int, bool, void*) {}
void Mic_Start(void*) {}
void Mic_Stop(void*) {}
int Mic_ReadInput(s16*, int, void*) { return 0; }

AACDecoder* AAC_Init() { return nullptr; }
void AAC_DeInit(AACDecoder*) {}
bool AAC_Configure(AACDecoder*, int, int) { return false; }
bool AAC_DecodeFrame(AACDecoder*, const void*, int, void*, int) { return false; }

bool Addon_KeyDown(KeyType, void*) { return false; }
void Addon_RumbleStart(u32, void*) {}
void Addon_RumbleStop(void*) {}
float Addon_MotionQuery(MotionQueryType, void*) { return 0.0f; }

DynamicLibrary* DynamicLibrary_Load(const char*) { return nullptr; }
void DynamicLibrary_Unload(DynamicLibrary*) {}
void* DynamicLibrary_LoadFunction(DynamicLibrary*, const char*) { return nullptr; }

} // namespace melonDS::Platform
