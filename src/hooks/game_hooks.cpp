#include "../pch.h"

#include "../storage.h"
#include "../resources/bundle.h"
#include "haxsdk/unity/modules/unity_core.h"
#include "haxsdk/unity/modules/unity_mscorlib.h"
#include "src/game_classes_decl.h"

#include <algorithm>

static void Hooked_EventSystem_Update(Unity::EventSystem __this);
static void Hooked_PlayerHealth_Hurt(PlayerHealth __this, int damage, bool savingGrace, int enemyIndex);
static void Hooked_PlayerAvatar_PlayerDeath(PlayerAvatar __this, int enemyIndex);
static void Hooked_PlayerController_FixedUpdate(PlayerController __this);
static void Hooked_PlayerController_Update(PlayerController __this);
static void Hooked_PlayerTumble_TumbleRequest(PlayerTumble __this, bool isTumbling, bool playerInput);
static void Hooked_FlashlightController_Update(FlashlightController __this);
static void Hooked_ItemUpgrade_Update(ItemUpgrade __this);
static void Hooked_ItemHealthPack_Update(ItemHealthPack __this);
static void Hooked_UpdateLoop();
static void Hooked_PhysGrabObject_PhysicsGrabbingManipulation(PhysGrabObject __this);
static void Hooked_PostProcessLayer_BuildCommandBuffers(Unity::PostProcessLayer __this);
static void Hooked_PlayerAvatarVisuals_Update(PlayerAvatarVisuals __this);
static void Hooked_PhysGrabber_PhysGrabLogic(PhysGrabber __this);
static void Hooked_PhysGrabber_RayCheck(PhysGrabber __this, bool grab);
static bool Hooked_Physics_Raycast(void* v1, void* v2, void* v3, float maxDistance, int v5, int v6);
static void Hooked_PhysGrabObjectImpactDetector_Break(PhysGrabObjectImpactDetector __this, float a1, void* a2, int a3, bool a4);
static void Hooked_PhysGrabObjectImpactDetector_DestroyObject(PhysGrabObjectImpactDetector __this, bool a1);
static bool Hooked_PhotonNetwork_IsMasterClient();
static void Hooked_ItemBattery_Update(ItemBattery __this);
static void Hooked_Camera_FireOnPreRender(Unity::Camera __this);
static void Hooked_ItemGun_Update(ItemGun __this);
static void Hooked_RunManager_SetRunLevel(RunManager __this);
static void Hooked_PhysGrabber_PhysGrabOverCharge(PhysGrabber __this, float _amount, float _multiplier);
static void Hooked_SpectateCamera_HeadEnergyLogic(SpectateCamera __this);
static void Hooked_PostLateUpdateLoop();
static void Hooked_PresentAfterDrawLoop();
static void Hooked_EnemyRigidbody_FixedUpdate(EnemyRigidbody __this);
static bool Hooked_List_Contains(void* __this, int val);
static void Hooked_RefreshScrollContent(void* __this);
static bool Hooked_CosmeticEquip(void* __this, void* a1, bool a2);
static void Hooked_MenuElementCosmeticButton_Start(void* __this);
static void Hooked_SwitchLocale(void* __this, void* a1, bool a2);
static void Hooked_ValuableDirector_Awake(void* __this);

static ::Optional<EnemyEspData>     ParseEnemyEspData(Enemy enemy);
static ::Optional<ValuableEspData>  ParseValuableEspData(ValuableObject obj);
static ::Optional<ExtrPointEspData> ParseExtrPointEspData(Unity::GameObject obj);
static ::Optional<TruckEspData>     ParseTruckEspData(TruckSafetySpawnPoint truck);
static ::Optional<PlayerEspData>    ParsePlayerEspData(PlayerAvatar avatar);
static ::Optional<CosmeticBoxEspData> ParseCosmeticBoxEspData(CosmeticWorldObject box);

static bool IsInGame();
static void* GetPlayerLoopPtr(System::Type type, System::Type subType);
static void Heal(PhysGrabObjectImpactDetector obj, float value);
static void SpawnItem(Item item);
static void SpawnCosmeticBox(int rarity);
static void ParseEnemies();
static void ParseItems();
static void ParseLevels();
static void DrawPlayerChams(PlayerAvatar player, Unity::CommandBuffer cb, Unity::Material aliveMat, Unity::Material deadMat);

static decltype(&Hooked_EventSystem_Update) Orig_EventSystem_Update;
static decltype(&Hooked_PlayerHealth_Hurt) Orig_PlayerHealth_Hurt;
static decltype(&Hooked_PlayerAvatar_PlayerDeath) Orig_PlayerAvatar_PlayerDeath;
static decltype(&Hooked_PlayerController_FixedUpdate) Orig_PlayerController_FixedUpdate;
static decltype(&Hooked_PlayerController_Update) Orig_PlayerController_Update;
static decltype(&Hooked_PlayerTumble_TumbleRequest) Orig_PlayerTumble_TumbleRequest;
static decltype(&Hooked_FlashlightController_Update) Orig_FlashlightController_Update;
static decltype(&Hooked_ItemUpgrade_Update) Orig_ItemUpgrade_Update;
static decltype(&Hooked_ItemHealthPack_Update) Orig_ItemHealthPack_Update;
static decltype(&Hooked_UpdateLoop) Orig_UpdateLoop;
static decltype(&Hooked_PhysGrabObject_PhysicsGrabbingManipulation) Orig_PhysGrabObject_PhysicsGrabbingManipulation;
static decltype(&Hooked_PostProcessLayer_BuildCommandBuffers) Orig_PostProcessLayer_BuildCommandBuffers;
static decltype(&Hooked_PlayerAvatarVisuals_Update) Orig_PlayerAvatarVisuals_Update;
static decltype(&Hooked_PhysGrabber_PhysGrabLogic) Orig_PhysGrabber_PhysGrabLogic;
static decltype(&Hooked_PhysGrabber_RayCheck) Orig_PhysGrabber_RayCheck;
static decltype(&Hooked_Physics_Raycast) Orig_Physics_Raycast;
static decltype(&Hooked_PhysGrabObjectImpactDetector_Break) Orig_PhysGrabObjectImpactDetector_Break;
static decltype(&Hooked_PhysGrabObjectImpactDetector_DestroyObject) Orig_PhysGrabObjectImpactDetector_DestroyObject;
static decltype(&Hooked_PhotonNetwork_IsMasterClient) Orig_PhotonNetwork_IsMasterClient;
static decltype(&Hooked_ItemBattery_Update) Orig_ItemBattery_Update;
static decltype(&Hooked_Camera_FireOnPreRender) Orig_Camera_FireOnPreRender;
static decltype(&Hooked_ItemGun_Update) Orig_ItemGun_Update;
static decltype(&Hooked_RunManager_SetRunLevel) Orig_RunManager_SetRunLevel;
static decltype(&Hooked_PhysGrabber_PhysGrabOverCharge) Orig_PhysGrabber_PhysGrabOverCharge;
static decltype(&Hooked_SpectateCamera_HeadEnergyLogic) Orig_SpectateCamera_HeadEnergyLogic;
static decltype(&Hooked_PostLateUpdateLoop) Orig_PostLateUpdateLoop;
static decltype(&Hooked_PresentAfterDrawLoop) Orig_PresentAfterDrawLoop;
static decltype(&Hooked_EnemyRigidbody_FixedUpdate) Orig_EnemyRigidbody_FixedUpdate;
static decltype(&Hooked_List_Contains) Orig_List_Contains;
static decltype(&Hooked_RefreshScrollContent) Orig_RefreshScrollContent;
static decltype(&Hooked_CosmeticEquip) Orig_CosmeticEquip;
static decltype(&Hooked_MenuElementCosmeticButton_Start) Orig_MenuElementCosmeticButton_Start;
static decltype(&Hooked_SwitchLocale) Orig_SwitchLocale;
static decltype(&Hooked_ValuableDirector_Awake) Orig_ValuableDirector_Awake;

static bool g_FakeContains;
static ::Vector<void*> g_Hooks;

static void MakeHook(void* ptr, void* detour, void*& out)
{
    HookStatus res = Hook::Create(ptr, detour, &out);
    HAX_PANIC(res == HookStatus::OK, L"%d", (int)res);
    Hook::QueueEnable(out);
    g_Hooks.PushBack(out);
}

