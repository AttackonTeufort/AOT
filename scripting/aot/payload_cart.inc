// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PAYLOAD_CART_INCLUDED
    #endinput
#endif
#define _AOT_PAYLOAD_CART_INCLUDED

// AOT: where the robots stand to push the cart, as the map hands the cart on.
// A payload map pushes a cart through a capture area (its push zone) that
// tells the stage's watcher how many players push (SetNumTrainCappers). Most
// maps parent that zone to the cart the watcher follows, but some hand it on:
//   - pl_embargo: a truck takes the bomb for its second stage. The watcher is
//     told to follow the truck's cab ("train truck_train"), while the zone
//     rides on the flatbed behind it. Later a crane lifts the bomb off the
//     truck: the watcher follows the bomb's own cart again, still parked back
//     at the first point, and no zone is open until the crane drops it at
//     the last stage's start.
//   - pl_frontier_final, pl_wutville_event: the last push is on a flatcar.
//   - pl_aquarius, pl_phoenix, plr_matterhorn: lifts carry the cart, each
//     with its own zone.
// So the robots go for the middle of the watcher's open push zone (the one
// nearest its cart). With none open, they go for the cart, but a cart that
// is far from where they pushed last (the map moves the bomb by other means)
// keeps them where they were for a while, not running back across the map.
// The zones are read from the map's entity list at OnMapInit; a map whose
// zones tell the watcher some other way keeps the cart as the goal.
//
// pl_embargo brings its cart in by helicopter in the last ten seconds of the
// setup (its round timer's On10SecRemain), from a storage spot off the
// robots' mesh. Mann vs. Machine never counts that setup down, and AOT only
// ended it (setup_gates.inc), so the cart stayed in storage with its zone
// shut. The countdown outputs of a round timer that move a cart (straight or
// through a logic_relay) are read here too, and setup_gates.inc fires them
// in their order before it ends the setup.
// Included from aot.sp, before robot_goal.inc.

// How far the cart may be from where the robots last pushed before they
// wait for it there, and how long they wait at most.
#define AOT_CART_JUMP 1024.0
#define AOT_CART_HOLD 60.0
// Relays followed from a countdown output.
#define AOT_CART_RELAY_DEPTH 2

enum struct AotPushZone
{
    char zone[64];
    // The output's target: a watcher's name, or a name ending in '*'.
    char watcher[64];
}

// One output of the map's entity list: of a round timer (from is its Hammer
// ID, output a countdown output) or of a logic_relay (from is its name).
enum struct AotLumpLink
{
    char from[64];
    char output[24];
    char target[64];
    char input[32];
}

// A round timer's countdown outputs, longest time first.
static const char g_AotCountdownOutputs[][] = {
    "On5MinRemain", "On4MinRemain", "On3MinRemain", "On2MinRemain", "On1MinRemain",
    "On30SecRemain", "On10SecRemain", "On5SecRemain", "On4SecRemain", "On3SecRemain", "On2SecRemain", "On1SecRemain"
};
static const int g_AotCountdownSeconds[] = { 300, 240, 180, 120, 60, 30, 10, 5, 4, 3, 2, 1 };

#define AOT_LUMP_TRAIN 1
#define AOT_LUMP_WATCHER 2
#define AOT_LUMP_ZONE 4

ArrayList g_AotPushZones;
// The countdown outputs that move a cart (AotLumpLink rows).
ArrayList g_AotCartCountdowns;
// The robots' last cart goal, and whether it was a push zone's middle.
float g_AotCartGoal[3];
bool g_AotCartGoalFromZone;
int g_AotCartGoalWatcher = INVALID_ENT_REFERENCE;
float g_AotCartHoldSince;

void ResetAotPayloadCart()
{
    delete g_AotPushZones;
    delete g_AotCartCountdowns;
    ResetAotPayloadWatcher();
}

// At a round start and at the put back between waves (ForgetAotLiveWatcher):
// the cart is at its start again, so nobody waits where it was pushed last.
// On plr_matterhorn the robots of the next wave stood at the finale's lift.
void ForgetAotCartGoal()
{
    g_AotCartGoalFromZone = false;
    g_AotCartGoalWatcher = INVALID_ENT_REFERENCE;
    g_AotCartHoldSince = 0.0;
}

