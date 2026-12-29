#ifndef RLB_PLATFORM_H
#define RLB_PLATFORM_H
#include <stdbool.h>

#if defined(_WIN32)
// Declared here because <windows.h> collides with raylib's Rectangle, CloseWindow and ShowCursor.
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
static unsigned long rlb_initial_thread;
__attribute__((constructor)) static void rlb_record_thread(void) { rlb_initial_thread = GetCurrentThreadId(); }
static inline bool rlb_main_thread(void) { return GetCurrentThreadId() == rlb_initial_thread; }
#else
#include <sys/syscall.h>
#include <unistd.h>
static inline bool rlb_main_thread(void) { return syscall(SYS_gettid) == getpid(); }
#endif
#endif
