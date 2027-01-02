// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_VSH_BOSS_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_VSH_BOSS_INCLUDED

// The Versus Saxton Hale boss (goal_vsh.inc): when it comes, which robot it
// is, what it is made into, and its end.
// It is one of the wave's own robots, made the boss where it stands: the wave
// counts it as the robot it was (its wave icon), so the wave ends when it dies
// and the robots after it fall. Only TF2's stock parts: a giant robot model of
// its class, stock attributes, and TF2's giant sound.
// Included from goal_vsh.inc.

// Its health for six humans (tank_scale.inc scales it like a Tank's).
#define AOT_VSH_HEALTH 15000
// Giant robot size.
#define AOT_VSH_SCALE 1.75
// Under this it is made giant again (something shrank it to get it unstuck),
// at most every AOT_VSH_REGROW seconds.
#define AOT_VSH_SCALE_LOW 1.7
#define AOT_VSH_REGROW 5.0
// The Medic, Sniper, Spy and Engineer have no giant robot model: one of them
// becomes the boss only when no other robot could for this long.
#define AOT_VSH_PICK_AFTER 10.0
// A robot this far from RED's last area counts as this much nearer for being
// a giant already, or a Heavy (the boss's look).
#define AOT_VSH_GIANT_LEAD 2000.0
#define AOT_VSH_CLASS_LEAD 4000.0
// TFBot's MELEE_ONLY weapon restriction.
#define AOT_VSH_MELEE_ONLY 1

// The boss's punches and slam, times the Tank's damage scale.
#define AOT_VSH_MELEE_BONUS 3.0
float g_AotVshDamageScale = 1.0;
float g_NextAotVshGrowAt;

// The giant robot model of each class TF2 has one for, or "" (index: TFClassType).
char g_AotVshBossModels[][] = {
    "",
    "models/bots/scout_boss/bot_scout_boss.mdl",
    "",
    "models/bots/soldier_boss/bot_soldier_boss.mdl",
    "models/bots/demo_boss/bot_demo_boss.mdl",
    "",
    "models/bots/heavy_boss/bot_heavy_boss.mdl",
    "models/bots/pyro_boss/bot_pyro_boss.mdl",
    "",
    ""
};
// Each class's own health (TF2's), which "max health additive bonus" adds to.
int g_AotVshClassHealth[] = { 0, 125, 125, 200, 175, 150, 300, 175, 125, 125 };

void PrecacheAotVshBoss()
{
    for (int i = 0; i < sizeof(g_AotVshBossModels); i++)
    {
        if (g_AotVshBossModels[i][0] != '\0')
        {
            PrecacheModel(g_AotVshBossModels[i]);
        }
    }
    PrecacheScriptSound("MVM.GiantHeavyEntrance");
}

// The boss alive, or -1.
int GetAotVshBoss()
{
    int client = g_AotVshBoss != 0 ? GetClientOfUserId(g_AotVshBoss) : 0;
    return client > 0 && IsAotRobot(client) ? client : -1;
}

// ---- When it comes -----------------------------------------------------------------

// Robots the wave still has to spawn: those its wave icons count (normal ones,
// the robots the wave waits for, Tanks too) minus those alive now. left is
// what the icons count. -1 without the objective resource.
int CountAotVshToSpawn(int &left)
{
    left = 0;
    int resource = GetAotObjectiveResource();
    if (resource == -1)
    {
        return -1;
    }
    char names[24][64];
    int normal[24];
    int slots;
    for (int half = 0; half < 2; half++)
    {
        char counts[48];
        char flags[48];
        char icons[48];
        strcopy(counts, sizeof(counts), half == 0 ? "m_nMannVsMachineWaveClassCounts" : "m_nMannVsMachineWaveClassCounts2");
        strcopy(flags, sizeof(flags), half == 0 ? "m_nMannVsMachineWaveClassFlags" : "m_nMannVsMachineWaveClassFlags2");
        strcopy(icons, sizeof(icons), half == 0 ? "m_iszMannVsMachineWaveClassNames" : "m_iszMannVsMachineWaveClassNames2");
        int size = GetEntPropArraySize(resource, Prop_Send, counts);
        for (int i = 0; i < size && slots < sizeof(names); i++)
        {
            int count = GetEntProp(resource, Prop_Send, counts, _, i);
            if (count > 0 && (GetEntProp(resource, Prop_Send, flags, _, i) & AOT_VSH_ICON_NORMAL))
            {
                GetEntPropString(resource, Prop_Send, icons, names[slots], sizeof(names[]), i);
                normal[slots++] = count;
                left += count;
            }
        }
    }
    return left - CountAotVshAliveNormal(names, normal, slots);
}

