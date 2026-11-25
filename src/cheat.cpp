#include "pch.h"

#include "haxsdk/graphics/gfx_dx11.h"
#include "haxsdk/hooks/hook.h"
#include "haxsdk/unity/unity.h"

#include "storage.h"
#include "overlay/localization.h"

extern void HookGraphicsDx11();
extern void UnhookGraphicsDx11();
extern void HookWinProcs();
extern void UnhookWinProcs();
extern void HookGameFuncs();
extern void UnhookGameFuncs();

static Path GetGameDataDir()
{
    Path dir = FileSystem::LocalAppData();
    dir.Append(L"Talok").Append(L"REPO");
    FileSystem::CreateDir(dir);
    return dir;
}

static Path GetConfigPath()
{
    return GetGameDataDir().Append(L"config.ini");
}

static Path GetLogPath()
{
    return GetGameDataDir().Append(L"logs.txt");
}

#define WIDEN_IMPL(x) L##x
#define WIDEN(x) WIDEN_IMPL(#x)
#define INI_BOOL(s, x) Ini::AddEntry(s, WIDEN(x), &S-> ## x, Ini::FileWrite_Bool, Ini::FileRead_Bool);
#define INI_INT(s, x) Ini::AddEntry(s, WIDEN(x), &S-> ## x, Ini::FileWrite_Int, Ini::FileRead_Int);
#define INI_FLOAT(s, x) Ini::AddEntry(s, WIDEN(x), &S-> ## x, Ini::FileWrite_Float, Ini::FileRead_Float);

static void SetupIni()
{
    Path path = GetConfigPath();
    Ini::Init(path);

    INI_BOOL(L"Settings", UseConsole);
    INI_INT(L"Settings", VkOpenClose);
    INI_INT(L"Settings", Lang);
    INI_BOOL(L"Settings", DarkTheme);

    INI_BOOL(L"Stats", Godmode);
    INI_BOOL(L"Stats", InfStamina);
    INI_INT(L"Stats",  WalkingSpeed);
    INI_INT(L"Stats",  SprintSpeed);
    INI_INT(L"Stats",  CrouchSpeed);
    INI_BOOL(L"Stats", InfJumps);
    INI_BOOL(L"Stats", NoTumble);
    INI_BOOL(L"Stats", EasyGrab);
    INI_BOOL(L"Stats", UnlimGrabRange);
    INI_BOOL(L"Stats", NoOvercharge);
    INI_BOOL(L"Stats", AutoUseUpgrs);

    static constexpr const c16* s_Names[(int)(UpgradeType::N)] = 
    {
        L"CrouchRest", L"ExtraJump", L"Range", L"SprintSpeed", L"Stamina", L"Strength",
        L"Launch", L"Wings", L"Health", L"PlayersCount", L"Climb", L"HeadBattery"
    };

    for (int i = 0; i < (int)UpgradeType::N; ++i)
        Ini::AddEntry(L"UpgradeAutoUse", s_Names[i], &S->UpgradesData[i].AutoUse, Ini::FileWrite_Bool, Ini::FileRead_Bool);

    INI_BOOL(L"Entities", NoGrabMaxTime);
    INI_BOOL(L"Entities", EnemiesEsp);
    INI_BOOL(L"Entities", PlayersEsp);
    INI_BOOL(L"Entities", PlayersChams);

    INI_BOOL(L"Vision",   BetterVision);
    INI_BOOL(L"Vision",   ThirdPerson);
    INI_INT(L"Vision", Fov);
    INI_INT(L"Vision", FlashIntensity);
    INI_INT(L"Vision", FlashAngle);
    INI_BOOL(L"Vision", FlashInCrouch);
    INI_BOOL(L"Vision", MaxHeadBattery);

    INI_BOOL(L"Valuables",  ValuablesEsp);
    INI_INT(L"Valuables", ValuablesEspRange);
    INI_BOOL(L"Valuables", ValuablesChams);
    INI_BOOL(L"Valuables", Unbreakable);
    INI_BOOL(L"Valuables", ExtrPointsEsp);

    INI_BOOL(L"Items", InfBattery);
    INI_BOOL(L"Items", UseLaser);

    INI_BOOL(L"Misc", TruckEsp);

    Ini::Load();
}

static Lang GetLangFromSystem()
{
    LANGID langId = ::GetUserDefaultUILanguage();
    WORD primaryLang = PRIMARYLANGID(langId);
    switch (primaryLang)
    {
        case LANG_RUSSIAN:  return Lang::Lang_Ru;
        case LANG_CHINESE:  return Lang::Lang_Ch;
        default:            return Lang::Lang_Eng;
    }
}

struct GameWindowSearch
{
    HWND      Chosen = nullptr;
    long long BestScore = 0;
    int       Found = 0;
    int       Own = 0;
    int       Foreign = 0;
    bool      LogCandidates = false;
    bool      LogOwnTopLevel = false;
};

