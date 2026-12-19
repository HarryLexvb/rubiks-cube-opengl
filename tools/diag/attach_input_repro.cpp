// Regression reproducer: two windows of the SAME application, input queues attached (what a UI automation /
// remote-control tool does with AttachThreadInput so it can drive a window). Then GetActiveWindow() in process A
// returns the window of process B, and glfwPollEvents() of A reads B's "GLFW" window property (a pointer of B's address
// space) as its own.
//
// Build:  g++ -O1 -o attach_input_repro.exe attach_input_repro.cpp          (or cl /EHsc attach_input_repro.cpp
// user32.lib) Run:    attach_input_repro.exe <RubikCube.exe> [--attach|--no-attach] [--pids-only] Prints for each
// process the exit code (0xC0000005 = access violation) and, with the attach, the window that process A sees as ACTIVE.
// Exit status 0 = both processes survived with the scenario verified (with --attach: queues attached AND the other
// process' window seen as active), 1 = one crashed, 2 = scenario not established, 77 = setup problem (no window:
// skipped by CTest).
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>

struct Proc {
    PROCESS_INFORMATION pi{};
    HWND hwnd = nullptr;
    DWORD tid = 0;
    std::string dir;
};

static BOOL CALLBACK findWindow(HWND h, LPARAM lp) {
    Proc* p = reinterpret_cast<Proc*>(lp);
    DWORD pid = 0;
    const DWORD tid = GetWindowThreadProcessId(h, &pid);
    char cls[64] = {};
    GetClassNameA(h, cls, sizeof cls);
    if (pid == p->pi.dwProcessId && std::string(cls) == "GLFW30" && IsWindowVisible(h)) {
        p->hwnd = h;
        p->tid = tid;
        return FALSE;
    }
    return TRUE;
}

static bool g_debugA = false;
static ULONG_PTR g_imageBase = 0;
static bool g_reported = false;

