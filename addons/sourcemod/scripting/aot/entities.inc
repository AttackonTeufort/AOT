#if defined _AOT_ENTITIES_INCLUDED
    #endinput
#endif
#define _AOT_ENTITIES_INCLUDED

// AOT: the hand-placed map edits of configs/aot/map_entities.cfg.
// Included from aot.sp.

// AOT's own map edits for AOT, made while the map loads, before its
// entities exist (OnMapInit). They used to come from the Stripper plugin,
// which edited every map on the server: its global filter renamed every BLU
// spawn point to "spawnbot", on normal maps too, and it ran in the same
// forward as AOT in no fixed order. Now only a map that loads as AOT is
// changed, and AOT makes all of its edits in one place:
//   - the hand-placed robot spawns of configs/aot/map_entities.cfg;
//   - entities that config removes by name;
//   - BLU's own spawn rooms as robot spawns (AppendAotSpawns).

#define AOT_MAP_ENTITIES_CONFIG "configs/aot/map_entities.cfg"

// The config section of this map, or null when it has none.
KeyValues OpenAotMapEntities(const char[] mapName)
{
    KeyValues kv = ImportAotConfig(AOT_MAP_ENTITIES_CONFIG, "AotMapEntities", false);
    if (kv == null)
    {
        return null;
    }
    char name[PLATFORM_MAX_PATH];
    strcopy(name, sizeof(name), mapName);
    LowerAotString(name);
    if (!kv.JumpToKey(name) || !kv.GotoFirstSubKey(false))
    {
        delete kv;
        return null;
    }
    return kv;
}

// An old install can still have Stripper.smx. It would rename every BLU
// spawn point on every map again, so say so in the error log.
void WarnAotStripperLoaded()
{
    if (FindPluginByFile("Stripper.smx") != null)
    {
        LogError("AOT: Stripper.smx is still loaded. AOT makes the AOT map edits itself; remove addons/sourcemod/plugins/Stripper.smx and configs/stripper");
    }
}

// Removes the entities the map's config names ("remove" "targetname").
void RemoveAotMapEntities(const char[] mapName)
{
    KeyValues kv = OpenAotMapEntities(mapName);
    if (kv == null)
    {
        return;
    }
    StringMap names = new StringMap();
    char key[32];
    char value[128];
    do
    {
        kv.GetSectionName(key, sizeof(key));
        if (StrEqual(key, "remove", false))
        {
            kv.GetString(NULL_STRING, value, sizeof(value));
            if (value[0] != '\0')
            {
                names.SetValue(value, 1);
            }
        }
    }
    while (kv.GotoNextKey(false));
    delete kv;

    int removed;
    if (names.Size > 0)
    {
        char targetname[128];
        int dummy;
        for (int index = EntityLump.Length() - 1; index >= 0; index--)
        {
            EntityLumpEntry entry = EntityLump.Get(index);
            bool match = entry.GetNextKey("targetname", targetname, sizeof(targetname)) != -1 && names.GetValue(targetname, dummy);
            delete entry;
            if (match)
            {
                EntityLump.Erase(index);
                removed++;
            }
        }
        LogMessage("AOT: %s loses %d entities named in %s", mapName, removed, AOT_MAP_ENTITIES_CONFIG);
    }
    delete names;
}

// Adds the map's hand-placed robot spawns ("spawnbot" "x y z") and lists
// them with the other robot spawns. Returns how many it added.
int AppendAotMapSpawns(const char[] mapName, ArrayList origins, ArrayList angles)
{
    KeyValues kv = OpenAotMapEntities(mapName);
    if (kv == null)
    {
        return 0;
    }
    int added;
    char key[32];
    char origin[64];
    char parts[4][24];
    do
    {
        kv.GetSectionName(key, sizeof(key));
        if (StrEqual(key, "spawnbot", false))
        {
            kv.GetString(NULL_STRING, origin, sizeof(origin));
            TrimString(origin);
            // Three numbers, or the line is a typo and would put a robot at 0 0 0.
            if (ExplodeString(origin, " ", parts, sizeof(parts), sizeof(parts[])) == 3)
            {
                AppendAotSpawnEntry("spawnbot", origin, "");
                PushAotSpawn(origins, angles, origin, "");
                added++;
            }
            else
            {
                LogError("AOT: %s spawnbot \"%s\" is not \"x y z\"", mapName, origin);
            }
        }
    }
    while (kv.GotoNextKey(false));
    delete kv;
    return added;
}
