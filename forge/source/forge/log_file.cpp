#include "forge/log.h"
#include "forge/hook.h"
#include "forge/mem.h"
#include "forge/nn/fs.h"
#include "forge/nn/ro.h"
#include "forge/version.h"
#include "forge/wrapper.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <switch/kernel/svc.h>

extern "C" char __start__[];
extern "C" char __code_end__[];

static nn::fs::FileHandle s_file;
static s64 s_offset;
static bool s_enabled;
static u8 s_mutex[FORGE_NNOS_MUTEX_SIZE] __attribute__((aligned(4)));

static uintptr_t s_pluginBase = 0;
static size_t s_pluginSize = 0;

alignas(4096) static u8 s_excStack[0x4000];
alignas(16) static u32 s_excInfo[256];
static volatile int s_inCrashHandler = 0;

extern "C" void forge_crash_registerPluginBase(uintptr_t base, size_t size)
{
    s_pluginBase = base;
    s_pluginSize = size;
    forge_log_trace("[forge] Registered plugin range: base=0x%08X size=0x%08X",
        (unsigned)base, (unsigned)size);
}

static void crash_write_raw(const char* fmt, ...)
{
    if (!s_enabled) {
        return;
    }
    char buf[520];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n <= 0) {
        return;
    }
    size_t len = (size_t)n;
    if (len >= sizeof(buf)) {
        len = sizeof(buf) - 1;
    }
    svcOutputDebugString(buf, len);
    const nn::fs::WriteOption flush { 1 };
    if (nn::fs::WriteFile(s_file, s_offset, buf, len, flush).IsSuccess()) {
        s_offset += len;
        if (nn::fs::WriteFile(s_file, s_offset, "\n", 1, flush).IsSuccess()) {
            s_offset++;
        }
    }
}

static const char* classify_addr(u32 addr, u32* out_off)
{
    const u32 main_base = (u32)g_mainTextAddr;
    const u32 sub_base = (u32)(uintptr_t)__start__;
    const u32 sub_end = (u32)(uintptr_t)__code_end__;
    if (main_base && addr >= main_base && addr < main_base + 0x1800000u) {
        *out_off = addr - main_base;
        return "main";
    }
    if (sub_base && addr >= sub_base && addr < sub_end + 0x100000u) {
        *out_off = addr - sub_base;
        return "subsdk";
    }
    if (s_pluginBase && addr >= (u32)s_pluginBase && addr < (u32)(s_pluginBase + s_pluginSize)) {
        *out_off = addr - (u32)s_pluginBase;
        return "nro";
    }
    *out_off = 0;
    return nullptr;
}

static void log_addr_if_code(const char* tag, u32 addr)
{
    u32 off = 0;
    const char* mod = classify_addr(addr, &off);
    if (mod) {
        crash_write_raw("[CRASH]   %s = 0x%08X (%s+0x%08X)", tag, addr, mod, off);
    }
}

static void forge_user_exception_handler(void* raw_info)
{
    if (s_inCrashHandler) {
        svcBreak(0, 0xDEAD0001u, 0);
        return;
    }
    s_inCrashHandler = 1;

    const u32* w = reinterpret_cast<const u32*>(raw_info ? raw_info : s_excInfo);
    crash_write_raw("[CRASH] === USER EXCEPTION CAUGHT ===");
    crash_write_raw("[CRASH] Bases: main=0x%08X subsdk=0x%08X nro=0x%08X(+0x%X)",
        (unsigned)g_mainTextAddr, (unsigned)(uintptr_t)__start__,
        (unsigned)s_pluginBase, (unsigned)s_pluginSize);

    for (unsigned row = 0; row < 40; row += 8) {
        crash_write_raw("[CRASH] w[%02u..%02u]: %08X %08X %08X %08X %08X %08X %08X %08X",
            row, row + 7,
            w[row + 0], w[row + 1], w[row + 2], w[row + 3],
            w[row + 4], w[row + 5], w[row + 6], w[row + 7]);
    }
    for (unsigned row = 56; row < 72; row += 8) {
        crash_write_raw("[CRASH] w[%02u..%02u]: %08X %08X %08X %08X %08X %08X %08X %08X",
            row, row + 7,
            w[row + 0], w[row + 1], w[row + 2], w[row + 3],
            w[row + 4], w[row + 5], w[row + 6], w[row + 7]);
    }
    for (unsigned row = 192; row < 216; row += 8) {
        crash_write_raw("[CRASH] w[%03u..%03u]: %08X %08X %08X %08X %08X %08X %08X %08X",
            row, row + 7,
            w[row + 0], w[row + 1], w[row + 2], w[row + 3],
            w[row + 4], w[row + 5], w[row + 6], w[row + 7]);
    }

    for (unsigned i = 0; i < 40; ++i) {
        char tag[16];
        snprintf(tag, sizeof(tag), "w[%02u]", i);
        log_addr_if_code(tag, w[i]);
    }
    for (unsigned i = 56; i < 72; ++i) {
        char tag[16];
        snprintf(tag, sizeof(tag), "w[%02u]", i);
        log_addr_if_code(tag, w[i]);
    }

    // Try AArch32 SP candidates (w[14] or w[17]) and AArch64-layout SP (w[66])
    const u32 sp_cands[4] = { w[14], w[17], w[64], w[66] };
    for (unsigned ci = 0; ci < 4; ++ci) {
        const u32 sp = sp_cands[ci];
        if (sp >= 0x04000000u && sp < 0xE0000000u && (sp & 3u) == 0u) {
            u32 dummy = 0;
            if (classify_addr(sp, &dummy) != nullptr) {
                continue;
            }
            crash_write_raw("[CRASH] Stack scan from cand[%u] SP=0x%08X:", ci, sp);
            const u32* sp_ptr = reinterpret_cast<const u32*>(static_cast<uintptr_t>(sp));
            for (unsigned k = 0; k < 48; ++k) {
                const u32 val = sp_ptr[k];
                u32 off = 0;
                const char* mod = classify_addr(val, &off);
                if (mod) {
                    crash_write_raw("[CRASH]   [SP+0x%02X] = 0x%08X (%s+0x%08X)", k * 4, val, mod, off);
                }
            }
            break;
        }
    }

    crash_write_raw("[CRASH] === END EXCEPTION ===");
    svcBreak(0, w[0], w[16]);
}

