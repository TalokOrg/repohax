#pragma once

#define LOC_LIST(X) \
X(LocKey_Stats, L"Stats", L"Статы", L"属性") \
X(LocKey_Invulnerability, L"Invulnerability", L"Неуязвимость", L"无敌") \
X(LocKey_HealToMax, L"Heal to max", L"Полностью исцелиться", L"回满生命值") \
X(LocKey_Movement, L"MOVEMENT", L"ПЕРЕДВИЖЕНИЕ", L"移动") \
X(LocKey_InfStamina, L"Infinite stamina", L"Беск. выносливость", L"无限耐力") \
X(LocKey_WalkingSpeed, L"Walking speed", L"Скорость ходьбы", L"步行速度") \
X(LocKey_RunningSpeed, L"Running speed", L"Скорость бега", L"奔跑速度") \
X(LocKey_CrouchingSpeed, L"Crouching speed", L"Скорость приседа", L"蹲行速度") \
X(LocKey_InfJumps, L"Infinite jumps", L"Беск. прыжки", L"无限跳跃") \
X(LocKey_NeverTumble, L"Never tumble", L"Не падать", L"防跌倒") \
\
X(LocKey_Grabbing, L"GRABBING", L"ЗАХВАТ", L"抓取") \
X(LocKey_HighStrength, L"High strength", L"Высокая сила", L"高力量") \
X(LocKey_UnlimitedRange, L"Unlimited range", L"Беск. дальность", L"无限范围") \
X(LocKey_Powerups_Large, L"POWERUPS", L"УСИЛЕНИЯ", L"强化功能") \
X(LocKey_Powerups_Small, L"Powerups", L"Усиления", L"强化功能") \
X(LocKey_AutoApply, L"Auto apply", L"Авто-применение", L"自动应用") \
X(LocKey_Enabled, L"Enabled", L"Включено", L"已启用") \
X(LocKey_MaxHealth, L"Max health", L"Макс. здоровье", L"最大生命值") \
X(LocKey_GrabRange, L"Grab range", L"Дальность захвата", L"抓取范围") \
X(LocKey_JumpsCount, L"Jumps count", L"Кол-во прыжков", L"跳跃次数") \
X(LocKey_ManualApply, L"Manual apply", L"Ручное применение", L"手动应用") \
\
X(LocKey_HealthPacks, L"Health packs", L"Аптечки", L"医疗包") \
\
X(LocKey_Players_Large, L"PLAYERS", L"ИГРОКИ", L"玩家列表") \
X(LocKey_Players_Small, L"Players", L"Игроки", L"玩家列表") \
X(LocKey_Wallhack, L"Wallhack", L"Видно сквозь стены", L"透视功能") \
X(LocKey_Chams, L"Chams", L"Чамсы", L"色块透视") \
X(LocKey_VoiceChat, L"VOICE CHAT", L"ГОЛОСОВОЙ ЧАТ", L"语音聊天") \
X(LocKey_Alive, L"Alive", L"Живых", L"活人") \
X(LocKey_Dead, L"Dead", L"Мертвых", L"死人") \
X(LocKey_Tumble, L"Tumble", L"Уронить", L"击倒") \
X(LocKey_Kill, L"Kill", L"Убить", L"击杀") \
X(LocKey_Revive, L"Revive", L"Воскресить", L"复活") \
\
X(LocKey_Enemies_Large, L"ENEMIES", L"ВРАГИ", L"敌人") \
X(LocKey_Enemies_Small, L"Enemies", L"Враги", L"敌人") \
X(LocKey_Spawn, L"Spawn", L"Спавн", L"生成") \
X(LocKey_Blind, L"Blind", L"Не видят игроков", L"敌人致盲") \
X(LocKey_HealthHost, L"Enemy health is only visible to the host", L"Здоровье отображается только у хоста", L"仅房主可见敌人生命值") \
X(LocKey_NoGrabTimeLimit, L"No grab time limit", L"Без лимита времени захвата", L"无限抓取时间") \
X(LocKey_Vision_Large, L"VISION", L"ЗРЕНИЕ", L"视觉") \
X(LocKey_Vision_Small, L"Vision", L"Зрение", L"视觉") \
X(LocKey_RemoveEffects, L"Remove effects", L"Убрать эффекты", L"移除特效") \
X(LocKey_ThirdPerson, L"Third person", L"Третье лицо", L"第三人称") \
X(LocKey_FieldOfView, L"Field of view", L"Угол обзора", L"视野") \
X(LocKey_Flashlight, L"FLASHLIGHT", L"ФОНАРИК", L"手电筒") \
X(LocKey_Intensity, L"Intensity", L"Интенсивность", L"亮度") \
X(LocKey_Angle, L"Angle", L"Угол", L"角度") \
X(LocKey_WorksWhileCrouching, L"Works while crouching", L"Работает в приседе", L"下蹲时有效") \
\
X(LocKey_Valuables_Large, L"VALUABLES", L"ЦЕННОСТИ", L"贵重物品") \
X(LocKey_Valuables_Small, L"Valuables", L"Ценности", L"贵重物品") \
X(LocKey_DisplayThroughWalls, L"Wallhack", L"Видно сквозь стены", L"透视显示") \
X(LocKey_XrayHighlight, L"Chams", L"Чамсы", L"X光高亮") \
X(LocKey_ValuablesDontGetDmg, L"Do not get damage", L"Не получают урона", L"免受伤害") \
X(LocKey_SetValueToMax, L"Set value to max", L"Максимальная цена", L"将价值设为最大") \
X(LocKey_SetValueTo0, L"Set value to 0", L"Обнулить цену", L"将价值设为0") \
X(LocKey_SeeExtrPoints, L"Show extraction points", L"Показывать точки сбора", L"显示撤离点") \
X(LocKey_ActiveNextExtrPoint, L"Active next extr. point", L"Активир. след. точку сбора", L"激活下一个撤离点") \
X(LocKey_Items_Large, L"ITEMS", L"ПРЕДМЕТЫ", L"物品") \
X(LocKey_Items_Small, L"Items", L"Предметы", L"物品") \
X(LocKey_MaxBattery, L"Max battery", L"Макс. батарея", L"最大电量") \
X(LocKey_LaserCrosshairs, L"Laser crosshair", L"Лазерный прицел", L"激光准星") \
\
X(LocKey_Level_Large, L"LEVEL", L"УРОВЕНЬ", L"关卡") \
X(LocKey_Level_Small, L"Level", L"Уровень", L"关卡") \
X(LocKey_MapFilter, L"Map filter", L"Фильтр карт", L"地图筛选") \
X(LocKey_HeadmanManor, L"Headman Manor", L"Поместье Старосты", L"村长庄园") \
X(LocKey_McJannekStation, L"McJannek Station", L"Станция Мак-Джаннек", L"麦克詹尼克站") \
X(LocKey_MuseumOfHumanArt, L"Museum of Human Art", L"Музей человеческого искусства", L"人类艺术博物馆") \
X(LocKey_SwiftbroomAcademy, L"Swiftbroom Academy", L"Академия Свифтбрум", L"疾帚学院") \
X(LocKey_Completed, L"Completed", L"Завершено", L"已完成") \
X(LocKey_GoNextLevel, L"Go next level", L"Следующий уровень", L"前往下一关") \
X(LocKey_Truck, L"TRUCK", L"ГРУЗОВИК", L"卡车") \
X(LocKey_TeleportInto, L"Teleport inside", L"Телепортироваться внутрь", L"传送至内部") \
X(LocKey_Miscellaneous_Large, L"MISCELLANEOUS", L"РАЗНОЕ", L"杂项") \
X(LocKey_Miscellaneous_Small, L"Miscellaneous", L"Разное", L"杂项") \
X(LocKey_DeadHeadMaxBattery, L"Dead head max battery", L"Макс. батарея мертвой головы", L"死头最大电量") \
\
X(LocKey_Cosmetics, L"COSMETICS", L"ВНЕШНИЙ ВИД", L"外观") \
X(LocKey_AllUnlocked, L"Everything unlocked", L"Все открыто", L"全解锁") \
X(LocKey_BoxesEsp, L"Boxes ESP", L"Отображение ящиков", L"箱子透视") \
X(LocKey_SoloOrHost, L"host / singleplayer only", L"только хост / один. режим", L"仅限房主 / 单人模式") \
X(LocKey_EffFps, L"effects fps", L"Влияет на FPS", L"影响 FPS") \
X(LocKey_NotHighlighted, L"some objects may not be highlighted", L"некоторые объекты не подсвечиваются", L"部分物体可能不会高亮显示") \
X(LocKey_ApplyAids, L"apply bought aid kits to yourself", L"применять купленные аптечки на себя", L"将购买的医疗包应用到自己身上") \
X(LocKey_TumbleHint, L"disable tumbling from external sources", L"отключить падение от внеш. ист.", L"禁用因外部原因导致的跌倒") \
\
X(LocKey_CrouchRest, L"Crouch rest", L"Восст. в приседе", L"蹲下恢复") \
X(LocKey_ExtraJump, L"Extra jump", L"Доп. прыжок", L"额外跳跃") \
X(LocKey_Range, L"Range", L"Дальность", L"范围") \
X(LocKey_SprintSpeed, L"Sprint speed", L"Скорость бега", L"冲刺速度") \
X(LocKey_Stamina, L"Stamina", L"Выносливость", L"耐力") \
X(LocKey_Strength, L"Strength", L"Сила", L"力量") \
X(LocKey_Launch, L"Launch", L"Запуск", L"启动") \
X(LocKey_Wings, L"Wings", L"Крылья", L"翅膀") \
X(LocKey_Health, L"HEALTH", L"ЗДОРОВЬЕ", L"生命值") \
X(LocKey_PlayersCount, L"Players count", L"Счетчик игроков", L"玩家数量") \
X(LocKey_Climb, L"Climb", L"Карабканье", L"攀爬") \
X(LocKey_HeadBattery, L"Head battery", L"Заряд головы", L"头部电池") \
X(LocKey_Small, L"Small", L"Маленькая", L"小") \
X(LocKey_Medium, L"Medium", L"Средняя", L"中") \
X(LocKey_Large, L"Large", L"Большая", L"大") \
X(LocKey_Unknown, L"Unknown", L"Неизвестное", L"未知") \
\
X(LocKey_Repo, L"R.E.P.O.", L"R.E.P.O.", L"R.E.P.O.") \
X(LocKey_Settings, L"Settings", L"Настройки", L"设置") \
X(LocKey_Language, L"Language", L"Язык", L"语言") \
X(LocKey_OpenCloseOverlay, L"Open / close overlay", L"Открыть / закрыть меню", L"打开 / 关闭菜单") \
X(LocKey_Updated, L"Updated: 2026-10-07", L"Обновлено: 2026-10-07", L"更新于：2026-10-07") \
\
X(LocKey_Theme, L"Theme", L"Тема", L"主题") \
X(LocKey_Dark, L"Dark", L"Темная", L"深色") \
X(LocKey_Light, L"Light", L"Светлая", L"浅色") \


