// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_CART_INCLUDED
    #endinput
#endif
#define _AOT_TANK_CART_INCLUDED

// AOT Tank: the hidden cart rides with the leading Tank
// (github.com/AttackonTeufort/AOT/issues/80 and /49).
// While a Tank is out it is the payload: the robots' cart is hidden and takes
// no point (tank_live.inc). It used to stay hidden where it stood, so the
// payload bar did not move with the Tank and the next Tank started back at the
// cart, at the start of the track, after the first one had taken checkpoints.
// Now the hidden cart is put on its own track beside the Tank that is
// furthest along, ten times a second (#98: once a second, the bar moved in
// steps behind the Tank): the train watcher measures the cart, so the payload
// bar (and its alarm near the end) follows that Tank. When the last Tank is
// gone the cart is shown there, so the robots push on from where the Tank got
// to, and the next Tank starts there (tank_start.inc). Tanks sent while others
// are out start where the first of them started, as Mann vs. Machine sends
// its Tanks from one place. The cart never goes past a checkpoint the robots'
// team does not own yet (a locked one, or the defenders' last point): it
// stops just before it, so pushing it over that point still takes it the
// map's way. Only the robots' own cart rides: on a payload race (plr_) the
// humans' cart and track are theirs.
// While it rides, the watcher's recede is off: a cart with nobody on it rolls
// back after a while, and this one is never pushed. The map's value comes
// back with the cart, and its time starts then. How the cart faces and how it
// comes back solid: tank_cart_land.inc (#99).
// Included from tank_start.inc.

// Seconds between two places of the hidden cart.
#define AOT_TANK_CART_EVERY 0.1

// The cart's nodes in track order: [path_track reference, route node index]
ArrayList g_AotTankCartTrack;
int g_AotTankCartRef = INVALID_ENT_REFERENCE;
int g_AotTankWatcherRef = INVALID_ENT_REFERENCE;
// The cart node the hidden cart was put on last, -1 before it rode.
int g_AotTankCartSegment = -1;
// The watcher's train_can_recede before the cart rode, -1 when not touched.
int g_AotTankCartRecede = -1;
// The route node the Tanks now out started from, -1 with none out.
int g_AotTankOutNode = -1;
// The route node the last Tank of this wave got the cart to, -1 before one
// did. A map may roll the cart back from there (a plr_ lift going down); the
// next Tank of the wave still starts there.
int g_AotTankLandNode = -1;
// The way the cart faced as its ride began: a cart its map keeps from turning
// stays that way.
float g_AotTankCartAngles[3];
// Models welded to the cart (phys_constraint), not parented: [reference, and
// in the cart's frame its place (3), its ahead (3) and its up (3)]
ArrayList g_AotTankCartWelds;
// Runs while a Tank is out.
Handle g_AotTankCartTimer;

void ClearAotTankCartTrack()
{
    if (g_AotTankCartTrack == null)
    {
        g_AotTankCartTrack = new ArrayList(2);
        g_AotTankCartWelds = new ArrayList(10);
    }
    g_AotTankCartTrack.Clear();
    g_AotTankCartRef = INVALID_ENT_REFERENCE;
    g_AotTankWatcherRef = INVALID_ENT_REFERENCE;
    g_AotTankCartSegment = -1;
}

// From the route planning (tank_route.inc): track holds the cart's
// path_track entities in track order, each with its route node index.
void SetAotTankCartTrack(int watcher, ArrayList track)
{
    ClearAotTankCartTrack();
    g_AotTankWatcherRef = AotEntRef(watcher);
    int cart = GetAotWatcherCart(watcher);
    g_AotTankCartRef = cart != -1 ? AotEntRef(cart) : INVALID_ENT_REFERENCE;
    for (int index = 0; index < track.Length; index++)
    {
        int row = g_AotTankCartTrack.Push(AotEntRef(track.Get(index, 0)));
        g_AotTankCartTrack.Set(row, track.Get(index, 1), 1);
    }
}

