#include "game_classes_decl.h"
#include "haxsdk/unity/modules/unity_core.h"
BEGIN_CLASS_BASE_EX(PrefabRef, System, Object)
    META("Assembly-CSharp", "", "PrefabRef");
    CUSTOM_CODE(Unity::GameObject Prefab() { THROW_IF_NULL(); return s_get_Prefab.Call<Unity::GameObject>(*this); })

    FIELD(prefabName, System::String);
    FIELD(resourcePath, System::String);

    METHOD_WRAPPER(get_Prefab);
END_CLASS();


BEGIN_CLASS_BASE_EX(MenuCursor, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "MenuCursor");
    FIELD(showTimer, float);
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS_BASE_EX(PlayerHealth, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PlayerHealth");
    CUSTOM_CODE(
        void HealOther(int healAmount, bool effect)
        {
            THROW_IF_NULL();
            s_HealOther.Call<void>(*this, healAmount, effect);
        }
    );
    FIELD(maxHealth, int);
    FIELD(health, int);
    FIELD(renderers, System::List<Unity::MeshRenderer>);
    METHOD_WRAPPER(Hurt);
    METHOD_WRAPPER(Update);
    METHOD_WRAPPER(HealOther);
END_CLASS();

CUSTOM_CODE(
    struct PlayerDeathHead;
    struct PhysGrabber;
    struct PlayerVoiceChat;
    struct PlayerTumble;
    struct MapToolController;
    struct PlayerAvatarVisuals;
);


BEGIN_CLASS_BASE_EX(PlayerAvatar, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PlayerAvatar");
    CUSTOM_CODE(
        void PlayerDeath(int enemyIndex)
        {
            THROW_IF_NULL();
            s_PlayerDeath.Call<void>(*this, enemyIndex);
        }
        void Revive(bool revivedByTruck = false)
        {
            THROW_IF_NULL();
            s_Revive.Call<void>(*this, revivedByTruck);
        }
    );
    STATIC_FIELD(instance, PlayerAvatar);
    FIELD(playerHealth, PlayerHealth);
    FIELD(isLocal, bool);
    FIELD(deadSet, bool);
    FIELD(playerDeathHead, PlayerDeathHead);
    FIELD(physGrabber, PhysGrabber);
    FIELD(playerName, System::String);
    FIELD(voiceChat, PlayerVoiceChat);
    FIELD(spawned, bool);
    FIELD(photonView, Unity::Photon::PhotonView);
    FIELD(tumble, PlayerTumble);
    FIELD(upgradeMapPlayerCount, int);
    FIELD(isCrouching, bool);
    FIELD(isDisabled, bool);
    FIELD(spectatePoint, Unity::Transform);
    FIELD(mapToolController, MapToolController);
    FIELD(playerTransform, Unity::Transform);
    FIELD(playerAvatarVisuals, PlayerAvatarVisuals);
    FIELD(voiceChatFetched, bool);
    METHOD_WRAPPER(OnDestroy);
    METHOD_WRAPPER(PlayerDeath);
    METHOD_WRAPPER(Revive);
END_CLASS();


BEGIN_CLASS_BASE_EX(PlayerVoiceChat, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PlayerVoiceChat");
    FIELD(inLobbyMixer, bool);
    CUSTOM_CODE(
        void ToggleMixer(bool toggle, bool distorted)
        {
            THROW_IF_NULL();
            s_ToggleMixer.Call<void>(*this, toggle, distorted);
        }
    );
    METHOD_WRAPPER(ToggleMixer);
END_CLASS();


BEGIN_CLASS_BASE_EX(PlayerController, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PlayerController");
    STATIC_FIELD(instance, PlayerController);
    FIELD(EnergyCurrent, float);
    FIELD(EnergyStart, float);
    FIELD(MoveSpeed, float);
    FIELD(SprintSpeed, float);
    FIELD(CrouchSpeed, float);
    FIELD(JumpExtra, int);
    FIELD(SprintSpeedUpgrades, float);
    METHOD_WRAPPER(FixedUpdate);
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS_BASE_EX(PlayerTumble, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PlayerTumble");
    CUSTOM_CODE(
        void TumbleRequest(bool _isTumbling, bool _playerInput) 
        { 
            THROW_IF_NULL(); 
            s_TumbleRequest.Call<void, PlayerTumble, bool, bool>(*this, _isTumbling, _playerInput); 
        }
    );
    FIELD(tumbleLaunch, int);
    FIELD(playerAvatar, PlayerAvatar);
    METHOD_WRAPPER(TumbleRequest);
END_CLASS();


BEGIN_CLASS_BASE_EX(FlashlightController, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "FlashlightController");
    FIELD(spotlight, Unity::Light);
    FIELD(baseIntensity, float);
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS_BASE_EX(ItemToggle, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ItemToggle");
    CUSTOM_CODE(
        void ToggleItem(bool toggle, int player = -1)
        {
            THROW_IF_NULL();
            s_ToggleItem.Call<void, ItemToggle, bool, int>(*this, toggle, player);
        }
    );
    FIELD(toggleState, bool);
    FIELD(photonView, Unity::Photon::PhotonView);
    METHOD_WRAPPER(ToggleItem);
END_CLASS();


BEGIN_CLASS_BASE_EX(ItemAttributes, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ItemAttributes");
    FIELD(itemAssetName, System::String);
END_CLASS();


BEGIN_CLASS_BASE_EX(ItemUpgrade, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ItemUpgrade");
    FIELD(upgradeDone, bool);
    FIELD(itemToggle, ItemToggle);
    FIELD(itemAttributes, ItemAttributes);
    FIELD(isPlayerUpgrade, bool);
    FIELD(photonView, Unity::Photon::PhotonView);
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS_BASE_EX(ItemHealthPack, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ItemHealthPack");
    FIELD(used, bool);
    FIELD(itemToggle, ItemToggle);
    FIELD(photonView, Unity::Photon::PhotonView);
    FIELD(itemAttributes, ItemAttributes);
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS(SemiFunc)
    META("Assembly-CSharp", "", "SemiFunc");
    CUSTOM_CODE(
        static inline Unity::Camera MainCamera() 
        { 
            return s_MainCamera.Call<Unity::Camera>(); 
        }
        static inline bool OnScreen(const Unity::Vector3& pos, float paddWidth, float paddHeight) 
        {
            return s_OnScreen.Call<bool>(System::Box(pos), paddWidth, paddHeight); 
        }
        static inline bool IsMasterClientOrSingleplayer()
        {
            return s_IsMasterClientOrSingleplayer.Call<bool>();
        }
        static inline bool IsMultiplayer()
        {
            return s_IsMultiplayer.Call<bool>();
        }
        static inline bool IsMasterClient()
        {
            return s_IsMasterClient.Call<bool>();
        }
        static inline System::String PlayerGetSteamID(PlayerAvatar player)
        {
            return s_PlayerGetSteamID.Call<System::String>(player);
        }
        static inline int StatSetRunCurrency(int value)
        {
            return s_StatSetRunCurrency.Call<int, int>(value);
        }
        static inline int PhotonViewIDPlayerAvatarLocal()
        {
            return s_PhotonViewIDPlayerAvatarLocal.Call<int>();
        }
        static inline int LayerMaskGetVisionObstruct()
        {
            return s_LayerMaskGetVisionObstruct.Call<System::Boxed<Unity::LayerMask>>().Unbox().m_Mask;
        }
        static inline System::String PlayerGetName(PlayerAvatar player)
        {
            return s_PlayerGetName.Call<System::String>(player);
        }
    );
    METHOD_WRAPPER(OnScreen);
    METHOD_WRAPPER(MainCamera);
    METHOD_WRAPPER(IsMasterClientOrSingleplayer);
    METHOD_WRAPPER(IsMultiplayer);
    METHOD_WRAPPER(IsMasterClient);
    METHOD_WRAPPER(PlayerGetSteamID);
    METHOD_WRAPPER(StatSetRunCurrency);
    METHOD_WRAPPER(PhotonViewIDPlayerAvatarLocal);
    METHOD_WRAPPER(LayerMaskGetVisionObstruct);
    METHOD_WRAPPER(PlayerGetName);
END_CLASS();

CUSTOM_CODE(
    struct PhysGrabObjectImpactDetector;
);


BEGIN_CLASS_BASE_EX(PhysGrabObject, Unity, Behaviour)
    META("Assembly-CSharp", "", "PhysGrabObject");
    FIELD(grabbedLocal, bool);
    FIELD(centerPoint, Unity::Vector3);
    FIELD(boundingBox, Unity::Vector3);
    FIELD(midPoint, Unity::Vector3);
    FIELD(colliders, System::List<Unity::Transform>);
    FIELD(impactDetector, PhysGrabObjectImpactDetector);
    METHOD_WRAPPER(PhysicsGrabbingManipulation);
END_CLASS();


BEGIN_CLASS_BASE_EX(PhysGrabber, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PhysGrabber");
    CUSTOM_CODE(
        void PhysGrabOverChargeImpact()
        {
            THROW_IF_NULL();
            s_PhysGrabOverChargeImpact.Call<void, PhysGrabber>(*this);
        }
    );
    FIELD(grabRange, float);
    FIELD(grabStrength, float);
    FIELD(throwStrength, float);
    METHOD_WRAPPER(PhysGrabLogic);
    METHOD_WRAPPER(RayCheck);
    METHOD_WRAPPER(PhysGrabOverChargeImpact);
    METHOD_WRAPPER(PhysGrabOverCharge);
END_CLASS();


BEGIN_CLASS_BASE_EX(Level, Unity, Object)
    META("Assembly-CSharp", "", "Level");
    FIELD(NarrativeName, System::String);
END_CLASS();


BEGIN_CLASS_BASE_EX(RunManager, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "RunManager");
    CUSTOM_CODE(
        void ChangeLevel(bool completedLevel, bool levelFailed, int changeLevelType = 0)
        {
            THROW_IF_NULL();
            s_ChangeLevel.Call<void, RunManager, bool, bool, int>(*this, completedLevel, levelFailed, changeLevelType);
        }
    );
    STATIC_FIELD(instance, RunManager);
    FIELD(levels, System::List<Level>);
    FIELD(levelCurrent, Level);
    FIELD(levelMainMenu, Level);
    FIELD(levelLobbyMenu, Level);
    FIELD(levelShop, Level);
    FIELD(previousRunLevel, Level);
    FIELD(levelsCompleted, int);
    FIELD(levelIsShop, bool);
    METHOD_WRAPPER(ChangeLevel);
    METHOD_WRAPPER(SetRunLevel);
END_CLASS();


BEGIN_CLASS_BASE_EX(GameDirector, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "GameDirector");
    STATIC_FIELD(instance, GameDirector);
    FIELD(MainCamera, Unity::Camera);
    FIELD(currentState, int);
    FIELD(PlayerList, System::List<PlayerAvatar>);
END_CLASS();


BEGIN_CLASS(GameDirector_gameState)
    META_NESTED("Assembly-CSharp", "", "GameDirector", "gameState");
    ENUM_VALUE(Main);
END_CLASS();


BEGIN_CLASS_BASE_EX(SpectateCamera, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "SpectateCamera");
    STATIC_FIELD(instance, SpectateCamera);
    FIELD(headEnergy, float);
    FIELD(headEnergyEnough, bool);
    METHOD_WRAPPER(HeadEnergyLogic);
END_CLASS();


BEGIN_CLASS_BASE_EX(PlayerHealthGrab, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PlayerHealthGrab");
END_CLASS();


BEGIN_CLASS_BASE_EX(PlayerAvatarVisuals, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PlayerAvatarVisuals");
    FIELD(playerAvatar, PlayerAvatar);
    FIELD(isMenuAvatar, bool);
    FIELD(meshParent, Unity::GameObject);
    FIELD(animator, Unity::Behaviour);
    FIELD(headSideTransform, Unity::Transform);
    FIELD(legTwistTransform, Unity::Transform);
    FIELD(showSelfOverrideTimer, float);
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS_BASE_EX(GameManager, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "GameManager");
    STATIC_FIELD(instance, GameManager);
    PROPERTY(gameMode, int);
END_CLASS();


BEGIN_CLASS_BASE_EX(MapToolController, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "MapToolController");
    FIELD(Active, bool);
END_CLASS();


BEGIN_CLASS_BASE_EX(EnemyRigidbody, Unity, Behaviour)
    META("Assembly-CSharp", "", "EnemyRigidbody");
    FIELD(physGrabObject, PhysGrabObject);
    FIELD(grabShakeReleaseTimer, float);
    FIELD(grabStrengthTimer, float);
    FIELD(grabStrengthTime, float);
    FIELD(grabTimeCurrent, float);
    METHOD_WRAPPER(FixedUpdate);
END_CLASS();


BEGIN_CLASS_BASE_EX(EnemyHealth, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "EnemyHealth");
    CUSTOM_CODE(
        void Hurt(int damage, const Unity::Vector3& hurtDirection)
        {
            THROW_IF_NULL();
            s_Hurt.Call<void>(*this, damage, System::Box(hurtDirection));
        }
    );
    FIELD(healthCurrent, int);
    FIELD(health, int);
    FIELD(dead, bool);
    METHOD_WRAPPER(Hurt);
END_CLASS();


BEGIN_CLASS(EnemyState)
    META("Assembly-CSharp", "", "EnemyState");
    ENUM_VALUE(None);
    ENUM_VALUE(Spawn);
    ENUM_VALUE(Despawn);
END_CLASS();

CUSTOM_CODE(
    struct EnemyParent;
);


BEGIN_CLASS_BASE_EX(Enemy, Unity, Behaviour)
    META("Assembly-CSharp", "", "Enemy");
    FIELD(Rigidbody, EnemyRigidbody);
    FIELD(CenterTransform, Unity::Transform);
    FIELD(Health, EnemyHealth);
    FIELD(CurrentState, int);
    FIELD_EX(enemyParent, "EnemyParent", EnemyParent);
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS_BASE_EX(LocalizedAsset, Unity, Object)
    META("Assembly-CSharp", "", "LocalizedAsset");
    METHOD_WRAPPER_EX(GetLocalizedString, "System.String(UnityEngine.Localization.Locale)");
    CUSTOM_CODE(
        System::String GetLocalizedString() { THROW_IF_NULL(); return s_GetLocalizedString.Call<System::String>(*this, nullptr); }
    );
END_CLASS();


BEGIN_CLASS_BASE_EX(EnemyParent, Unity, Behaviour)
    META("Assembly-CSharp", "", "EnemyParent");
    FIELD_EX(enemy, "Enemy", Enemy);
    FIELD(Spawned, bool);
    FIELD(enemyName, System::String);
    FIELD(enemyNameLocalized, LocalizedAsset);
END_CLASS();


BEGIN_CLASS_BASE_EX(EnemySetup, Unity, Object)
    META("Assembly-CSharp", "", "EnemySetup");
    FIELD(spawnObjects, System::List<PrefabRef>);
END_CLASS();


BEGIN_CLASS_BASE_EX(EnemyDirector, Unity, Behaviour)
    META("Assembly-CSharp", "", "EnemyDirector");
    STATIC_FIELD(instance, EnemyDirector);
    FIELD(enemiesSpawned, System::List<EnemyParent>);
    FIELD(enemiesDifficulty1, System::List<EnemySetup>);
    FIELD(enemiesDifficulty2, System::List<EnemySetup>);
    FIELD(enemiesDifficulty3, System::List<EnemySetup>);
    FIELD(debugNoVision, bool);
    FIELD(debugNoGrabMaxTime, bool);
    FIELD(debugEasyGrab, bool);
END_CLASS();


BEGIN_CLASS_BASE_EX(RoomVolume, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "RoomVolume");
    CUSTOM_CODE(
        void SetExplored()
        {
            THROW_IF_NULL();
            s_SetExplored.Call<void, RoomVolume>(*this);
        }
    );
    METHOD_WRAPPER(SetExplored);
END_CLASS();


BEGIN_CLASS_BASE_EX(LevelPoint, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "LevelPoint");
    FIELD(Room, RoomVolume);
END_CLASS();


BEGIN_CLASS_BASE_EX(LevelGenerator, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "LevelGenerator");
    CUSTOM_CODE(
        void EnemySpawn(EnemySetup enemySetup, Unity::Vector3 position)
        {
            THROW_IF_NULL();
            s_EnemySpawn.Call<void>(*this, enemySetup, System::Box(position));
        }
    );
    STATIC_FIELD(Instance, LevelGenerator);
    FIELD(LevelPathPoints, System::List<LevelPoint>);
    FIELD(Generated, bool);
    METHOD_WRAPPER(EnemySpawn);
END_CLASS();


BEGIN_CLASS_BASE_EX(EnemySlowMouth, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "EnemySlowMouth");
    FIELD(attachedTimer, float);
END_CLASS();


BEGIN_CLASS_BASE_EX(MenuManager, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "MenuManager");
    STATIC_FIELD(instance, MenuManager);
    FIELD(currentMenuPage, Component);
END_CLASS();


BEGIN_CLASS_BASE_EX(PhysGrabObjectImpactDetector, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PhysGrabObjectImpactDetector");
    CUSTOM_CODE(
        void HealLogic(float healAmount, const Unity::Vector3& healingPoint)
        {
            s_HealLogic.Call<void>(*this, healAmount, System::Box(healingPoint));
        }
    );
    FIELD(isValuable, bool);
    FIELD(impactDisabledTimer, float);
    FIELD(photonView, Unity::Photon::PhotonView);
    METHOD_WRAPPER(FixedUpdate);
    METHOD_WRAPPER(Break);
    METHOD_WRAPPER(DestroyObject);
    METHOD_WRAPPER(HealLogic);
END_CLASS();


BEGIN_CLASS_BASE_EX(ItemBattery, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ItemBattery");
    CUSTOM_CODE(
        void SetBatteryLife(int batteryLife)
        {
            THROW_IF_NULL();
            s_SetBatteryLife.Call<void>(*this, batteryLife);
        }
        void BatteryFullPercentChange(int batteryLifeInt, bool charge = false, bool playSound = true)
        {
            THROW_IF_NULL();
            s_BatteryFullPercentChange.Call<void>(*this, batteryLifeInt, charge, playSound);
        }
    );
    FIELD(batteryLife, float);
    FIELD(batteryLifeInt, int);
    FIELD(batteryBars, int);
    FIELD(physGrabObject, PhysGrabObject);
    METHOD_WRAPPER(Update);
    METHOD_WRAPPER(SetBatteryLife);
    METHOD_WRAPPER(BatteryFullPercentChange);
END_CLASS();


BEGIN_CLASS_BASE_EX(ValuableObject, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ValuableObject");
    CUSTOM_CODE(
        void Discover(int state)
        {
            THROW_IF_NULL();
            s_Discover.Call<void, ValuableObject, int>(*this, state);
        }
    );
    FIELD(physGrabObject, PhysGrabObject);
    FIELD(dollarValueCurrent, float);
    METHOD_WRAPPER(Discover);
END_CLASS();


BEGIN_CLASS_BASE_EX(CosmeticWorldObjectSetup, System, Object)
    META_NESTED("Assembly-CSharp", "", "ValuableDirector", "CosmeticWorldObjectSetup");
    FIELD(prefab, PrefabRef);
END_CLASS();


BEGIN_CLASS_BASE_EX(ValuableDirector, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ValuableDirector");
    STATIC_FIELD(instance, ValuableDirector);
    FIELD(valuableList, System::List<ValuableObject>);
    FIELD(cosmeticWorldObjectSetups, System::List<CosmeticWorldObjectSetup>);
    METHOD_WRAPPER(Awake);
END_CLASS();


BEGIN_CLASS_BASE_EX(ItemGun, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ItemGun");
    FIELD(gunRandomSpread, float);
    FIELD(physGrabObject, PhysGrabObject);
    FIELD(gunMuzzle, Unity::Transform);
    FIELD(gunRange, float);
    METHOD_WRAPPER(Shoot);
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS_BASE_EX(Item, Unity, Object)
    META("Assembly-CSharp", "", "Item");
    FIELD(prefab, PrefabRef);
    FIELD(itemName, System::String);
    FIELD(itemNameLocalized, LocalizedAsset);
END_CLASS();


BEGIN_CLASS(LocalizationManager)
    META("Assembly-CSharp", "", "LocalizationManager");
    METHOD_WRAPPER(SwitchLocale);
END_CLASS();


BEGIN_CLASS_BASE_EX(StatsManager, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "StatsManager");
    CUSTOM_CODE(
        void LoadItemsFromFolder()
        {
            THROW_IF_NULL();
            s_LoadItemsFromFolder.Call<void, StatsManager>(*this);
        }
    );
    STATIC_FIELD(instance, StatsManager);
    FIELD(itemDictionary, System::Dictionary<System::String COMMA Item>);
    METHOD_WRAPPER(LoadItemsFromFolder);
END_CLASS();


BEGIN_CLASS_BASE_EX(ExtractionPoint, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "ExtractionPoint");
    FIELD(isLocked, bool);
    FIELD(currentState, int);
    CUSTOM_CODE(
        void HaulGoalSet(int value)
        {
            THROW_IF_NULL();
            s_HaulGoalSet.Call<void, ExtractionPoint, int>(*this, value);
        }
        void OnClick()
        {
            THROW_IF_NULL();
            s_OnClick.Call<void, ExtractionPoint>(*this);
        }
    );
    METHOD_WRAPPER(HaulGoalSet);
    METHOD_WRAPPER(OnClick);
END_CLASS();


BEGIN_CLASS_BASE_EX(CosmeticWorldObject, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "CosmeticWorldObject");
    FIELD(rarity, int);
END_CLASS();


BEGIN_CLASS_BASE_EX(RoundDirector, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "RoundDirector");
    CUSTOM_CODE(
        void ExtractionPointsUnlock()
        {
            THROW_IF_NULL();
            s_ExtractionPointsUnlock.Call<void>(*this);
        }
    );
    STATIC_FIELD(instance, RoundDirector);
    FIELD(extractionPointActive, bool);
    FIELD(extractionPointCurrent, ExtractionPoint);
    FIELD(extractionPointList, System::List<Unity::GameObject>);
    FIELD(cosmeticWorldObjects, System::List<CosmeticWorldObject>);
    METHOD_WRAPPER(ExtractionPointsUnlock);
END_CLASS();


BEGIN_CLASS(ExtractionPoint_State)
    META_NESTED("Assembly-CSharp", "", "ExtractionPoint", "State");
    ENUM_VALUE(Complete);
    ENUM_VALUE(Active);
    ENUM_VALUE(Idle);
END_CLASS();


BEGIN_CLASS_BASE_EX(TruckSafetySpawnPoint, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "TruckSafetySpawnPoint");
    STATIC_FIELD(instance, TruckSafetySpawnPoint);
END_CLASS();


BEGIN_CLASS_BASE_EX(PlayerDeathHead, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "PlayerDeathHead");
    FIELD(colliders, System::Array<Unity::Collider>);
    FIELD(meshRenderers, System::List<Unity::MeshRenderer>);
    FIELD(eyeRenderers, System::Array<Unity::MeshRenderer>);
END_CLASS();


BEGIN_CLASS_BASE_EX(MetaManager, Unity, MonoBehaviour)
    META("Assembly-CSharp", "", "MetaManager");
    CUSTOM_CODE(
        bool CosmeticUnlockAll()
        {
            THROW_IF_NULL();
            return s_CosmeticUnlockAll.Call<bool, MetaManager>(*this);
        }
        void Reset()
        {
            THROW_IF_NULL();
            s_Reset.Call<void, MetaManager>(*this);
        }
    );
    STATIC_FIELD(instance, MetaManager);
    FIELD(cosmeticUnlocks, void*);
    METHOD_WRAPPER(CosmeticEquip);
    METHOD_WRAPPER(CosmeticUnlockAll);
    METHOD_WRAPPER(Reset);
END_CLASS();


BEGIN_CLASS_BASE_EX(EventSystem, Unity, MonoBehaviour)
    META("UnityEngine.UI", "UnityEngine.EventSystems", "EventSystem");
    METHOD_WRAPPER(Update);
END_CLASS();


BEGIN_CLASS(UnityCursor)
    META("UnityEngine.CoreModule", "UnityEngine", "Cursor");
    METHOD_WRAPPER(set_visible);
END_CLASS();


BEGIN_CLASS(PostProcessLayer)
    META("Unity.Postprocessing.Runtime", "UnityEngine.Rendering.PostProcessing", "PostProcessLayer");
    METHOD_WRAPPER(BuildCommandBuffers);
END_CLASS();


BEGIN_CLASS(Physics)
    META("UnityEngine.PhysicsModule", "UnityEngine", "Physics");
    METHOD_WRAPPER_EX(Raycast, "System.Boolean(UnityEngine.Vector3,UnityEngine.Vector3,UnityEngine.RaycastHit&,System.Single,System.Int32,UnityEngine.QueryTriggerInteraction)");
END_CLASS();


BEGIN_CLASS(Camera)
    META("UnityEngine.CoreModule", "UnityEngine", "Camera");
    METHOD_WRAPPER(FireOnPreRender);
END_CLASS();


BEGIN_CLASS(MenuPageCosmetics)
    META("Assembly-CSharp", "", "MenuPageCosmetics");
    METHOD_WRAPPER(RefreshScrollContent);
END_CLASS();


BEGIN_CLASS(MenuElementCosmeticButton)
    META("Assembly-CSharp", "", "MenuElementCosmeticButton");
    METHOD_WRAPPER(Start);
END_CLASS();