// At OnMapInit: the push zones of each watcher, and the countdown outputs
// that move a cart.
void ReadAotPayloadCart()
{
    ResetAotPayloadCart();
    if (!g_AotPlanned || IsAotMvmMap())
    {
        return;
    }
    StringMap kinds = new StringMap();
    ArrayList relays = new ArrayList(sizeof(AotLumpLink));
    ArrayList countdowns = new ArrayList(sizeof(AotLumpLink));
    g_AotPushZones = new ArrayList(sizeof(AotPushZone));
    g_AotCartCountdowns = new ArrayList(sizeof(AotLumpLink));
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        ReadAotPayloadEntry(entry, kinds, relays, countdowns);
        delete entry;
    }
    AotLumpLink link;
    for (int row = 0; row < countdowns.Length; row++)
    {
        countdowns.GetArray(row, link);
        if (DoesAotOutputMoveCart(kinds, relays, link.target, link.input, 0))
        {
            g_AotCartCountdowns.PushArray(link);
        }
    }
    delete kinds;
    delete relays;
    delete countdowns;
    if (g_AotPushZones.Length > 0 || g_AotCartCountdowns.Length > 0)
    {
        LogMessage("AOT: %s has %d push zones that tell a watcher, and %d countdown outputs that move a cart", g_AotMap, g_AotPushZones.Length, g_AotCartCountdowns.Length);
    }
}

void ReadAotPayloadEntry(EntityLumpEntry entry, StringMap kinds, ArrayList relays, ArrayList countdowns)
{
    char classname[64];
    char name[64];
    char hammer[16];
    GetAotLumpKey(entry, "classname", classname, sizeof(classname));
    GetAotLumpKey(entry, "targetname", name, sizeof(name));
    GetAotLumpKey(entry, "hammerid", hammer, sizeof(hammer));
    LowerAotText(name);
    int kind;
    if (StrEqual(classname, "func_tracktrain", false))
    {
        kind = AOT_LUMP_TRAIN;
    }
    else if (StrEqual(classname, "team_train_watcher", false))
    {
        kind = AOT_LUMP_WATCHER;
    }
    else if (StrEqual(classname, "trigger_capture_area", false))
    {
        kind = AOT_LUMP_ZONE;
    }
    if (kind != 0 && name[0] != '\0')
    {
        int known;
        kinds.GetValue(name, known);
        kinds.SetValue(name, known | kind);
    }
    bool relay = StrEqual(classname, "logic_relay", false) && name[0] != '\0';
    bool timer = StrEqual(classname, "team_round_timer", false) && hammer[0] != '\0';
    if (kind != AOT_LUMP_ZONE && !relay && !timer)
    {
        return;
    }
    char value[256];
    AotLumpLink link;
    AotPushZone zone;
    int uses;
    for (int key = 0; key < entry.Length; key++)
    {
        entry.Get(key, link.output, sizeof(link.output), value, sizeof(value));
        if (!SplitAotOutput(value, link.target, sizeof(link.target), link.input, sizeof(link.input), uses))
        {
            continue;
        }
        LowerAotText(link.target);
        if (kind == AOT_LUMP_ZONE && name[0] != '\0' && StrEqual(link.input, "SetNumTrainCappers", false))
        {
            strcopy(zone.zone, sizeof(zone.zone), name);
            strcopy(zone.watcher, sizeof(zone.watcher), link.target);
            g_AotPushZones.PushArray(zone);
        }
        else if (relay && StrEqual(link.output, "OnTrigger", false))
        {
            strcopy(link.from, sizeof(link.from), name);
            relays.PushArray(link);
        }
        else if (timer && GetAotCountdownSeconds(link.output) > 0)
        {
            strcopy(link.from, sizeof(link.from), hammer);
            countdowns.PushArray(link);
        }
    }
}

