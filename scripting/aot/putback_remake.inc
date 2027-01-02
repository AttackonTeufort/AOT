// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PUTBACK_REMAKE_INCLUDED
    #endinput
#endif
#define _AOT_PUTBACK_REMAKE_INCLUDED

// AOT: what the map removed in the wave is made again from the map's own keys
// (putback_lump.inc), in the order TF2 makes a map: all of them spawn, then
// they get their parents, then they are activated.
// A payload race map (Hierarch, Banana Bay, Hightower) blows a cart up at the
// end of its track: the train, its model, the weld between the two and all
// that rides on it. Those are made again before the carts are sent home, for
// they belong together where the map has them. What rode on a cart that is
// still there comes after that, when the cart is home, at its place on it.
// Included from putback_cart.inc.

// The carts that are gone or in pieces. Returns how many entities were made.
int RemakeAotCarts()
{
    bool gone;
    AotThingState state;
    for (int index = 0; index < g_AotThings.Length; index++)
    {
        g_AotThings.GetArray(index, state);
        if (StrEqual(state.classname, "phys_constraint"))
        {
            gone = ClearAotBrokenCart(index, state) || gone;
        }
        else if (StrContains(state.classname, "func_tracktrain") == 0 && EntRefToEntIndex(state.ref) == INVALID_ENT_REFERENCE)
        {
            gone = true;
        }
    }
    return gone ? RemakeAotThings(true) : 0;
}

// When one of a weld, its train and its model is gone, the others go too.
bool ClearAotBrokenCart(int weld, AotThingState state)
{
    char first[128];
    char second[128];
    GetAotKeptKey(state.hammer, "attach1", first, sizeof(first));
    GetAotKeptKey(state.hammer, "attach2", second, sizeof(second));
    if (first[0] == '\0' || second[0] == '\0')
    {
        return false;
    }
    int train = FindAotEntityByName(first);
    int model = FindAotEntityByName(second);
    bool welded = EntRefToEntIndex(state.ref) != INVALID_ENT_REFERENCE;
    if (welded && train != -1 && model != -1)
    {
        return false;
    }
    AotTrace("aot_putback_broken", "weld=%d train=%d model=%d", welded, train != -1, model != -1);
    RemoveAotThing(EntRefToEntIndex(state.ref));
    RemoveAotThing(train);
    RemoveAotThing(model);
    g_AotThings.Set(weld, INVALID_ENT_REFERENCE, AotThingState::ref);
    return true;
}

// It goes at the end of this tick and takes its children with it, so AOT
// forgets them and their names now.
void RemoveAotThing(int entity)
{
    if (entity == INVALID_ENT_REFERENCE || entity == -1)
    {
        return;
    }
    for (int index = 0; index < g_AotThings.Length; index++)
    {
        int thing = EntRefToEntIndex(g_AotThings.Get(index, AotThingState::ref));
        if (thing != INVALID_ENT_REFERENCE && (thing == entity || IsAotRidingOn(thing, entity)))
        {
            SetEntPropString(thing, Prop_Data, "m_iName", "");
            g_AotThings.Set(index, INVALID_ENT_REFERENCE, AotThingState::ref);
        }
    }
    RemoveEntity(entity);
}

bool IsAotRidingOn(int entity, int carrier)
{
    int parent = GetEntPropEnt(entity, Prop_Data, "m_hMoveParent");
    while (parent != -1 && parent != carrier)
    {
        parent = GetEntPropEnt(parent, Prop_Data, "m_hMoveParent");
    }
    return parent == carrier;
}

