// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_TEAM_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_TEAM_INCLUDED

// AOT: reversed team mode. When all humans play BLU (team mode, team_side.inc)
// the map loads with its teams swapped (map_swap.inc) and the mission's robots
// play RED, with no filler bots: they spawn where they always do, in the
// attackers' base (RED's now), and push the cart, take the points, the hill
// or BLU's intel, while the humans defend as BLU. Every map type reverses.
// With the humans attacking as BLU (blu_attack.inc) the robots play RED the
// same way, only from RED's spawn rooms and guarding RED's base.
// TF2's wave spawner always puts a robot on BLU (TF_TEAM_PVE_INVADERS) and
// applies its items there, so a frame after it spawns AOT moves it to RED with
// VScript's ForceChangeTeam where it stands: that keeps it alive, with its
// model, items, attributes and conditions (ChangeClientTeam would kill it),
// and paints its weapons and cosmetics RED.
// Mann vs. Machine robot behavior does not care about teams: a RED robot goes
// for the enemy's flag and delivers it at its own team's capture zone
// (CTFBotDeliverFlag, CTFBotMvMDeployBomb), and dies, drops cash and counts
// for the wave the same way.
// What only invaders get, and AOT gives RED's robots back every tick: full
// ammo and metal, a full cloak, and uber inside RED's spawn rooms.
// A dead RED robot goes to spectator, where the spawner takes its bots from,
// a frame after it dies (not for a Dead Ringer's fake death); so does every
// RED robot when a wave ends, the round restarts or the mode changes.
// blu_slots.inc keeps TF2's robot limit right while robots play RED.
// Included from aot.sp, after team_side.inc.

// Who AOT moved to RED: the userid, so a reused slot does not count.
int g_AotRedRobot[MAXPLAYERS + 1];
bool g_AotFlipping[MAXPLAYERS + 1];

void InitAotRobotTeam()
{
    HookEvent("player_death", OnAotRobotTeamDeath);
    HookEvent("teamplay_round_start", OnAotRobotTeamRoundStart, EventHookMode_PostNoCopy);
}

// ---- Events ---------------------------------------------------------------

// Every player_spawn (modes.inc).
void OnAotRobotTeamSpawn(int client)
{
    if (!IsAotMissionBot(client) || g_AotFlipping[client])
    {
        return;
    }
    int team = GetClientTeam(client);
    if (team == view_as<int>(TFTeam_Red) && IsAotRedRobot(client))
    {
        // TF2 respawned a RED robot in RED's base: it belongs on the bench.
        RequestFrame(Frame_AotBenchRobot, GetClientUserId(client));
    }
    else if (team == view_as<int>(TFTeam_Blue) && IsAotRobotsRed() && !IsAotMvmMap() && IsAotMvmGame())
    {
        RequestFrame(Frame_AotFlipRobot, GetClientUserId(client));
    }
}

public void OnAotRobotTeamDeath(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    // TF_DEATHFLAG_DEADRINGER: a spy's fake death, the robot lives on.
    if (IsAotClient(client) && IsAotRedRobot(client) && !(event.GetInt("death_flags") & 32))
    {
        RequestFrame(Frame_AotBenchRobot, GetClientUserId(client));
    }
}

public void OnAotRobotTeamRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    ClearAotRedRobots("round_start");
}

// ---- Moving robots ------------------------------------------------------------

bool IsAotRedRobot(int client)
{
    return g_AotRedRobot[client] != 0 && g_AotRedRobot[client] == GetClientUserId(client);
}

public void Frame_AotFlipRobot(int userid)
{
    int client = GetClientOfUserId(userid);
    if (!IsAotMissionBot(client) || !IsPlayerAlive(client) || GetClientTeam(client) != view_as<int>(TFTeam_Blue) || !IsAotRobotsRed())
    {
        return;
    }
    int red = view_as<int>(TFTeam_Red);
    g_AotFlipping[client] = true;
    RunAotScript(client, "self.ForceChangeTeam(%d, true)", red);
    g_AotFlipping[client] = false;
    if (GetClientTeam(client) != red)
    {
        LogError("AOT: could not move robot %N to RED (VScript ForceChangeTeam)", client);
        return;
    }
    g_AotRedRobot[client] = userid;
    PaintAotRobotItems(client, red);
    UpdateAotRobotSlots();
    AotTrace("robot_red", "client=%d", client);
}

// The robot's weapons and cosmetics in RED's colors.
void PaintAotRobotItems(int client, int team)
{
    int size = GetEntPropArraySize(client, Prop_Send, "m_hMyWeapons");
    for (int slot = 0; slot < size; slot++)
    {
        int weapon = GetEntPropEnt(client, Prop_Send, "m_hMyWeapons", slot);
        if (weapon > MaxClients && IsValidEntity(weapon))
        {
            PaintAotItem(weapon, team);
        }
    }
    char classname[64];
    int maxEntities = GetMaxEntities();
    for (int entity = MaxClients + 1; entity < maxEntities; entity++)
    {
        if (IsValidEdict(entity) && GetEntityClassname(entity, classname, sizeof(classname)) && (strncmp(classname, "tf_wearable", 11) == 0 || StrEqual(classname, "tf_powerup_bottle"))
            && GetEntPropEnt(entity, Prop_Send, "m_hOwnerEntity") == client)
        {
            PaintAotItem(entity, team);
        }
    }
}

