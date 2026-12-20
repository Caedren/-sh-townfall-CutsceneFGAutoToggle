// SPDX-License-Identifier: MIT
// Cutscene FG Auto Toggle - OptiScaler ASI plugin for Silent Hill: Townfall
//
// Turns OptiScaler frame generation off during cutscenes and back on afterwards.
// The UE4SS Lua mod (ue4ss\Mods\CutsceneFGToggle) detects cutscenes and writes "cut" or "game"
// to state.txt. This plugin, loaded by OptiScaler from its plugins folder (LoadAsiPlugins=true),
// reads that file and sends OptiScaler's FG toggle key to the game window when the state changes.
//
// No external process, no PowerShell, no file written outside the plugin's own log lines.
// Settings: CutsceneFGAutoToggle.ini next to the plugin (all optional).
// The FG key is read from OptiScaler.ini ([Menu] FGShortcutKey) unless FGKey is set.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "optiscaler_plugin.h"

#define PLUGIN_NAME "Cutscene FG Auto Toggle"
#define PLUGIN_VERSION "1.1.0"

enum { METHOD_WINDOW_MESSAGE = 0, METHOD_SEND_INPUT = 1 };
enum { STATE_UNKNOWN = -1, STATE_GAME = 0, STATE_CUT = 1 };

static HMODULE g_module = NULL;
static const OptiPluginApi* g_api = NULL;
static OptiPlugin* g_self = NULL;

static CRITICAL_SECTION g_lock;
static volatile LONG g_running = 1;
static FILETIME g_startTime;

// Settings
static char g_statePath[MAX_PATH * 2];
static int g_vk = VK_END;
static int g_keyOverride = 0;              // FGKey in CutsceneFGAutoToggle.ini, 0 = follow OptiScaler
static char g_keySource[MAX_PATH * 2] = "default (End)";
static int g_method = METHOD_WINDOW_MESSAGE;
static int g_pollMs = 100;

// Runtime state, read by the menu tab
static volatile LONG g_fgAssumedOn = 1;  // the player starts the game with FG on
static volatile LONG g_lastState = STATE_UNKNOWN;
static volatile LONG g_presses = 0;
static char g_status[160] = "Starting";
static HWND g_hwnd = NULL;

// ---------------------------------------------------------------------------------------------------------------------

static void Log(OptiLogLevel level, const char* msg)
{
    if (g_api != NULL && g_self != NULL && g_api->Log != NULL)
        g_api->Log(g_self, level, msg);

    char line[512];
    _snprintf_s(line, sizeof(line), _TRUNCATE, "[CutsceneFGAutoToggle] %s\n", msg);
    OutputDebugStringA(line);
}

static void SetStatus(const char* msg)
{
    EnterCriticalSection(&g_lock);
    strncpy_s(g_status, sizeof(g_status), msg, _TRUNCATE);
    LeaveCriticalSection(&g_lock);
}

static void ExeDir(char* out, size_t outSize)
{
    char path[MAX_PATH * 2] = { 0 };
    GetModuleFileNameA(NULL, path, (DWORD) sizeof(path));
    char* slash = strrchr(path, '\\');
    if (slash != NULL)
        *slash = '\0';
    strncpy_s(out, outSize, path, _TRUNCATE);
}

