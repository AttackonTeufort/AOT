// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// aot_vsh_test.sp: what AOT's VSH traces say (the boss, its powers, its
// minions, its end, the wave lost to it), counted for the test's RESULT.
// Included from aot_vsh_test.sp after its globals.

// ---- What AOT says -----------------------------------------------------------------

public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "aot_vsh_area"))
    {
        g_HasArea = true;
        g_Area[0] = FieldFloat(detail, "x");
        g_Area[1] = FieldFloat(detail, "y");
        g_Area[2] = FieldFloat(detail, "z");
    }
    else if (StrEqual(kind, "aot_vsh_due"))
    {
        g_Due = true;
    }
    else if (StrEqual(kind, "aot_vsh_boss"))
    {
        int client = FieldInt(detail, "client");
        g_BossUser = client > 0 && IsClientInGame(client) ? GetClientUserId(client) : 0;
        g_BossAt = g_Ticks;
        g_BossHealth = FieldInt(detail, "health");
        g_Bosses++;
        g_Vulnerable = false;
        g_Nudged = false;
        CreateTimer(1.0, Timer_BossLook, g_BossUser, TIMER_FLAG_NO_MAPCHANGE);
        int standIn = GetClientOfUserId(g_StandIn);
        if (standIn > 0 && g_Lose == 1 && g_LostWipe > 0)
        {
            // A wave was lost to a wipe: now the boss must walk to RED's last area.
            TF2_RespawnPlayer(standIn);
        }
    }
    else if (StrEqual(kind, "aot_vsh_power"))
    {
        char power[16];
        Field(detail, "power", power, sizeof(power));
        if (StrEqual(power, "jump"))
        {
            g_Jumps++;
        }
        else if (StrEqual(power, "weighdown"))
        {
            g_Drops++;
        }
        else if (StrEqual(power, "slam"))
        {
            g_Slams++;
            g_SlamHits += FieldInt(detail, "hits");
        }
        else if (StrEqual(power, "rage"))
        {
            g_Rages++;
            g_Stunned += FieldInt(detail, "stunned");
        }
    }
    else if (StrEqual(kind, "aot_vsh_minion"))
    {
        g_Minions++;
    }
    else if (StrEqual(kind, "aot_vsh_down"))
    {
        g_Downs++;
    }
    else if (StrEqual(kind, "aot_vsh_lost"))
    {
        char by[16];
        Field(detail, "by", by, sizeof(by));
        g_LostHale += StrEqual(by, "hale") ? 1 : 0;
        g_LostWipe += StrEqual(by, "wipe") ? 1 : 0;
    }
}

// The value after "key=" in a trace detail.
bool Field(const char[] detail, const char[] key, char[] value, int maxlen)
{
    char needle[32];
    FormatEx(needle, sizeof(needle), "%s=", key);
    int len = strlen(needle);
    // The key at the start of the detail or after a space, not inside another.
    int at = StrContains(detail, needle);
    while (at > 0 && detail[at - 1] != ' ')
    {
        int found = StrContains(detail[at + 1], needle);
        at = found == -1 ? -1 : at + 1 + found;
    }
    if (at == -1)
    {
        value[0] = '\0';
        return false;
    }
    int start = at + len;
    int i;
    while (detail[start + i] != '\0' && detail[start + i] != ' ' && i < maxlen - 1)
    {
        value[i] = detail[start + i];
        i++;
    }
    value[i] = '\0';
    return true;
}

int FieldInt(const char[] detail, const char[] key)
{
    char value[32];
    Field(detail, key, value, sizeof(value));
    return StringToInt(value);
}

float FieldFloat(const char[] detail, const char[] key)
{
    char value[32];
    Field(detail, key, value, sizeof(value));
    return StringToFloat(value);
}

public Action Timer_BossLook(Handle timer, int userid)
{
    int boss = GetClientOfUserId(userid);
    if (boss <= 0 || !IsPlayerAlive(boss))
    {
        return Plugin_Stop;
    }
    int resource = GetPlayerResourceEntity();
    g_BossTfMax = resource != -1 ? GetEntProp(resource, Prop_Send, "m_iMaxHealth", _, boss) : 0;
    char model[PLATFORM_MAX_PATH] = "?";
    if (HasEntProp(boss, Prop_Send, "m_iszCustomModel"))
    {
        GetEntPropString(boss, Prop_Send, "m_iszCustomModel", model, sizeof(model));
    }
    PrintToServer("[VSHTEST] BOSS client=%d class=%d health=%d tf_max=%d traced=%d scale=%.2f giant=%d model=%s",
        boss, view_as<int>(TF2_GetPlayerClass(boss)), GetClientHealth(boss), g_BossTfMax, g_BossHealth,
        GetEntPropFloat(boss, Prop_Send, "m_flModelScale"), GetEntProp(boss, Prop_Send, "m_bIsMiniBoss"), model);
    return Plugin_Stop;
}
