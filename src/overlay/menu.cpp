#include "../pch.h"

#include "haxsdk/core/core.h"
#include "haxsdk/core/cursor.h"
#include "haxsdk/unity/modules/unity_mscorlib.h"
#include "widgets.h"
#include "localization.h"
#include "../storage.h"

extern void RenderEsp();

// ------------------------- Идентификаторы окон ------------------------------
static constexpr usize kIdStats     = ConstHash(L"nui_win_stats");
static constexpr usize kIdPowerups  = ConstHash(L"nui_win_powerups");
static constexpr usize kIdVision    = ConstHash(L"nui_win_vision");
static constexpr usize kIdPlayers   = ConstHash(L"nui_win_players");
static constexpr usize kIdEnemies   = ConstHash(L"nui_win_enemies");
static constexpr usize kIdValuables = ConstHash(L"nui_win_valuables");
static constexpr usize kIdItems     = ConstHash(L"nui_win_items");
static constexpr usize kIdLevel     = ConstHash(L"nui_win_level");
static constexpr usize kIdMisc      = ConstHash(L"nui_win_misc");
static constexpr usize kIdSettings  = ConstHash(L"nui_win_settings");

static const ::WStringView* Loc;
static bool s_Inited;

// f32-зеркала для Scrubber: сам виджет работает с f32, а настройки в S - целые
static f32 s_WalkSpeed;
static f32 s_RunSpeed;
static f32 s_CrouchSpeed;
static f32 s_Fov;
static f32 s_FlashIntensity;
static f32 s_FlashAngle;
static f32 s_ValuablesRange;

// Игрок, чьё подменю действий рисуется в данный момент
static PlayerAvatar s_CurPlayer;

static bool IsPlayerAlive()
{
    PlayerAvatar avatar = PlayerAvatar::instance();
    if (!avatar)
        return false;

    return !avatar.deadSet() && !avatar.isDisabled();
}

static bool IsPlayerFullHp()
{
    PlayerAvatar avatar = PlayerAvatar::instance();
    if (!avatar || avatar.deadSet() || avatar.isDisabled())
        return true;

    PlayerHealth health = avatar.playerHealth();
    if (!health)
        return true;

    return health.health() >= health.maxHealth();
}

static void SpawnItem(Item item)
{
    if (!item)
        return;

    PrefabRef prefab = item.prefab();
    if (prefab == null)
        return;

    Unity::Camera camera = SemiFunc::MainCamera();
    if (!camera)
        return;

    Unity::Transform transform = camera.GetTransform();
    if (!transform)
        return;

    Unity::Vector3 pos = transform.GetPosition() + transform.GetForward() * 2.f - transform.GetUp();

    if (SemiFunc::IsMasterClient())
        Unity::Photon::PhotonNetwork::InstantiateRoomObject(item.prefab().resourcePath(), pos, Unity::Quaternion::identity());
    if (!SemiFunc::IsMultiplayer())
        Unity::Object::Instantiate<Unity::GameObject>(item.prefab().Prefab(), pos, Unity::Quaternion::identity());
}

static void Heal(PhysGrabObjectImpactDetector obj, float value)
{
    if (!obj)
        return;

    if (SemiFunc::IsMultiplayer())
    {
        auto photonView = obj.photonView();
        if (!photonView)
            return;

        System::Array<System::Object> params = { System::Single(value), Unity::Vector3() };
        photonView.RPC(System::String::New("HealRPC"), Unity::Photon::RpcTarget::All, params);
    }
    else
    {
        obj.HealLogic(value, Unity::Vector3::zero());
    }
}