static void (*s_origAbort)(void) = nullptr;
static void forge_abort_hook(void)
{
    const u32 lr = (u32)(uintptr_t)__builtin_return_address(0);
    crash_write_raw("[CRASH] abort() called! LR=0x%08X main=0x%08X subsdk=0x%08X nro=0x%08X",
        lr, (unsigned)g_mainTextAddr, (unsigned)(uintptr_t)__start__, (unsigned)s_pluginBase);
    log_addr_if_code("abort.LR", lr);
    if (s_origAbort) {
        s_origAbort();
    }
    svcBreak(0, lr, 0);
}

static void (*s_origTerminate)(void) = nullptr;
static void forge_terminate_hook(void)
{
    const u32 lr = (u32)(uintptr_t)__builtin_return_address(0);
    crash_write_raw("[CRASH] std::terminate() called! LR=0x%08X", lr);
    log_addr_if_code("terminate.LR", lr);
    if (s_origTerminate) {
        s_origTerminate();
    }
    svcBreak(0, lr, 0);
}

static void (*s_origAbortImpl4)(const char*, const char*, const char*, int) = nullptr;
static void forge_abort_impl4_hook(const char* expr, const char* func, const char* file, int line)
{
    const u32 lr = (u32)(uintptr_t)__builtin_return_address(0);
    crash_write_raw("[CRASH] nn::diag::AbortImpl4 LR=0x%08X file=%s line=%d func=%s expr=%s",
        lr, file ? file : "?", line, func ? func : "?", expr ? expr : "?");
    log_addr_if_code("AbortImpl4.LR", lr);
    if (s_origAbortImpl4) {
        s_origAbortImpl4(expr, func, file, line);
    }
    svcBreak(0, lr, (u32)line);
}

static void (*s_origAbortImpl5)(const char*, const char*, const char*, int, u32) = nullptr;
static void forge_abort_impl5_hook(const char* expr, const char* func, const char* file, int line, u32 res)
{
    const u32 lr = (u32)(uintptr_t)__builtin_return_address(0);
    crash_write_raw("[CRASH] nn::diag::AbortImpl5 LR=0x%08X res=0x%08X file=%s line=%d func=%s expr=%s",
        lr, res, file ? file : "?", line, func ? func : "?", expr ? expr : "?");
    log_addr_if_code("AbortImpl5.LR", lr);
    if (s_origAbortImpl5) {
        s_origAbortImpl5(expr, func, file, line, res);
    }
    svcBreak(0, lr, res);
}

