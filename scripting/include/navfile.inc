// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _navfile_included
    #endinput
#endif
#define _navfile_included

// A map's navigation mesh read straight from maps/<map>.nav (also inside the
// game's VPKs), with no extension. aot.smx reads it for Tank routes and for
// robot exits; plugins built on AOT can include it too.
// Layout from the SDK's CNavArea::Load (nav_file.cpp) and CTFNavArea::Load.

#define NAVFILE_MAGIC 0xFEEDFACE
#define NAVFILE_MAX_AREAS 100000

// One row of the areas list. Corners are floats stored as cells.
enum
{
    NavArea_Id,
    NavArea_NwX,
    NavArea_NwY,
    NavArea_NwZ,
    NavArea_SeX,
    NavArea_SeY,
    NavArea_SeZ,
    NavArea_NeZ,
    NavArea_SwZ,
    // The engine's attribute flags (NAV_MESH_CROUCH, NAV_MESH_JUMP, ...).
    NavArea_Flags,
    // First row in the links list, and how many links follow it.
    NavArea_Link,
    NavArea_Links,
    // TF's own saved attributes (CTFNavArea, 0 in an older file).
    NavArea_TfFlags,
    NavArea_Block
};

// Engine flags a spawn must avoid: crouch-only, jump, no-jump and stop areas.
#define NAVFILE_MESH_CROUCH 0x0001
#define NAVFILE_MESH_JUMP 0x0002
#define NAVFILE_MESH_NO_JUMP 0x0008
#define NAVFILE_MESH_STOP 0x0010
// TF: a nav author marked the area as no place for bots to appear.
#define NAVFILE_TF_NO_SPAWNING 0x02000000

stock int ReadNavFileInt(File file)
{
    int value;
    file.ReadInt32(value);
    return value;
}

// Skips bytes by reading them. Seek from the current place cannot be used:
// on a file inside the game's VPKs it lands at the end of the file. Whole
// cells first: SourceMod reads those in one go, and single bytes one call
// at a time, which on a big mesh's visibility lists ran past SourceMod's
// time limit for a plugin call (tc_hydro, pass_brickyard).
stock bool SkipNavFileBytes(File file, int bytes)
{
    int scratch[1024];
    while (bytes >= 4)
    {
        int cells = bytes / 4 < sizeof(scratch) ? bytes / 4 : sizeof(scratch);
        if (file.Read(scratch, cells, 4) != cells)
        {
            return false;
        }
        bytes -= cells * 4;
    }
    return bytes == 0 || file.Read(scratch, bytes, 1) == bytes;
}

// Skips one area after its corners and links: hiding spots, encounter paths,
// place, ladders, occupy times, light, visibility. Returns the TF flags.
stock int ReadNavFileAreaTail(File file, int version, int subVersion)
{
    int spots;
    file.ReadUint8(spots);
    SkipNavFileBytes(file, spots * 17);
    if (version < 15)
    {
        int approach;
        file.ReadUint8(approach);
        SkipNavFileBytes(file, approach * 14);
    }
    int encounters = ReadNavFileInt(file);
    for (int encounter = 0; encounter < encounters; encounter++)
    {
        SkipNavFileBytes(file, 10);
        int spotCount;
        file.ReadUint8(spotCount);
        SkipNavFileBytes(file, spotCount * 5);
    }
    SkipNavFileBytes(file, 2);
    for (int ladderDir = 0; ladderDir < 2; ladderDir++)
    {
        int ladders = ReadNavFileInt(file);
        SkipNavFileBytes(file, ladders * 4);
    }
    SkipNavFileBytes(file, 8);
    if (version >= 11)
    {
        SkipNavFileBytes(file, 16);
    }
    if (version >= 16)
    {
        int visible = ReadNavFileInt(file);
        SkipNavFileBytes(file, visible * 5 + 4);
    }
    return subVersion > 1 ? ReadNavFileInt(file) : 0;
}

// Reads the file header up to the area count. Returns the count, or 0.
stock int ReadNavFileHeader(File file, const char[] path, int &version, int &subVersion, char[] reason, int maxlen)
{
    int magic = ReadNavFileInt(file);
    version = ReadNavFileInt(file);
    if (magic != NAVFILE_MAGIC || version < 9 || version > 16)
    {
        FormatEx(reason, maxlen, "%s has version %d, which is not read", path, version);
        return 0;
    }
    subVersion = version >= 10 ? ReadNavFileInt(file) : 0;
    ReadNavFileInt(file);
    if (version >= 14)
    {
        int analyzed;
        file.ReadUint8(analyzed);
    }
    int places;
    file.ReadUint16(places);
    for (int place = 0; place < places; place++)
    {
        int length;
        file.ReadUint16(length);
        SkipNavFileBytes(file, length);
    }
    if (version > 11)
    {
        int unnamed;
        file.ReadUint8(unnamed);
    }
    int count = ReadNavFileInt(file);
    if (count <= 0 || count > NAVFILE_MAX_AREAS)
    {
        FormatEx(reason, maxlen, "%s lists %d areas", path, count);
        return 0;
    }
    return count;
}