static void InitMenu()
{
    s_Inited = true;

    Nui::Init();
    Nui::SetTheme(S->DarkTheme);

    Nui::RegisterWindow(kIdStats,     L"\uf693", {157.f,  95.f},  308_px, true);
    Nui::RegisterWindow(kIdPowerups,  L"\uf0e7", {158.f,  674.f}, 308_px, true);
    Nui::RegisterWindow(kIdVision,    L"\uf06e", {474.f,  96.f},  308_px, true);
    Nui::RegisterWindow(kIdPlayers,   L"\uf500", {473.f,  471.f}, 308_px, true);
    Nui::RegisterWindow(kIdEnemies,   L"\uf8f5", {790.f,  95.f},  308_px, true);
    Nui::RegisterWindow(kIdValuables, L"\uf81d", {791.f,  307.f}, 308_px, true);
    Nui::RegisterWindow(kIdItems,     L"\uf0b1", {1107.f, 94.f},  308_px, true);
    Nui::RegisterWindow(kIdLevel,     L"\uf5fd", {1108.f, 306.f}, 308_px, true);
    Nui::RegisterWindow(kIdMisc,      L"\uf86d", {1423.f, 96.f},  308_px, true);
    Nui::RegisterWindow(kIdSettings,  L"\uf013", {1425.f, 484.f}, 308_px, true);

    Nui::AddWindowsToIni();
    Ini::Load();
}

