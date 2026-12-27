// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_CP_CAPTURE_INCLUDED
    #endinput
#endif
#define _AOT_CP_CAPTURE_INCLUDED

// AOT: how fast the humans capture on a control point map (cp_rules.inc).
//   - Capture time: the capture area's own time (area_time_to_cap, the only
//     part of it a plugin may set) times the scale, on every point the humans
//     may take now; on a neutral point both teams get it. TF2 reads it as the
//     capture goes, so AOT changes it only while nobody is capturing there,
//     and sets the HUD's time for it as TF2 does at round start
//     (CTriggerAreaCapture::InputRoundSpawn).
//   - Cappers: TF2 counts each player on a point by his capture value (a
//     Scout 2, any other class 1; the Pain Train adds 1) and every one of
//     them speeds the capture up. AOT gives the humans on a point they take a
//     value through TF2's own attribute for it ("increase player capture
//     value", the Pain Train's): the first aot_cp_cappers who came onto the
//     point count 1 each, the others 0 (they still block the robots). A Scout
//     or a Pain Train counts 1 wherever he is, unless aot_cp_scout_double.
//     A respawn takes the attribute off; AOT puts it back at the next tick.
//   - Decay: mp_capdeteriorate_time, for the whole map: TF2 has no capture
//     decay per point. It is the robots' too.
// Included from cp_rules.inc.

#define AOT_CP_VALUE "increase player capture value"
#define AOT_CP_PAIN_TRAIN 154
// A player whose attribute AOT does not know (he respawned).
#define AOT_CP_VALUE_UNKNOWN 1000
#define AOT_CP_HINT 4.0

// The capture areas AOT scaled: the map's own time and the scale now.
int g_AotCpScaledArea[AOT_CP_MAX_AREAS] = {INVALID_ENT_REFERENCE, ...};
float g_AotCpAreaTime[AOT_CP_MAX_AREAS];
float g_AotCpAreaScale[AOT_CP_MAX_AREAS];
// Per player: the capture value AOT added, the point he stands on and since.
int g_AotCpValue[MAXPLAYERS + 1];
bool g_AotCpValued[MAXPLAYERS + 1];
int g_AotCpOn[MAXPLAYERS + 1] = {-1, ...};
float g_AotCpOnSince[MAXPLAYERS + 1];
float g_AotCpHintAt[MAXPLAYERS + 1];
// mp_capdeteriorate_time as the map had it, while AOT sets it; -1 when not.
float g_AotCpDecayWas = -1.0;

// The humans' capture time, times the map's own.
float GetAotCpCapScale()
{
    if (IsAotCpAttackDefend())
    {
        return g_CvarAotCpAdCapTime.FloatValue;
    }
    int humans = CountAotHumans(GetAotTargetTeam());
    float scale = g_CvarAotCpCapTime.FloatValue + g_CvarAotCpCapTimePlayer.FloatValue * float(humans > 1 ? humans - 1 : 0);
    if (GetAotTankServerScale() > 1.0)
    {
        scale += g_CvarAotCpCapTimeModded.FloatValue;
    }
    float most = g_CvarAotCpCapTimeMax.FloatValue;
    scale = scale > most ? most : scale;
    return scale < 1.0 ? 1.0 : scale;
}

void TickAotCpCapture(int resource)
{
    float scale = GetAotCpCapScale();
    bool target[AOT_MAX_POINTS];
    int count = GetAotCpPointCount(resource);
    for (int index = 0; index < count; index++)
    {
        target[index] = CanAotHumansTakePoint(resource, index);
    }
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        int index = GetAotCpAreaIndex(area);
        if (index != -1 && index < count)
        {
            ScaleAotCpArea(resource, area, index, target[index] ? scale : 1.0);
        }
    }
    TickAotCpCappers(resource, target, count);
}

