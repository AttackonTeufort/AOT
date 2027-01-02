// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_NAMES_INCLUDED
    #endinput
#endif
#define _AOT_TANK_NAMES_INCLUDED

// AOT Tank: the names a mission gives its Tanks.
// Included from aot.sp.

// ---- The mission's names -----------------------------------------------------------

// StartingPathTrackNode, and the Target of OnBombDroppedOutput and
// OnKilledOutput, of every Tank in the mission file, and whether it has a
// Tank at all. Tanks are not templates, so a #base file holds none.
void ReadAotTankNames(const char[] popfile)
{
    char path[PLATFORM_MAX_PATH];
    FormatEx(path, sizeof(path), "scripts/population/%s.pop", popfile);
    File file = OpenFile(path, "r", true, NULL_STRING);
    if (file == null)
    {
        return;
    }
    char line[512];
    char token[128];
    char key[64];
    int depth;
    int mode;
    int modeDepth;
    while (!file.EndOfFile() && file.ReadLine(line, sizeof(line)))
    {
        int comment = StrContains(line, "//");
        if (comment != -1)
        {
            line[comment] = '\0';
        }
        TrimString(line);
        if (line[0] == '\0' || line[0] == '#')
        {
            continue;
        }
        int at = 0;
        while (at != -1 && line[at] != '\0')
        {
            int next = BreakString(line[at], token, sizeof(token));
            at = next == -1 ? -1 : at + next;
            if (token[0] == '\0')
            {
                continue;
            }
            if (StrEqual(token, "{"))
            {
                depth++;
                if (StrEqual(key, "Tank", false))
                {
                    g_AotTankInMission = true;
                }
                if (StrEqual(key, "OnBombDroppedOutput", false) || StrEqual(key, "OnKilledOutput", false))
                {
                    mode = StrEqual(key, "OnBombDroppedOutput", false) ? 1 : 2;
                    modeDepth = depth;
                }
                key[0] = '\0';
            }
            else if (StrEqual(token, "}"))
            {
                if (mode != 0 && depth <= modeDepth)
                {
                    mode = 0;
                }
                depth--;
                key[0] = '\0';
            }
            else if (key[0] == '\0')
            {
                strcopy(key, sizeof(key), token);
            }
            else
            {
                if (StrEqual(key, "StartingPathTrackNode", false))
                {
                    g_AotTankStartNames.SetValue(token, 1);
                }
                else if (StrEqual(key, "Target", false) && mode == 1)
                {
                    g_AotTankBombTargets.SetValue(token, 1);
                }
                else if (StrEqual(key, "Target", false) && mode == 2)
                {
                    g_AotTankKilledTargets.SetValue(token, 1);
                }
                key[0] = '\0';
            }
        }
    }
    delete file;
}
