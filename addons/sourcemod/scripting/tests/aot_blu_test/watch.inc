// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// aot_blu_test.sp: what the test watches besides the gates and the stand-ins:
//   - the defending robots (#77): AOT's defend_spawn traces (placed ahead of
//     BLU, freed from the spawn room, no spot), and each robot's place
//     ROBOT_LOOK seconds after it spawned: still in RED's spawn room or not;
//   - the announcer (#75): every line the server broadcasts, and AOT's
//     aot_announcer traces of the lines it silenced.
// Included from aot_blu_test.sp after its globals.

// A robot is looked at this long after its spawn (AOT frees it after 10 s).
#define ROBOT_LOOK 13

static const char g_MutedLines[][] =
{
    "Announcer.MVM_Tank_Alert_Spawn",
    "Announcer.MVM_Tank_Alert_Another",
    "Announcer.MVM_Tank_Alert_Multiple",
    "Announcer.MVM_Tank_Alert_Near_Hatch",
    "Announcer.MVM_Tank_Alert_Deploying",
    "Announcer.MVM_Tank_Alert_Halfway",
    "Announcer.MVM_Tank_Alert_Halfway_Multiple",
    "Announcer.MVM_Tank_Planted",
    "Announcer.MVM_Bomb_Alert_Near_Hatch",
    "Announcer.MVM_Bomb_Alert_Deploying",
    "Announcer.MVM_Robots_Planted",
};

int g_RobotUser[MAXPLAYERS + 1];
int g_RobotSpawnTick[MAXPLAYERS + 1];

public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "defend_spawn"))
    {
        if (FieldInt(detail, "placed") == 1)
        {
            g_Placed += StrContains(detail, "why=spawn") != -1 ? 1 : 0;
            g_Freed += StrContains(detail, "why=stuck") != -1 ? 1 : 0;
            float dist = FieldFloat(detail, "goal_dist");
            g_GoalNear = g_GoalNear < 0.0 || dist < g_GoalNear ? dist : g_GoalNear;
            g_GoalFar = dist > g_GoalFar ? dist : g_GoalFar;
            if (!g_HasSpot && FieldVector(detail, "to", g_Spot))
            {
                g_HasSpot = true;
            }
        }
        else
        {
            g_NoSpot++;
        }
    }
    else if (StrEqual(kind, "aot_announcer"))
    {
        if (StrContains(detail, "line=all_dead") != -1 && StrContains(detail, "result=silenced") != -1)
        {
            g_AllDeadSilenced++;
        }
        else if (StrContains(detail, "result=silenced") != -1)
        {
            g_LinesSilenced++;
        }
    }
    else if (StrEqual(kind, "aot_blu_gates") && StrContains(detail, "kept=") == 0)
    {
        g_HeldTraces++;
    }
    else if (StrEqual(kind, "blu_respawn_wave") && StrContains(detail, "why=wave_begin") != -1 && (g_Step == STEP_WAIT2 || g_Step == STEP_PLAY2))
    {
        g_W2Stayed = FieldInt(detail, "stayed");
        g_W2Dead = FieldInt(detail, "dead");
        g_W2Moved = FieldInt(detail, "moved");
    }
}

public Action Event_Audio(Event event, const char[] name, bool dontBroadcast)
{
    char sound[64];
    event.GetString("sound", sound, sizeof(sound));
    int team = event.GetInt("team");
    PrintToServer("[BLUTEST] audio team=%d sound=%s wave=%d running=%d", team, sound, g_Wave, IsWaveRunning());
    if (StrContains(g_Lines, sound) == -1 && strlen(g_Lines) + strlen(sound) + 2 < sizeof(g_Lines))
    {
        Format(g_Lines, sizeof(g_Lines), "%s%s%s", g_Lines, g_Lines[0] != '\0' ? "," : "", sound);
    }
    for (int index = 0; index < sizeof(g_MutedLines); index++)
    {
        if (StrEqual(sound, g_MutedLines[index], false))
        {
            g_MutedHeard++;
            break;
        }
    }
    return Plugin_Continue;
}

// ---- Robots -----------------------------------------------------------------------

void NoteRobotSpawn(int client)
{
    if (!IsRobot(client) || !IsWaveRunning())
    {
        return;
    }
    int userid = GetClientUserId(client);
    if (g_RobotUser[client] == userid && g_Ticks - g_RobotSpawnTick[client] < 2)
    {
        return;
    }
    g_RobotUser[client] = userid;
    g_RobotSpawnTick[client] = g_Ticks;
    g_Robots++;
}

// Once a second: robots ROBOT_LOOK seconds old.
void LookAtRobots()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (g_RobotUser[client] == 0 || g_Ticks - g_RobotSpawnTick[client] != ROBOT_LOOK)
        {
            continue;
        }
        if (!IsClientInGame(client) || GetClientUserId(client) != g_RobotUser[client] || !IsPlayerAlive(client) || !IsRobot(client))
        {
            g_RobotUser[client] = 0;
            continue;
        }
        g_Looked++;
        if (IsInRoomOf(client, RobotSide()))
        {
            g_Stuck++;
            float at[3];
            GetClientAbsOrigin(client, at);
            PrintToServer("[BLUTEST] robot %N still in its spawn room %d s after its spawn at %.0f %.0f %.0f", client, ROBOT_LOOK, at[0], at[1], at[2]);
        }
    }
}

bool IsRobot(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client) && AOT_IsMissionBot(client) && GetClientTeam(client) == RobotSide();
}

// ---- Trace fields -----------------------------------------------------------------

// "<key>=<value>" in a trace detail, the value up to the next space.
bool FieldString(const char[] detail, const char[] key, char[] value, int maxlen)
{
    char find[40];
    FormatEx(find, sizeof(find), "%s=", key);
    int at = StrContains(detail, find);
    // Only a whole key: at the start or after a space.
    while (at > 0 && detail[at - 1] != ' ')
    {
        int next = StrContains(detail[at + 1], find);
        at = next == -1 ? -1 : at + 1 + next;
    }
    if (at == -1)
    {
        value[0] = '\0';
        return false;
    }
    strcopy(value, maxlen, detail[at + strlen(find)]);
    int space = FindCharInString(value, ' ');
    if (space != -1)
    {
        value[space] = '\0';
    }
    return true;
}

int FieldInt(const char[] detail, const char[] key)
{
    char value[32];
    return FieldString(detail, key, value, sizeof(value)) ? StringToInt(value) : 0;
}

float FieldFloat(const char[] detail, const char[] key)
{
    char value[32];
    return FieldString(detail, key, value, sizeof(value)) ? StringToFloat(value) : 0.0;
}

// "x,y,z"
bool FieldVector(const char[] detail, const char[] key, float vector[3])
{
    char value[64];
    char parts[3][20];
    if (!FieldString(detail, key, value, sizeof(value)) || ExplodeString(value, ",", parts, sizeof(parts), sizeof(parts[])) != 3)
    {
        return false;
    }
    for (int axis = 0; axis < 3; axis++)
    {
        vector[axis] = StringToFloat(parts[axis]);
    }
    return true;
}
