// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MISSION_TANKS_INCLUDED
    #endinput
#endif
#define _AOT_MISSION_TANKS_INCLUDED

// AOT: a mission's Tanks on a map without a cart. Included from aot.sp.
//
// Tanks run only on payload and payload race maps (IsAotTankMap, read from
// the map's own carts): they follow the cart's track (tank.inc). A mixed map
// (cppl_gavle) has a part with control points only: the waves played there
// (attack_stages.inc) lose their Tanks and the others keep them. On every
// other map a mission's Tank squads come out of the mission before TF2 reads
// it, so the wave panel, the wave bar and the money never count a Tank that
// cannot come. Each Tank becomes one giant of similar weight: a Giant Heavy
// with a sixth of the Tank's health (rounded to 500, at least TF2's 5000), in
// the same squad, so the squad's money, count and timing stay as they were.
// Its squad gets a spawn point, since a Tank needs none.
//
// AOT writes that copy to scripts/population/aot_no_tank/<file>.pop and loads
// it in place of the mission's file. TF2 looks a "#base" file up next to the
// file that names it, so the copy's #base files are copied next to it. The
// copy is written again at each load, so it always follows the mission. A
// mission AOT cannot rewrite (a Tank inside another block, a #base file in
// another folder, a file it cannot write) runs as it is, and each of its Tanks
// is still taken out as it spawns (tank_start.inc).

#define AOT_NO_TANK_FOLDER "aot_no_tank"
#define AOT_NO_TANK_GIANT_MIN 5000
#define AOT_NO_TANK_HEALTH_SHARE 6
#define AOT_NO_TANK_BASE_DEPTH 4

// On a map or in waves without a cart: loadName becomes the mission's copy without Tanks,
// when the mission sends any. False when the mission runs from its own file.
bool AdaptAotMissionTanks(const char[] mission, char[] loadName, int maxlen)
{
    ReadAotMapParts();
    if (!HasAotNoTankWaves())
    {
        return false;
    }
    char spawn[64];
    if (!PickAotNoTankSpawn(loadName, spawn, sizeof(spawn)))
    {
        return false;
    }
    char source[PLATFORM_MAX_PATH];
    char target[PLATFORM_MAX_PATH];
    AOT_FormatPopfilePath(loadName, source, sizeof(source));
    FormatEx(target, sizeof(target), "scripts/population/%s/%s.pop", AOT_NO_TANK_FOLDER, loadName);
    int tanks;
    if (!WriteAotNoTankCopy(source, target, spawn, tanks))
    {
        return false;
    }
    if (!CopyAotNoTankBases(source, 0))
    {
        DeleteFile(target);
        LogError("AOT: %s keeps the Tanks of mission %s in its wave panel: a #base file of %s could not be copied; each Tank is still taken out as it spawns", g_AotMap, mission, source);
        return false;
    }
    char adapted[AOT_MAX_MISSION];
    FormatEx(adapted, sizeof(adapted), "%s/%s", AOT_NO_TANK_FOLDER, loadName);
    strcopy(loadName, maxlen, adapted);
    LogMessage("AOT: %s has no cart%s, so mission %s runs without Tanks there: %d Tank squads send a Giant Heavy each, for the same money (file %s.pop)", g_AotMap, HasAotMapCart() ? " in one of its parts" : "", mission, tanks, loadName);
    AotTrace("aot_no_tank", "map=%s mission=%s tanks=%d file=%s", g_AotMap, mission, tanks, loadName);
    return true;
}

// The spawn point the giants come from: "spawnbot" when the mission uses it,
// else the first the mission names. False when the mission sends no Tank.
bool PickAotNoTankSpawn(const char[] loadName, char[] spawn, int maxlen)
{
    char path[PLATFORM_MAX_PATH];
    AOT_FormatPopfilePath(loadName, path, sizeof(path));
    if (!HasAotMissionTank(path))
    {
        return false;
    }
    StringMap names = new StringMap();
    AOT_CollectSpawnNames(loadName, names);
    StringMapSnapshot snapshot = names.Snapshot();
    spawn[0] = '\0';
    int dummy;
    if (names.GetValue("spawnbot", dummy))
    {
        strcopy(spawn, maxlen, "spawnbot");
    }
    else if (snapshot.Length > 0)
    {
        snapshot.GetKey(0, spawn, maxlen);
    }
    delete snapshot;
    delete names;
    if (spawn[0] == '\0')
    {
        LogError("AOT: %s keeps the Tanks of %s in its wave panel: the mission names no spawn point for the giants; each Tank is still taken out as it spawns", g_AotMap, path);
        return false;
    }
    return true;
}

bool HasAotMissionTank(const char[] path)
{
    File file = OpenFile(path, "r", true, NULL_STRING);
    if (file == null)
    {
        return false;
    }
    bool found;
    char line[1024];
    char token[64];
    while (!found && !file.EndOfFile() && file.ReadLine(line, sizeof(line)))
    {
        TrimString(line);
        BreakString(line, token, sizeof(token));
        found = StrEqual(token, "Tank", false);
    }
    delete file;
    return found;
}