static BOOL FileExists(const char* path)
{
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

// Finds OptiScaler.ini: the plugin sits in <OptiScaler folder>\plugins, so the ini is one folder up.
// Falls back to the game exe folder.
static BOOL FindOptiScalerIni(char* out, size_t outSize)
{
    char path[MAX_PATH * 2] = { 0 };
    GetModuleFileNameA(g_module, path, (DWORD) sizeof(path));

    char* slash = strrchr(path, '\\');  // remove the file name
    if (slash != NULL)
    {
        *slash = '\0';
        slash = strrchr(path, '\\');    // remove "plugins"
        if (slash != NULL)
        {
            *slash = '\0';
            _snprintf_s(out, outSize, _TRUNCATE, "%s\\OptiScaler.ini", path);
            if (FileExists(out))
                return TRUE;
        }
    }

    char dir[MAX_PATH * 2];
    ExeDir(dir, sizeof(dir));
    _snprintf_s(out, outSize, _TRUNCATE, "%s\\OptiScaler.ini", dir);
    return FileExists(out);
}

// OptiScaler's FG toggle key, from [Menu] FGShortcutKey in OptiScaler.ini (hex like 0x23 or decimal).
// Read again before every key press, so a key changed in OptiScaler's menu is picked up after Save INI.
static void RefreshFgKey(void)
{
    if (g_keyOverride > 0 && g_keyOverride <= 255)
    {
        g_vk = g_keyOverride;
        strncpy_s(g_keySource, sizeof(g_keySource), "FGKey in CutsceneFGAutoToggle.ini", _TRUNCATE);
        return;
    }

    char ini[MAX_PATH * 2];
    char value[32] = { 0 };

    if (!FindOptiScalerIni(ini, sizeof(ini)))
    {
        g_vk = VK_END;
        strncpy_s(g_keySource, sizeof(g_keySource), "default (End): OptiScaler.ini not found", _TRUNCATE);
        return;
    }

    GetPrivateProfileStringA("Menu", "FGShortcutKey", "auto", value, (DWORD) sizeof(value), ini);

    long vk = (value[0] == '\0' || _stricmp(value, "auto") == 0) ? VK_END : strtol(value, NULL, 0);
    if (vk <= 0 || vk > 255)
        vk = VK_END;

    g_vk = (int) vk;
    _snprintf_s(g_keySource, sizeof(g_keySource), _TRUNCATE, "FGShortcutKey in %s", ini);
}

// Settings file: CutsceneFGAutoToggle.ini next to the plugin (works with any OptiScaler version)
static char g_configPath[MAX_PATH * 2];

static void ConfigPath(void)
{
    char path[MAX_PATH * 2] = { 0 };
    GetModuleFileNameA(g_module, path, (DWORD) sizeof(path));
    char* dot = strrchr(path, '.');
    if (dot != NULL)
        *dot = '\0';
    _snprintf_s(g_configPath, sizeof(g_configPath), _TRUNCATE, "%s.ini", path);
}

static int ReadConfigInt(const char* key, int defaultValue)
{
    char value[32] = { 0 };
    GetPrivateProfileStringA("Settings", key, "auto", value, (DWORD) sizeof(value), g_configPath);
    if (value[0] == '\0' || _stricmp(value, "auto") == 0)
        return defaultValue;
    return (int) strtol(value, NULL, 0);  // accepts 0x23 or 35
}

static void LoadSettings(void)
{
    char dir[MAX_PATH * 2];
    ExeDir(dir, sizeof(dir));
    _snprintf_s(g_statePath, sizeof(g_statePath), _TRUNCATE, "%s\\ue4ss\\Mods\\CutsceneFGToggle\\state.txt", dir);

    ConfigPath();

    char custom[MAX_PATH * 2] = { 0 };
    GetPrivateProfileStringA("Settings", "StateFile", "auto", custom, (DWORD) sizeof(custom), g_configPath);
    if (custom[0] != '\0' && _stricmp(custom, "auto") != 0)
        strncpy_s(g_statePath, sizeof(g_statePath), custom, _TRUNCATE);

    g_keyOverride = ReadConfigInt("FGKey", 0);
    g_method = ReadConfigInt("Method", METHOD_WINDOW_MESSAGE);
    g_pollMs = ReadConfigInt("PollMs", 100);

    if (g_method != METHOD_SEND_INPUT)
        g_method = METHOD_WINDOW_MESSAGE;
    if (g_pollMs < 50 || g_pollMs > 1000)
        g_pollMs = 100;

    RefreshFgKey();

    char msg[1024];
    _snprintf_s(msg, sizeof(msg), _TRUNCATE, "v%s, key 0x%02X (%s), method %s, state file %s", PLUGIN_VERSION, g_vk, g_keySource,
                g_method == METHOD_SEND_INPUT ? "SendInput" : "window message", g_statePath);
    Log(OptiLog_Info, msg);
}

// ---------------------------------------------------------------------------------------------------------------------

static BOOL CALLBACK FindWindowProc(HWND hwnd, LPARAM lParam)
{
    HWND* best = (HWND*) lParam;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);

    if (pid != GetCurrentProcessId() || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER) != NULL)
        return TRUE;

    char cls[64] = { 0 };
    GetClassNameA(hwnd, cls, (int) sizeof(cls));

    if (strcmp(cls, "UnrealWindow") == 0)
    {
        *best = hwnd;
        return FALSE;  // the game's main window, stop here
    }

    if (*best == NULL)
        *best = hwnd;

    return TRUE;
}