// The robots' cart of the planned route, or -1.
int GetAotTankRouteCart()
{
    int cart = EntRefToEntIndex(g_AotTankCartRef);
    if (cart != INVALID_ENT_REFERENCE)
    {
        return cart;
    }
    return FindAotPayloadCart();
}

// The route node a Tank spawning now starts at: where the Tanks out started,
// else the cart's (tank_start.inc).
int GetAotTankOutNode(bool tanksOut)
{
    return tanksOut ? g_AotTankOutNode : -1;
}

void SetAotTankOutNode(int node)
{
    g_AotTankOutNode = node;
}

// The cart node of the first checkpoint the robots' team does not own, or -1.
int GetAotTankCartLimit()
{
    if (g_AotTankPoints == null)
    {
        return -1;
    }
    for (int row = 0; row < g_AotTankPoints.Length; row++)
    {
        int point = EntRefToEntIndex(g_AotTankPoints.Get(row, 1));
        if (point != INVALID_ENT_REFERENCE && GetEntProp(point, Prop_Send, "m_iTeamNum") != GetAotAttackSide())
        {
            return g_AotTankPoints.Get(row, 3);
        }
    }
    return -1;
}

// From a Tank's spawn (OnAotTankSpawned) until TickAotTank took the last one off its list.
void StartAotTankCartRide()
{
    if (g_AotTankCartTimer == null)
    {
        g_AotTankCartTimer = CreateTimer(AOT_TANK_CART_EVERY, Timer_AotTankCart, _, TIMER_REPEAT);
    }
}

public Action Timer_AotTankCart(Handle timer)
{
    if (g_AotTanks.Length == 0)
    {
        g_AotTankCartTimer = null;
        return Plugin_Stop;
    }
    FollowAotTankCart();
    return Plugin_Continue;
}

// How far along the cart's track from one of its nodes to the next a place is:
// 0 at the node, 1 at the next one, less or more before and past them. False
// with either of them gone.
bool GetAotTankCartShare(int segment, const float origin[3], float from[3], float along[3], float &share)
{
    int node = EntRefToEntIndex(g_AotTankCartTrack.Get(segment, 0));
    int next = EntRefToEntIndex(g_AotTankCartTrack.Get(segment + 1, 0));
    if (node == INVALID_ENT_REFERENCE || next == INVALID_ENT_REFERENCE)
    {
        return false;
    }
    float to[3];
    float offset[3];
    GetEntPropVector(node, Prop_Data, "m_vecAbsOrigin", from);
    GetEntPropVector(next, Prop_Data, "m_vecAbsOrigin", to);
    SubtractVectors(to, from, along);
    SubtractVectors(origin, from, offset);
    float span = GetVectorDotProduct(along, along);
    share = span > 0.0 ? GetVectorDotProduct(offset, along) / span : 1.0;
    return true;
}

