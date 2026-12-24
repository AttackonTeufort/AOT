// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// TF2's HUD draws an intel icon for every flag a player's game has that is
// switched on, so AOT keeps the loose intel and its own marker from players
// (marker_hide.inc). Looks at every CTF flag and at AOT's marker ten times a
// second, from INTEL_SETTLE seconds after the mission loaded to the end of the
// map. "Shown" is a flag nobody carries, switched on, that TF2 sends to
// players: not marked FL_EDICT_DONTSEND. Taking FL_EDICT_ALWAYS off is not
// enough, TF2 sets it again as it sends the next frame. RED's intel while the
// humans attack as BLU is theirs to find, so while a wave runs it counts as a
// carried one: it must be sent. Between waves nobody can take it, and a map may
// have it off (ctf_foundry, as it is captured). The map's own bomb on an mvm_ map is not counted. Printed as
// the map ends:
//   [HOSTCHECK] INTEL map=<map> flags=<flags and markers seen at once, at most>
//               carried=<seconds one was carried> missed=<seconds a carried
//               one was not sent to everyone> shown=<longest seconds one was
//               shown without a break> flag=<that one: its name and team>
// and, as it happens, INTEL-SHOWN for a flag shown for INTEL_REPORT looks.

#define INTEL_EVERY 0.1
#define INTEL_SETTLE 3.0
// Looks in a row after which a shown flag is reported on its own, with its state.
#define INTEL_REPORT 3

float g_IntelFrom;
int g_IntelFlags;
int g_IntelCarried;
int g_IntelMissed;
int g_IntelLongest;
char g_IntelWhich[80];
int g_IntelRun[2049];

void ResetIntel()
{
    g_IntelFrom = 0.0;
    g_IntelFlags = 0;
    g_IntelCarried = 0;
    g_IntelMissed = 0;
    g_IntelLongest = 0;
    strcopy(g_IntelWhich, sizeof(g_IntelWhich), "-");
    for (int entity = 0; entity < sizeof(g_IntelRun); entity++)
    {
        g_IntelRun[entity] = 0;
    }
    CreateTimer(INTEL_EVERY, Timer_Intel, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

void IntelSawMission()
{
    if (g_IntelFrom == 0.0)
    {
        g_IntelFrom = GetGameTime() + INTEL_SETTLE;
    }
}

public Action Timer_Intel(Handle timer)
{
    if (g_IntelFrom == 0.0 || GetGameTime() < g_IntelFrom)
    {
        return Plugin_Continue;
    }
    int flags = 0;
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        char name[64];
        GetEntPropString(flag, Prop_Data, "m_iName", name, sizeof(name));
        if (GetEntProp(flag, Prop_Send, "m_nType") != 0 && !StrEqual(name, "aot_robot_marker"))
        {
            continue;
        }
        flags++;
        int state = GetEdictFlags(flag);
        bool on = !GetEntProp(flag, Prop_Send, "m_bDisabled");
        bool carried = GetEntProp(flag, Prop_Send, "m_nFlagStatus") == 1;
        bool theirs = IsAttackMode() && GetEntProp(flag, Prop_Send, "m_iTeamNum") == view_as<int>(TFTeam_Red);
        if (theirs && !carried && GameRules_GetRoundState() != RoundState_RoundRunning)
        {
            g_IntelRun[flag] = 0;
            continue;
        }
        if (carried || theirs)
        {
            g_IntelCarried += carried ? 1 : 0;
            g_IntelMissed += on && (state & FL_EDICT_ALWAYS) ? 0 : 1;
            g_IntelRun[flag] = 0;
            continue;
        }
        g_IntelRun[flag] = on && !(state & FL_EDICT_DONTSEND) ? g_IntelRun[flag] + 1 : 0;
        if (g_IntelRun[flag] == INTEL_REPORT)
        {
            PrintToServer("[HOSTCHECK] INTEL-SHOWN t=%.1f flag=%d name=%s status=%d disabled=%d nodraw=%d next_think=%d round_state=%d",
                GetGameTime() - g_IntelFrom, flag, name, GetEntProp(flag, Prop_Send, "m_nFlagStatus"), GetEntProp(flag, Prop_Send, "m_bDisabled"),
                GetEntProp(flag, Prop_Send, "m_fEffects") & 32, GetEntProp(flag, Prop_Data, "m_nNextThinkTick") - GetGameTickCount(), view_as<int>(GameRules_GetRoundState()));
        }
        if (g_IntelRun[flag] > g_IntelLongest)
        {
            g_IntelLongest = g_IntelRun[flag];
            Format(g_IntelWhich, sizeof(g_IntelWhich), "%s/%d", name[0] != '\0' ? name : "unnamed", GetEntProp(flag, Prop_Send, "m_iTeamNum"));
            ReplaceString(g_IntelWhich, sizeof(g_IntelWhich), " ", "_");
        }
    }
    if (flags > g_IntelFlags)
    {
        g_IntelFlags = flags;
    }
    return Plugin_Continue;
}

void PrintIntel(const char[] map)
{
    PrintToServer("[HOSTCHECK] INTEL map=%s flags=%d carried=%.1f missed=%.1f shown=%.1f flag=%s",
        map, g_IntelFlags, g_IntelCarried * INTEL_EVERY, g_IntelMissed * INTEL_EVERY, g_IntelLongest * INTEL_EVERY, g_IntelWhich);
}