// Ищем только своё окно (UnityWndClass нашего процесса). Раньше бралось первое видимое
// UnityWndClass со всего рабочего стола без проверки PID: у юзера со вторым инстансом игры
// / любым другим Unity-окном (свёрнутые тоже считаются видимыми) мод подхватывал чужое окно,
// и тогда WM_USER (переключение меню) уходил в чужой процесс, а меню не открывалось.
static BOOL CALLBACK EnumGameWindowsProc(HWND hwnd, LPARAM lParam)
{
    GameWindowSearch* search = (GameWindowSearch*)lParam;

    WCHAR className[64]{};
    const bool hasClass = ::GetClassNameW(hwnd, className, ARRAYSIZE(className)) != 0;
    const bool isUnityWindow = hasClass && ::wcscmp(className, L"UnityWndClass") == 0;

    // Полезно видеть свои top-level окна, даже если класс не UnityWndClass
    // (обёртки/лончеры/другой класс окна у конкретного билда игры)
    if (search->LogOwnTopLevel && !isUnityWindow)
    {
        DWORD ownerPid = 0;
        ::GetWindowThreadProcessId(hwnd, &ownerPid);

        if (ownerPid == ::GetCurrentProcessId())
        {
            WCHAR ownerTitle[128]{};
            ::GetWindowTextW(hwnd, ownerTitle, ARRAYSIZE(ownerTitle));

            Log::Info(L"[WinFind] own top-level window: hwnd=%p class=%ls title=\"%ls\" visible=%d",
                hwnd, className[0] != L'\0' ? className : L"?", ownerTitle, (int)(::IsWindowVisible(hwnd) == TRUE));
        }
    }

    if (!isUnityWindow)
        return TRUE;

    ++search->Found;

    WCHAR title[128]{};
    RECT client{};
    ::GetWindowTextW(hwnd, title, ARRAYSIZE(title));
    ::GetClientRect(hwnd, &client);

    DWORD pid = 0;
    const DWORD tid = ::GetWindowThreadProcessId(hwnd, &pid);
    const bool ours = pid == ::GetCurrentProcessId();
    const bool visible = ::IsWindowVisible(hwnd) == TRUE;
    const bool minimized = ::IsIconic(hwnd) == TRUE;
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;

    if (search->LogCandidates)
    {
        Log::Info(
            L"[WinFind] candidate hwnd=%p class=%ls title=\"%ls\" pid=%u tid=%u ours=%d visible=%d minimized=%d client=%dx%d",
            hwnd, className, title, (unsigned)pid, (unsigned)tid, (int)ours, (int)visible, (int)minimized, width, height);
    }

    if (!ours)
    {
        ++search->Foreign;
        return TRUE;
    }

    ++search->Own;

    if (!visible)
        return TRUE;

    // Приоритет: не свёрнутое окно, с заголовком и наибольшей клиентской областью
    long long area = (long long)width * (long long)height;
    if (area > 99999)
        area = 99999;

    const long long score = (minimized ? 0 : 1000000) + (title[0] != L'\0' ? 100000 : 0) + area;

    if (search->Chosen == nullptr || score > search->BestScore)
    {
        search->Chosen = hwnd;
        search->BestScore = score;
    }

    return TRUE;
}

static DWORD Start(LPVOID g_hModule)
{
    S = new Storage();
    S->DllHandle = (HMODULE)g_hModule;
    S->Lang = GetLangFromSystem();
    S->ExitEvent = CreateEventW(
        NULL,
        TRUE,
        FALSE,
        L"Local\\repo_Disable"
    );
    HAX_PANIC(S->ExitEvent, 0, L"CreateEventW %d", ::GetLastError());

    SetupIni();

    Path path = GetLogPath();
    Log::Init(path);

    UINT attempt = 0;
    while (true)
    {
        GameWindowSearch search{};
        search.LogCandidates = (attempt % 25) == 0;  // список окон пишем раз в ~5 сек, чтобы не засорять лог
        search.LogOwnTopLevel = (attempt % 50) == 0; // свои top-level окна — раз в ~10 сек

        ::EnumWindows(EnumGameWindowsProc, (LPARAM)&search);

        if (search.Chosen != nullptr)
        {
            S->Hwnd = search.Chosen;
            S->GameMainThread = ::GetWindowThreadProcessId(search.Chosen, nullptr);

            Log::Info(L"[WinFind] selected own window on attempt %u: candidates=%d own=%d foreign=%d",
                (unsigned)attempt, search.Found, search.Own, search.Foreign);
            //LogGameWindow(L"[WinFind] selected:", S->Hwnd);
            break;
        }

        if ((attempt % 25) == 0)
        {
            if (search.Found > 0)
                Log::Info(L"[WinFind] own \"UnityWndClass\" window not found yet: candidates=%d own=%d foreign=%d (list above)", search.Found, search.Own, search.Foreign);
            else
                Log::Info(L"[WinFind] no \"UnityWndClass\" windows found yet, waiting...");
        }

        ++attempt;
        Sleep(200);
    }

    Hook::Init();
    HookWinProcs();
    HookGraphicsDx11();

    Unity::Init();
    #include "game_classes_init.h"

    HookGameFuncs();

    ::WaitForSingleObject(S->ExitEvent, INFINITE);
    while (Core::Inited() || Graphics::Dx11::Inited())
        ::Sleep(200);

    UnhookGraphicsDx11();
    UnhookGameFuncs();
    UnhookWinProcs();
    ::Sleep(1000);

    ::CloseHandle(S->ExitEvent);
    Hook::Shutdown();

    delete S;

    #ifdef _DEBUG
    ::FreeLibraryAndExitThread((HMODULE)g_hModule, 0);
    #endif

    return 0;
}

int DllMain(HMODULE hModule, DWORD  ul_reason_for_call, LPVOID lpReserved)
{
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
    {
        ::DisableThreadLibraryCalls(hModule);

        HANDLE hThread = (HANDLE)::CreateThread(nullptr, 0, Start, (void*)hModule, 0, nullptr);
        if (hThread == nullptr)
            return 0;

        ::CloseHandle(hThread);
    }
    return 1;
}

