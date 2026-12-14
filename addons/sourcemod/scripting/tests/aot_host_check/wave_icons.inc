// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_WAVE_ICONS_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_WAVE_ICONS_INCLUDED

// The AOT host check: the robot icons TF2 sends to the wave panel.
// After the watch of wave 1 each wave of the mission is made the current one,
// the way a host does from the console (tf_mvm_jump_to_wave), and the icon
// names of that wave are read from tf_objective_resource, which is what every
// player's wave panel draws. One line a wave:
//   [HOSTCHECK] ICONS map=<map> mission=<name> wave=<current> of=<waves>
//               icons=<name,name,...>
// tools/host-check-icons.ts reads the lines: a name TF2 does not ship draws
// as the missing-texture checkerboard.
// Included from aot_host_check.sp, which gives LeaveMap().

#define ICON_JUMP "tf_mvm_jump_to_wave"
// Slots in each of the resource's two icon lists.
#define ICON_SLOTS 12
// Seconds TF2 gets to make a wave the current one.
#define ICON_SETTLE 2.0

int g_IconWave;
int g_IconWaves;
int g_IconJumpFlags;

void StartWaveIcons()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    g_IconWave = 0;
    g_IconWaves = resource == -1 ? 0 : GetEntProp(resource, Prop_Send, "m_nMannVsMachineMaxWaveCount");
    if (g_IconWaves <= 0)
    {
        LeaveMap();
        return;
    }
    // The command is a cheat to TF2; a host has sv_cheats for it, this
    // plugin lifts the mark for its own calls.
    g_IconJumpFlags = GetCommandFlags(ICON_JUMP);
    SetCommandFlags(ICON_JUMP, g_IconJumpFlags & ~FCVAR_CHEAT);
    NextIconWave();
}

void NextIconWave()
{
    g_IconWave++;
    ServerCommand("%s %d", ICON_JUMP, g_IconWave);
    CreateTimer(ICON_SETTLE, Timer_WaveIcons, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_WaveIcons(Handle timer)
{
    PrintWaveIcons();
    if (g_IconWave < g_IconWaves)
    {
        NextIconWave();
        return Plugin_Stop;
    }
    SetCommandFlags(ICON_JUMP, g_IconJumpFlags);
    LeaveMap();
    return Plugin_Stop;
}

// The wave TF2 says is current goes into the line, not the one asked for: a
// jump that did not happen shows as a wave reported twice.
void PrintWaveIcons()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource == -1)
    {
        return;
    }
    char icons[960];
    AddWaveIcons(resource, "m_iszMannVsMachineWaveClassNames", icons, sizeof(icons));
    AddWaveIcons(resource, "m_iszMannVsMachineWaveClassNames2", icons, sizeof(icons));
    char map[PLATFORM_MAX_PATH];
    char mission[AOT_MAX_MISSION];
    GetCurrentMap(map, sizeof(map));
    AOT_GetMission(mission, sizeof(mission));
    PrintToServer("[HOSTCHECK] ICONS map=%s mission=%s wave=%d of=%d icons=%s", map, mission,
        GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveCount"), g_IconWaves, icons);
}

void AddWaveIcons(int resource, const char[] list, char[] icons, int size)
{
    char name[64];
    for (int slot = 0; slot < ICON_SLOTS; slot++)
    {
        GetEntPropString(resource, Prop_Send, list, name, sizeof(name), slot);
        if (name[0] != '\0')
        {
            Format(icons, size, "%s%s%s", icons, icons[0] != '\0' ? "," : "", name);
        }
    }
}
