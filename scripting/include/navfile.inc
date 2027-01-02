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

// Cells read from the file at a time (2 KB).
#define NAVFILE_READ_CELLS 512

// Reads the file in blocks of whole cells and takes the values out of them
// here. Each File read is a call through the game's file system, and a big
// mesh holds millions of small values: read one at a time they ran past
// SourceMod's time limit for a plugin call at map start (pl_embargo, issue
// github.com/AttackonTeufort/AOT/issues/92; before that tc_hydro and
// pass_brickyard). Seek cannot skip either: on a file inside the game's VPKs
// it lands at the end of the file.
enum struct NavFileReader
{
    File file;
    // Little-endian bytes, four to a cell.
    int buffer[NAVFILE_READ_CELLS];
    // Bytes in the buffer, and the next one to take.
    int length;
    int at;
    // The file had no more whole cells.
    bool drained;
    // A value was asked for past the end of the file.
    bool overrun;

    // The next block, when the buffer is used up.
    bool Fill()
    {
        if (this.at < this.length)
        {
            return true;
        }
        this.at = 0;
        this.length = 0;
        if (this.drained)
        {
            this.overrun = true;
            return false;
        }
        int cells = this.file.Read(this.buffer, NAVFILE_READ_CELLS, 4);
        if (cells < NAVFILE_READ_CELLS)
        {
            // The last 1 to 3 bytes of a file that does not end on a whole
            // cell are lost; a mesh has its ladders after the areas.
            this.drained = true;
        }
        this.length = cells > 0 ? cells * 4 : 0;
        if (this.length == 0)
        {
            this.overrun = true;
            return false;
        }
        return true;
    }

    int Byte()
    {
        if (!this.Fill())
        {
            return 0;
        }
        int index = this.at;
        this.at = index + 1;
        return (this.buffer[index >> 2] >> ((index & 3) * 8)) & 0xFF;
    }

    int Uint16()
    {
        int low = this.Byte();
        return low | (this.Byte() << 8);
    }

    int Int()
    {
        // A whole cell in place: one read.
        if ((this.at & 3) == 0 && this.at + 4 <= this.length)
        {
            int value = this.buffer[this.at >> 2];
            this.at += 4;
            return value;
        }
        int b0 = this.Byte();
        int b1 = this.Byte();
        int b2 = this.Byte();
        return b0 | (b1 << 8) | (b2 << 16) | (this.Byte() << 24);
    }

    bool Skip(int bytes)
    {
        if (bytes < 0)
        {
            this.overrun = true;
            return false;
        }
        while (bytes > 0)
        {
            if (!this.Fill())
            {
                return false;
            }
            int take = this.length - this.at < bytes ? this.length - this.at : bytes;
            this.at += take;
            bytes -= take;
        }
        return true;
    }
}

// Skips one area after its corners and links: hiding spots, encounter paths,
// place, ladders, occupy times, light, visibility. Returns the TF flags.
stock int ReadNavFileAreaTail(NavFileReader reader, int version, int subVersion)
{
    reader.Skip(reader.Byte() * 17);
    if (version < 15)
    {
        reader.Skip(reader.Byte() * 14);
    }
    int encounters = reader.Int();
    for (int encounter = 0; encounter < encounters && !reader.overrun; encounter++)
    {
        reader.Skip(10);
        reader.Skip(reader.Byte() * 5);
    }
    reader.Skip(2);
    for (int ladderDir = 0; ladderDir < 2; ladderDir++)
    {
        reader.Skip(reader.Int() * 4);
    }
    reader.Skip(8);
    if (version >= 11)
    {
        reader.Skip(16);
    }
    if (version >= 16)
    {
        reader.Skip(reader.Int() * 5 + 4);
    }
    return subVersion > 1 ? reader.Int() : 0;
}