static HWND GameWindow(void)
{
    if (g_hwnd != NULL && IsWindow(g_hwnd))
        return g_hwnd;

    HWND found = NULL;
    EnumWindows(FindWindowProc, (LPARAM) &found);
    g_hwnd = found;
    return found;
}

static BOOL IsExtendedKey(int vk)
{
    switch (vk)
    {
    case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
    case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
    case VK_NUMLOCK: case VK_RCONTROL: case VK_RMENU: case VK_DIVIDE:
        return TRUE;
    default:
        return FALSE;
    }
}

// Sends one press and release of the FG toggle key. Returns FALSE when it could not be sent (retry later).
static BOOL PressFgKey(void)
{
    HWND hwnd = GameWindow();
    if (hwnd == NULL)
        return FALSE;

    RefreshFgKey();
    UINT scan = MapVirtualKeyA((UINT) g_vk, MAPVK_VK_TO_VSC);
    BOOL ext = IsExtendedKey(g_vk);

    if (g_method == METHOD_SEND_INPUT)
    {
        // Global key press, only when the game has the focus so no other program receives it
        if (GetForegroundWindow() != hwnd)
            return FALSE;

        INPUT in[2];
        ZeroMemory(in, sizeof(in));
        in[0].type = INPUT_KEYBOARD;
        in[0].ki.wVk = (WORD) g_vk;
        in[0].ki.wScan = (WORD) scan;
        in[0].ki.dwFlags = ext ? KEYEVENTF_EXTENDEDKEY : 0;
        in[1] = in[0];
        in[1].ki.dwFlags |= KEYEVENTF_KEYUP;

        SendInput(1, &in[0], sizeof(INPUT));
        Sleep(60);
        SendInput(1, &in[1], sizeof(INPUT));
        return TRUE;
    }

    // Default: post the key to the game window only. OptiScaler reads it through its window hook.
    DWORD down = 1u | (scan << 16) | (ext ? (1u << 24) : 0u);
    DWORD up = down | (1u << 30) | (1u << 31);

    if (!PostMessageA(hwnd, WM_KEYDOWN, (WPARAM) g_vk, (LPARAM) down))
        return FALSE;

    Sleep(60);
    PostMessageA(hwnd, WM_KEYUP, (WPARAM) g_vk, (LPARAM) up);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------------------------------

// Reads state.txt. Ignores a file older than this game session (left over from a previous run).
static int ReadState(void)
{
    WIN32_FILE_ATTRIBUTE_DATA attr;
    if (!GetFileAttributesExA(g_statePath, GetFileExInfoStandard, &attr))
        return STATE_UNKNOWN;

    if (CompareFileTime(&attr.ftLastWriteTime, &g_startTime) < 0)
        return STATE_UNKNOWN;

    HANDLE file = CreateFileA(g_statePath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return STATE_UNKNOWN;

    char buf[16] = { 0 };
    DWORD read = 0;
    ReadFile(file, buf, sizeof(buf) - 1, &read, NULL);
    CloseHandle(file);

    if (strncmp(buf, "cut", 3) == 0)
        return STATE_CUT;
    if (strncmp(buf, "game", 4) == 0)
        return STATE_GAME;

    return STATE_UNKNOWN;
}

static DWORD WINAPI Worker(LPVOID param)
{
    (void) param;

    // Lets OptiScaler call OptiPluginInit first, so the settings come from OptiScaler.ini
    Sleep(1000);
    LoadSettings();
    SetStatus("Waiting for the UE4SS mod (state.txt)");

    while (InterlockedCompareExchange(&g_running, 1, 1) == 1)
    {
        int state = ReadState();

        if (state != STATE_UNKNOWN)
        {
            InterlockedExchange(&g_lastState, state);

            LONG wantOn = (state == STATE_GAME) ? 1 : 0;
            if (wantOn != InterlockedCompareExchange(&g_fgAssumedOn, 0, 0))
            {
                if (PressFgKey())
                {
                    InterlockedExchange(&g_fgAssumedOn, wantOn);
                    InterlockedIncrement(&g_presses);
                    Log(OptiLog_Info, wantOn ? "Cutscene end: FG key sent (FG on)" : "Cutscene start: FG key sent (FG off)");
                    SetStatus(wantOn ? "Gameplay: FG on" : "Cutscene: FG off");
                }
                else
                {
                    SetStatus("Could not send the key yet (game window not found or not focused), retrying");
                }
            }
            else if (g_presses == 0)
            {
                SetStatus(wantOn ? "Gameplay: FG on" : "Cutscene: FG off");
            }
        }

        Sleep((DWORD) g_pollMs);
    }

    return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// OptiScaler menu tab (needs an OptiScaler build with the plugin API)

static void DrawTab(void* userData)
{
    (void) userData;
    char line[256];
    char status[160];

    EnterCriticalSection(&g_lock);
    strncpy_s(status, sizeof(status), g_status, _TRUNCATE);
    LeaveCriticalSection(&g_lock);

    g_api->Section(PLUGIN_NAME " v" PLUGIN_VERSION);
    g_api->Text(status);

    _snprintf_s(line, sizeof(line), _TRUNCATE, "FG toggle key: 0x%02X   Key presses sent: %ld", g_vk, g_presses);
    g_api->Text(line);
    _snprintf_s(line, sizeof(line), _TRUNCATE, "Game window: %s", (g_hwnd != NULL && IsWindow(g_hwnd)) ? "found" : "not found");
    g_api->Text(line);
    g_api->TextDisabled(g_keySource);
    g_api->TextDisabled(g_statePath);

    g_api->Section("Settings");

    static const char* const methods[] = { "Game window message (default)", "Global key press (SendInput)" };
    int32_t method = g_method;
    if (g_api->Combo("Key sending method", &method, methods, 2, NULL))
    {
        g_method = method;
        if (g_configPath[0] != '\0')
            WritePrivateProfileStringA("Settings", "Method", method == METHOD_SEND_INPUT ? "1" : "0", g_configPath);
    }
    g_api->ItemTooltip("Use the global key press only if the default method does not toggle FG with your OptiScaler build.\n"
                       "Saved to CutsceneFGAutoToggle.ini.");

    if (g_api->Button("Resync (I pressed the FG key myself)"))
    {
        LONG on = InterlockedCompareExchange(&g_fgAssumedOn, 0, 0);
        InterlockedExchange(&g_fgAssumedOn, on ? 0 : 1);
        Log(OptiLog_Info, "Resync requested from the menu");
    }
    g_api->ItemTooltip("If FG is on in cutscenes and off in gameplay, click this once, or press the FG key once.");
}

__declspec(dllexport) bool OptiPluginInit(const OptiPluginApi* api, OptiPlugin* plugin)
{
    g_api = api;
    g_self = plugin;

    if (api != NULL && api->RegisterTab != NULL)
        api->RegisterTab(plugin, "Cutscene FG", "Turns frame generation off during cutscenes", DrawTab, NULL);

    return true;
}

// Called by OptiScaler right after loading the plugin, kept for ASI loader compatibility
__declspec(dllexport) void InitializeASI(void)
{
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void) reserved;

    if (reason == DLL_PROCESS_ATTACH)
    {
        g_module = instance;
        DisableThreadLibraryCalls(instance);
        InitializeCriticalSection(&g_lock);
        GetSystemTimeAsFileTime(&g_startTime);

        HANDLE thread = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
        if (thread != NULL)
            CloseHandle(thread);
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        InterlockedExchange(&g_running, 0);
    }

    return TRUE;
}