// Robots and Tanks alive that a normal wave icon counts. A support robot (its
// icon only a support one) does not; with no icon to read every robot does.
int CountAotVshAliveNormal(const char[][] names, const int[] normal, int slots)
{
    int alive;
    char icon[64];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotRobot(client))
        {
            continue;
        }
        if (!HasEntProp(client, Prop_Send, "m_iszClassIcon"))
        {
            alive++;
            continue;
        }
        GetEntPropString(client, Prop_Send, "m_iszClassIcon", icon, sizeof(icon));
        for (int i = 0; i < slots; i++)
        {
            if (normal[i] > 0 && StrEqual(names[i], icon, false))
            {
                alive++;
                break;
            }
        }
    }
    int team = GetAotRobotTeam();
    int tank = -1;
    while ((tank = FindEntityByClassname(tank, "tank_boss")) != -1)
    {
        alive += GetEntProp(tank, Prop_Send, "m_iTeamNum") == team ? 1 : 0;
    }
    return alive;
}

// ---- Which robot -------------------------------------------------------------------

// The robot out on the map nearest RED's last area, a giant or a Heavy before
// others. None in a spawn room or still spawning, and never a Sentry Buster.
void TryAotVshBoss()
{
    float area[3];
    if (!FindAotVshLastArea(area))
    {
        return;
    }
    bool anyClass = GetGameTime() - g_AotVshDueAt >= AOT_VSH_PICK_AFTER;
    int best = -1;
    float bestScore;
    float origin[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotRobot(client) || IsAotSentryBuster(client) || TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden))
        {
            continue;
        }
        int class = view_as<int>(TF2_GetPlayerClass(client));
        bool model = class < sizeof(g_AotVshBossModels) && g_AotVshBossModels[class][0] != '\0';
        if (!model && !anyClass)
        {
            continue;
        }
        GetClientAbsOrigin(client, origin);
        if (IsAotInRespawnRoom(origin))
        {
            continue;
        }
        float score = GetVectorDistance(origin, area);
        score += IsAotGiant(client) ? 0.0 : AOT_VSH_GIANT_LEAD;
        score += class == view_as<int>(TFClass_Heavy) ? 0.0 : (model ? AOT_VSH_CLASS_LEAD : 2.0 * AOT_VSH_CLASS_LEAD);
        if (best == -1 || score < bestScore)
        {
            best = client;
            bestScore = score;
        }
    }
    if (best != -1)
    {
        MakeAotVshBoss(best);
    }
}

// ---- What it is made into ----------------------------------------------------------

void MakeAotVshBoss(int client)
{
    int players = CountAotHumans(GetAotDefendTeam());
    float server = GetAotTankServerScale();
    bool scaled = IsAotTankScaled();
    float scale = scaled ? GetAotTankHealthScale(players, server) : 1.0;
    g_AotVshDamageScale = scaled ? GetAotTankDamageScale(players, server) : 1.0;
    int health = GetAotTankScaledHealth(AOT_VSH_HEALTH, scale);
    int class = view_as<int>(TF2_GetPlayerClass(client));
    if (class >= sizeof(g_AotVshBossModels))
    {
        class = 0;
    }
    bool giant = IsAotGiant(client);

    g_AotVshPhase = AOT_VSH_BOSS;
    g_AotVshBoss = GetClientUserId(client);
    g_AotVshMax = health;
    g_AotVshGrown = false;
    g_NextAotVshGrowAt = 0.0;

    // Fists, a sword, a bat: whatever its melee weapon is, and nothing else.
    TF2_RemoveWeaponSlot(client, TFWeaponSlot_Primary);
    TF2_RemoveWeaponSlot(client, TFWeaponSlot_Secondary);
    RunAotScript(client, "self.AddWeaponRestriction(%d)", AOT_VSH_MELEE_ONLY);
    int melee = GetPlayerWeaponSlot(client, TFWeaponSlot_Melee);
    if (melee != -1)
    {
        RunAotScript(client, "self.Weapon_Switch(EntIndexToHScript(%d))", melee);
    }
    if (g_AotVshBossModels[class][0] != '\0')
    {
        RunAotScript(client, "self.SetCustomModelWithClassAnimations(\"%s\")", g_AotVshBossModels[class]);
    }
    SetEntProp(client, Prop_Send, "m_bIsMiniBoss", 1);
    AddAotPlayerAttribute(client, "max health additive bonus", float(health - g_AotVshClassHealth[class]));
    AddAotPlayerAttribute(client, "move speed bonus", 0.85);
    AddAotPlayerAttribute(client, "damage bonus", AOT_VSH_MELEE_BONUS * g_AotVshDamageScale);
    AddAotPlayerAttribute(client, "damage force reduction", 0.3);
    AddAotPlayerAttribute(client, "airblast vulnerability multiplier", 0.3);
    AddAotPlayerAttribute(client, "cancel falling damage", 1.0);
    SetEntityHealth(client, health);
    CreateTimer(0.2, Timer_AotVshBossHealth, g_AotVshBoss, TIMER_FLAG_NO_MAPCHANGE);
    StartAotVshPowers(client);
    KeepAotVshBossSize(client);

    EmitGameSoundToAll("MVM.GiantHeavyEntrance", client);
    AnnounceAotVshBoss(health);
    LogMessage("AOT: %N becomes the boss of wave %d on %s: %d health (%d for six humans, scale %.2f for %d humans and server x%.2f), damage x%.2f",
        client, GetAotWave(), g_AotMap, health, AOT_VSH_HEALTH, scale, players, server, g_AotVshDamageScale);
    AotTrace("aot_vsh_boss", "client=%d userid=%d class=%d giant=%d health=%d base=%d players=%d server=%.2f scale=%.2f damage=%.2f",
        client, g_AotVshBoss, class, giant ? 1 : 0, health, AOT_VSH_HEALTH, players, server, scale, g_AotVshDamageScale);
}