// Link rows hold an area id while reading; this turns them into row indexes
// (-1 for an id that is not in the file).
stock void ResolveNavFileLinks(ArrayList areas, ArrayList links)
{
    StringMap byId = new StringMap();
    char key[16];
    for (int area = 0; area < areas.Length; area++)
    {
        IntToString(areas.Get(area, NavArea_Id), key, sizeof(key));
        byId.SetValue(key, area);
    }
    for (int link = 0; link < links.Length; link++)
    {
        IntToString(links.Get(link, 0), key, sizeof(key));
        int index = -1;
        if (!byId.GetValue(key, index))
        {
            index = -1;
        }
        links.Set(link, index, 0);
    }
    delete byId;
}

// The mesh TF2 loads for the map: maps/<map>.nav, else the maps/embed.nav that
// a Workshop map packs because it doesn't know its own name there. False when
// there is none.
stock bool FindNavFile(const char[] map, char[] path, int maxlen)
{
    FormatEx(path, maxlen, "maps/%s.nav", map);
    if (FileExists(path, true))
    {
        return true;
    }
    if (FileExists("maps/embed.nav", true))
    {
        strcopy(path, maxlen, "maps/embed.nav");
        return true;
    }
    return false;
}

// Loads every area of the map's mesh. `areas` gets NavArea_Block cells per
// row, `links` [area row, direction] per link. Both are new lists the caller
// owns (deleted and replaced here). False with a reason when there is no
// usable file.
stock bool LoadNavFileAreas(const char[] map, ArrayList &areas, ArrayList &links, char[] reason, int maxlen)
{
    delete areas;
    delete links;
    char path[PLATFORM_MAX_PATH];
    FindNavFile(map, path, sizeof(path));
    // As TF2 does: the file in maps/ first, then the one inside the map.
    File file = OpenFile(path, "rb", true, "MOD");
    if (file == null)
    {
        file = OpenFile(path, "rb", true, NULL_STRING);
    }
    if (file == null)
    {
        FormatEx(reason, maxlen, "no %s", path);
        return false;
    }
    int version, subVersion;
    int count = ReadNavFileHeader(file, path, version, subVersion, reason, maxlen);
    if (count == 0)
    {
        delete file;
        return false;
    }
    areas = new ArrayList(NavArea_Block);
    links = new ArrayList(2);
    int block[NavArea_Block];
    for (int area = 0; area < count; area++)
    {
        if (!file.ReadInt32(block[NavArea_Id]))
        {
            delete file;
            delete areas;
            delete links;
            FormatEx(reason, maxlen, "%s ends after %d of %d areas", path, area, count);
            return false;
        }
        if (version < 13)
        {
            file.ReadUint16(block[NavArea_Flags]);
        }
        else
        {
            block[NavArea_Flags] = ReadNavFileInt(file);
        }
        for (int field = NavArea_NwX; field <= NavArea_SwZ; field++)
        {
            block[field] = ReadNavFileInt(file);
        }
        block[NavArea_Link] = links.Length;
        for (int dir = 0; dir < 4; dir++)
        {
            int linkCount = ReadNavFileInt(file);
            for (int link = 0; link < linkCount; link++)
            {
                int row = links.Push(ReadNavFileInt(file));
                links.Set(row, dir, 1);
            }
        }
        block[NavArea_Links] = links.Length - block[NavArea_Link];
        block[NavArea_TfFlags] = ReadNavFileAreaTail(file, version, subVersion);
        areas.PushArray(block, NavArea_Block);
    }
    delete file;
    ResolveNavFileLinks(areas, links);
    return true;
}

stock float GetNavFileFloat(ArrayList areas, int area, int field)
{
    return view_as<float>(areas.Get(area, field));
}

// Height of an area at x, y, from its four corners.
stock float GetNavFileZ(ArrayList areas, int area, float x, float y)
{
    float nwx = GetNavFileFloat(areas, area, NavArea_NwX);
    float nwy = GetNavFileFloat(areas, area, NavArea_NwY);
    float sex = GetNavFileFloat(areas, area, NavArea_SeX);
    float sey = GetNavFileFloat(areas, area, NavArea_SeY);
    float u = sex > nwx ? (x - nwx) / (sex - nwx) : 0.0;
    float v = sey > nwy ? (y - nwy) / (sey - nwy) : 0.0;
    u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
    v = v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
    float nwz = GetNavFileFloat(areas, area, NavArea_NwZ);
    float swz = GetNavFileFloat(areas, area, NavArea_SwZ);
    float northZ = nwz + u * (GetNavFileFloat(areas, area, NavArea_NeZ) - nwz);
    float southZ = swz + u * (GetNavFileFloat(areas, area, NavArea_SeZ) - swz);
    return northZ + v * (southZ - northZ);
}

stock void GetNavFileCenter(ArrayList areas, int area, float center[3])
{
    center[0] = (GetNavFileFloat(areas, area, NavArea_NwX) + GetNavFileFloat(areas, area, NavArea_SeX)) * 0.5;
    center[1] = (GetNavFileFloat(areas, area, NavArea_NwY) + GetNavFileFloat(areas, area, NavArea_SeY)) * 0.5;
    center[2] = GetNavFileZ(areas, area, center[0], center[1]);
}

// The area's smaller side in units: how wide a body can stand on it.
stock float GetNavFileWidth(ArrayList areas, int area)
{
    float sizeX = GetNavFileFloat(areas, area, NavArea_SeX) - GetNavFileFloat(areas, area, NavArea_NwX);
    float sizeY = GetNavFileFloat(areas, area, NavArea_SeY) - GetNavFileFloat(areas, area, NavArea_NwY);
    return sizeX < sizeY ? sizeX : sizeY;
}