void ScaleAotCpArea(int resource, int area, int index, float scale)
{
    int ref = AotEntRef(area);
    int slot = -1;
    int free = -1;
    for (int row = 0; row < AOT_CP_MAX_AREAS && slot == -1; row++)
    {
        if (g_AotCpScaledArea[row] == ref)
        {
            slot = row;
        }
        else if (free == -1 && EntRefToEntIndex(g_AotCpScaledArea[row]) == INVALID_ENT_REFERENCE)
        {
            free = row;
        }
    }
    if ((slot == -1 && (scale == 1.0 || free == -1)) || GetEntProp(resource, Prop_Send, "m_iCappingTeam", _, index) != 0)
    {
        // Not scaled and not to be, or a capture goes on: later.
        return;
    }
    if (slot == -1)
    {
        slot = free;
        g_AotCpScaledArea[slot] = ref;
        g_AotCpAreaTime[slot] = GetEntPropFloat(area, Prop_Data, "m_flCapTime");
        g_AotCpAreaScale[slot] = 1.0;
    }
    if (FloatAbs(g_AotCpAreaScale[slot] - scale) < 0.01)
    {
        return;
    }
    float time = g_AotCpAreaTime[slot] * scale;
    SetAotCpAreaTime(resource, area, index, time);
    AotTrace("cp_cap_time", "index=%d map_time=%.2f scale=%.2f time=%.2f", index, g_AotCpAreaTime[slot], scale, time);
    g_AotCpAreaScale[slot] = scale;
    if (scale == 1.0)
    {
        g_AotCpScaledArea[slot] = INVALID_ENT_REFERENCE;
    }
}

void SetAotCpAreaTime(int resource, int area, int index, float time)
{
    SetEntPropFloat(area, Prop_Data, "m_flCapTime", time);
    ConVar style = FindConVar("mp_capstyle");
    for (int team = view_as<int>(TFTeam_Red); team <= view_as<int>(TFTeam_Blue); team++)
    {
        int element = index + team * AOT_MAX_POINTS;
        int required = GetEntProp(resource, Prop_Send, "m_iTeamReqCappers", _, element);
        float total = style == null || style.IntValue != 0 ? time * 2.0 * float(required < 1 ? 1 : required) : time;
        SetEntPropFloat(resource, Prop_Send, "m_flTeamCapTime", total, element);
    }
}

// Every area back to the map's own time.
void ReleaseAotCpScale(int resource)
{
    for (int slot = 0; slot < AOT_CP_MAX_AREAS; slot++)
    {
        int area = EntRefToEntIndex(g_AotCpScaledArea[slot]);
        g_AotCpScaledArea[slot] = INVALID_ENT_REFERENCE;
        int index = area != INVALID_ENT_REFERENCE ? GetAotCpAreaIndex(area) : -1;
        if (index != -1 && resource != -1)
        {
            SetAotCpAreaTime(resource, area, index, g_AotCpAreaTime[slot]);
            AotTrace("cp_cap_time", "index=%d map_time=%.2f scale=1.00 time=%.2f", index, g_AotCpAreaTime[slot], g_AotCpAreaTime[slot]);
        }
    }
}

// ---- Cappers -------------------------------------------------------------------