// The mission with each Tank block swapped for a giant. tanks: Tank blocks swapped.
bool WriteAotNoTankCopy(const char[] source, const char[] target, const char[] spawn, int &tanks)
{
    File input = OpenFile(source, "r", true, NULL_STRING);
    if (input == null || !EnsureAotNoTankFolder())
    {
        delete input;
        return false;
    }
    char temporary[PLATFORM_MAX_PATH];
    FormatEx(temporary, sizeof(temporary), "%s.tmp", target);
    File output = OpenFile(temporary, "w");
    if (output == null)
    {
        delete input;
        LogError("AOT: %s keeps the Tanks of %s in its wave panel: %s cannot be written; each Tank is still taken out as it spawns", g_AotMap, source, temporary);
        return false;
    }
    char line[1024];
    char clean[1024];
    char token[128];
    char key[64];
    char blocks[16][32];
    char indent[64];
    int depth;
    int tankDepth = -1;
    int tankHealth;
    int wave;
    bool ok = true;
    bool full;
    while (ok && !full && !input.EndOfFile() && input.ReadLine(line, sizeof(line)))
    {
        strcopy(clean, sizeof(clean), line);
        int comment = StrContains(clean, "//");
        if (comment != -1)
        {
            clean[comment] = '\0';
        }
        TrimString(clean);
        bool startsTank = false;
        int at = 0;
        bool first = true;
        while (clean[0] != '#' && at != -1 && clean[at] != '\0')
        {
            int next = BreakString(clean[at], token, sizeof(token));
            at = next == -1 ? -1 : at + next;
            if (token[0] == '\0')
            {
                continue;
            }
            if (StrEqual(token, "{"))
            {
                if (depth + 1 >= sizeof(blocks))
                {
                    ok = false;
                    break;
                }
                depth++;
                strcopy(blocks[depth], sizeof(blocks[]), key);
                key[0] = '\0';
                // WaveSchedule > Wave.
                wave += depth == 2 && StrEqual(blocks[2], "Wave", false) ? 1 : 0;
            }
            else if (StrEqual(token, "}"))
            {
                depth = depth > 0 ? depth - 1 : 0;
                key[0] = '\0';
            }
            else if (key[0] == '\0')
            {
                strcopy(key, sizeof(key), token);
                if (tankDepth == -1 && StrEqual(token, "Tank", false) && IsAotNoTankWave(depth >= 2 && StrEqual(blocks[2], "Wave", false) ? wave : 0))
                {
                    // Only a Tank of its own line, right in its squad.
                    if (!first || !StrEqual(blocks[depth], "WaveSpawn", false))
                    {
                        LogError("AOT: %s keeps the Tanks of %s in its wave panel: a Tank there is not on a line of its own in a WaveSpawn; each Tank is still taken out as it spawns", g_AotMap, source);
                        ok = false;
                        break;
                    }
                    startsTank = true;
                    tankDepth = depth;
                    tankHealth = 0;
                    CopyAotLineIndent(line, indent, sizeof(indent));
                }
            }
            else
            {
                if (tankDepth != -1 && depth == tankDepth + 1 && StrEqual(key, "Health", false))
                {
                    tankHealth = StringToInt(token);
                }
                key[0] = '\0';
            }
            first = false;
        }
        if (!ok)
        {
            break;
        }
        if (tankDepth == -1)
        {
            full = !output.WriteString(line, false);
            continue;
        }
        // An empty line or a comment may stand before the block's "{".
        if (startsTank || depth > tankDepth || clean[0] == '\0')
        {
            continue;
        }
        // The Tank's block closed on this line.
        WriteAotNoTankGiant(output, indent, spawn, tankHealth);
        tanks++;
        tankDepth = -1;
    }
    delete input;
    // A full disk cuts the copy short: TF2 would get half a mission.
    full = !output.Flush() || full;
    delete output;
    if (!ok || full || tankDepth != -1 || tanks == 0)
    {
        DeleteFile(temporary);
        if (full)
        {
            LogError("AOT: %s keeps the Tanks of %s in its wave panel: %s cannot be written whole (is the disk full?); each Tank is still taken out as it spawns", g_AotMap, source, temporary);
        }
        else if (ok && tankDepth != -1)
        {
            LogError("AOT: %s keeps the Tanks of %s in its wave panel: a Tank block there never closes; each Tank is still taken out as it spawns", g_AotMap, source);
        }
        return false;
    }
    if (FileExists(target))
    {
        DeleteFile(target);
    }
    if (!RenameFile(target, temporary))
    {
        DeleteFile(temporary);
        LogError("AOT: %s keeps the Tanks of %s in its wave panel: %s cannot be written; each Tank is still taken out as it spawns", g_AotMap, source, target);
        return false;
    }
    return true;
}