// apart: only what has no parent on the map.
int RemakeAotThings(bool apart)
{
    AotThingState state;
    ArrayList gone = new ArrayList();
    for (int index = 0; index < g_AotThings.Length; index++)
    {
        g_AotThings.GetArray(index, state);
        if (EntRefToEntIndex(state.ref) == INVALID_ENT_REFERENCE && !(apart && IsAotParentThere(state.hammer)))
        {
            gone.Push(index);
        }
    }
    ArrayList made = new ArrayList();
    for (int slot = 0; slot < gone.Length; slot++)
    {
        int index = gone.Get(slot);
        g_AotThings.GetArray(index, state);
        int entity = MakeAotKeptThing(state.hammer);
        if (entity == -1)
        {
            // Not from this map's list, or AOT did not expect it to go.
            LogMessage("AOT: %s removed its %s %d in the wave, and AOT cannot make it again", g_AotMap, state.classname, state.hammer);
            continue;
        }
        g_AotThings.Set(index, AotEntRef(entity), AotThingState::ref);
        WatchAotOnceOutputs(entity, state.hammer);
        made.Push(index);
    }
    int count = made.Length;
    for (int slot = 0; slot < count; slot++)
    {
        g_AotThings.GetArray(made.Get(slot), state);
        char parent[128];
        GetAotKeptKey(state.hammer, "parentname", parent, sizeof(parent));
        if (parent[0] != '\0')
        {
            int entity = EntRefToEntIndex(state.ref);
            if (!apart)
            {
                // The map's own place for it is not where the cart starts.
                TeleportEntity(entity, state.origin, state.angles, NULL_VECTOR);
            }
            // "cart,light" is the cart and a place on its model. TF2 takes it
            // apart as the map loads; the input knows names only.
            int comma = FindCharInString(parent, ',');
            if (comma != -1)
            {
                parent[comma] = '\0';
            }
            SetVariantString(parent);
            AcceptEntityInput(entity, "SetParent");
            if (comma != -1)
            {
                SetVariantString(parent[comma + 1]);
                AcceptEntityInput(entity, "SetParentAttachmentMaintainOffset");
            }
        }
    }
    for (int slot = 0; slot < count; slot++)
    {
        g_AotThings.GetArray(made.Get(slot), state);
        int entity = EntRefToEntIndex(state.ref);
        ActivateEntity(entity);
        if (StrEqual(state.classname, "trigger_capture_area"))
        {
            // It looks for its control point at a round start only.
            AcceptEntityInput(entity, "RoundSpawn");
        }
    }
    // What could not be made is not looked for again.
    for (int slot = gone.Length - 1; slot >= 0; slot--)
    {
        if (EntRefToEntIndex(g_AotThings.Get(gone.Get(slot), AotThingState::ref)) == INVALID_ENT_REFERENCE)
        {
            g_AotThings.Erase(gone.Get(slot));
        }
    }
    delete gone;
    delete made;
    return count;
}

bool IsAotParentThere(int hammer)
{
    char parent[128];
    GetAotKeptKey(hammer, "parentname", parent, sizeof(parent));
    int comma = FindCharInString(parent, ',');
    if (comma != -1)
    {
        parent[comma] = '\0';
    }
    return parent[0] != '\0' && FindAotEntityByName(parent) != -1;
}

// Empty when the map's list has no such key for the entity.
void GetAotKeptKey(int hammer, const char[] key, char[] value, int maxlen)
{
    AotKeptKey kept;
    value[0] = '\0';
    for (int row = FindAotRow(g_AotKeptKeys, hammer, 0); row != -1; row = FindAotRow(g_AotKeptKeys, hammer, row + 1))
    {
        g_AotKeptKeys.GetArray(row, kept);
        if (StrEqual(kept.key, key, false))
        {
            strcopy(value, maxlen, kept.value);
            return;
        }
    }
}

// Spawned, with no parent yet and not activated.
int MakeAotKeptThing(int hammer)
{
    char classname[64];
    GetAotKeptKey(hammer, "classname", classname, sizeof(classname));
    int entity = classname[0] != '\0' ? CreateEntityByName(classname) : -1;
    if (entity == -1)
    {
        return -1;
    }
    AotKeptKey kept;
    for (int row = FindAotRow(g_AotKeptKeys, hammer, 0); row != -1; row = FindAotRow(g_AotKeptKeys, hammer, row + 1))
    {
        g_AotKeptKeys.GetArray(row, kept);
        if (!StrEqual(kept.key, "parentname", false) && !StrEqual(kept.key, "classname", false))
        {
            DispatchKeyValue(entity, kept.key, kept.value);
        }
    }
    if (!DispatchSpawn(entity))
    {
        RemoveEntity(entity);
        return -1;
    }
    return entity;
}