// The player's box touches the area's (a capture area is a box brush).
bool IsAotCpInArea(int client, int area)
{
    float origin[3];
    float mins[3];
    float maxs[3];
    float at[3];
    float low[3];
    float high[3];
    GetEntPropVector(area, Prop_Data, "m_vecAbsOrigin", origin);
    GetEntPropVector(area, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(area, Prop_Send, "m_vecMaxs", maxs);
    GetClientAbsOrigin(client, at);
    GetClientMins(client, low);
    GetClientMaxs(client, high);
    for (int axis = 0; axis < 3; axis++)
    {
        if (at[axis] + high[axis] < origin[axis] + mins[axis] || at[axis] + low[axis] > origin[axis] + maxs[axis])
        {
            return false;
        }
    }
    return true;
}

// TF2 counts him on a point (PlayerMayCapturePoint): not cloaked, not
// disguised as the other team, not in Bonk's phase.
bool CanAotCpCount(int client)
{
    if (TF2_IsPlayerInCondition(client, TFCond_Cloaked) || TF2_IsPlayerInCondition(client, TFCond_Stealthed) || TF2_IsPlayerInCondition(client, TFCond_Bonked))
    {
        return false;
    }
    return !TF2_IsPlayerInCondition(client, TFCond_Disguised) || GetEntProp(client, Prop_Send, "m_nDisguiseTeam") == GetClientTeam(client);
}

// TF2's own capture value of the player (CTFGameRules::GetCaptureValueForPlayer).
int GetAotCpBaseValue(int client)
{
    int value = 1;
    if (TF2_GetPlayerClass(client) == TFClass_Scout)
    {
        ConVar style = FindConVar("mp_capstyle");
        value = style == null || style.IntValue == 1 ? 2 : 10;
    }
    int melee = GetPlayerWeaponSlot(client, 2);
    if (melee != -1 && HasEntProp(melee, Prop_Send, "m_iItemDefinitionIndex") && GetEntProp(melee, Prop_Send, "m_iItemDefinitionIndex") == AOT_CP_PAIN_TRAIN)
    {
        value++;
    }
    return value;
}

void TickAotCpCappers(int resource, const bool[] target, int count)
{
    int humans = GetAotTargetTeam();
    // Who stands on which point the humans may take, since when.
    int area = -1;
    int areas[AOT_CP_MAX_AREAS];
    int areaIndex[AOT_CP_MAX_AREAS];
    int found;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1 && found < AOT_CP_MAX_AREAS)
    {
        int index = GetAotCpAreaIndex(area);
        if (index != -1 && index < count && target[index])
        {
            areas[found] = area;
            areaIndex[found++] = index;
        }
    }
    float now = GetGameTime();
    for (int client = 1; client <= MaxClients; client++)
    {
        int on = -1;
        if (IsAotHuman(client) && IsPlayerAlive(client) && GetClientTeam(client) == humans && CanAotCpCount(client))
        {
            for (int row = 0; row < found && on == -1; row++)
            {
                on = IsAotCpInArea(client, areas[row]) ? areaIndex[row] : -1;
            }
        }
        if (on != g_AotCpOn[client])
        {
            g_AotCpOn[client] = on;
            g_AotCpOnSince[client] = now;
        }
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotClient(client) || !IsAotHuman(client) || !IsPlayerAlive(client) || GetClientTeam(client) != humans)
        {
            continue;
        }
        int base = GetAotCpBaseValue(client);
        int value = g_CvarAotCpScoutDouble.BoolValue ? base : 1;
        int on = g_AotCpOn[client];
        if (on != -1 && GetAotCpRank(client) >= GetAotCpCappers(resource, on, humans))
        {
            value = 0;
        }
        SetAotCpValue(client, value - base);
        HintAotCpGate(client, on, now);
    }
}

// How many humans came onto his point before him.
int GetAotCpRank(int client)
{
    int rank;
    for (int other = 1; other <= MaxClients; other++)
    {
        if (other != client && g_AotCpOn[other] == g_AotCpOn[client] && IsAotClient(other)
            && (g_AotCpOnSince[other] < g_AotCpOnSince[client] || (g_AotCpOnSince[other] == g_AotCpOnSince[client] && other < client)))
        {
            rank++;
        }
    }
    return rank;
}

// aot_cp_cappers (aot_cp_ad_cappers), or the players the point needs at least (a map may ask for more).
int GetAotCpCappers(int resource, int index, int team)
{
    int cappers = IsAotCpAttackDefend() ? g_CvarAotCpAdCappers.IntValue : g_CvarAotCpCappers.IntValue;
    if (cappers <= 0)
    {
        return MAXPLAYERS;
    }
    int required = GetEntProp(resource, Prop_Send, "m_iTeamReqCappers", _, index + team * AOT_MAX_POINTS);
    return required > cappers ? required : cappers;
}