extern "C" void forge_crash_install(void)
{
    forge_log_trace("[forge] Bases: main=0x%08X subsdk=0x%08X..0x%08X",
        (unsigned)g_mainTextAddr, (unsigned)(uintptr_t)__start__, (unsigned)(uintptr_t)__code_end__);

    using SetExcFn = void (*)(void (*)(void*), void*, size_t, void*);
    static const char* const kExcSyms[] = {
        "_ZN2nn2os23SetUserExceptionHandlerEPFvPNS0_17UserExceptionInfoEEPvjS2_",
        "_ZN2nn2os23SetUserExceptionHandlerEPFvPNS0_17UserExceptionInfoEEPvmS2_",
        "nnosSetUserExceptionHandler",
    };
    bool exc_ok = false;
    for (const char* sym : kExcSyms) {
        uintptr_t fn = 0;
        if (nn::ro::LookupSymbol(&fn, sym).IsSuccess() && fn != 0) {
            reinterpret_cast<SetExcFn>(fn)(forge_user_exception_handler, s_excStack, sizeof(s_excStack), s_excInfo);
            forge_log_trace("[forge] Installed UserExceptionHandler via %s @ 0x%08X", sym, (unsigned)fn);
            exc_ok = true;
            break;
        }
    }
    if (!exc_ok) {
        forge_log_trace("[forge] SetUserExceptionHandler symbol not found");
    }

    uintptr_t sym_addr = 0;
    if (nn::ro::LookupSymbol(&sym_addr, "abort").IsSuccess() && sym_addr != 0) {
        forge_hook_create(reinterpret_cast<void*>(sym_addr), reinterpret_cast<void*>(forge_abort_hook),
            reinterpret_cast<void**>(&s_origAbort));
        forge_log_trace("[forge] Hooked abort @ 0x%08X", (unsigned)sym_addr);
    }
    sym_addr = 0;
    if (nn::ro::LookupSymbol(&sym_addr, "_ZSt9terminatev").IsSuccess() && sym_addr != 0) {
        forge_hook_create(reinterpret_cast<void*>(sym_addr), reinterpret_cast<void*>(forge_terminate_hook),
            reinterpret_cast<void**>(&s_origTerminate));
        forge_log_trace("[forge] Hooked std::terminate @ 0x%08X", (unsigned)sym_addr);
    }
    sym_addr = 0;
    if (nn::ro::LookupSymbol(&sym_addr, "_ZN2nn4diag6detail9AbortImplEPKcS3_S3_i").IsSuccess() && sym_addr != 0) {
        forge_hook_create(reinterpret_cast<void*>(sym_addr), reinterpret_cast<void*>(forge_abort_impl4_hook),
            reinterpret_cast<void**>(&s_origAbortImpl4));
        forge_log_trace("[forge] Hooked nn::diag::AbortImpl4 @ 0x%08X", (unsigned)sym_addr);
    }
    sym_addr = 0;
    if (nn::ro::LookupSymbol(&sym_addr, "_ZN2nn4diag6detail9AbortImplEPKcS3_S3_iNS_6ResultE").IsSuccess() && sym_addr != 0) {
        forge_hook_create(reinterpret_cast<void*>(sym_addr), reinterpret_cast<void*>(forge_abort_impl5_hook),
            reinterpret_cast<void**>(&s_origAbortImpl5));
        forge_log_trace("[forge] Hooked nn::diag::AbortImpl5 @ 0x%08X", (unsigned)sym_addr);
    }
}

extern "C" void forge_log_openFile(void)
{
    // Use SDK file handles: ARM32 FileHandle is four bytes, not eight.
    auto r = nn::fs::MountSdCard("forge_log");
    if (r.IsFailure()) {
        svcOutputDebugString("Forge: SD log mount failed", 26);
        return;
    }

    constexpr auto path = "forge_log:/forge-loader.log";
    r = nn::fs::OpenFile(&s_file, path, nn::fs::OpenMode_Write | nn::fs::OpenMode_Append);
    if (r.IsFailure()) {
        r = nn::fs::CreateFile(path, 0);
        if (r.IsFailure()) {
            return;
        }
        r = nn::fs::OpenFile(&s_file, path, nn::fs::OpenMode_Write | nn::fs::OpenMode_Append);
        if (r.IsFailure()) {
            return;
        }
    }
    r = nn::fs::SetFileSize(s_file, 0);
    if (r.IsFailure()) {
        nn::fs::CloseFile(s_file);
        return;
    }

    forge_nnosInitializeMutex(s_mutex, false);
    s_enabled = true;
    forge_log_trace("Forge hardware source build %s", FORGE_VERSION);
}

extern "C" void forge_log_writeFile(const char* text, size_t size)
{
    if (!s_enabled) {
        return;
    }

    forge_nnosLockMutex(s_mutex);
    const nn::fs::WriteOption flush { 1 };
    auto r = nn::fs::WriteFile(s_file, s_offset, text, size, flush);
    if (r.IsSuccess()) {
        s_offset += size;
        r = nn::fs::WriteFile(s_file, s_offset, "\n", 1, flush);
        if (r.IsSuccess()) {
            s_offset++;
        }
    }
    forge_nnosUnlockMutex(s_mutex);
}