void CopyAotLineIndent(const char[] line, char[] indent, int maxlen)
{
    int length = 0;
    while (length < maxlen - 1 && (line[length] == ' ' || line[length] == '\t'))
    {
        indent[length] = line[length];
        length++;
    }
    indent[length] = '\0';
}

// TF2's own Giant Heavy (robot_giant.pop), written out so the mission needs no template.
void WriteAotNoTankGiant(File output, const char[] indent, const char[] spawn, int tankHealth)
{
    int health = RoundToNearest(float(tankHealth) / float(AOT_NO_TANK_HEALTH_SHARE) / 500.0) * 500;
    if (health < AOT_NO_TANK_GIANT_MIN)
    {
        health = AOT_NO_TANK_GIANT_MIN;
    }
    output.WriteLine("%sWhere %s // AOT: this map has no cart, so this squad's Tank (%d health) is a giant", indent, spawn, tankHealth);
    output.WriteLine("%sTFBot", indent);
    output.WriteLine("%s{", indent);
    output.WriteLine("%s\tClass Heavyweapons", indent);
    output.WriteLine("%s\tName \"Giant Heavy\"", indent);
    output.WriteLine("%s\tSkill Hard", indent);
    output.WriteLine("%s\tHealth %d", indent, health);
    output.WriteLine("%s\tWeaponRestrictions PrimaryOnly", indent);
    output.WriteLine("%s\tAttributes MiniBoss", indent);
    output.WriteLine("%s\tCharacterAttributes", indent);
    output.WriteLine("%s\t{", indent);
    output.WriteLine("%s\t\t\"move speed bonus\" 0.5", indent);
    output.WriteLine("%s\t\t\"damage force reduction\" 0.3", indent);
    output.WriteLine("%s\t\t\"airblast vulnerability multiplier\" 0.3", indent);
    output.WriteLine("%s\t\t\"override footstep sound set\" 2", indent);
    output.WriteLine("%s\t}", indent);
    output.WriteLine("%s}", indent);
}

bool EnsureAotNoTankFolder()
{
    static const char folders[][] = { "scripts", "scripts/population", "scripts/population/aot_no_tank" };
    for (int index = 0; index < sizeof(folders); index++)
    {
        if (!DirExists(folders[index]) && !CreateDirectory(folders[index], FPERM_U_READ | FPERM_U_WRITE | FPERM_U_EXEC | FPERM_G_READ | FPERM_G_EXEC | FPERM_O_READ | FPERM_O_EXEC))
        {
            LogError("AOT: %s cannot make the folder %s for its missions without Tanks", g_AotMap, folders[index]);
            return false;
        }
    }
    return true;
}

// Each #base file a mission names, copied next to its copy without Tanks.
bool CopyAotNoTankBases(const char[] path, int depth)
{
    File file = OpenFile(path, "r", true, NULL_STRING);
    if (file == null)
    {
        return false;
    }
    bool ok = true;
    char line[512];
    char base[PLATFORM_MAX_PATH];
    char from[PLATFORM_MAX_PATH];
    char to[PLATFORM_MAX_PATH];
    while (ok && !file.EndOfFile() && file.ReadLine(line, sizeof(line)))
    {
        TrimString(line);
        if (!AOT_ReadPopfileBase(line, base, sizeof(base)))
        {
            continue;
        }
        ok = depth < AOT_NO_TANK_BASE_DEPTH && FindCharInString(base, '/') == -1 && FindCharInString(base, '\\') == -1;
        if (ok)
        {
            AOT_FormatPopfilePath(base, from, sizeof(from));
            FormatEx(to, sizeof(to), "scripts/population/%s/%s", AOT_NO_TANK_FOLDER, base);
            ok = CopyAotTextFile(from, to) && CopyAotNoTankBases(from, depth + 1);
        }
    }
    delete file;
    return ok;
}

// A file from the game's file system (a VPK too), written whole to the game folder.
bool CopyAotTextFile(const char[] from, const char[] to)
{
    File input = OpenFile(from, "r", true, NULL_STRING);
    if (input == null)
    {
        return false;
    }
    char temporary[PLATFORM_MAX_PATH];
    FormatEx(temporary, sizeof(temporary), "%s.tmp", to);
    File output = OpenFile(temporary, "w");
    if (output == null)
    {
        delete input;
        return false;
    }
    char line[1024];
    bool ok = true;
    while (ok && !input.EndOfFile() && input.ReadLine(line, sizeof(line)))
    {
        ok = output.WriteString(line, false);
    }
    delete input;
    ok = output.Flush() && ok;
    delete output;
    if (!ok)
    {
        DeleteFile(temporary);
        return false;
    }
    if (FileExists(to))
    {
        DeleteFile(to);
    }
    return RenameFile(to, temporary);
}