// With --debug the process A is our debuggee: wait up to 'ms' for debug events and report the first access violation
static void pump(DWORD ms) {
    if (!g_debugA) {
        Sleep(ms);
        return;
    }
    const DWORD end = GetTickCount() + ms;
    for (;;) {
        const DWORD now = GetTickCount();
        const DWORD left = end > now ? end - now : 0;
        DEBUG_EVENT ev{};
        if (!WaitForDebugEvent(&ev, left)) return;
        DWORD status = DBG_CONTINUE;
        if (ev.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) {
            g_imageBase = reinterpret_cast<ULONG_PTR>(ev.u.CreateProcessInfo.lpBaseOfImage);
            CloseHandle(ev.u.CreateProcessInfo.hFile);
        } else if (ev.dwDebugEventCode == LOAD_DLL_DEBUG_EVENT) {
            CloseHandle(ev.u.LoadDll.hFile);
        } else if (ev.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
            const EXCEPTION_RECORD& er = ev.u.Exception.ExceptionRecord;
            status = DBG_EXCEPTION_NOT_HANDLED;
            if (er.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && !g_reported) {
                g_reported = true;
                CONTEXT ctx{};
                ctx.ContextFlags = CONTEXT_INTEGER | CONTEXT_CONTROL;
                HANDLE th = OpenThread(THREAD_GET_CONTEXT, FALSE, ev.dwThreadId);
                GetThreadContext(th, &ctx);
                CloseHandle(th);
                std::printf("ACCESS VIOLATION in A: %s of address %p; RIP = image base + 0x%llX; RBX = %p\n",
                            er.ExceptionInformation[0] == 0 ? "read" : "write", (void*)er.ExceptionInformation[1],
                            (unsigned long long)((ULONG_PTR)er.ExceptionAddress - g_imageBase), (void*)ctx.Rbx);
            }
        } else if (ev.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) {
            ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, DBG_CONTINUE);
            return;
        }
        ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, status);
    }
}
static bool launch(Proc& p, const std::string& exe, const std::string& name) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    p.dir = std::string(tmp) + "attach_repro_" + name + "_" + std::to_string(GetCurrentProcessId());
    CreateDirectoryA(p.dir.c_str(), nullptr);
    const std::string src = exe.substr(0, exe.find_last_of("\\/"));
    const std::string cmdCopy = "cmd /c xcopy /E /I /Q /Y \"" + src + "\\image\" \"" + p.dir + "\\image\" >nul";
    system(cmdCopy.c_str());
    CopyFileA(exe.c_str(), (p.dir + "\\RubikCube.exe").c_str(), FALSE);
    STARTUPINFOA si{};
    si.cb = sizeof si;
    std::string cmd = "\"" + p.dir + "\\RubikCube.exe\" --play --window 700x500";
    if (!CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, FALSE,
                        (g_debugA && name == "A") ? DEBUG_ONLY_THIS_PROCESS : 0, nullptr, p.dir.c_str(), &si, &p.pi))
        return false;
    for (int i = 0; i < 100 && !p.hwnd; ++i) {
        pump(100);
        EnumWindows(findWindow, reinterpret_cast<LPARAM>(&p));
    }
    return p.hwnd != nullptr;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: attach_input_repro <RubikCube.exe> [--attach|--no-attach] [--debug]\n");
        return 77;
    }
    for (int i = 2; i < argc; ++i)
        if (std::string(argv[i]) == "--debug") g_debugA = true;
    const bool attach = !(argc > 2 && std::string(argv[2]) == "--no-attach");
    Proc a, b;
    if (!launch(a, argv[1], "A") || !launch(b, argv[1], "B")) {
        std::printf("setup: a window did not appear\n");
        return 77;
    }
    pump(2000);
    std::printf("A: pid %lu tid %lu hwnd %p | B: pid %lu tid %lu hwnd %p\n", a.pi.dwProcessId, a.tid, (void*)a.hwnd,
                b.pi.dwProcessId, b.tid, (void*)b.hwnd);
    // B is the foreground window
    DWORD me = GetCurrentThreadId();
    AttachThreadInput(me, b.tid, TRUE);
    SetForegroundWindow(b.hwnd);
    SetActiveWindow(b.hwnd);
    AttachThreadInput(me, b.tid, FALSE);
    pump(500);
    bool attachOk = !attach,
         foreignActive = !attach;   // with --attach both must be observed, or the run proves nothing
    if (attach) {
        AttachThreadInput(me, a.tid, TRUE);   // this thread asks the same question A's glfwPollEvents asks
        const BOOL ok = AttachThreadInput(a.tid, b.tid, TRUE);   // A's input is now processed with B's
        std::printf("AttachThreadInput(A,B) = %d\n", ok);
        attachOk = ok != FALSE;
        // What glfwPollEvents() of A does: GetActiveWindow(), then GetPropW(handle, L"GLFW") used as its own window
        // pointer
        const HWND active = GetActiveWindow();
        DWORD activePid = 0;
        if (active) GetWindowThreadProcessId(active, &activePid);
        foreignActive = active && activePid == b.pi.dwProcessId;
        std::printf("GetActiveWindow() seen from A's queue: %p, owned by pid %lu (%s); GLFW property: %p\n",
                    (void*)active, activePid,
                    activePid == a.pi.dwProcessId   ? "A itself"
                    : activePid == b.pi.dwProcessId ? "process B"
                                                    : "other",
                    active ? (void*)GetPropW(active, L"GLFW") : nullptr);
        AttachThreadInput(me, a.tid, FALSE);
    }
    // give A time to run glfwPollEvents a few hundred times
    for (int i = 0; i < 50; ++i) {
        pump(100);
        DWORD ea = 0, eb = 0;
        GetExitCodeProcess(a.pi.hProcess, &ea);
        GetExitCodeProcess(b.pi.hProcess, &eb);
        if (ea != STILL_ACTIVE || eb != STILL_ACTIVE) break;
    }
    DWORD ea = 0, eb = 0;
    GetExitCodeProcess(a.pi.hProcess, &ea);
    GetExitCodeProcess(b.pi.hProcess, &eb);
    auto describe = [](DWORD c) { return c == STILL_ACTIVE ? std::string("running") : std::to_string(c); };
    char buf[32];
    std::printf("A: %s", describe(ea).c_str());
    if (ea != STILL_ACTIVE) {
        std::snprintf(buf, sizeof buf, " (0x%08lX)", ea);
        std::printf("%s", buf);
    }
    std::printf(" | B: %s", describe(eb).c_str());
    if (eb != STILL_ACTIVE) {
        std::snprintf(buf, sizeof buf, " (0x%08lX)", eb);
        std::printf("%s", buf);
    }
    std::printf("\n");
    const bool crashed = (ea != STILL_ACTIVE && ea != 0) || (eb != STILL_ACTIVE && eb != 0);
    if (ea == STILL_ACTIVE) TerminateProcess(a.pi.hProcess, 0);
    if (eb == STILL_ACTIVE) TerminateProcess(b.pi.hProcess, 0);
    Sleep(300);
    system(("cmd /c rmdir /S /Q \"" + a.dir + "\" 2>nul").c_str());
    system(("cmd /c rmdir /S /Q \"" + b.dir + "\" 2>nul").c_str());
    if (!crashed && !(attachOk && foreignActive)) {
        // The scenario was not set up (queues not attached, or the foreign window was not the active one): surviving
        // proves nothing, so this is a failure of the check, never a passed regression
        std::printf("RESULT: invalid run (attached=%d, foreign window active=%d): not a passed check\n", attachOk,
                    foreignActive);
        return 2;
    }
    std::printf(crashed ? "RESULT: crashed\n" : "RESULT: both survived\n");
    return crashed ? 1 : 0;
}
