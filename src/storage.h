#pragma once

#include "game_classes_decl.h"
#include "haxsdk/unity/modules/unity_core.h"
#include "haxsdk/unity/modules/unity_physics.h"
#include "overlay/localization.h"

enum class UpgradeType : int { Rest, Jump, Range, Speed, Stamina, Strength, Tumble, Wings, Health, Map, Climb, Battery, N };
enum class AidType { Small, Medium, Large, N };
enum class CosmeticRarity { Common, Uncommon, Rare, UltraRare, N };

struct UpgradeData
{
    HTexture Icon;
    ::WStringView InternalNameEnd;
    LocKey LocKey;
    bool AutoUse;
};

struct AidData
{
    ::WStringView InternalNameEnd;
    ::WStringView Icon;
    LocKey LocKey;
};

struct LevelBan
{
    ::WStringView Name;
    int Index;
    bool Allowed = true;
};

struct EnemyEspData
{
    ::Rect           Box;
    ::WStringView    Name;
    float               Distance;
    int                 CurHp;
    int                 MaxHp;
};

struct PlayerEspData
{
    ::Rect           Box;
    ::WStringView    Name;
    float               Distance;
    int                 CurHp;
    int                 MaxHp;
    bool                Dead;
};

struct ValuableEspData
{
    ::WStringView    Name;
    ::Vector2        Pos;
    float               Distance;
    float               Value;
};

struct ExtrPointEspData
{
    ::Vector2        Pos;
    float               Distance;
    bool                Completed;
    bool                Active;
};

struct TruckEspData
{
    ::Vector2        Pos;
    float               Distance;
};

struct CosmeticBoxEspData
{
    ::Vector2        Pos;
    float               Distance;
    int                 Rarity;
};

struct EnemyInfo
{
    EnemySlowMouth SlowMouth;
    Vector<Unity::Collider>* Colliders;
};

struct Storage
{
    bool Enabled = true;
    HANDLE ExitEvent;
    HWND Hwnd;
    HMODULE DllHandle;
    DWORD GameMainThread;
    //::LogFile LogFile;
    bool Shutdown;
    bool DarkTheme = true;

    bool MenuVisible;
    bool IgnoreCursorLock;
    bool BlockGameInput;
    ::Optional<POINT> LastCursorPos;

    KeyCode VkOpenClose = KeyCode::Tilde;
    int Lang;
    bool UseConsole;

    // Instances
    PlayerAvatar Avatar;
    PlayerHealth Health;
    PlayerVoiceChat Chat;
    RoundDirector RoundDir;
    PlayerAvatar SelectedPlayer;

    // Stats
    bool                                Godmode;
    bool                                InfStamina;
    bool                                InfJumps;
    bool                                NoTumble;
    bool                                EasyGrab;
    bool                                UnlimGrabRange;
    bool                                NoOvercharge;
    bool                                AutoUseUpgrs;
    //bool                                HealToMax;
    int WalkingSpeed = 1;
    int SprintSpeed = 1;
    int CrouchSpeed = 1;
    //ItemUpgrade                         UpgradeToToggle;
    //ItemHealthPack                      AidToToggle;
    //::TripleBuffer<::Vector<ItemHealthPack>>   AidsPool;
    //::TripleBuffer<::Vector<ItemUpgrade>>      UpgradesPool;

    ::Vector<ItemHealthPack> Aids;
    ::Vector<ItemUpgrade> Upgrades;

    UpgradeData UpgradesData[(int)UpgradeType::N + 1] =
    {
        { .InternalNameEnd = L"Rest",     .LocKey = LocKey_CrouchRest },
        { .InternalNameEnd = L"Jump",     .LocKey = LocKey_ExtraJump },
        { .InternalNameEnd = L"Range",    .LocKey = LocKey_Range },
        { .InternalNameEnd = L"Speed",    .LocKey = LocKey_SprintSpeed },
        { .InternalNameEnd = L"Energy",   .LocKey = LocKey_Stamina },
        { .InternalNameEnd = L"Strength", .LocKey = LocKey_Strength },
        { .InternalNameEnd = L"Launch",   .LocKey = LocKey_Launch },
        { .InternalNameEnd = L"Wings",    .LocKey = LocKey_Wings },
        { .InternalNameEnd = L"Health",   .LocKey = LocKey_Health },
        { .InternalNameEnd = L"Count",    .LocKey = LocKey_PlayersCount },
        { .InternalNameEnd = L"Climb",    .LocKey = LocKey_Climb },
        { .InternalNameEnd = L"Battery",  .LocKey = LocKey_HeadBattery },
        { .InternalNameEnd = L"",         .LocKey = LocKey_Unknown }
    };