void HookGameFuncs()
{
    MakeHook(::EventSystem::s_Update.Address, Hooked_EventSystem_Update, *(void**)&Orig_EventSystem_Update);
    MakeHook(PlayerHealth::s_Hurt.Address, Hooked_PlayerHealth_Hurt, *(void**)&Orig_PlayerHealth_Hurt);
    MakeHook(PlayerAvatar::s_PlayerDeath.Address, Hooked_PlayerAvatar_PlayerDeath, *(void**)&Orig_PlayerAvatar_PlayerDeath);
    MakeHook(PlayerController::s_FixedUpdate.Address, Hooked_PlayerController_FixedUpdate, *(void**)&Orig_PlayerController_FixedUpdate);
    MakeHook(PlayerController::s_Update.Address, Hooked_PlayerController_Update, *(void**)&Orig_PlayerController_Update);
    MakeHook(PlayerTumble::s_TumbleRequest.Address, Hooked_PlayerTumble_TumbleRequest, *(void**)&Orig_PlayerTumble_TumbleRequest);
    MakeHook(FlashlightController::s_Update.Address, Hooked_FlashlightController_Update, *(void**)&Orig_FlashlightController_Update);
    MakeHook(ItemUpgrade::s_Update.Address, Hooked_ItemUpgrade_Update, *(void**)&Orig_ItemUpgrade_Update);
    MakeHook(ItemHealthPack::s_Update.Address, Hooked_ItemHealthPack_Update, *(void**)&Orig_ItemHealthPack_Update);
    //Hook(UpdateLoop::s_UpdateLoop.Address, Hooked_UpdateLoop, *(void**)&Orig_UpdateLoop); // Без класса, имя продублировано
    MakeHook(PhysGrabObject::s_PhysicsGrabbingManipulation.Address, Hooked_PhysGrabObject_PhysicsGrabbingManipulation, *(void**)&Orig_PhysGrabObject_PhysicsGrabbingManipulation);
    MakeHook(::PostProcessLayer::s_BuildCommandBuffers.Address, Hooked_PostProcessLayer_BuildCommandBuffers, *(void**)&Orig_PostProcessLayer_BuildCommandBuffers);
    MakeHook(PlayerAvatarVisuals::s_Update.Address, Hooked_PlayerAvatarVisuals_Update, *(void**)&Orig_PlayerAvatarVisuals_Update);
    MakeHook(PhysGrabber::s_PhysGrabLogic.Address, Hooked_PhysGrabber_PhysGrabLogic, *(void**)&Orig_PhysGrabber_PhysGrabLogic);
    MakeHook(PhysGrabber::s_RayCheck.Address, Hooked_PhysGrabber_RayCheck, *(void**)&Orig_PhysGrabber_RayCheck);
    MakeHook(::Physics::s_Raycast.Address, Hooked_Physics_Raycast, *(void**)&Orig_Physics_Raycast);
    MakeHook(PhysGrabObjectImpactDetector::s_Break.Address, Hooked_PhysGrabObjectImpactDetector_Break, *(void**)&Orig_PhysGrabObjectImpactDetector_Break);
    MakeHook(PhysGrabObjectImpactDetector::s_DestroyObject.Address, Hooked_PhysGrabObjectImpactDetector_DestroyObject, *(void**)&Orig_PhysGrabObjectImpactDetector_DestroyObject);
    MakeHook(ItemBattery::s_Update.Address, Hooked_ItemBattery_Update, *(void**)&Orig_ItemBattery_Update);
    MakeHook(::Camera::s_FireOnPreRender.Address, Hooked_Camera_FireOnPreRender, *(void**)&Orig_Camera_FireOnPreRender);
    MakeHook(ItemGun::s_Update.Address, Hooked_ItemGun_Update, *(void**)&Orig_ItemGun_Update);
    MakeHook(RunManager::s_SetRunLevel.Address, Hooked_RunManager_SetRunLevel, *(void**)&Orig_RunManager_SetRunLevel);
    MakeHook(PhysGrabber::s_PhysGrabOverCharge.Address, Hooked_PhysGrabber_PhysGrabOverCharge, *(void**)&Orig_PhysGrabber_PhysGrabOverCharge);
    MakeHook(SpectateCamera::s_HeadEnergyLogic.Address, Hooked_SpectateCamera_HeadEnergyLogic, *(void**)&Orig_SpectateCamera_HeadEnergyLogic);
    //Hook(PostLateUpdateLoop::s_PostLateUpdateLoop.Address, Hooked_PostLateUpdateLoop, *(void**)&Orig_PostLateUpdateLoop); // Без класса
    //Hook(PresentAfterDrawLoop::s_PresentAfterDrawLoop.Address, Hooked_PresentAfterDrawLoop, *(void**)&Orig_PresentAfterDrawLoop); // Без класса
    MakeHook(EnemyRigidbody::s_FixedUpdate.Address, Hooked_EnemyRigidbody_FixedUpdate, *(void**)&Orig_EnemyRigidbody_FixedUpdate);
    MakeHook(MenuElementCosmeticButton::s_Start.Address, Hooked_MenuElementCosmeticButton_Start, *(void**)&Orig_MenuElementCosmeticButton_Start);
    MakeHook(MenuPageCosmetics::s_RefreshScrollContent.Address, Hooked_RefreshScrollContent, *(void**)&Orig_RefreshScrollContent);
    MakeHook(MetaManager::s_CosmeticEquip.Address, Hooked_CosmeticEquip, *(void**)&Orig_CosmeticEquip);
    MakeHook(LocalizationManager::s_SwitchLocale.Address, Hooked_SwitchLocale, *(void**)&Orig_SwitchLocale);
    MakeHook(ValuableDirector::s_Awake.Address, Hooked_ValuableDirector_Awake, *(void**)&Orig_ValuableDirector_Awake);

    Hook::ApplyQueued();
}

void UnhookGameFuncs()
{
    for (void* ptr : g_Hooks)
        Hook::QueueDisable(ptr);

    Hook::ApplyQueued();
}