// ----------------------------------------------------------------------------
// Окно "Статы": здоровье, передвижение, захват
// ----------------------------------------------------------------------------
static void WindowStats()
{
    Nui::BeginWindow(kIdStats, 308_px, Loc[LocKey_Stats]);

    Nui::SectionLabel(Loc[LocKey_Health]);
    Nui::Toggle(ConstHash(L"st_god"), Loc[LocKey_Invulnerability], S->Godmode);

    Nui::SetNextItemEnabled(S->IsInGame && S->Health && S->Health.health() < S->Health.maxHealth());
    if (Nui::Button(ConstHash(L"st_heal"), Loc[LocKey_HealToMax]))
        S->Health.HealOther(99999, true);

    Nui::Separator();

    Nui::SectionLabel(Loc[LocKey_Movement]);
    Nui::Toggle(ConstHash(L"st_stamina"), Loc[LocKey_InfStamina], S->InfStamina);

    ::WStringBuilder<32> sb{};

    s_WalkSpeed = (f32)S->WalkingSpeed;
    const f32 walkBefore = s_WalkSpeed;
    sb.Clear();
    sb.AppendF(L"%dx", (i32)Round(s_WalkSpeed));
    Nui::Scrubber(ConstHash(L"st_walk"), Loc[LocKey_WalkingSpeed], sb.View(), s_WalkSpeed, 1.f, 5.f, 0.025f);
    if (s_WalkSpeed != walkBefore)
        S->WalkingSpeed = (i32)Round(s_WalkSpeed);

    s_RunSpeed = (f32)S->SprintSpeed;
    const f32 runBefore = s_RunSpeed;
    sb.Clear();
    sb.AppendF(L"%dx", (i32)Round(s_RunSpeed));
    Nui::Scrubber(ConstHash(L"st_run"), Loc[LocKey_RunningSpeed], sb.View(), s_RunSpeed, 1.f, 5.f, 0.025f);
    if (s_RunSpeed != runBefore)
        S->SprintSpeed = (i32)Round(s_RunSpeed);

    s_CrouchSpeed = (f32)S->CrouchSpeed;
    const f32 crouchBefore = s_CrouchSpeed;
    sb.Clear();
    sb.AppendF(L"%dx", (i32)Round(s_CrouchSpeed));
    Nui::Scrubber(ConstHash(L"st_crouch"), Loc[LocKey_CrouchingSpeed], sb.View(), s_CrouchSpeed, 1.f, 5.f, 0.025f);
    if (s_CrouchSpeed != crouchBefore)
        S->CrouchSpeed = (i32)Round(s_CrouchSpeed);

    Nui::Toggle(ConstHash(L"st_jumps"), Loc[LocKey_InfJumps], S->InfJumps);

    Nui::SetNextItemHint(Loc[LocKey_TumbleHint]);
    Nui::Toggle(ConstHash(L"st_tumble"), Loc[LocKey_NeverTumble], S->NoTumble);

    Nui::Separator();

    Nui::SectionLabel(Loc[LocKey_Grabbing]);

    S->EasyGrab &= !S->IsClient;
    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    Nui::SetNextItemEnabled(!S->IsClient);
    Nui::Toggle(ConstHash(L"st_easyGrab"), Loc[LocKey_HighStrength], S->EasyGrab);

    Nui::Toggle(ConstHash(L"st_grabRange"), Loc[LocKey_UnlimitedRange], S->UnlimGrabRange);

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Окно "Усиления": применение апгрейдов и аптечек
// ----------------------------------------------------------------------------
static void WindowPowerups()
{
    Nui::BeginWindow(kIdPowerups, 308_px, Loc[LocKey_Powerups_Small]);

    Nui::SectionLabel(Loc[LocKey_Powerups_Large]);

    Nui::ExpandButton(ConstHash(L"pw_upgradeList"), Loc[LocKey_ManualApply], 300_px, []()
    {
        //float w = Gui::GetContentRegionAvail().X;
        //Gui::BeginContainer(__LINE__, {.W = w, .H = 320_px, .Clip = true, .ScrollY = true, .Style = {.TrackWidth = 15_px, .ThumbPadding = 3_px, .TrackCol = 0x161616FF, .ThumbCol = 0x242424FF, .ThumbHovCol = 0x242424FF, .ThumbActiveCol = 0x242424FF}});
        //Gui::BeginVertical();

        for (usize i = 0; i < S->Upgrades.Size(); ++i)
        {
            auto item = S->Upgrades[i];
            if (!item)
                continue;

            auto attrs = item.itemAttributes();
            auto toggle = item.itemToggle();
            if (!attrs || !toggle)
                continue;

            auto assetName = attrs.itemAssetName();
            if (assetName == null)
                continue;

            UpgradeData& data = S->UpgradesData[(int)UpgradeType::N];
            auto name = assetName.ToHaxView();
            for (usize j = 0; j < (usize)UpgradeType::N; ++j)
            {
                if (name.EndsWith(S->UpgradesData[j].InternalNameEnd))
                {
                    data = S->UpgradesData[j];
                    break;
                }
            }

            Nui::SetNextItemEnabled(toggle.toggleState() == false);
            if (Nui::Button(ConstHash(L"pw_upg") + i * 5542, Loc[data.LocKey]))
            {
                auto pv = item.photonView();
                if (pv)
                {
                    toggle.photonView() = pv;
                    toggle.ToggleItem(true, SemiFunc::PhotonViewIDPlayerAvatarLocal());
                }
            }
        }

        //Gui::EndVertical();
        //Gui::EndContainer();
    });

    Nui::SetNextItemHint(Loc[LocKey_ApplyAids]);
    Nui::ExpandButton(ConstHash(L"pw_aidList"), Loc[LocKey_HealthPacks], 300_px, []()
    {
        //float w = Gui::GetContentRegionAvail().X;
        //Gui::BeginContainer(__LINE__, {.W = w, .H = 320_px, .Clip = true, .ScrollY = true, .Style = {.TrackWidth = 15_px, .ThumbPadding = 3_px, .TrackCol = 0x161616FF, .ThumbCol = 0x242424FF, .ThumbHovCol = 0x242424FF, .ThumbActiveCol = 0x242424FF}});
        //Gui::BeginVertical();

        for (usize i = 0; i < S->Aids.Size(); ++i)
        {
            ItemHealthPack aid = S->Aids[i];
            if (!aid)
                continue;

            auto attrs = aid.itemAttributes();
            auto toggle = aid.itemToggle();
            if (!attrs || !toggle)
                continue;

            auto assetName = attrs.itemAssetName();
            if (assetName == null)
                continue;

            AidData& data = S->AidsData[(int)AidType::N];
            auto name = assetName.ToHaxView();
            for (usize j = 0; j < (usize)AidType::N; ++j)
            {
                if (name.EndsWith(S->AidsData[j].InternalNameEnd))
                {
                    data = S->AidsData[j];
                    break;
                }
            }

            Nui::SetNextItemEnabled(toggle.toggleState() == false && !IsPlayerFullHp());
            if (Nui::Button2(ConstHash(L"pw_aid") + i * 5542, data.Icon, Loc[data.LocKey], L""))
            {
                auto pv = aid.photonView();
                if (pv)
                {
                    toggle.photonView() = pv;
                    toggle.ToggleItem(true, SemiFunc::PhotonViewIDPlayerAvatarLocal());
                }
            }
        }

        //Gui::EndVertical();
        //Gui::EndContainer();
    });

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Окно "Зрение": визуальные эффекты и фонарик
// ----------------------------------------------------------------------------
static void WindowVision()
{
    Nui::BeginWindow(kIdVision, 308_px, Loc[LocKey_Vision_Small]);

    Nui::SectionLabel(Loc[LocKey_Vision_Large]);
    Nui::Toggle(ConstHash(L"vs_effects"), Loc[LocKey_RemoveEffects], S->BetterVision);
    Nui::Toggle(ConstHash(L"vs_third"), Loc[LocKey_ThirdPerson], S->ThirdPerson);

    ::WStringBuilder<32> sb{};

    s_Fov = (f32)S->Fov;
    const f32 fovBefore = s_Fov;
    sb.AppendF(L"%d\u00B0", (i32)Round(s_Fov));
    Nui::Scrubber(ConstHash(L"vs_fov"), Loc[LocKey_FieldOfView], sb.View(), s_Fov, 70.f, 140.f, 0.3f);
    if (s_Fov != fovBefore)
        S->Fov = (i32)Round(s_Fov);

    Nui::Separator();

    Nui::SectionLabel(Loc[LocKey_Flashlight]);

    s_FlashIntensity = (f32)S->FlashIntensity;
    const f32 flashIntBefore = s_FlashIntensity;
    sb.Clear();
    sb.AppendF(L"%d", (i32)Round(s_FlashIntensity));
    Nui::Scrubber(ConstHash(L"vs_flashInt"), Loc[LocKey_Intensity], sb.View(), s_FlashIntensity, 10.f, 20.f, 0.1f);
    if (s_FlashIntensity != flashIntBefore)
        S->FlashIntensity = (i32)Round(s_FlashIntensity);

    s_FlashAngle = (f32)S->FlashAngle;
    const f32 flashAngleBefore = s_FlashAngle;
    sb.Clear();
    sb.AppendF(L"%d\u00B0", (i32)Round(s_FlashAngle));
    Nui::Scrubber(ConstHash(L"vs_flashAngle"), Loc[LocKey_Angle], sb.View(), s_FlashAngle, 60.f, 120.f, 0.2f);
    if (s_FlashAngle != flashAngleBefore)
        S->FlashAngle = (i32)Round(s_FlashAngle);

    Nui::Toggle(ConstHash(L"vs_flashCrouch"), Loc[LocKey_WorksWhileCrouching], S->FlashInCrouch);

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Окно "Игроки": ESP, чамсы, голосовой чат и действия над игроками
// ----------------------------------------------------------------------------
static void WindowPlayers()
{
    Nui::BeginWindow(kIdPlayers, 308_px, Loc[LocKey_Players_Small]);

    Nui::SectionLabel(Loc[LocKey_Players_Large]);
    Nui::Toggle(ConstHash(L"pl_esp"), Loc[LocKey_Wallhack], S->PlayersEsp);
    Nui::Toggle(ConstHash(L"pl_chams"), Loc[LocKey_Chams], S->PlayersChams);

    Nui::SectionLabel(Loc[LocKey_VoiceChat]);

    const bool voiceEn = S->IsInGame && S->Avatar && S->Avatar.voiceChatFetched() && S->Chat;

    Nui::SetNextItemEnabled(voiceEn);
    if (Nui::RadioButton(ConstHash(L"pl_voiceAlive"), {}, Loc[LocKey_Alive], voiceEn && !S->Chat.inLobbyMixer()))
        S->Chat.ToggleMixer(false, false);

    Nui::SetNextItemEnabled(voiceEn);
    if (Nui::RadioButton(ConstHash(L"pl_voiceDead"), {}, Loc[LocKey_Dead], voiceEn && S->Chat.inLobbyMixer()))
        S->Chat.ToggleMixer(true, false);

    GameDirector dir = GameDirector::instance();
    System::List<PlayerAvatar> players = dir ? dir.PlayerList() : null;

    if (players != null)
    {
        usize idx = 0;
        for (PlayerAvatar player : players)
        {
            ++idx;
            if (!player)
                continue;

            System::String rawName = SemiFunc::PlayerGetName(player);
            if (rawName == null)
                continue;

            auto name = rawName.ToHaxView();

            s_CurPlayer = player;
            Nui::ExpandButton(Hash(name) + idx * 7919, name, 180_px, []()
            {
                const bool en = S->IsInGame && !S->IsClient && s_CurPlayer;

                Nui::SetNextItemEnabled(en && !s_CurPlayer.isDisabled());
                Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
                if (Nui::Button(ConstHash(L"pl_actTumble"), Loc[LocKey_Tumble]))
                {
                    if (s_CurPlayer && !s_CurPlayer.isDisabled())
                    {
                        auto tumble = s_CurPlayer.tumble();
                        if (tumble)
                            tumble.TumbleRequest(true, false);
                    }
                }

                Nui::SetNextItemEnabled(en && !s_CurPlayer.deadSet());
                Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
                if (Nui::Button(ConstHash(L"pl_actKill"), Loc[LocKey_Kill]))
                {
                    if (s_CurPlayer && !s_CurPlayer.deadSet() && !S->IsClient)
                        s_CurPlayer.PlayerDeath(-1);
                }

                Nui::SetNextItemEnabled(en && s_CurPlayer.deadSet());
                Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
                if (Nui::Button(ConstHash(L"pl_actRevive"), Loc[LocKey_Revive]))
                {
                    if (s_CurPlayer && s_CurPlayer.deadSet() && !S->IsClient)
                        s_CurPlayer.Revive(false);
                }
            });
        }
    }

    Nui::EndWindow();
}
// ----------------------------------------------------------------------------
// Окно "Враги": спавн, ESP, лимит времени захвата
// ----------------------------------------------------------------------------
static void WindowEnemies()
{
    Nui::BeginWindow(kIdEnemies, 308_px, Loc[LocKey_Enemies_Small]);

    Nui::SectionLabel(Loc[LocKey_Enemies_Large]);

    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    Nui::ExpandButton(ConstHash(L"en_spawnList"), Loc[LocKey_Spawn], 300_px, []()
    {
        const bool en = S->IsInGame && !S->IsClient;

        float w = Gui::GetContentRegionAvail().X;
        Gui::BeginContainer(__LINE__, {.W = w, .H = 320_px, .Clip = true, .ScrollY = true, .Style = {.TrackWidth = 15_px, .ThumbPadding = 3_px, .TrackCol = 0x161616FF, .ThumbCol = 0x242424FF, .ThumbHovCol = 0x242424FF, .ThumbActiveCol = 0x242424FF}});
        Gui::BeginVertical();

        for (usize i = 0; i < S->EnemiesPool.Size(); ++i)
        {
            auto& entry = *(S->EnemiesPool.begin() + i);
            Nui::SetNextItemEnabled(en && entry.value);
            if (Nui::Button(ConstHash(L"en_item") + i * 391, entry.key))
            {
                if (entry.value)
                {
                    if (LevelGenerator gen = LevelGenerator::Instance())
                    {
                        System::List<LevelPoint> points = gen.LevelPathPoints();
                        if (points != null && points.Count() > 0)
                        {
                            LevelPoint point = points[0];
                            if (point)
                                gen.EnemySpawn(entry.value, point.GetTransform().GetPosition());
                        }
                    }
                }
            }
        }

        Gui::EndVertical();
        Gui::EndContainer();
    });

    Nui::SetNextItemHint(Loc[LocKey_HealthHost]);
    Nui::Toggle(ConstHash(L"en_esp"), Loc[LocKey_Wallhack], S->EnemiesEsp);

    S->NoGrabMaxTime &= !S->IsClient;
    Nui::SetNextItemEnabled(!S->IsClient);
    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    Nui::Toggle(ConstHash(L"en_noGrabLimit"), Loc[LocKey_NoGrabTimeLimit], S->NoGrabMaxTime);

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Окно "Ценности": ESP, чамсы, цена и точки сбора
// ----------------------------------------------------------------------------
static void WindowValuables()
{
    Nui::BeginWindow(kIdValuables, 308_px, Loc[LocKey_Valuables_Small]);

    Nui::SectionLabel(Loc[LocKey_Valuables_Large]);

    Nui::Toggle(ConstHash(L"vl_esp"), Loc[LocKey_DisplayThroughWalls], S->ValuablesEsp);

    ::WStringBuilder<32> sb{};
    s_ValuablesRange = (f32)S->ValuablesEspRange;
    const f32 rangeBefore = s_ValuablesRange;
    sb.AppendF(L"%dm", (i32)Round(s_ValuablesRange));
    Nui::SetNextItemHint(Loc[LocKey_EffFps]);
    Nui::Scrubber(ConstHash(L"vl_espRange"), Loc[LocKey_Range], sb.View(), s_ValuablesRange, 5.f, 500.f, 1.f);
    if (s_ValuablesRange != rangeBefore)
        S->ValuablesEspRange = (i32)Round(s_ValuablesRange);

    Nui::SetNextItemHint(Loc[LocKey_NotHighlighted]);
    Nui::Toggle(ConstHash(L"vl_chams"), Loc[LocKey_XrayHighlight], S->ValuablesChams);

    Nui::Separator();

    S->Unbreakable &= !S->IsClient;
    Nui::SetNextItemEnabled(!S->IsClient);
    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    Nui::Toggle(ConstHash(L"vl_unbreakable"), Loc[LocKey_ValuablesDontGetDmg], S->Unbreakable);

    Nui::SetNextItemEnabled(S->IsInGame && !S->IsClient);
    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    if (Nui::Button(ConstHash(L"vl_setMax"), Loc[LocKey_SetValueToMax]))
    {
        if (ValuableDirector dir = ValuableDirector::instance())
        {
            if (auto list = dir.valuableList(); list != null)
            {
                for (ValuableObject obj : list)
                {
                    if (obj)
                    {
                        if (auto physObj = obj.physGrabObject())
                            Heal(physObj.impactDetector(), 999999.f);
                    }
                }
            }
        }
    }

    Nui::SetNextItemEnabled(S->IsInGame && !S->IsClient);
    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    if (Nui::Button(ConstHash(L"vl_setZero"), Loc[LocKey_SetValueTo0]))
    {
        if (ValuableDirector dir = ValuableDirector::instance())
        {
            if (auto list = dir.valuableList(); list != null)
            {
                for (ValuableObject obj : list)
                {
                    if (obj)
                    {
                        if (auto physObj = obj.physGrabObject())
                            Heal(physObj.impactDetector(), -999999.f);
                    }
                }
            }
        }
    }

    Nui::Separator();

    Nui::Toggle(ConstHash(L"vl_extrPoints"), Loc[LocKey_SeeExtrPoints], S->ExtrPointsEsp);

    Nui::SetNextItemEnabled(S->IsInGame && S->RoundDir && !S->RoundDir.extractionPointActive());
    if (Nui::Button(ConstHash(L"vl_activateExtr"), Loc[LocKey_ActiveNextExtrPoint]))
    {
        if (RoundDirector dir = RoundDirector::instance())
        {
            if (auto list = dir.extractionPointList(); list != null)
            {
                for (Unity::GameObject go : list)
                {
                    if (!go)
                        continue;

                    ExtractionPoint point = go.GetComponent<ExtractionPoint>();
                    if (point && point.currentState() == ExtractionPoint_State::Idle() && !point.isLocked())
                    {
                        point.OnClick();
                        break;
                    }
                }
            }
        }
    }

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Окно "Предметы": спавн, батарея, лазерный прицел
// ----------------------------------------------------------------------------
static void WindowItems()
{
    Nui::BeginWindow(kIdItems, 308_px, Loc[LocKey_Items_Small]);

    Nui::SectionLabel(Loc[LocKey_Items_Large]);

    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    Nui::ExpandButton(ConstHash(L"it_spawnList"), Loc[LocKey_Spawn], 300_px, []()
    {
        const bool en = S->IsInGame && !S->IsClient;

        float w = Gui::GetContentRegionAvail().X;
        Gui::BeginContainer(__LINE__, {.W = w, .H = 400_px, .Clip = true, .ScrollY = true, .Style = {.TrackWidth = 15_px, .ThumbPadding = 3_px, .TrackCol = 0x161616FF, .ThumbCol = 0x242424FF, .ThumbHovCol = 0x242424FF, .ThumbActiveCol = 0x242424FF}});
        Gui::BeginVertical();

        for (usize i = 0; i < S->ItemsPool.Size(); ++i)
        {
            Nui::SetNextItemEnabled(en);
            if (Nui::Button(ConstHash(L"it_item") + i * 347, (S->ItemsPool.begin() + i)->key))
                SpawnItem((S->ItemsPool.begin() + i)->value);
        }

        Gui::EndVertical();
        Gui::EndContainer();
    });

    S->InfBattery &= !S->IsClient;
    Nui::SetNextItemEnabled(!S->IsClient);
    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    Nui::Toggle(ConstHash(L"it_maxBattery"), Loc[LocKey_MaxBattery], S->InfBattery);

    Nui::Toggle(ConstHash(L"it_laser"), Loc[LocKey_LaserCrosshairs], S->UseLaser);

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Окно "Уровень": фильтр карт, прогресс и переход на следующий уровень
// ----------------------------------------------------------------------------
static void WindowLevel()
{
    Nui::BeginWindow(kIdLevel, 308_px, Loc[LocKey_Level_Small]);

    Nui::SectionLabel(Loc[LocKey_Level_Large]);

    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    Nui::ExpandButton(ConstHash(L"lv_mapFilter"), Loc[LocKey_MapFilter], 260_px, []()
    {
        const bool en = !S->IsClient;

        int allowed = 0;
        for (auto& b : S->LevelBans)
        {
            b.Allowed |= S->IsClient;
            allowed += b.Allowed;
        }

        for (auto& b : S->LevelBans)
        {
            Nui::SetNextItemEnabled(en && (!b.Allowed || allowed > 1));
            if (Nui::Toggle(Hash(b.Name), b.Name, b.Allowed))
                allowed = b.Allowed ? allowed + 1 : allowed - 1;
        }
    });

    Nui::Separator();

    RunManager manager = RunManager::instance();

    ::WStringBuilder<32> sb{};

    Nui::SetNextItemEnabled(manager && !S->IsClient && S->IsInGame);
    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);

    if (manager)
    {
        f32 completed = (f32)manager.levelsCompleted();
        const f32 completedBefore = completed;
        sb.AppendF(L"%d", (i32)Round(completed));
        Nui::Scrubber(ConstHash(L"lv_completed"), Loc[LocKey_Completed], sb.View(), completed, 0.f, 99999.f, 0.05f);
        if (completed != completedBefore)
            manager.levelsCompleted() = (i32)Round(completed);
    }
    else
    {
        f32 completed = 0.f;
        Nui::Scrubber(ConstHash(L"lv_completed"), Loc[LocKey_Completed], L"?", completed, 0.f, 99999.f, 0.05f);
    }

    Nui::SetNextItemEnabled(S->IsInGame && !S->IsClient);
    Nui::SetNextItemHint(Loc[LocKey_SoloOrHost]);
    if (Nui::Button(ConstHash(L"lv_nextLevel"), Loc[LocKey_GoNextLevel]))
    {
        if (RunManager run = RunManager::instance())
            run.ChangeLevel(true, false);
    }

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Окно "Разное": грузовик, косметика и прочее
// ----------------------------------------------------------------------------
static void WindowMisc()
{
    Nui::BeginWindow(kIdMisc, 308_px, Loc[LocKey_Miscellaneous_Small]);

    Nui::SectionLabel(Loc[LocKey_Truck]);
    Nui::Toggle(ConstHash(L"mi_truckEsp"), Loc[LocKey_DisplayThroughWalls], S->TruckEsp);

    PlayerAvatar avatar = PlayerAvatar::instance();
    Nui::SetNextItemEnabled(S->IsInGame);
    if (Nui::Button(ConstHash(L"mi_truckTp"), Loc[LocKey_TeleportInto]))
    {
        if (avatar && !avatar.deadSet())
        {
            auto playerTransform = avatar.playerTransform();
            auto spawnPoint = TruckSafetySpawnPoint::instance();
            if (playerTransform && spawnPoint)
                playerTransform.SetPosition(spawnPoint.GetTransform().GetPosition());
        }
    }

    Nui::Separator();

    Nui::SectionLabel(Loc[LocKey_Cosmetics]);
    Nui::Toggle(ConstHash(L"mi_cosmetics"), Loc[LocKey_AllUnlocked], S->CosmeticsUnlocked);
    Nui::Toggle(ConstHash(L"mi_boxesEsp"), Loc[LocKey_BoxesEsp], S->CosmeticBoxesEsp);

    Nui::Separator();

    Nui::SectionLabel(Loc[LocKey_Miscellaneous_Large]);
    Nui::Toggle(ConstHash(L"mi_headBattery"), Loc[LocKey_DeadHeadMaxBattery], S->MaxHeadBattery);

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Окно "Настройки": язык и клавиша меню
// ----------------------------------------------------------------------------
static void WindowSettings()
{
    Nui::BeginWindow(kIdSettings, 308_px, Loc[LocKey_Settings]);

    Gui::Space(5_px);

    if (Nui::Button2(ConstHash(L"se_language"), L"", Loc[LocKey_Language], S->Lang == 0 ? L"English" : (S->Lang == 1 ? L"Русский" : L"中國人")))
        S->Lang = (S->Lang + 1) % Lang::Lang_Count;

    if (Nui::Button2(__LINE__, L"", Loc[LocKey_Theme], S->DarkTheme ? Loc[LocKey_Dark] : Loc[LocKey_Light]))
    {
        S->DarkTheme = !S->DarkTheme;
        Nui::SetTheme(S->DarkTheme);
    }

    Nui::Hotkey(ConstHash(L"se_openClose"), Loc[LocKey_OpenCloseOverlay], S->VkOpenClose);

    Nui::EndWindow();
}

// ----------------------------------------------------------------------------
// Точка входа оверлея
// ----------------------------------------------------------------------------
void DrawMenu()
{
    Loc = g_LocDict[S->Lang];

    if (!s_Inited)
        InitMenu();

    S->IgnoreCursorLock = true;
    Core::BeginFrame();
    S->IgnoreCursorLock = false;
    Cursor::SetType(CursorType::Arrow);

    // ESP рисуем до анимации прозрачности, чтобы он не зависел от меню
    Gui::SetGlobalAlpha(1.f);
    RenderEsp();

    static f32 s_TargetAlpha = 1.f;
    static f32 s_Alpha       = 0.f;

    if (Nui::IsKeyJustDown(__LINE__, S->VkOpenClose))
    {
        ::PostMessageW(S->Hwnd, WM_USER, 0, 0);
        s_TargetAlpha = (s_TargetAlpha > 0.5f) ? 0.f : 1.f;
    }

    const f32 speed = 12.5f; // ~0.08 сек на полное открытие/закрытие
    const f32 step  = speed * Time::Delta();

    if (s_Alpha < s_TargetAlpha)      s_Alpha = Min(s_Alpha + step, s_TargetAlpha);
    else if (s_Alpha > s_TargetAlpha) s_Alpha = Max(s_Alpha - step, s_TargetAlpha);

    Gui::SetGlobalAlpha(s_Alpha * s_Alpha);

    if (s_Alpha > 0.f)
    {
        Nui::BeginOverlay();
        Nui::NavBar();

        if (Nui::WindowOpen(kIdStats))     WindowStats();
        if (Nui::WindowOpen(kIdPowerups))  WindowPowerups();
        if (Nui::WindowOpen(kIdVision))    WindowVision();
        if (Nui::WindowOpen(kIdPlayers))   WindowPlayers();
        if (Nui::WindowOpen(kIdEnemies))   WindowEnemies();
        if (Nui::WindowOpen(kIdValuables)) WindowValuables();
        if (Nui::WindowOpen(kIdItems))     WindowItems();
        if (Nui::WindowOpen(kIdLevel))     WindowLevel();
        if (Nui::WindowOpen(kIdMisc))      WindowMisc();
        if (Nui::WindowOpen(kIdSettings))  WindowSettings();

        Nui::EndOverlay();
    }

    Core::EndFrame();
}