void AnnounceAotVshBoss(int health)
{
    char here[128];
    char kill[128];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotReader(client))
        {
            AotText(client, here, sizeof(here), "The robots' Hale boss is here! Health: %d", health);
            AotText(client, kill, sizeof(kill), "Kill it to win the wave!");
            PrintCenterText(client, "%s%s%s", here, AOT_GAP, kill);
        }
    }
    AotChatAll("The robots' Hale boss is here! Health: %d", health);
    AotChatAll("It wins the wave if it reaches your last area or kills all of you.");
}

// Its health once its attributes hold, and what TF2 then gives as its most.
public Action Timer_AotVshBossHealth(Handle timer, int userid)
{
    int client = GetAotVshBoss();
    if (client == -1 || userid != g_AotVshBoss)
    {
        return Plugin_Stop;
    }
    SetEntityHealth(client, g_AotVshMax);
    int resource = GetPlayerResourceEntity();
    int most = resource != -1 ? GetEntProp(resource, Prop_Send, "m_iMaxHealth", _, client) : 0;
    AotTrace("aot_vsh_health", "client=%d health=%d max=%d tf_max=%d", client, GetClientHealth(client), g_AotVshMax, most);
    return Plugin_Stop;
}

// Giant size where it has room for it; tried again each tick until then, and
// again when something shrank it.
void KeepAotVshBossSize(int boss)
{
    if (g_AotVshGrown && GetEntPropFloat(boss, Prop_Send, "m_flModelScale") < AOT_VSH_SCALE_LOW && AotDue(g_NextAotVshGrowAt, AOT_VSH_REGROW))
    {
        g_AotVshGrown = false;
    }
    if (g_AotVshGrown)
    {
        return;
    }
    float origin[3];
    float stand[3];
    GetClientAbsOrigin(boss, origin);
    if (!FindAotRobotStandAt(boss, origin, AOT_VSH_SCALE, AOT_FIT_MARGIN, stand))
    {
        return;
    }
    if (GetVectorDistance(origin, stand) > 1.0)
    {
        TeleportEntity(boss, stand, NULL_VECTOR, NULL_VECTOR);
    }
    SetAotRobotScale(boss, AOT_VSH_SCALE, 0.5);
    g_AotVshGrown = true;
    AotTrace("aot_vsh_grow", "client=%d scale=%.2f lifted=%.0f", boss, AOT_VSH_SCALE, stand[2] - origin[2]);
}

// ---- Its end -----------------------------------------------------------------------

// The boss died: the wave is won. Its minions fall with it, and the robots the
// wave still spawns fall at their spawn (goal_vsh.inc), so the wave ends.
// Tanks are left to the humans. Gone without dying (kicked, moved team): the
// next robot out becomes the boss.
void EndAotVshBoss(int killer, const char[] why)
{
    if (g_AotVshPhase != AOT_VSH_BOSS)
    {
        return;
    }
    StopAotVshPowers(GetClientOfUserId(g_AotVshBoss));
    if (StrEqual(why, "gone"))
    {
        g_AotVshPhase = AOT_VSH_DUE;
        g_AotVshDueAt = GetGameTime();
        g_AotVshBoss = 0;
        LogMessage("AOT: the boss of wave %d on %s is gone without dying; the next robot out takes its place", GetAotWave(), g_AotMap);
        AotTrace("aot_vsh_gone", "wave=%d", GetAotWave());
        return;
    }
    g_AotVshPhase = AOT_VSH_DOWN;
    int felled;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotRobot(client))
        {
            FellAotVshRobot(client);
            felled++;
        }
    }
    bool human = killer > 0 && killer <= MaxClients && IsClientInGame(killer);
    if (human)
    {
        char name[AOT_SHOWN_NAME];
        GetAotShownName(killer, name, sizeof(name));
        AotChatAll("%s killed the robots' Hale boss! Its minions fall with it.", name);
    }
    else
    {
        AotChatAll("The robots' Hale boss is dead! Its minions fall with it.");
    }
    LogMessage("AOT: the boss of wave %d on %s is %s by %s; %d robots fall with it", GetAotWave(), g_AotMap, why,
        human ? "a human" : "the world", felled);
    AotTrace("aot_vsh_down", "wave=%d by=%s killer=%d felled=%d max=%d", GetAotWave(), why, human ? killer : 0, felled, g_AotVshMax);
}