//namespace Cheat
//{
enum LocKey
{
#define X(key, en, ru, ch) key,
    LOC_LIST(X)
#undef X
    LocKey_Count
};

enum Lang
{
    Lang_Eng,
    Lang_Ru,
    Lang_Ch,
    Lang_Count
};

inline constexpr ::WStringView g_LocDict[Lang_Count][LocKey_Count] = 
{
    {
        #define X(key, en, ru, ch) en,
        LOC_LIST(X)
        #undef X
    },
    {
        #define X(key, en, ru, ch) ru,
        LOC_LIST(X)
        #undef X
    },
    {
        #define X(key, en, ru, ch) ch,
        LOC_LIST(X)
        #undef X
    }
};

inline constexpr ::WStringView g_StatusDict[3][15] = 
{
    {
        L"Injury",
        L"Hunger",
        L"Cold",
        L"Poison",
        L"Crab",
        L"Curse",
        L"Drowsy",
        L"Weight",
        L"Hot",
        L"Thorns",
        L"Spores",
        L"Web",
        L"Arrow",
        L"Petrify",
        L"FlyTrap"
    },
    {
        L"Травма",
        L"Голод",
        L"Холод",
        L"Отравление",
        L"Краб",
        L"Проклятие",
        L"Сонливость",
        L"Перегруз",
        L"Жара",
        L"Шипы",
        L"Споры",
        L"Паутина",
        L"Стрела",
        L"Окаменение",
        L"Мухоловка"
    },
    {
        L"受伤",
        L"饥饿",
        L"寒冷",
        L"中毒",
        L"螃蟹",
        L"诅咒",
        L"昏昏欲睡",
        L"超重",
        L"炎热",
        L"荆棘",
        L"孢子",
        L"蛛网",
        L"箭矢",
        L"石化",
        L"捕蝇草"
    }
};