    AidData AidsData[(int)AidType::N + 1] =
    {
        { .InternalNameEnd = L"Small",  .Icon = L"\ue27e",  .LocKey = LocKey_Small},
        { .InternalNameEnd = L"Medium", .Icon = L"\uf0c8",  .LocKey = LocKey_Medium },
        { .InternalNameEnd = L"Large",  .Icon = L"\uf45c",  .LocKey = LocKey_Large },
        { .InternalNameEnd = L"",       .Icon = {},         .LocKey = LocKey_Unknown}
    };

    // Entities
    bool                                NoGrabMaxTime;
    bool                                EnemiesEsp;
    bool                                PlayersEsp;
    bool                                PlayersChams;
    //EnemySetup                          EnemyToSpawn;
    //PlayerAvatar                        PlayerToTumble;
    //PlayerAvatar                        PlayerToRevive;
    //PlayerAvatar                        PlayerToKill;
    usize SelectedEnemySetup;

    // Vision
    bool                                BetterVision;
    bool                                ThirdPerson;
    bool                                MaxHeadBattery;
    int                                 Fov = 70;
    int                                 FlashIntensity = 10;
    int                                 FlashAngle = 60;
    bool                                FlashInCrouch;

    ::Unity::CommandBuffer              CommandBuffer;
    ::Unity::AssetBundle                Bundle;
    ::Unity::Material                   ItemsChamsMat;
    ::Unity::Material                   PlayerChamsMat;
    ::Unity::Material                   HeadChamsMat;

    HashMap<Unity::Object, Vector<Unity::MeshRenderer>*> CachedMeshes;
    HashMap<Unity::Object, EnemyInfo> CachedEnemies;

    // Valuables
    bool                                ValuablesEsp;
    bool                                ValuablesChams;
    bool                                Unbreakable; // TODO: rename
    bool                                ExtrPointsEsp;
    //bool                                SetToZero;
    //bool                                SetToMax;
    //bool                                ActivateNextPoint;
    int                                 ValuablesEspRange = 50;

    // Items
    bool                                InfBattery;
    bool                                UseLaser;
    //Item                                ItemToSpawn = null;

    // Levels
    ::Vector<LevelBan>               LevelBans;
    size_t                              TotalBans;
    //bool                                ForceNextLevel;

    // Cosmetics
    bool                                CosmeticsUnlocked;
    bool                                CosmeticBoxesEsp;
    //int                                 RarityToSpawn;

    // Misc
    bool                                TruckEsp;
    //bool                                TeleportToTruck;

    // Events
    HANDLE                              UnityLoadedEvent;

    // WinHooks
    bool                                ForceCursorVisible;
    bool                                OrigCursorVisible;
    bool                                ForceCursorUnclip;
    bool                                OrigCursorUnclip;
    bool                                GameInputPrevented;
    bool                                ForceCustomCursorTex;
    ::Optional<POINT>                LockedCursorPos;
    ::Optional<RECT>                 OrigClipArea;
    HCURSOR                             OrigMouseTexture;

    struct
    {
        bool                            ReadyToHook;
        void*                           UpdatePtr;
        void*                           PostLateUpdatePtr;
        void*                           PresentAfterDrawPtr;
    } PlayerLoop;

    // Esp
    ::Vector<EnemyEspData>           EnemiesEspBuffer;
    ::Vector<ValuableEspData>        ValuablesEspBuffer;
    ::Vector<ExtrPointEspData>       ExtrPointsEspBuffer;
    ::Vector<TruckEspData>           TruckEspBuffer;
    ::Vector<PlayerEspData>          PlayersEspBuffer;
    ::Vector<CosmeticBoxEspData>     CosmeticBoxesEspBuffer;


    // Misc
    bool                                IsClient;
    bool                                IsInGame;
    ::Map<::WStringView, EnemySetup> EnemiesPool;
    ::Map<::WStringView, Item>     ItemsPool;
    float PixelHeight;
    float PixelWidth;
    float ScreenHeight;
    float ScreenWidth;
};

inline Storage* S;