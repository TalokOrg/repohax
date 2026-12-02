#include "pch.h"

#include <haxsdk/graphics/gfx_dx11.h>
#include <haxsdk/hook/hook.h>
#include <haxsdk/unity/unity.h>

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

#define WIDEN_IMPL(x) L##x
#define WIDEN(x) WIDEN_IMPL(#x)
#define INI_BOOL(s, x) Ini::AddEntry(s, WIDEN(x), &S-> ## x, Ini::FileWrite_Bool, Ini::FileRead_Bool);
#define INI_INT(s, x) Ini::AddEntry(s, WIDEN(x), &S-> ## x, Ini::FileWrite_Int, Ini::FileRead_Int);
#define INI_FLOAT(s, x) Ini::AddEntry(s, WIDEN(x), &S-> ## x, Ini::FileWrite_Float, Ini::FileRead_Float);

static void SetupIni()
{
    Ini::Init(GetGameDataDir().Append(L"config.ini"));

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

static DWORD Start(LPVOID hModule)
{
    S = new Storage();
    S->DllHandle = (HMODULE)hModule;
    S->Lang = GetLangFromSystem();
    S->ExitEvent = CreateEventW(NULL, TRUE, FALSE, L"Local\\repo_Disable");
    HAX_PANIC(S->ExitEvent, 0, L"CreateEventW %d", ::GetLastError());

    SetupIni();

    Log::Init(GetGameDataDir().Append(L"logs.txt"));

    while (!S->Hwnd)
    {
        S->Hwnd = FindWindowW(L"UnityWndClass", L"R.E.P.O.");
        Sleep(200);
    }

    Hook::Init();
    HookWinProcs();
    HookGraphicsDx11();

    Unity::Init();
    #include "game_classes_init.h"

    HookGameFuncs();

    WaitForSingleObject(S->ExitEvent, INFINITE);
    while (Core::Inited() || Graphics::Dx11::Inited())
        Sleep(200);

    UnhookGraphicsDx11();
    UnhookGameFuncs();
    UnhookWinProcs();
    Sleep(1000);

    CloseHandle(S->ExitEvent);
    Hook::Shutdown();

    delete S;

    Log::Close();
    Ini::Shutdown();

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