void SetAotCpValue(int client, int added)
{
    if (g_AotCpValue[client] == added && (g_AotCpValued[client] || added == 0))
    {
        return;
    }
    if (added == 0)
    {
        RemoveAotPlayerAttribute(client, AOT_CP_VALUE);
    }
    else
    {
        AddAotPlayerAttribute(client, AOT_CP_VALUE, float(added));
    }
    AotTrace("cp_capper", "client=%d class=%d on=%d added=%d", client, view_as<int>(TF2_GetPlayerClass(client)), g_AotCpOn[client], added);
    g_AotCpValue[client] = added;
    g_AotCpValued[client] = true;
}

// A human on a point the gate shuts hears why it does not move.
void HintAotCpGate(int client, int on, float now)
{
    int left = GetAotCpGateLeft();
    if (on == -1 || left <= 0 || !IsAotCpHeld(on, GetClientTeam(client)) || IsFakeClient(client) || now < g_AotCpHintAt[client])
    {
        return;
    }
    g_AotCpHintAt[client] = now + AOT_CP_HINT;
    char locked[AOT_HINT_TEXT];
    char robots[AOT_HINT_TEXT];
    AotText(client, locked, sizeof(locked), "This point is locked.");
    AotText(client, robots, sizeof(robots), "Robots to destroy before it opens: %d", left);
    PrintHintText(client, "%s%s%s", locked, AOT_GAP, robots);
}

// He respawned: TF2 took the attribute off, or he is somebody else.
void ForgetAotCpValue(int client)
{
    if (client < 1 || client > MaxClients)
    {
        return;
    }
    if (g_AotCpValued[client])
    {
        g_AotCpValue[client] = AOT_CP_VALUE_UNKNOWN;
    }
    g_AotCpOn[client] = -1;
}

void ReleaseAotCpCapture()
{
    ReleaseAotCpScale(GetAotObjectiveResource());
    for (int client = 1; client <= MaxClients; client++)
    {
        if (g_AotCpValued[client] && IsAotClient(client))
        {
            RemoveAotPlayerAttribute(client, AOT_CP_VALUE);
            AotTrace("cp_capper", "client=%d class=%d on=-1 added=0", client, view_as<int>(TF2_GetPlayerClass(client)));
        }
        g_AotCpValued[client] = false;
        g_AotCpValue[client] = 0;
        g_AotCpOn[client] = -1;
    }
}

void ForgetAotCpCapture()
{
    for (int slot = 0; slot < AOT_CP_MAX_AREAS; slot++)
    {
        g_AotCpScaledArea[slot] = INVALID_ENT_REFERENCE;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        g_AotCpValued[client] = false;
        g_AotCpValue[client] = 0;
        g_AotCpOn[client] = -1;
        g_AotCpHintAt[client] = 0.0;
    }
}

// ---- Decay ---------------------------------------------------------------------

void SetAotCpDecay(bool on)
{
    ConVar decay = FindConVar("mp_capdeteriorate_time");
    if (decay == null)
    {
        return;
    }
    ConVar setting = on && IsAotCpAttackDefend() ? g_CvarAotCpAdDecay : g_CvarAotCpDecay;
    float want = setting != null ? setting.FloatValue : 0.0;
    if (on && want > 0.0)
    {
        if (g_AotCpDecayWas < 0.0)
        {
            g_AotCpDecayWas = decay.FloatValue;
        }
        if (FloatAbs(decay.FloatValue - want) > 0.01)
        {
            decay.FloatValue = want;
            LogMessage("AOT: on %s a capture nobody stands on falls back in %.0f s (mp_capdeteriorate_time; the map's %.0f)", g_AotMap, want, g_AotCpDecayWas);
            AotTrace("cp_decay", "time=%.2f was=%.2f", want, g_AotCpDecayWas);
        }
    }
    else if (g_AotCpDecayWas >= 0.0)
    {
        decay.FloatValue = g_AotCpDecayWas;
        AotTrace("cp_decay", "time=%.2f was=%.2f", g_AotCpDecayWas, g_AotCpDecayWas);
        g_AotCpDecayWas = -1.0;
    }
}