// Reads the file header up to the area count. Returns the count, or 0.
stock int ReadNavFileHeader(NavFileReader reader, const char[] path, int &version, int &subVersion, char[] reason, int maxlen)
{
    int magic = reader.Int();
    version = reader.Int();
    if (magic != NAVFILE_MAGIC || version < 9 || version > 16)
    {
        FormatEx(reason, maxlen, "%s has version %d, which is not read", path, version);
        return 0;
    }
    subVersion = version >= 10 ? reader.Int() : 0;
    reader.Int();
    if (version >= 14)
    {
        reader.Byte();
    }
    int places = reader.Uint16();
    for (int place = 0; place < places && !reader.overrun; place++)
    {
        reader.Skip(reader.Uint16());
    }
    if (version > 11)
    {
        reader.Byte();
    }
    int count = reader.Int();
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
    NavFileReader reader;
    reader.file = file;
    int version, subVersion;
    int count = ReadNavFileHeader(reader, path, version, subVersion, reason, maxlen);
    if (count == 0 || reader.overrun)
    {
        if (count != 0)
        {
            FormatEx(reason, maxlen, "%s ends in its header", path);
        }
        delete file;
        return false;
    }
    areas = new ArrayList(NavArea_Block);
    links = new ArrayList(2);
    int block[NavArea_Block];
    for (int area = 0; area < count; area++)
    {
        block[NavArea_Id] = reader.Int();
        block[NavArea_Flags] = version < 13 ? reader.Uint16() : reader.Int();
        for (int field = NavArea_NwX; field <= NavArea_SwZ; field++)
        {
            block[field] = reader.Int();
        }
        block[NavArea_Link] = links.Length;
        for (int dir = 0; dir < 4 && !reader.overrun; dir++)
        {
            int linkCount = reader.Int();
            for (int link = 0; link < linkCount && !reader.overrun; link++)
            {
                int row = links.Push(reader.Int());
                links.Set(row, dir, 1);
            }
        }
        block[NavArea_Links] = links.Length - block[NavArea_Link];
        block[NavArea_TfFlags] = ReadNavFileAreaTail(reader, version, subVersion);
        if (reader.overrun)
        {
            delete file;
            delete areas;
            delete links;
            FormatEx(reason, maxlen, "%s ends after %d of %d areas", path, area, count);
            return false;
        }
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

// The helpers below read an area's whole row in one list call: a scan over a
// big mesh (pl_embargo) runs them for every area many times, and one call
// per corner ran past SourceMod's script time limit (#92).

// Height of an area at x, y, from its four corners.
stock float GetNavFileZ(ArrayList areas, int area, float x, float y)
{
    any row[NavArea_Block];
    areas.GetArray(area, row, NavArea_Block);
    return GetNavFileRowZ(row, x, y);
}

stock float GetNavFileRowZ(const any[] row, float x, float y)
{
    float nwx = view_as<float>(row[NavArea_NwX]);
    float nwy = view_as<float>(row[NavArea_NwY]);
    float sex = view_as<float>(row[NavArea_SeX]);
    float sey = view_as<float>(row[NavArea_SeY]);
    float u = sex > nwx ? (x - nwx) / (sex - nwx) : 0.0;
    float v = sey > nwy ? (y - nwy) / (sey - nwy) : 0.0;
    u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
    v = v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
    float nwz = view_as<float>(row[NavArea_NwZ]);
    float swz = view_as<float>(row[NavArea_SwZ]);
    float northZ = nwz + u * (view_as<float>(row[NavArea_NeZ]) - nwz);
    float southZ = swz + u * (view_as<float>(row[NavArea_SeZ]) - swz);
    return northZ + v * (southZ - northZ);
}

stock void GetNavFileCenter(ArrayList areas, int area, float center[3])
{
    any row[NavArea_Block];
    areas.GetArray(area, row, NavArea_Block);
    GetNavFileRowCenter(row, center);
}

stock void GetNavFileRowCenter(const any[] row, float center[3])
{
    center[0] = (view_as<float>(row[NavArea_NwX]) + view_as<float>(row[NavArea_SeX])) * 0.5;
    center[1] = (view_as<float>(row[NavArea_NwY]) + view_as<float>(row[NavArea_SeY])) * 0.5;
    center[2] = GetNavFileRowZ(row, center[0], center[1]);
}

// The area's smaller side in units: how wide a body can stand on it.
stock float GetNavFileWidth(ArrayList areas, int area)
{
    any row[NavArea_Block];
    areas.GetArray(area, row, NavArea_Block);
    return GetNavFileRowWidth(row);
}

stock float GetNavFileRowWidth(const any[] row)
{
    float sizeX = view_as<float>(row[NavArea_SeX]) - view_as<float>(row[NavArea_NwX]);
    float sizeY = view_as<float>(row[NavArea_SeY]) - view_as<float>(row[NavArea_NwY]);
    return sizeX < sizeY ? sizeX : sizeY;
}