// The time a countdown output fires at, or 0 for any other output.
int GetAotCountdownSeconds(const char[] output)
{
    for (int index = 0; index < sizeof(g_AotCountdownOutputs); index++)
    {
        if (StrEqual(output, g_AotCountdownOutputs[index], false))
        {
            return g_AotCountdownSeconds[index];
        }
    }
    return 0;
}

// An input that moves a cart: any input of a cart, a watcher or a push zone
// turned on, or a relay triggered that sends one.
bool DoesAotOutputMoveCart(StringMap kinds, ArrayList relays, const char[] target, const char[] input, int depth)
{
    int kind;
    kinds.GetValue(target, kind);
    if ((kind & AOT_LUMP_TRAIN) || ((kind & (AOT_LUMP_WATCHER | AOT_LUMP_ZONE)) && StrEqual(input, "Enable", false)))
    {
        return true;
    }
    if (depth >= AOT_CART_RELAY_DEPTH || !StrEqual(input, "Trigger", false))
    {
        return false;
    }
    AotLumpLink link;
    for (int row = 0; row < relays.Length; row++)
    {
        relays.GetArray(row, link);
        if (StrEqual(link.from, target) && DoesAotOutputMoveCart(kinds, relays, link.target, link.input, depth + 1))
        {
            return true;
        }
    }
    return false;
}

void LowerAotText(char[] text)
{
    for (int index = 0; text[index] != '\0'; index++)
    {
        text[index] = CharToLower(text[index]);
    }
}

// setup_gates.inc, ending a timer's setup: its countdown outputs that move a
// cart and that a setup of its length passes, longest time first. Each
// output fires once, with every action the map gave it.
void FireAotCartCountdowns(int timer)
{
    if (g_AotCartCountdowns == null || g_AotCartCountdowns.Length == 0)
    {
        return;
    }
    int hammer = GetEntProp(timer, Prop_Data, "m_iHammerID");
    int setup = GetEntProp(timer, Prop_Send, "m_nSetupTimeLength");
    AotLumpLink link;
    for (int index = 0; index < sizeof(g_AotCountdownOutputs); index++)
    {
        if (g_AotCountdownSeconds[index] > setup)
        {
            continue;
        }
        for (int row = 0; row < g_AotCartCountdowns.Length; row++)
        {
            g_AotCartCountdowns.GetArray(row, link);
            if (StringToInt(link.from) == hammer && StrEqual(link.output, g_AotCountdownOutputs[index], false))
            {
                LogMessage("AOT: %s's round timer moves a cart %d seconds before its setup ends (%s); AOT fires it", g_AotMap, g_AotCountdownSeconds[index], link.output);
                AotTrace("aot_cart_countdown", "output=%s target=%s", link.output, link.target);
                FireEntityOutput(timer, g_AotCountdownOutputs[index], timer);
                break;
            }
        }
    }
}

// ---- The goal -------------------------------------------------------------------

// The middle of the place to push the stage's cart from. False with no cart
// to push.
bool FindAotCartGoal(float origin[3])
{
    int watcher = FindAotPayloadWatcher();
    if (watcher == -1)
    {
        return false;
    }
    int ref = AotEntRef(watcher);
    if (ref != g_AotCartGoalWatcher)
    {
        g_AotCartGoalWatcher = ref;
        g_AotCartGoalFromZone = false;
        g_AotCartHoldSince = 0.0;
    }
    int cart = GetAotWatcherCart(watcher);
    float cartAt[3];
    if (cart != -1)
    {
        GetAotWorldPoint(cart, NULL_VECTOR, cartAt);
    }
    int zone = FindAotOpenPushZone(watcher, cart, cartAt);
    if (zone != -1)
    {
        GetAotRidingCenter(zone, origin);
        DropAotGoalToGround(origin);
        g_AotCartGoal = origin;
        g_AotCartGoalFromZone = true;
        g_AotCartHoldSince = 0.0;
        return true;
    }
    if (g_AotCartGoalFromZone && (cart == -1 || GetVectorDistance(cartAt, g_AotCartGoal) > AOT_CART_JUMP))
    {
        float now = GetGameTime();
        if (g_AotCartHoldSince == 0.0)
        {
            g_AotCartHoldSince = now;
            LogMessage("AOT: on %s no push zone is open and the cart is away from where the robots pushed; they wait there", g_AotMap);
            AotTrace("aot_cart_hold", "x=%.0f y=%.0f z=%.0f", g_AotCartGoal[0], g_AotCartGoal[1], g_AotCartGoal[2]);
        }
        if (now - g_AotCartHoldSince < AOT_CART_HOLD)
        {
            origin = g_AotCartGoal;
            return true;
        }
    }
    if (cart == -1)
    {
        return false;
    }
    origin = cartAt;
    DropAotGoalToGround(origin);
    g_AotCartGoal = origin;
    g_AotCartGoalFromZone = false;
    return true;
}