void PaintAotItem(int entity, int team)
{
    SetEntProp(entity, Prop_Send, "m_iTeamNum", team);
    if (HasEntProp(entity, Prop_Send, "m_nSkin"))
    {
        SetEntProp(entity, Prop_Send, "m_nSkin", team == view_as<int>(TFTeam_Red) ? 0 : 1);
    }
}

public void Frame_AotBenchRobot(int userid)
{
    int client = GetClientOfUserId(userid);
    if (IsAotClient(client))
    {
        BenchAotRobot(client, "death");
    }
}

// A RED robot to spectator, where the spawner takes it from again. Alive it
// goes with VScript (ChangeClientTeam would count a suicide), as TF2's own
// end of a wave does.
void BenchAotRobot(int client, const char[] why)
{
    g_AotRedRobot[client] = 0;
    if (!IsAotMissionBot(client) || GetClientTeam(client) != view_as<int>(TFTeam_Red))
    {
        return;
    }
    if (IsPlayerAlive(client))
    {
        RunAotScript(client, "self.ForceChangeTeam(%d, true)", view_as<int>(TFTeam_Spectator));
    }
    if (GetClientTeam(client) == view_as<int>(TFTeam_Red))
    {
        ChangeClientTeam(client, view_as<int>(TFTeam_Spectator));
    }
    UpdateAotRobotSlots();
    AotTrace("robot_bench", "client=%d why=%s", client, why);
}

// Every RED robot to spectator: at a wave end, a round start, a side or mode
// change. Only AOT's own while humans play RED (a mission's reprogrammed
// robots stay).
void ClearAotRedRobots(const char[] why)
{
    int benched;
    bool robotsRed = IsAotRobotsRed();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotMissionBot(client) && GetClientTeam(client) == view_as<int>(TFTeam_Red) && (robotsRed || IsAotRedRobot(client)))
        {
            BenchAotRobot(client, why);
            benched++;
        }
    }
    if (benched > 0)
    {
        LogMessage("AOT: %d RED robots to spectator (%s)", benched, why);
    }
}

// ---- The tick ----------------------------------------------------------------

// What invaders get for free, for RED's robots (modes.inc).
void TickAotRobotTeam()
{
    if (!IsAotRobotsRed())
    {
        return;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotClient(client) || !IsAotRedRobot(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        for (int slot = 0; slot <= 1; slot++)
        {
            int weapon = GetPlayerWeaponSlot(client, slot);
            int type = weapon > MaxClients && HasEntProp(weapon, Prop_Send, "m_iPrimaryAmmoType") ? GetEntProp(weapon, Prop_Send, "m_iPrimaryAmmoType") : -1;
            if (type > 0)
            {
                GivePlayerAmmo(client, 999, type, true);
            }
        }
        // TF_AMMO_METAL.
        GivePlayerAmmo(client, 999, 3, true);
        if (TF2_GetPlayerClass(client) == TFClass_Spy)
        {
            SetEntPropFloat(client, Prop_Send, "m_flCloakMeter", 100.0);
        }
        float origin[3];
        GetClientAbsOrigin(client, origin);
        if (IsAotInTeamSpawnRoom(origin, view_as<int>(TFTeam_Red)))
        {
            TF2_AddCondition(client, TFCond_UberchargedHidden, AOT_TICK * 2.0);
        }
    }
}

// Inside a func_respawnroom of this team.
bool IsAotInTeamSpawnRoom(const float point[3], int team)
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "func_respawnroom")) != -1)
    {
        if (GetEntProp(entity, Prop_Send, "m_iTeamNum") != team)
        {
            continue;
        }
        float origin[3];
        float mins[3];
        float maxs[3];
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
        bool inside = true;
        for (int axis = 0; axis < 3 && inside; axis++)
        {
            inside = point[axis] >= origin[axis] + mins[axis] && point[axis] <= origin[axis] + maxs[axis];
        }
        if (inside)
        {
            return true;
        }
    }
    return false;
}

// ---- A side switch ----------------------------------------------------------

// The humans changed side (side_live.inc, team_side.inc): the old defenders' intel goes
// home if it lies dropped, the capture zones and point locks follow, and the
// spawn exits robots remembered (stuck_exits.inc) are of the other base.
void OnAotRobotTeamChanged()
{
    if (g_AotExits != null)
    {
        g_AotExits.Clear();
    }
    ForgetAotFieldPlaces();
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (flag == GetAotMarker() || GetEntProp(flag, Prop_Send, "m_nType") != 0 || IsAotRedIntel(flag))
        {
            continue;
        }
        // TF_FLAGINFO_DROPPED, nobody carrying it.
        if (GetEntProp(flag, Prop_Send, "m_nFlagStatus") == 2 && GetEntPropEnt(flag, Prop_Send, "moveparent") == -1)
        {
            AcceptEntityInput(flag, "ForceReset");
            AotTrace("intel_home", "flag=%d", flag);
        }
    }
    FindAotRedIntel();
    UnlockAotHumanPoints();
}