void FollowAotTankCart()
{
    int cart = EntRefToEntIndex(g_AotTankCartRef);
    if (cart == INVALID_ENT_REFERENCE || g_AotTankCartTrack == null || g_AotTankCartTrack.Length < 2 || g_AotTankCartParts.Length == 0)
    {
        return;
    }
    int lead = -1;
    int best = -1;
    for (int row = 0; row < g_AotTanks.Length; row++)
    {
        int tank = EntRefToEntIndex(g_AotTanks.Get(row, 0));
        int node = g_AotTanks.Get(row, 1);
        if (tank != INVALID_ENT_REFERENCE && node > best)
        {
            best = node;
            lead = tank;
        }
    }
    if (lead == -1)
    {
        return;
    }
    int last = g_AotTankCartTrack.Length - 2;
    int limit = GetAotTankCartLimit();
    if (limit != -1 && limit - 1 < last)
    {
        last = limit - 1;
    }
    int segment = -1;
    for (int index = 0; index <= last; index++)
    {
        int node = g_AotTankCartTrack.Get(index, 1);
        if (node > best)
        {
            break;
        }
        if (segment == -1 || node != g_AotTankCartTrack.Get(segment, 1))
        {
            segment = index;
        }
    }
    // The Tank's place on the cart's stretch of track. The Tank's route leaves
    // out cart nodes close to the one before (tank_route.inc): those come one
    // after the other as the Tank gets past them. Put on the last of them at
    // once, the bar jumped ahead and stood still until the Tank was there (#98).
    float origin[3];
    float a[3];
    float along[3];
    float share;
    GetEntPropVector(lead, Prop_Data, "m_vecAbsOrigin", origin);
    if (segment == -1 || !GetAotTankCartShare(segment, origin, a, along, share))
    {
        return;
    }
    // TF2 counts a node as passed a little before the Tank is on it: until then
    // the Tank is still on the stretch before. Put on the node at once, the bar
    // stood still at every node for up to 0.4 seconds (#98).
    while (share < 0.0 && segment > 0 && g_AotTankCartTrack.Get(segment - 1, 1) >= best - 1)
    {
        segment--;
        if (!GetAotTankCartShare(segment, origin, a, along, share))
        {
            return;
        }
    }
    while (share >= 1.0 && segment < last && g_AotTankCartTrack.Get(segment + 1, 1) == g_AotTankCartTrack.Get(segment, 1))
    {
        segment++;
        if (!GetAotTankCartShare(segment, origin, a, along, share))
        {
            return;
        }
    }
    share = share < 0.0 ? 0.0 : (share > 1.0 ? 1.0 : share);
    if (limit != -1 && segment == limit - 1 && share > 0.9)
    {
        share = 0.9;
    }
    float place[3];
    ScaleVector(along, share);
    AddVectors(a, along, place);
    if (HasEntProp(cart, Prop_Data, "m_height"))
    {
        place[2] += GetEntPropFloat(cart, Prop_Data, "m_height");
    }
    if (g_AotTankCartRecede == -1)
    {
        HoldAotTankCartRecede(true);
        GetEntPropVector(cart, Prop_Data, "m_angAbsRotation", g_AotTankCartAngles);
    }
    if (GetEntPropFloat(cart, Prop_Data, "m_flSpeed") != 0.0)
    {
        AcceptEntityInput(cart, "Stop");
    }
    if (segment != g_AotTankCartSegment)
    {
        // The train measures its way to the goal from the node it is on, the
        // one behind it as long as it heads forward: a cart that was rolling
        // back as the Tank came faced backwards here.
        if (HasEntProp(cart, Prop_Data, "m_dir"))
        {
            SetEntPropFloat(cart, Prop_Data, "m_dir", 1.0);
        }
        char name[128];
        GetEntPropString(EntRefToEntIndex(g_AotTankCartTrack.Get(segment, 0)), Prop_Data, "m_iName", name, sizeof(name));
        SetVariantString(name);
        AcceptEntityInput(cart, "TeleportToPathTrack");
        g_AotTankCartSegment = segment;
        AotTrace("aot_tank_cart_follow", "segment=%d of=%d node=%d nodes=%d limit=%d", segment + 1, g_AotTankCartTrack.Length, best + 1, g_AotTankRoute.Length, limit + 1);
    }
    float facing[3];
    GetAotTankCartFacing(cart, segment, share, place, facing);
    TeleportEntity(cart, place, facing, NULL_VECTOR);
    MoveAotTankCartWelds(cart);
}