// The cart a watcher follows now (a map may hand it another), or -1.
int GetAotWatcherCart(int watcher)
{
    char trainName[128];
    GetEntPropString(watcher, Prop_Data, "m_iszTrain", trainName, sizeof(trainName));
    return trainName[0] != '\0' ? FindAotEntityByName(trainName, AOT_CART_CLASS) : -1;
}

// The watcher's open push zone nearest its cart, or -1.
int FindAotOpenPushZone(int watcher, int cart, const float cartAt[3])
{
    if (g_AotPushZones == null || g_AotPushZones.Length == 0)
    {
        return -1;
    }
    char watcherName[64];
    GetEntPropString(watcher, Prop_Data, "m_iName", watcherName, sizeof(watcherName));
    LowerAotText(watcherName);
    char name[64];
    float center[3];
    float bestDistance;
    int best = -1;
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        if (GetEntProp(area, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        GetEntPropString(area, Prop_Data, "m_iName", name, sizeof(name));
        LowerAotText(name);
        if (!IsAotPushZoneOf(name, watcherName))
        {
            continue;
        }
        GetAotRidingCenter(area, center);
        float distance = cart != -1 ? GetVectorDistance(center, cartAt) : 0.0;
        if (best == -1 || distance < bestDistance)
        {
            best = area;
            bestDistance = distance;
        }
    }
    return best;
}

// The middle of an entity's box, in the world, also when it rides on a cart.
// The game only refreshes a riding entity's stored world position when
// something asks for it, so that one can be old; this works it out instead.
void GetAotRidingCenter(int entity, float center[3])
{
    float mins[3];
    float maxs[3];
    float middle[3];
    GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        middle[axis] = (mins[axis] + maxs[axis]) * 0.5;
    }
    GetAotWorldPoint(entity, middle, center);
}

// Where a point given in an entity's own frame is in the world: turn and move
// it by the entity, then by each thing it rides on, up to the top one.
void GetAotWorldPoint(int entity, const float local[3], float world[3])
{
    world = local;
    float angles[3];
    float ahead[3];
    float right[3];
    float up[3];
    float offset[3];
    float point[3];
    for (int depth = 0; entity != -1 && depth < 8; depth++)
    {
        GetEntPropVector(entity, Prop_Data, "m_angRotation", angles);
        GetEntPropVector(entity, Prop_Data, "m_vecOrigin", offset);
        GetAngleVectors(angles, ahead, right, up);
        point = world;
        for (int axis = 0; axis < 3; axis++)
        {
            world[axis] = offset[axis] + ahead[axis] * point[0] - right[axis] * point[1] + up[axis] * point[2];
        }
        entity = GetEntPropEnt(entity, Prop_Data, "m_hMoveParent");
    }
}

bool IsAotPushZoneOf(const char[] zoneName, const char[] watcherName)
{
    if (zoneName[0] == '\0')
    {
        return false;
    }
    AotPushZone zone;
    for (int row = 0; row < g_AotPushZones.Length; row++)
    {
        g_AotPushZones.GetArray(row, zone);
        if (!StrEqual(zone.zone, zoneName))
        {
            continue;
        }
        int length = strlen(zone.watcher);
        if (StrEqual(zone.watcher, watcherName) || (length > 0 && zone.watcher[length - 1] == '*' && strncmp(zone.watcher, watcherName, length - 1) == 0))
        {
            return true;
        }
    }
    return false;
}