static void Hooked_EventSystem_Update(Unity::EventSystem __this)
{
    try
    {
        if (__this != Unity::EventSystem::GetCurrent())
            return;

        PlayerAvatar avatar = PlayerAvatar::instance();
        PlayerHealth health = avatar ? avatar.playerHealth() : nullptr;

        S->IsClient = !SemiFunc::IsMasterClientOrSingleplayer();
        S->IsInGame = IsInGame();
        S->Avatar = PlayerAvatar::instance();
        S->Health = S->Avatar ? S->Avatar.playerHealth() : null;
        S->Chat = S->Avatar ? S->Avatar.voiceChat() : null;
        S->RoundDir = RoundDirector::instance();

        if (S->EnemiesPool.Empty())
            ParseEnemies();

        if (S->ItemsPool.Empty())
            ParseItems();

        if (S->LevelBans.Empty())
            ParseLevels();

        static bool s_PlayerLoopHooked;
        if (!s_PlayerLoopHooked)
        {
            s_PlayerLoopHooked = true;

            void* postLateUpdatePtr = GetPlayerLoopPtr(Unity::PlayerLoop::PostLateUpdate::typeof(), Unity::PlayerLoop::PlayerSendFrameStarted::typeof());
            wprintf(L"PostLateUpdate ptr = %p", postLateUpdatePtr);
            MakeHook(postLateUpdatePtr, Hooked_PostLateUpdateLoop, *(void**)&Orig_PostLateUpdateLoop);

            void* updatePtr = GetPlayerLoopPtr(Unity::PlayerLoop::Update::typeof(), Unity::PlayerLoop::ScriptRunBehaviourUpdate::typeof());
            wprintf(L"Update ptr = %p", updatePtr);
            MakeHook(updatePtr, Hooked_UpdateLoop, *(void**)&Orig_UpdateLoop);

            void* presentAfterDrawPtr = GetPlayerLoopPtr(Unity::PlayerLoop::PostLateUpdate::typeof(), Unity::PlayerLoop::PresentAfterDraw::typeof());
            wprintf(L"PresentAfterDraw ptr = %p", updatePtr);
            MakeHook(presentAfterDrawPtr, Hooked_PresentAfterDrawLoop, *(void**)&Orig_PresentAfterDrawLoop);

            void* ptr = System::List<System::Int32>::typeof().GetMethod(ConstHash("Contains"), "System.Boolean(System.Int32)", true).GetAddress();
            wprintf(L"List<int>.Contains ptr = %p", ptr);
            MakeHook(ptr, Hooked_List_Contains, *(void**)&Orig_List_Contains);

            Hook::ApplyQueued();
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex.Message();
        Log::Error(L"%d: %ls", __LINE__, message != null ? message.ToString().GetRawStringData() : L"Exception without message");
    }

    Orig_EventSystem_Update(__this);
}

static void Hooked_PlayerHealth_Hurt(PlayerHealth __this, int damage, bool savingGrace, int enemyIndex)
{
    if (S->Godmode)
        return;

    Orig_PlayerHealth_Hurt(__this, damage, savingGrace, enemyIndex);
}

static void Hooked_PlayerAvatar_PlayerDeath(PlayerAvatar __this, int enemyIndex)
{
    if (S->Godmode && __this && __this.isLocal())
        return;

    Orig_PlayerAvatar_PlayerDeath(__this, enemyIndex);
}

static void Hooked_PlayerController_FixedUpdate(PlayerController __this)
{
    if (__this == null)
    {
        Orig_PlayerController_FixedUpdate(__this);
        return;
    }

    try
    {
        float& walkSpeed = __this.MoveSpeed();
        float& sprintSpeed = __this.SprintSpeed();
        float& crouchSpeed = __this.CrouchSpeed();

        float backup[3] = { walkSpeed, sprintSpeed, crouchSpeed };

        if (S->InfStamina)
            __this.EnergyCurrent() = __this.EnergyStart();

        walkSpeed *= (float)S->WalkingSpeed;
        sprintSpeed *= (float)S->SprintSpeed;
        crouchSpeed *= (float)S->CrouchSpeed;

        Orig_PlayerController_FixedUpdate(__this);

        walkSpeed = backup[0];
        sprintSpeed = backup[1];
        crouchSpeed = backup[2];
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");

        Orig_PlayerController_FixedUpdate(__this);
    }
}

static void Hooked_PlayerController_Update(PlayerController __this)
{
    if (__this == null)
    {
        Orig_PlayerController_Update(__this);
        return;
    }

    int& jumps = __this.JumpExtra();
    int cachedJumps = jumps;
    if (S->InfJumps)
        jumps = 9999;

    Orig_PlayerController_Update(__this);

    jumps = cachedJumps;
}

static void Hooked_PlayerTumble_TumbleRequest(PlayerTumble __this, bool isTumbling, bool playerInput)
{
    if (S->NoTumble && !playerInput && __this != null)
    {
        PlayerAvatar avatar = __this.playerAvatar();
        if (avatar != null && avatar.isLocal())
            return;
    }

    Orig_PlayerTumble_TumbleRequest(__this, isTumbling, playerInput);
}

static void Hooked_FlashlightController_Update(FlashlightController __this)
{
    if (__this == null)
    {
        Orig_FlashlightController_Update(__this);
        return;
    }

    try
    {
        PlayerAvatar avatar = PlayerAvatar::instance();

        bool wasCrouching = false;
        if (S->FlashInCrouch && avatar != null)
        {
            wasCrouching = avatar.isCrouching();
            avatar.isCrouching() = false;
        }

        Orig_FlashlightController_Update(__this);

        if (S->FlashInCrouch && avatar != null)
            avatar.isCrouching() = wasCrouching;

        Unity::Light spotLight = __this.spotlight();
        if (spotLight != null)
        {
            if ((float)S->FlashAngle != spotLight.GetSpotAngle())
                spotLight.SetSpotAngle((float)S->FlashAngle);

            spotLight.SetIntensity(spotLight.GetIntensity() * (S->FlashIntensity / 10.f));
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");

        Orig_FlashlightController_Update(__this);
    }
}

static UpgradeData* GetUpgradeInfoFromName(System::String name)
{
    if (name == null)
        return nullptr;

    for (int i = 0; i < (int)UpgradeType::N; ++i)
    {
        if (name.ToHaxView().EndsWith(S->UpgradesData[i].InternalNameEnd))
            return &S->UpgradesData[i];
    }
    return nullptr;
}

static void Hooked_ItemUpgrade_Update(ItemUpgrade __this)
{
    if (__this == null)
    {
        Orig_ItemUpgrade_Update(__this);
        return;
    }

    try
    {
        S->Upgrades.PushBack(__this);

        if (S->AutoUseUpgrs)
        {
            auto attrs = __this.itemAttributes();
            UpgradeData* data = attrs != null ? GetUpgradeInfoFromName(attrs.itemAssetName()) : nullptr;
            if (data != nullptr && data->AutoUse)
            {
                ItemToggle toggle = __this.itemToggle();
                auto pv = __this.photonView();
                if (toggle != null && pv != null)
                {
                    toggle.photonView() = pv;
                    toggle.ToggleItem(true, SemiFunc::PhotonViewIDPlayerAvatarLocal());
                }
            }
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
    }

    Orig_ItemUpgrade_Update(__this);
}

static void Hooked_ItemHealthPack_Update(ItemHealthPack __this)
{
    if (__this != null)
    {
        RunManager manager = RunManager::instance();
        if (manager != null && !manager.levelIsShop())
            S->Aids.PushBack(__this);
    }

    Orig_ItemHealthPack_Update(__this);
}

static void Hooked_UpdateLoop()
{
    S->Upgrades.Clear();
    S->Aids.Clear();

    Orig_UpdateLoop();
}

static void SetThirdPerson()
{
    static System::String playerTag = null;
    if (playerTag == null)
    {
        playerTag = System::String::New("Player");
        System::GCHandle::Alloc(playerTag, true);
    }

    PlayerAvatar avatar = PlayerAvatar::instance();
    if (avatar == null)
        return;

    Unity::Transform normalTransformPivot = avatar.spectatePoint();
    if (normalTransformPivot == null)
        return;

    Unity::Camera mainCamera = SemiFunc::MainCamera();
    if (mainCamera == null)
        return;

    float dist = 3.f;
    static int layerMask = SemiFunc::LayerMaskGetVisionObstruct();
    auto hits = Unity::Physics::SphereCastAll(normalTransformPivot.GetPosition(), 0.1f, normalTransformPivot.GetForward() * -1.f, 3.f, layerMask);
    auto mapController = avatar.mapToolController();
    bool isMapOpen = mapController != null && mapController.Active();
    if (hits != null && !isMapOpen)
    {
        for (Unity::RaycastHit& hit : hits)
        {
            Unity::Transform transform = hit.GetTransform();
            if (transform == null)
                continue;

            if (transform.GetComponent<PlayerHealthGrab>() == null && !transform.GetGameObject().CompareTag(playerTag) && transform.GetComponent<PlayerTumble>() == null && transform.GetComponent<EnemyRigidbody>() == null)
                dist = ::Min(::Max(1.f, hit.m_Distance), 3.f);
        }
    }
    else if (isMapOpen)
        dist = 1.f;

    mainCamera.GetTransform().SetLocalPosition(Unity::Vector3(0.f, 0.f, -dist));
}

static bool ShouldDrawEsp()
{
    MenuManager menu = MenuManager::instance();
    return S->IsInGame && menu != null && menu.currentMenuPage() == null;
}

extern void DrawMenu();
static float prevPlane;
static float prevFov;
static void Hooked_PostLateUpdateLoop()
{
    if (S->Shutdown)
    {
        if (Core::Inited())
        {
            Ini::Save();
            Core::Shutdown();

            if (S->Bundle != null)
                S->Bundle.Unload(true);
        }
    }
    else
    {
        if (!Core::Inited())
        {
            Core::Init(S->Hwnd);

            {
                Span<const u8> ptr = {bundle, ARRAYSIZE(bundle)};
                auto bundleRaw = System::Array<System::Char>::CreateInstance(ptr.Size());
                if (bundleRaw != null)
                {
                    memcpy(bundleRaw.begin(), ptr.Data(), ptr.Size());
                    S->Bundle = Unity::AssetBundle::LoadFromMemory(bundleRaw);
                    if (S->Bundle != null)
                    {
                        S->Bundle.SetHideFlags(Unity::HideFlags::DontUnloadUnusedAsset);
                        Log::Debug(L"Bundle loaded");
                    }
                }
            }

            if (S->Bundle != null)
            {
                auto shader = As<Unity::Shader>(S->Bundle.LoadAsset(System::String::New("assets/myshader.shader"), Unity::Shader::typeof()));
                if (shader != null)
                {
                    S->ItemsChamsMat = Unity::Material::New(shader);
                    if (S->ItemsChamsMat != null)
                    {
                        S->ItemsChamsMat.SetHideFlags(Unity::HideFlags::DontUnloadUnusedAsset);
                        S->ItemsChamsMat.SetColor(Unity::Color(1.f, 1.f, 0.9f, 1.f));
                        System::GCHandle::Alloc(S->ItemsChamsMat, true);
                        Log::Debug(L"Items chams mat loaded");
                    }

                    S->PlayerChamsMat = Unity::Material::New(shader);
                    if (S->PlayerChamsMat != null)
                    {
                        S->PlayerChamsMat.SetHideFlags(Unity::HideFlags::DontUnloadUnusedAsset);
                        S->PlayerChamsMat.SetColor(Unity::Color::green());
                        System::GCHandle::Alloc(S->PlayerChamsMat, true);
                        Log::Debug(L"Player chams mat loaded");
                    }

                    S->HeadChamsMat = Unity::Material::New(shader);
                    if (S->HeadChamsMat != null)
                    {
                        S->HeadChamsMat.SetHideFlags(Unity::HideFlags::DontUnloadUnusedAsset);
                        S->HeadChamsMat.SetColor(Unity::Color(0x54 / 255.f, 0x54 / 255.f, 0x54 / 255.f, 1.f));
                        System::GCHandle::Alloc(S->HeadChamsMat, true);
                        Log::Debug(L"Head chams mat loaded");
                    }
                }
            }

            {
                S->CommandBuffer = Unity::CommandBuffer::New();
                if (S->CommandBuffer != null)
                    System::GCHandle::Alloc(S->CommandBuffer, true);
            }
        }

        DrawMenu();
    }

    if (!S->Shutdown)
    {
        try
        {
            Unity::Camera mainCam = SemiFunc::MainCamera();
            PlayerAvatar avatar = PlayerAvatar::instance();
            if (mainCam != null && S->IsInGame && avatar != null)
            {
                if (S->BetterVision)
                {
                    prevPlane = mainCam.GetFarClipPlane();
                    if (prevPlane < 32.f)
                        mainCam.SetFarClipPlane(32.f);
                }

                prevFov = mainCam.GetFieldOfView();
                if (prevFov < (float)S->Fov)
                    mainCam.SetFieldOfView((float)S->Fov);

                if (S->ThirdPerson && SpectateCamera::instance() == null)
                    SetThirdPerson();

                if (ShouldDrawEsp())
                {
                    S->PixelHeight = (float)mainCam.GetPixelHeight();
                    S->PixelWidth = (float)mainCam.GetPixelWidth();
                    S->ScreenHeight = (float)Unity::Screen::GetHeight();
                    S->ScreenWidth = (float)Unity::Screen::GetWidth();

                    if (S->EnemiesEsp)
                    {
                        auto& back = S->EnemiesEspBuffer;
                        back.Clear();
                        if (EnemyDirector dir = EnemyDirector::instance(); dir != null)
                        {
                            if (auto list = dir.enemiesSpawned(); list != null)
                            {
                                for (EnemyParent parent : list)
                                {
                                    if (parent == null)
                                        continue;

                                    Enemy enemy = parent.enemy();
                                    if (enemy != null && parent.Spawned())
                                    {
                                        ::Optional<EnemyEspData> data = ParseEnemyEspData(enemy);
                                        if (data.HasValue())
                                            back.PushBack(*data);
                                    }
                                }
                            }
                        }
                    }

                    if (S->ValuablesEsp)
                    {
                        auto& back = S->ValuablesEspBuffer;
                        back.Clear();
                        if (ValuableDirector dir = ValuableDirector::instance(); dir != null)
                        {
                            if (auto list = dir.valuableList(); list != null)
                            {
                                for (ValuableObject obj : list)
                                {
                                    if (obj == null)
                                        continue;

                                    ::Optional<ValuableEspData> data = ParseValuableEspData(obj);
                                    if (data.HasValue())
                                        back.PushBack(*data);
                                }
                            }
                        }
                    }

                    if (S->ExtrPointsEsp)
                    {
                        auto& back = S->ExtrPointsEspBuffer;
                        back.Clear();
                        if (RoundDirector dir = RoundDirector::instance(); dir != null)
                        {
                            if (auto list = dir.extractionPointList(); list != null)
                            {
                                for (Unity::GameObject go : list)
                                {
                                    if (go == null)
                                        continue;

                                    ::Optional<ExtrPointEspData> data = ParseExtrPointEspData(go);
                                    if (data.HasValue())
                                        back.PushBack(*data);
                                }
                            }
                        }
                    }

                    if (S->TruckEsp)
                    {
                        auto& back = S->TruckEspBuffer;
                        back.Clear();
                        if (TruckSafetySpawnPoint truck = TruckSafetySpawnPoint::instance(); truck != null)
                        {
                            ::Optional<TruckEspData> data = ParseTruckEspData(truck);
                            if (data.HasValue())
                                back.PushBack(*data);
                        }
                    }

                    if (S->PlayersEsp)
                    {
                        auto& back = S->PlayersEspBuffer;
                        back.Clear();
                        if (GameDirector dir = GameDirector::instance(); dir != null)
                        {
                            if (auto list = dir.PlayerList(); list != null)
                            {
                                for (PlayerAvatar player : list)
                                {
                                    if (player == null)
                                        continue;

                                    ::Optional<PlayerEspData> data = ParsePlayerEspData(player);
                                    if (data.HasValue())
                                        back.PushBack(*data);
                                }
                            }
                        }
                    }

                    if (S->CosmeticBoxesEsp)
                    {
                        auto& back = S->CosmeticBoxesEspBuffer;
                        back.Clear();
                        if (RoundDirector dir = RoundDirector::instance(); dir != null)
                        {
                            if (auto list = dir.cosmeticWorldObjects(); list != null)
                            {
                                for (CosmeticWorldObject box : list)
                                {
                                    if (box == null)
                                        continue;

                                    ::Optional<CosmeticBoxEspData> data = ParseCosmeticBoxEspData(box);
                                    if (data.HasValue())
                                        back.PushBack(*data);
                                }
                            }
                        }
                    }
                }
            }
        }
        catch (System::Exception& ex)
        {
            System::String message = ex != null ? ex.Message() : null;
            System::String str = message != null ? message.ToString() : null;
            Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
        }
    }

    Orig_PostLateUpdateLoop();
}

static void Hooked_PresentAfterDrawLoop()
{
    if (!S->Shutdown)
    {
        try
        {
            Unity::Camera mainCam = SemiFunc::MainCamera();
            if (mainCam != null && S->IsInGame)
            {
                if (S->BetterVision)
                    mainCam.SetFarClipPlane(prevPlane);

                mainCam.SetFieldOfView(prevFov);

                if (S->ThirdPerson && SpectateCamera::instance() == null)
                    mainCam.GetTransform().SetLocalPosition(Unity::Vector3::zero());
            }
        }
        catch (System::Exception& ex)
        {
            System::String message = ex != null ? ex.Message() : null;
            System::String str = message != null ? message.ToString() : null;
            Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
        }
    }

    Orig_PresentAfterDrawLoop();
}

static void Hooked_PhysGrabObject_PhysicsGrabbingManipulation(PhysGrabObject __this)
{
    try
    {
        if (PlayerAvatar avatar = PlayerAvatar::instance(); avatar != null)
        {
            if (PhysGrabber grabber = avatar.physGrabber(); grabber != null)
            {
                float backup = grabber.grabStrength();
                if (S->EasyGrab && backup < 20.f)
                    grabber.grabStrength() = 20.f;

                Orig_PhysGrabObject_PhysicsGrabbingManipulation(__this);

                grabber.grabStrength() = backup;
                return;
            }
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
    }

    Orig_PhysGrabObject_PhysicsGrabbingManipulation(__this);
}

static void Hooked_PostProcessLayer_BuildCommandBuffers(Unity::PostProcessLayer __this)
{
    try
    {
        if (!S->Shutdown && S->BetterVision && S->IsInGame && __this != null)
        {
            if (auto buf = __this.m_LegacyCmdBufferBeforeReflections(); buf != null)
                buf.Clear();
            if (auto buf = __this.m_LegacyCmdBufferBeforeLighting(); buf != null)
                buf.Clear();
            if (auto buf = __this.m_LegacyCmdBufferOpaque(); buf != null)
                buf.Clear();
            if (auto buf = __this.m_LegacyCmdBuffer(); buf != null)
                buf.Clear();
            return;
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
    }

    Orig_PostProcessLayer_BuildCommandBuffers(__this);
}

void Hooked_PlayerAvatarVisuals_Update(PlayerAvatarVisuals __this)
{
    try
    {
        if (__this != null && GameManager::instance() != null)
        {
            PlayerAvatar avatar = __this.playerAvatar();
            if (S->ThirdPerson && avatar != null && !__this.isMenuAvatar() && avatar.isLocal())
            {
                __this.showSelfOverrideTimer() = ::Max(0.1f, __this.showSelfOverrideTimer());
            }
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
    }

    Orig_PlayerAvatarVisuals_Update(__this);
}

static void Hooked_PhysGrabber_PhysGrabLogic(PhysGrabber __this)
{
    if (__this == null)
    {
        Orig_PhysGrabber_PhysGrabLogic(__this);
        return;
    }

    float& range = __this.grabRange();
    float cached = range;
    PlayerAvatar playerAvatar = PlayerAvatar::instance();

    if (S->UnlimGrabRange && playerAvatar != null && __this == playerAvatar.physGrabber())
        range = 999999.f;

    Orig_PhysGrabber_PhysGrabLogic(__this);

    range = cached;
}

static bool g_RaycastMaxDist;
static void Hooked_PhysGrabber_RayCheck(PhysGrabber __this, bool grab)
{
    if (__this == null)
    {
        Orig_PhysGrabber_RayCheck(__this, grab);
        return;
    }

    float& range = __this.grabRange();
    float cached = range;
    PlayerAvatar playerAvatar = PlayerAvatar::instance();

    if (S->UnlimGrabRange && playerAvatar != null && __this == playerAvatar.physGrabber()) 
    {
        range = 999999.f;
        g_RaycastMaxDist = true;
    }

    Orig_PhysGrabber_RayCheck(__this, grab);

    range = cached;
    g_RaycastMaxDist = false;
}

static bool Hooked_Physics_Raycast(void* v1, void* v2, void* v3, float maxDistance, int v5, int v6)
{
    if (g_RaycastMaxDist)
        maxDistance = 999999.f;

    return Orig_Physics_Raycast(v1, v2, v3, maxDistance, v5, v6);
}

static void Hooked_PhysGrabObjectImpactDetector_Break(PhysGrabObjectImpactDetector __this, float a1, void* a2, int a3, bool a4)
{
    if (S->Unbreakable && __this != null && __this.isValuable())
        return;

    Orig_PhysGrabObjectImpactDetector_Break(__this, a1, a2, a3, a4);
}

static void Hooked_PhysGrabObjectImpactDetector_DestroyObject(PhysGrabObjectImpactDetector __this, bool a1)
{
    if (S->Unbreakable && __this != null && __this.isValuable())
        return;

    Orig_PhysGrabObjectImpactDetector_DestroyObject(__this, a1);
}

static bool g_PretendMaster;
static bool Hooked_PhotonNetwork_IsMasterClient()
{
    if (g_PretendMaster)
    {
        g_PretendMaster = false;
        return true;
    }
    return Orig_PhotonNetwork_IsMasterClient();
}

static void Hooked_ItemBattery_Update(ItemBattery __this)
{
    try
    {
        if (S->InfBattery && __this != null)
        {
            PhysGrabObject physObj = __this.physGrabObject();
            if (physObj != null && physObj.grabbedLocal())
                __this.batteryLife() = 100.f;
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
    }

    Orig_ItemBattery_Update(__this);
}

static void Hooked_Camera_FireOnPreRender(Unity::Camera __this)
{
    try
    {
        GameDirector gameDir = GameDirector::instance();
        if (__this != null && IsInGame() && gameDir != null && __this == gameDir.MainCamera() && S->ItemsChamsMat != null && S->CommandBuffer != null)
        {
            S->CommandBuffer.Clear();

            static Unity::Camera s_PrevCam = null;
            if (__this != s_PrevCam)
            {
                s_PrevCam = __this;
                __this.AddCommandBuffer(Unity::CameraEvent::AfterEverything, S->CommandBuffer);
            }

            if (S->ValuablesChams)
            {
                ValuableDirector valDir = ValuableDirector::instance();
                auto list = valDir != null ? valDir.valuableList() : null;
                if (list != null)
                {
                    for (ValuableObject obj : list)
                    {
                        if (obj != null && obj.GetEnabled())
                        {
                            auto*& vec = S->CachedMeshes.FindOrAdd(obj);
                            if (!vec)
                            {
                                vec = new Vector<Unity::MeshRenderer>();
                                auto arr = obj.GetComponentsInChildren<Unity::MeshRenderer>();
                                if (arr != null)
                                {
                                    for (auto mesh : arr)
                                    {
                                        if (mesh != null)
                                            vec->PushBack(mesh);
                                    }
                                }
                            }

                            for (Unity::MeshRenderer renderer : *vec)
                            {
                                if (renderer && renderer.GetEnabled())
                                    S->CommandBuffer.DrawRenderer(renderer, S->ItemsChamsMat);
                            }

                            // Unity::Transform tr = obj.GetTransform();
                            // if (tr.GetChildCount() > 0)
                            // {
                            //     Unity::Transform child = tr.GetChild(0);
                            //     auto renderers = child != null ? child.GetComponentsInChildren<Unity::MeshRenderer>(true) : null;
                            //     if (renderers != null)
                            //     {
                            //         for (Unity::MeshRenderer renderer : renderers)
                            //         {
                            //             if (renderer != null)
                            //                 S->CommandBuffer.DrawRenderer(renderer, S->ItemsChamsMat);
                            //         }
                            //     }
                            // }
                        }
                    }
                }
            }

            if (S->PlayersChams)
            {
                auto players = gameDir.PlayerList();
                if (players != null)
                {
                    for (PlayerAvatar player : players)
                    {
                        if (player != null)
                            DrawPlayerChams(player, S->CommandBuffer, S->PlayerChamsMat, S->HeadChamsMat);
                    }
                }
            }
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
    }

    Orig_Camera_FireOnPreRender(__this);
}

static void Hooked_ItemGun_Update(ItemGun __this)
{
    try
    {
        if (__this != null)
        {
            Unity::LineRenderer laser = __this.GetComponent<Unity::LineRenderer>();
            PhysGrabObject physObj = __this.physGrabObject();

            if (physObj != null && physObj.grabbedLocal() && S->UseLaser)
            {
                if (laser == null)
                {
                    laser = __this.GetGameObject().AddComponent<Unity::LineRenderer>();
                    if (laser != null)
                    {
                        laser.SetStartWidth(0.02f);
                        laser.SetEndWidth(0.02f);
                        laser.SetSortingOrder(1);
                        Unity::Shader shader = Unity::Shader::Find(System::String::New("Sprites/Default"));
                        if (shader != null)
                        {
                            Unity::Material mat = Unity::Material::New(shader);
                            if (mat != null)
                            {
                                mat.SetColor(Unity::Color::red());
                                laser.SetMaterial(mat);
                            }
                        }
                        laser.SetPositionCount(2);
                    }
                }

                Unity::Transform transform = __this.gunMuzzle();
                if (laser != null && transform != null)
                {
                    laser.SetEnabled(true);
                    laser.SetPosition(0, transform.GetPosition());
                    laser.SetPosition(1, transform.GetPosition() + transform.GetForward() * __this.gunRange());
                }
            }
            else if (laser != null)
            {
                laser.SetEnabled(false);
            }
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
    }

    Orig_ItemGun_Update(__this);
}

static void Hooked_RunManager_SetRunLevel(RunManager __this)
{
    try
    {
        if (__this != null && S->LevelBans.Size() > 0)
        {
            RunManager mgr = RunManager::instance();
            System::List<Level> levels = mgr != null ? mgr.levels() : null;
            if (levels != null && levels.Count() > 0)
            {
                LevelBan* levelBan = &S->LevelBans[0];
                Level prevLevel = __this.previousRunLevel();

                while (!levelBan->Allowed || ((S->LevelBans.Size() - S->TotalBans) > 1 && prevLevel != null && levelBan->Index < levels.Count() && levels[levelBan->Index] == prevLevel))
                    levelBan = &S->LevelBans[rand() % S->LevelBans.Size()];

                if (levelBan->Index >= 0 && levelBan->Index < levels.Count())
                {
                    __this.levelCurrent() = levels[levelBan->Index];
                    return;
                }
            }
        }
    }
    catch (System::Exception& ex)
    {
        System::String message = ex != null ? ex.Message() : null;
        System::String str = message != null ? message.ToString() : null;
        Log::Error(L"%d: %ls", __LINE__, str != null ? str.GetRawStringData() : L"Exception without message");
    }

    Orig_RunManager_SetRunLevel(__this);
}

static void Hooked_PhysGrabber_PhysGrabOverCharge(PhysGrabber __this, float _amount, float _multiplier)
{
    if (S->NoOvercharge)
        return;

    Orig_PhysGrabber_PhysGrabOverCharge(__this, _amount, _multiplier);
}

static void Hooked_SpectateCamera_HeadEnergyLogic(SpectateCamera __this)
{
    if (S->MaxHeadBattery && __this != null)
    {
        __this.headEnergy() = 9999.f;
        __this.headEnergyEnough() = true;
    }

    Orig_SpectateCamera_HeadEnergyLogic(__this);
}

static void Hooked_EnemyRigidbody_FixedUpdate(EnemyRigidbody __this)
{
    if (S->NoGrabMaxTime && __this != null && SemiFunc::IsMasterClientOrSingleplayer())
    {
        __this.grabShakeReleaseTimer() = 0.f;
        __this.grabTimeCurrent() = 0.f;
    }

    Orig_EnemyRigidbody_FixedUpdate(__this);
}

static bool Hooked_List_Contains(void* __this, int val)
{
    if (g_FakeContains)
    {
        MetaManager man = MetaManager::instance();
        if (man != null && man.cosmeticUnlocks() == __this)
            return true;
    }

    return Orig_List_Contains(__this, val);
}

static void Hooked_RefreshScrollContent(void* __this)
{
    g_FakeContains = S->CosmeticsUnlocked;
    Orig_RefreshScrollContent(__this);
    g_FakeContains = false;
}

static bool Hooked_CosmeticEquip(void* __this, void* a1, bool a2)
{
    g_FakeContains = S->CosmeticsUnlocked;
    bool res = Orig_CosmeticEquip(__this, a1, a2);
    g_FakeContains = false;
    return res;
}

static void Hooked_MenuElementCosmeticButton_Start(void* __this)
{
    g_FakeContains = S->CosmeticsUnlocked;
    Orig_MenuElementCosmeticButton_Start(__this);
    g_FakeContains = false;
}

static void Hooked_SwitchLocale(void* __this, void* a1, bool a2)
{
    Orig_SwitchLocale(__this, a1, a2);

    S->ItemsPool.Clear();
}

static void Hooked_ValuableDirector_Awake(void* __this)
{
    Orig_ValuableDirector_Awake(__this);

    for (auto& p : S->CachedMeshes)
        delete p.Value;
    S->CachedMeshes.Clear();

    for (auto& p : S->CachedEnemies)
        delete p.Value.Colliders;
    S->CachedEnemies.Clear();
}

static Unity::Rect CalcBoundsInScreenSpace(const Unity::Bounds& bigBounds, Unity::Camera cam)
{
    if (cam == null)
        return Unity::Rect();

    float scaleX = S->ScreenWidth / S->PixelWidth;
    float scaleY = S->ScreenHeight / S->PixelHeight;

    Unity::Vector3 screenSpaceCorners[] =
    {
        {bigBounds.Center.X + bigBounds.Extents.X, bigBounds.Center.Y + bigBounds.Extents.Y, bigBounds.Center.Z + bigBounds.Extents.Z},
        {bigBounds.Center.X + bigBounds.Extents.X, bigBounds.Center.Y + bigBounds.Extents.Y, bigBounds.Center.Z - bigBounds.Extents.Z},
        {bigBounds.Center.X + bigBounds.Extents.X, bigBounds.Center.Y - bigBounds.Extents.Y, bigBounds.Center.Z + bigBounds.Extents.Z},
        {bigBounds.Center.X + bigBounds.Extents.X, bigBounds.Center.Y - bigBounds.Extents.Y, bigBounds.Center.Z - bigBounds.Extents.Z},
        {bigBounds.Center.X - bigBounds.Extents.X, bigBounds.Center.Y + bigBounds.Extents.Y, bigBounds.Center.Z + bigBounds.Extents.Z},
        {bigBounds.Center.X - bigBounds.Extents.X, bigBounds.Center.Y + bigBounds.Extents.Y, bigBounds.Center.Z - bigBounds.Extents.Z},
        {bigBounds.Center.X - bigBounds.Extents.X, bigBounds.Center.Y - bigBounds.Extents.Y, bigBounds.Center.Z + bigBounds.Extents.Z},
        {bigBounds.Center.X - bigBounds.Extents.X, bigBounds.Center.Y - bigBounds.Extents.Y, bigBounds.Center.Z - bigBounds.Extents.Z}
    };

    for (int i = 0; i < 8; ++i)
    {
        screenSpaceCorners[i] = cam.WorldToScreenPoint(screenSpaceCorners[i]);
        screenSpaceCorners[i].X *= scaleX;
        screenSpaceCorners[i].Y = S->ScreenHeight - screenSpaceCorners[i].Y * scaleY;
    }

    float x = FLT_MAX;
    float y = FLT_MAX;
    float x2 = FLT_MIN;
    float y2 = FLT_MIN;

    for (const Unity::Vector3& v : screenSpaceCorners)
    {
        if (v.Z <= 0.f)
            continue;

        x = ::Min(v.X, x);
        y = ::Min(v.Y, y);
        x2 = ::Max(v.X, x2);
        y2 = ::Max(v.Y, y2);
    }

    if (y2 - y < 15.f)
        y2 = y + 15.f;

    return Unity::Rect::MinMaxRect(x, y, x2, y2);
}

Optional<EnemyEspData> ParseEnemyEspData(Enemy enemy)
{
    GameDirector gameDir = GameDirector::instance();
    Unity::Camera mainCam = gameDir != null ? gameDir.MainCamera() : null;
    if (mainCam == null || enemy == null)
        return {};

    float dist = mainCam.GetTransform().GetPosition().Distance(enemy.GetTransform().GetPosition());
    if (dist < 2.f)
        return {};

    EnemyParent parent = enemy.enemyParent();
    if (parent == null)
        return {};

    System::String rawParentName = parent.enemyName();

    EnemyInfo& info = S->CachedEnemies.FindOrAdd(enemy);

    if (info.SlowMouth == null && rawParentName != null && rawParentName == L"Spewer")
        info.SlowMouth = enemy.GetComponent<EnemySlowMouth>();

    if (info.SlowMouth != null && info.SlowMouth.attachedTimer() > 0.f)
        return {};

    // Один раз собираем все коллайдеры врага (либо из PhysGrabObject, либо из иерархии)
    if (info.Colliders == nullptr)
    {
        info.Colliders = new Vector<Unity::Collider>(); // Или твой аллокатор

        if (EnemyRigidbody rb = enemy.Rigidbody(); rb != null)
        {
            if (PhysGrabObject grabObj = rb.physGrabObject(); grabObj != null)
            {
                if (auto colList = grabObj.colliders(); colList != null)
                {
                    for (Unity::Transform colTr : colList)
                    {
                        if (!colTr)
                            continue;

                        if (Unity::Collider col = colTr.GetComponent<Unity::Collider>(); col != null)
                            info.Colliders->PushBack(col);
                    }
                }
            }
        }
        else
        {
            Unity::Transform tr = enemy.GetTransform();
            if (tr != null && tr.GetChildCount() > 1)
            {
                Unity::Transform child1 = tr.GetChild(1);
                if (child1 != null && child1.GetChildCount() > 0)
                {
                    Unity::Transform child0 = child1.GetChild(0);
                    if (child0 != null)
                    {
                        if (Unity::Collider col = child0.GetComponent<Unity::Collider>(); col != null)
                            info.Colliders->PushBack(col);
                    }
                }
            }
        }
    }

    Unity::Bounds enemyBounds;
    bool hasValidBounds = false;

    for (Unity::Collider col : *info.Colliders)
    {
        if (col == null || !col.GetEnabled())
            continue;

        Unity::Bounds b = col.GetBounds();
        if (b.Extents.X <= 0.001f && b.Extents.Y <= 0.001f && b.Extents.Z <= 0.001f)
            continue;

        if (!hasValidBounds)
        {
            enemyBounds = b;
            hasValidBounds = true;
        }
        else
        {
            enemyBounds.Encapsulate(b);
        }
    }

    if (!hasValidBounds)
        return {};

    Unity::Rect bounds = CalcBoundsInScreenSpace(enemyBounds, mainCam);
    Unity::Rect screenRect{0.f, 0.f, S->ScreenWidth, S->ScreenHeight};

    if (!bounds.Overlaps(screenRect))
        return {};

    EnemyHealth health = enemy.Health();
    if (health == null)
        return {};

    LocalizedAsset enemyNameLocalized = parent.enemyNameLocalized();
    System::String locStr = enemyNameLocalized != null ? enemyNameLocalized.GetLocalizedString() : null;
    ::WStringView enemyName = locStr != null ? locStr.ToHaxView() : (rawParentName != null ? rawParentName.ToHaxView() : ::WStringView{});

    return EnemyEspData
    {
        .Box = bounds,
        .Name = enemyName,
        .Distance = dist,
        .CurHp = health.healthCurrent(),
        .MaxHp = health.health(),
    };
}

::Optional<ValuableEspData> ParseValuableEspData(ValuableObject obj)
{
    if (obj == null || !obj.GetEnabled())
        return {};

    GameDirector gameDir = GameDirector::instance();
    Unity::Camera cam = gameDir != null ? gameDir.MainCamera() : null;
    if (cam == null)
        return {};

    float dist = cam.GetTransform().GetPosition().Distance(obj.GetTransform().GetPosition());
    if (dist < 2.f || dist > (float)S->ValuablesEspRange)
        return {};

    PhysGrabObject physObject = obj.physGrabObject();
    if (physObject == null)
        return {};

    Unity::Vector3 worldPos = physObject.midPoint();
    Unity::Vector3 screenPos = cam.WorldToScreenPoint(worldPos);
    Unity::Rect screenRect{0.f, 0.f, S->ScreenWidth, S->ScreenHeight};
    if (screenPos.Z <= 0 || !screenRect.Contains(screenPos))
        return {};

    float scaleX = S->ScreenWidth / S->PixelWidth;
    float scaleY = S->ScreenHeight / S->PixelHeight;

    screenPos.X *= scaleX;
    screenPos.Y = S->ScreenHeight - screenPos.Y * scaleY;

    System::String objName = obj.GetName();

    return ValuableEspData
    {
        .Name = objName != null ? objName.ToHaxView() : ::WStringView{},
        .Pos = Unity::Vector2(screenPos),
        .Distance = dist,
        .Value = obj.dollarValueCurrent()
    };
}

::Optional<ExtrPointEspData> ParseExtrPointEspData(Unity::GameObject obj)
{
    GameDirector gameDir = GameDirector::instance();
    Unity::Camera cam = gameDir != null ? gameDir.MainCamera() : null;

    if (obj == null || cam == null)
        return {};

    ExtractionPoint point = obj.GetComponent<ExtractionPoint>();
    if (point == null)
        return {};

    float dist = cam.GetTransform().GetPosition().Distance(obj.GetTransform().GetPosition());
    if (dist < 1.f)
        return {};

    Unity::Vector3 screenPos = cam.WorldToScreenPoint(obj.GetTransform().GetPosition());
    Unity::Rect screenRect{0.f, 0.f, S->ScreenWidth, S->ScreenHeight};
    if (screenPos.Z <= 0 || !screenRect.Contains(screenPos))
        return {};

    float scaleX = S->ScreenWidth / S->PixelWidth;
    float scaleY = S->ScreenHeight / S->PixelHeight;

    screenPos.X *= scaleX;
    screenPos.Y = S->ScreenHeight - screenPos.Y * scaleY;

    RoundDirector roundDir = RoundDirector::instance();

    return ExtrPointEspData 
    {
        .Pos = Unity::Vector2(screenPos),
        .Distance = dist,
        .Completed = (point.currentState() == ExtractionPoint_State::Complete()),
        .Active = (roundDir != null && point == roundDir.extractionPointCurrent())
    };
}

::Optional<TruckEspData> ParseTruckEspData(TruckSafetySpawnPoint truck)
{
    GameDirector gameDir = GameDirector::instance();
    Unity::Camera cam = gameDir != null ? gameDir.MainCamera() : null;

    if (truck == null || cam == null)
        return {};

    Unity::Vector3 worldPos = truck.GetTransform().GetPosition();

    float dist = cam.GetTransform().GetPosition().Distance(worldPos);
    if (dist < 1.f)
        return {};

    Unity::Vector3 screenPos = cam.WorldToScreenPoint(worldPos);
    Unity::Rect screenRect{0.f, 0.f, S->ScreenWidth, S->ScreenHeight};
    if (screenPos.Z <= 0 || !screenRect.Contains(screenPos))
        return {};

    float scaleX = S->ScreenWidth / S->PixelWidth;
    float scaleY = S->ScreenHeight / S->PixelHeight;

    screenPos.X *= scaleX;
    screenPos.Y = S->ScreenHeight - screenPos.Y * scaleY;

    return TruckEspData
    {
        .Pos = Unity::Vector2(screenPos),
        .Distance = dist
    };
}

::Optional<PlayerEspData> ParsePlayerEspData(PlayerAvatar avatar)
{
    GameDirector gameDir = GameDirector::instance();
    Unity::Camera mainCam = gameDir != null ? gameDir.MainCamera() : null;
    if (mainCam == null || avatar == null || avatar.isLocal())
        return {};

    float dist = mainCam.GetTransform().GetPosition().Distance(avatar.GetTransform().GetPosition());
    if (dist < 1.f)
        return {};

    if (avatar.deadSet())
    {
        PlayerDeathHead head = avatar.playerDeathHead();
        if (head != null && head.GetEnabled())
        {
            System::Array<Unity::Collider> colliders = head.colliders();
            if (colliders == null || colliders.Length() == 0)
                return {};

            Unity::Bounds bounds{};
            bool hasBounds = false;
            for (auto col : colliders)
            {
                if (col != null)
                {
                    if (!hasBounds)
                    {
                        bounds = col.GetBounds();
                        hasBounds = true;
                    }
                    else
                    {
                        bounds.Encapsulate(col.GetBounds());
                    }
                }
            }

            if (!hasBounds || bounds.Extents == Unity::Vector3::zero())
                return {};

            Unity::Rect rect = CalcBoundsInScreenSpace(bounds, mainCam);
            Unity::Rect screenRect{0.f, 0.f, S->ScreenWidth, S->ScreenHeight};

            if (!rect.Overlaps(screenRect))
                return {};

            System::String rawName = SemiFunc::PlayerGetName(avatar);

            PlayerEspData espData{};
            espData.Box = rect;
            espData.Distance = dist;
            espData.Name = rawName != null ? rawName.ToHaxView() : ::WStringView{};
            espData.CurHp = 0;
            espData.MaxHp = 0;
            espData.Dead = true;

            return espData;
        }

        return {};
    }

    if (avatar.isDisabled())
        return {};

    PlayerAvatarVisuals visuals = avatar.playerAvatarVisuals();
    if (visuals == null)
        return {};

    Unity::Transform headSide = visuals.headSideTransform();
    Unity::Collider headCol = headSide != null ? headSide.GetComponent<Unity::Collider>() : null;
    if (headCol == null)
        return {};

    Unity::Bounds bounds2 = headCol.GetBounds();
    Unity::Vector3 ext = bounds2.Extents;

    Unity::Transform legTwist = visuals.legTwistTransform();
    if (legTwist != null)
    {
        auto legColliders = legTwist.GetComponentsInChildren<Unity::Collider>();
        if (legColliders != null)
        {
            for (Unity::Collider col2 : legColliders)
            {
                if (col2 != null)
                    bounds2.Encapsulate(col2.GetBounds());
            }
        }
    }

    if (bounds2.Extents == Unity::Vector3::zero())
        return {};

    ext.Y = bounds2.Extents.Y * 1.2f;
    ext.Z *= 1.5f;
    ext.X *= 1.5f;
    bounds2.Extents = ext;
    Unity::Rect rect = CalcBoundsInScreenSpace(bounds2, mainCam);

    Unity::Rect screenRect{0.f, 0.f, S->ScreenWidth, S->ScreenHeight};
    if (!rect.Overlaps(screenRect))
        return {};

    PlayerHealth health = avatar.playerHealth();
    if (health == null)
        return {};

    System::String rawName = SemiFunc::PlayerGetName(avatar);

    return PlayerEspData
    {
        .Box = rect,
        .Name = rawName != null ? rawName.ToHaxView() : ::WStringView{},
        .Distance = dist,
        .CurHp = health.health(),
        .MaxHp = health.maxHealth(),
        .Dead = false,
    };
}

::Optional<CosmeticBoxEspData> ParseCosmeticBoxEspData(CosmeticWorldObject box)
{
    GameDirector gameDir = GameDirector::instance();
    Unity::Camera cam = gameDir != null ? gameDir.MainCamera() : null;

    if (box == null || cam == null)
        return {};

    Unity::Vector3 worldPos = box.GetTransform().GetPosition();

    float dist = cam.GetTransform().GetPosition().Distance(worldPos);
    if (dist < 1.f)
        return {};

    Unity::Vector3 screenPos = cam.WorldToScreenPoint(worldPos);
    Unity::Rect screenRect{0.f, 0.f, S->ScreenWidth, S->ScreenHeight};
    if (screenPos.Z <= 0 || !screenRect.Contains(screenPos))
        return {};

    float scaleX = S->ScreenWidth / S->PixelWidth;
    float scaleY = S->ScreenHeight / S->PixelHeight;

    screenPos.X *= scaleX;
    screenPos.Y = S->ScreenHeight - screenPos.Y * scaleY;

    return CosmeticBoxEspData
    {
        .Pos = Unity::Vector2(screenPos),
        .Distance = dist,
        .Rarity = box.rarity()
    };
}

static bool IsInGame()
{
    RunManager runManager = RunManager::instance();
    GameDirector gameDirector = GameDirector::instance();
    return runManager != null && PlayerAvatar::instance() != null && gameDirector != null
        && runManager.levelCurrent() != runManager.levelLobbyMenu()
        && runManager.levelCurrent() != runManager.levelMainMenu()
        && gameDirector.currentState() == GameDirector_gameState::Main();
}

static void* GetPlayerLoopPtr(System::Type type, System::Type subType)
{
    auto mainLoop = Unity::LowLevel::PlayerLoop::GetDefaultPlayerLoop();
    for (Unity::PlayerLoopSystem& loop : mainLoop.m_SubSystemList)
    {
        if (loop.m_Type != type)
            continue;

        for (Unity::PlayerLoopSystem& subLoop : loop.m_SubSystemList)
            if (subLoop.m_Type == subType)
                return *subLoop.m_UpdateFunction;
    }
    return nullptr;
}

static void Heal(PhysGrabObjectImpactDetector obj, float value)
{
    if (obj == null)
        return;

    if (SemiFunc::IsMultiplayer())
    {
        auto pv = obj.photonView();
        if (pv == null)
            return;

        System::Array<System::Object> params = { System::Single(value), Unity::Vector3() };
        pv.RPC(System::String::New("HealRPC"), Unity::Photon::RpcTarget::All, params);
    }
    else
    {
        obj.HealLogic(value, Unity::Vector3::zero());
    }
}

static void SpawnItem(Item item)
{
    Unity::Camera camera = SemiFunc::MainCamera();
    if (camera == null || item == null)
        return;

    auto prefab = item.prefab();
    if (prefab == null)
        return;

    Unity::Transform transform = camera.GetTransform();
    Unity::Vector3 pos = transform.GetPosition() + transform.GetForward() * 2.f - transform.GetUp();

    if (SemiFunc::IsMasterClient())
    {
        System::String path = prefab.resourcePath();
        if (path != null)
            Unity::Photon::PhotonNetwork::InstantiateRoomObject(path, pos, Unity::Quaternion::identity());
    }
    if (!SemiFunc::IsMultiplayer())
    {
        Unity::GameObject go = prefab.Prefab();
        if (go != null)
            Unity::Object::Instantiate<Unity::GameObject>(go, pos, Unity::Quaternion::identity());
    }
}

static void SpawnCosmeticBox(int rarity)
{
    Unity::Camera camera = SemiFunc::MainCamera();
    if (camera == null)
        return;

    ValuableDirector dir = ValuableDirector::instance();
    if (dir == null)
        return;

    auto setups = dir.cosmeticWorldObjectSetups();
    if (setups == null || rarity < 1 || rarity >= setups.Count())
        return;

    CosmeticWorldObjectSetup setup = setups[rarity];
    if (setup == null)
        return;

    auto prefab = setup.prefab();
    if (prefab == null)
        return;

    GameManager gm = GameManager::instance();
    if (gm == null)
        return;

    Unity::Transform transform = camera.GetTransform();
    Unity::Vector3 pos = transform.GetPosition() + transform.GetForward() * 2.f - transform.GetUp();

    if (gm.gameMode() == 0)
    {
        Unity::GameObject go = prefab.Prefab();
        if (go != null)
            Unity::Object::Instantiate<Unity::GameObject>(go, pos, Unity::Quaternion::identity());
    }
    else
    {
        System::String path = prefab.resourcePath();
        if (path != null)
            Unity::Photon::PhotonNetwork::InstantiateRoomObject(path, pos, Unity::Quaternion::identity());
    }
}

static void ParseEnemies()
{
    EnemyDirector dir = EnemyDirector::instance();
    if (!S->EnemiesPool.Empty() || dir == null)
        return;

    Log::Debug(L"Parsing enemies");

    System::List<EnemySetup> setups[] = {dir.enemiesDifficulty1(), dir.enemiesDifficulty2(), dir.enemiesDifficulty3()};
    for (size_t i = 0; i < 3; ++i)
    {
        if (setups[i] == null)
            continue;

        for (EnemySetup setup : setups[i])
        {
            if (setup == null)
                continue;

            System::String name = setup.GetName();
            if (name != null && (name.Contains(L"Bang") || name.Contains(L"Gnome")))
                continue;

            auto spawnObjs = setup.spawnObjects();
            if (spawnObjs == null)
                continue;

            for (PrefabRef ref : spawnObjs)
            {
                if (ref == null)
                    continue;

                System::String resPath = ref.resourcePath();
                if (resPath != null)
                    auto req = Unity::Resources::LoadAsync(resPath);

                System::String pName = ref.prefabName();
                if (pName == null || pName.GetLength() <= 8)
                    continue;

                ::WStringView enemyName = pName.begin() + 8;

                EnemySetup& entry = S->EnemiesPool.FindOrAdd(enemyName);
                if (entry == null)
                {
                    entry = setup;
                    if (name != null)
                        System::GCHandle::Alloc(name, true);
                    Log::Debug(L"Enemy parsed %ls", enemyName.begin());
                }
            }
        }
    }
}

static void ParseItems()
{
    StatsManager manager = StatsManager::instance();
    if (manager == null)
        return;

    auto itemDict = manager.itemDictionary();
    if (itemDict == null)
        return;

    if (itemDict.Count() == 0)
        manager.LoadItemsFromFolder();

    for (auto& entry : itemDict)
    {
        if (entry.Value == null)
            continue;

        auto asset = entry.Value.itemNameLocalized();
        System::String locStr = asset != null ? asset.GetLocalizedString() : null;
        System::String rawName = entry.Value.itemName();

        if (locStr == null && rawName == null)
            continue;

        ::WStringView name = locStr != null ? locStr.ToHaxView() : rawName.ToHaxView();

        if (!S->ItemsPool.Contains(name))
        {
            S->ItemsPool.Insert(name, entry.Value);

            auto prefab = entry.Value.prefab();
            System::String resPath = prefab != null ? prefab.resourcePath() : null;
            if (resPath != null)
                auto req = Unity::Resources::LoadAsync(resPath);

            Log::Debug(L"Item parsed %s", name.begin());
        }
    }
}

static void ParseLevels()
{
    RunManager manager = RunManager::instance();
    if (manager == null)
        return;

    Log::Debug(L"Parsing levels");

    System::List<Level> levels = manager.levels();
    if (levels == null)
        return;

    S->LevelBans.Reserve(levels.Count());

    for (int i = 0; i < levels.Count(); ++i)
    {
        Level level = levels[i];
        if (level == null)
            continue;

        System::String levelName = level.NarrativeName();
        if (levelName == null)
            continue;

        LevelBan ban = {levelName.ToHaxView(), i, true};
        S->LevelBans.PushBack(ban);

        System::GCHandle::Alloc(levelName, true);
        Log::Debug(L"Parsed level %s", levelName.begin());
    }

    std::sort(S->LevelBans.begin(), S->LevelBans.end(), [](const LevelBan& o1, const LevelBan& o2) { return o1.Name < o2.Name; });
}

static void DrawPlayerChams(PlayerAvatar player, Unity::CommandBuffer cb, Unity::Material aliveMat, Unity::Material deadMat)
{
    if (cb == null || aliveMat == null || deadMat == null || player == null || player.isLocal())
        return;

    if (player.deadSet())
    {
        PlayerDeathHead head = player.playerDeathHead();
        if (head != null && head.GetEnabled())
        {
            auto renderers = head.meshRenderers();
            if (renderers != null)
            {
                for (Unity::MeshRenderer r : renderers)
                {
                    if (r != null)
                        cb.DrawRenderer(r, deadMat);
                }
            }
        }
        return;
    }

    if (!player.isDisabled())
    {
        PlayerHealth health = player.playerHealth();
        if (health != null)
        {
            auto renderers = health.renderers();
            if (renderers != null)
            {
                for (Unity::MeshRenderer renderer : renderers)
                {
                    if (renderer != null && renderer.GetEnabled())
                        cb.DrawRenderer(renderer, aliveMat);
                }
            }
        }
    }
}