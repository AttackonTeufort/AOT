// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _aot_popfiles_included
    #endinput
#endif
#define _aot_popfiles_included

// Mission file helpers of Attack on Teufort, as stocks: aot.smx uses them,
// and a plugin that switches MvM missions itself (on mvm_ maps too, with or
// without aot.smx) can use the same checks. Included by <aot>.

// How deep #base files may nest before a mission counts as broken.
#define AOT_POPFILE_BASE_DEPTH 4

/**
 * Whether a mission name is safe to hand to tf_mvm_popfile: letters, digits,
 * "_" and "-" only.
 *
 * @param popfile   Mission name.
 * @return          True when the name is safe.
 */
stock bool AOT_IsSafePopfile(const char[] popfile)
{
    if (popfile[0] == '\0')
    {
        return false;
    }
    for (int index = 0; popfile[index] != '\0'; index++)
    {
        char current = popfile[index];
        if ((current < 'a' || current > 'z') && (current < 'A' || current > 'Z') && (current < '0' || current > '9') && current != '_' && current != '-')
        {
            return false;
        }
    }
    return true;
}

/**
 * The path of a population file: scripts/population/<popfile>.pop, or
 * scripts/population/<popfile> when the name already ends in ".pop".
 *
 * @param popfile   Mission name or file name.
 * @param path      Buffer for the path.
 * @param maxlen    Size of path.
 */
stock void AOT_FormatPopfilePath(const char[] popfile, char[] path, int maxlen)
{
    int length = strlen(popfile);
    if (length > 4 && StrEqual(popfile[length - 4], ".pop", false))
    {
        FormatEx(path, maxlen, "scripts/population/%s", popfile);
    }
    else
    {
        FormatEx(path, maxlen, "scripts/population/%s.pop", popfile);
    }
}

/**
 * The file to load for a mission. One population file serves a mission on
 * every map: a mission keeps the name <map>_<template> that other plugins
 * know it by, but its file is looked up twice, scripts/population/
 * <map>_<template>.pop first, for a map that needs a copy of its own, then
 * scripts/population/<template>.pop. TF2 tries the exact name before anything
 * else on every map (CPopulationManager::FindPopulationFileByShortName), so a
 * template needs no renamed copy per map.
 *
 * @param mapName   Map the mission runs on.
 * @param mission   Mission name.
 * @param loadName  Buffer for the name to give tf_mvm_popfile.
 * @param maxlen    Size of loadName.
 */
stock void AOT_GetPopfileLoadName(const char[] mapName, const char[] mission, char[] loadName, int maxlen)
{
    strcopy(loadName, maxlen, mission);
    char path[PLATFORM_MAX_PATH];
    FormatEx(path, sizeof(path), "scripts/population/%s.pop", mission);
    if (FileExists(path, true, NULL_STRING))
    {
        return;
    }
    int prefix = strlen(mapName);
    if (prefix == 0 || strncmp(mission, mapName, prefix, false) != 0 || mission[prefix] != '_' || mission[prefix + 1] == '\0')
    {
        return;
    }
    FormatEx(path, sizeof(path), "scripts/population/%s.pop", mission[prefix + 1]);
    if (FileExists(path, true, NULL_STRING))
    {
        strcopy(loadName, maxlen, mission[prefix + 1]);
    }
}

/**
 * The file a "#base <file>" line names, without quotes or a trailing comment.
 *
 * @param line      One line of a population file, trimmed.
 * @param base      Buffer for the file name; empty when the line is no #base line.
 * @param maxlen    Size of base.
 * @return          True when the line names a #base file.
 */
stock bool AOT_ReadPopfileBase(const char[] line, char[] base, int maxlen)
{
    base[0] = '\0';
    if (strncmp(line, "#base", 5, false) != 0)
    {
        return false;
    }
    strcopy(base, maxlen, line[5]);
    int comment = StrContains(base, "//");
    if (comment != -1)
    {
        base[comment] = '\0';
    }
    TrimString(base);
    StripQuotes(base);
    TrimString(base);
    return base[0] != '\0';
}

/**
 * Whether a population file and every #base file it names exist. TF2 does
 * not refuse a popfile whose #base file is missing: it crashes the whole
 * server on the next round start, inside CTFBotSpawner::Parse, because the
 * robot templates it reads were never loaded. The check goes through the
 * game's own file system, so templates inside the game's VPKs
 * (robot_standard.pop, robot_giant.pop) count as present. Each missing file
 * is written to the error log.
 *
 * @param popfile   File name, with or without ".pop".
 * @param depth     Leave at 0.
 * @return          True when the mission is complete.
 */
stock bool AOT_ArePopfileBasesPresent(const char[] popfile, int depth = 0)
{
    char path[PLATFORM_MAX_PATH];
    AOT_FormatPopfilePath(popfile, path, sizeof(path));
    File file = OpenFile(path, "r", true, NULL_STRING);
    if (file == null)
    {
        LogError("Popfile check: %s is missing", path);
        return false;
    }
    bool present = true;
    char line[512];
    while (present && !file.EndOfFile() && file.ReadLine(line, sizeof(line)))
    {
        TrimString(line);
        char base[PLATFORM_MAX_PATH];
        if (!AOT_ReadPopfileBase(line, base, sizeof(base)))
        {
            continue;
        }
        if (depth >= AOT_POPFILE_BASE_DEPTH)
        {
            LogError("Popfile check: %s nests #base files too deep", path);
            present = false;
        }
        else if (!AOT_ArePopfileBasesPresent(base, depth + 1))
        {
            LogError("Popfile check: %s needs #base %s, which is missing", path, base);
            present = false;
        }
    }
    delete file;
    return present;
}

/**
 * Every spawn point name a population file and its #base files send robots
 * to ("Where" and "ClosestPoint" values other than Ahead, Behind and
 * Anywhere), as keys of names.
 *
 * @param popfile   File name, with or without ".pop".
 * @param names     Map that receives the names.
 * @param depth     Leave at 0.
 * @param withBases False to read this file alone, without its #base files.
 */
stock void AOT_CollectSpawnNames(const char[] popfile, StringMap names, int depth = 0, bool withBases = true)
{
    char path[PLATFORM_MAX_PATH];
    AOT_FormatPopfilePath(popfile, path, sizeof(path));
    File file = OpenFile(path, "r", true, NULL_STRING);
    if (file == null)
    {
        return;
    }
    char line[512];
    char key[64];
    char value[64];
    while (!file.EndOfFile() && file.ReadLine(line, sizeof(line)))
    {
        int comment = StrContains(line, "//");
        if (comment != -1)
        {
            line[comment] = '\0';
        }
        TrimString(line);
        if (line[0] == '\0')
        {
            continue;
        }
        char base[PLATFORM_MAX_PATH];
        if (AOT_ReadPopfileBase(line, base, sizeof(base)))
        {
            if (withBases && depth < AOT_POPFILE_BASE_DEPTH)
            {
                AOT_CollectSpawnNames(base, names, depth + 1);
            }
            continue;
        }
        int next = BreakString(line, key, sizeof(key));
        if (next == -1 || (!StrEqual(key, "Where", false) && !StrEqual(key, "ClosestPoint", false)))
        {
            continue;
        }
        BreakString(line[next], value, sizeof(value));
        if (value[0] != '\0' && !StrEqual(value, "Ahead", false) && !StrEqual(value, "Behind", false) && !StrEqual(value, "Anywhere", false))
        {
            names.SetValue(value, 1);
        }
    }
    delete file;
}