// The watcher's recede off while the cart rides (hold), or back as the map had
// it. The watcher starts the time until the cart rolls back only as it hears
// that nobody is at the cart (SetNumTrainCappers 0) with its recede on and no
// such time running: heard with it off, a time from before the Tank ends.
void HoldAotTankCartRecede(bool hold)
{
    int watcher = EntRefToEntIndex(g_AotTankWatcherRef);
    if (watcher == INVALID_ENT_REFERENCE || !HasEntProp(watcher, Prop_Data, "m_bTrainCanRecede"))
    {
        g_AotTankCartRecede = hold ? 0 : -1;
        return;
    }
    if (hold)
    {
        g_AotTankCartRecede = GetEntProp(watcher, Prop_Data, "m_bTrainCanRecede");
        SetEntProp(watcher, Prop_Data, "m_bTrainCanRecede", 0);
        // A cart that was rolling back as the Tank came: the watcher still has
        // that speed in mind, and would not start the cart again with the same
        // one after the ride. A blocked cart (-1) stands still for it.
        TellAotTankWatcher(watcher, -1);
        TellAotTankWatcher(watcher, 0);
    }
    else if (g_AotTankCartRecede != -1)
    {
        TellAotTankWatcher(watcher, 0);
        SetEntProp(watcher, Prop_Data, "m_bTrainCanRecede", g_AotTankCartRecede);
        g_AotTankCartRecede = -1;
        TellAotTankWatcher(watcher, 0);
    }
}

void TellAotTankWatcher(int watcher, int cappers)
{
    SetVariantInt(cappers);
    AcceptEntityInput(watcher, "SetNumTrainCappers");
}

void ResetAotTankCartRide()
{
    g_AotTankCartSegment = -1;
    g_AotTankCartRecede = -1;
    g_AotTankOutNode = -1;
    g_AotTankLandNode = -1;
}

// A new wave: its Tanks start at the cart, wherever it was put.
void ForgetAotTankLanding()
{
    g_AotTankLandNode = -1;
}

// The route node a Tank spawning now with none out starts at: the cart's, or
// further where the last Tank of the wave got the cart to.
int GetAotTankLandedStart(int cartNode)
{
    return g_AotTankLandNode > cartNode ? g_AotTankLandNode : cartNode;
}

// The last Tank is gone: the cart is shown where it rode to (RestoreAotTankCart).
void LandAotTankCart()
{
    bool rode = g_AotTankCartSegment != -1;
    HoldAotTankCartRecede(false);
    g_AotTankCartSegment = -1;
    g_AotTankOutNode = -1;
    if (!rode)
    {
        return;
    }
    int cart = EntRefToEntIndex(g_AotTankCartRef);
    int watcher = EntRefToEntIndex(g_AotTankWatcherRef);
    float progress = watcher != INVALID_ENT_REFERENCE ? GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress") : 0.0;
    int node = cart != INVALID_ENT_REFERENCE ? FindAotTankCartNode() : 0;
    g_AotTankLandNode = node > g_AotTankLandNode ? node : g_AotTankLandNode;
    LogMessage("AOT: the last Tank on %s is gone; the cart is back at %.0f%% of its track (node %d of %d), where the leading Tank got to", g_AotMap, progress * 100.0, node + 1, g_AotTankRoute.Length);
    AotTrace("aot_tank_cart_land", "node=%d nodes=%d progress=%.2f", node + 1, g_AotTankRoute.Length, progress);
}

// ---- Models welded to the cart --------------------------------------------------

// As the cart is hidden: each model welded to it, hidden too, and its place
// on the cart kept, so it rides along. Gives how many there are.
int HideAotTankCartWelds(int cart)
{
    if (g_AotTankCartWelds == null)
    {
        return 0;
    }
    g_AotTankCartWelds.Clear();
    char name[128];
    char first[128];
    char second[128];
    GetEntPropString(cart, Prop_Data, "m_iName", name, sizeof(name));
    if (name[0] == '\0')
    {
        return 0;
    }
    float origin[3];
    float angles[3];
    float ahead[3];
    float right[3];
    float up[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", origin);
    GetEntPropVector(cart, Prop_Data, "m_angAbsRotation", angles);
    GetAngleVectors(angles, ahead, right, up);
    int weld = -1;
    while ((weld = FindEntityByClassname(weld, "phys_constraint")) != -1)
    {
        GetEntPropString(weld, Prop_Data, "m_nameAttach1", first, sizeof(first));
        GetEntPropString(weld, Prop_Data, "m_nameAttach2", second, sizeof(second));
        int model = -1;
        if (StrEqual(first, name, false) && second[0] != '\0')
        {
            model = FindAotEntityByName(second);
        }
        else if (StrEqual(second, name, false) && first[0] != '\0')
        {
            model = FindAotEntityByName(first);
        }
        if (model == -1 || model == cart || g_AotTankCartWelds.FindValue(AotEntRef(model)) != -1
            || (HasEntProp(model, Prop_Send, "moveparent") && GetEntPropEnt(model, Prop_Send, "moveparent") == cart))
        {
            continue;
        }
        float at[3];
        float turn[3];
        GetEntPropVector(model, Prop_Data, "m_vecAbsOrigin", at);
        GetEntPropVector(model, Prop_Data, "m_angAbsRotation", turn);
        SubtractVectors(at, origin, at);
        int row = g_AotTankCartWelds.Push(AotEntRef(model));
        float modelAhead[3];
        float modelUp[3];
        GetAngleVectors(turn, modelAhead, NULL_VECTOR, modelUp);
        SetAotTankWeldVector(row, 1, at, ahead, right, up);
        SetAotTankWeldVector(row, 4, modelAhead, ahead, right, up);
        SetAotTankWeldVector(row, 7, modelUp, ahead, right, up);
        HideAotTankCartPart(model);
    }
    return g_AotTankCartWelds.Length;
}

void MoveAotTankCartWelds(int cart)
{
    if (g_AotTankCartWelds == null || g_AotTankCartWelds.Length == 0)
    {
        return;
    }
    float origin[3];
    float angles[3];
    float ahead[3];
    float right[3];
    float up[3];
    float still[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", origin);
    GetEntPropVector(cart, Prop_Data, "m_angAbsRotation", angles);
    GetAngleVectors(angles, ahead, right, up);
    for (int row = 0; row < g_AotTankCartWelds.Length; row++)
    {
        int model = EntRefToEntIndex(g_AotTankCartWelds.Get(row, 0));
        if (model == INVALID_ENT_REFERENCE)
        {
            continue;
        }
        float place[3];
        float modelAhead[3];
        float modelUp[3];
        GetAotTankWeldVector(row, 1, ahead, right, up, place);
        GetAotTankWeldVector(row, 4, ahead, right, up, modelAhead);
        GetAotTankWeldVector(row, 7, ahead, right, up, modelUp);
        AddVectors(origin, place, place);
        // The angles with that ahead, rolled until up is up.
        float turn[3];
        float flatRight[3];
        float flatUp[3];
        GetVectorAngles(modelAhead, turn);
        GetAngleVectors(turn, NULL_VECTOR, flatRight, flatUp);
        turn[2] = RadToDeg(ArcTangent2(GetVectorDotProduct(modelUp, flatRight), GetVectorDotProduct(modelUp, flatUp)));
        TeleportEntity(model, place, turn, still);
    }
}

// A vector of the map as a welded model's row keeps it: along the cart's axes.
void SetAotTankWeldVector(int row, int block, const float vector[3], const float ahead[3], const float right[3], const float up[3])
{
    g_AotTankCartWelds.Set(row, GetVectorDotProduct(vector, ahead), block);
    g_AotTankCartWelds.Set(row, GetVectorDotProduct(vector, right), block + 1);
    g_AotTankCartWelds.Set(row, GetVectorDotProduct(vector, up), block + 2);
}

void GetAotTankWeldVector(int row, int block, const float ahead[3], const float right[3], const float up[3], float vector[3])
{
    for (int axis = 0; axis < 3; axis++)
    {
        vector[axis] = ahead[axis] * view_as<float>(g_AotTankCartWelds.Get(row, block))
            + right[axis] * view_as<float>(g_AotTankCartWelds.Get(row, block + 1)) + up[axis] * view_as<float>(g_AotTankCartWelds.Get(row, block + 2));
    }
}

#include "tank_cart_land.inc"
