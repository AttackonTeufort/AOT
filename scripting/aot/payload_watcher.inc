// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PAYLOAD_WATCHER_INCLUDED
    #endinput
#endif
#define _AOT_PAYLOAD_WATCHER_INCLUDED

// AOT: which payload watcher the robots play, and the cart each watcher had at
// the round start. A team_train_watcher tells the HUD and the round how far
// its cart is; the robots go for the cart of the one that is on.
//   - Most payload maps give their watcher no team (TeamNum unset: Badwater,
//     Embargo, Gold Rush and nearly every other single-cart map), and Payload
//     Race gives each team its own. The attacking side's watcher comes first,
//     then one of no team, then the defenders'. Between two that are on at
//     once the one the robots already play stays.
//   - A map can switch its watcher off and on again to hand it another cart:
//     pl_embargo sends "train truck_train", Disable and, 0.1 seconds later,
//     Enable, when its bomb goes on the truck, and the same back to its bomb
//     when the crane lifts it off. A stage's watcher can also go off a moment
//     before the next one's comes on (pl_cactuscanyon, pl_thundermountain:
//     0.1 and 0.2 seconds), or turn the next one on only after a while
//     (pl_goldrush, pl_hoodoo_final: 14.5 seconds after a capture), and
//     pl_corruption switches its watcher off while its cart waits. With no
//     watcher on, the one played last stays the robots' until another one
//     comes on or the round starts again (OnAotPayloadRoundStart, and the put
//     back between waves), so the robots never go after a player
//     (objective.inc) or plan a Tank without a track in the middle of a round.
//   - A watcher handed another cart keeps it: TF2 only reads the map again at
//     a round restart. AOT's put back between waves (putback.inc) sent the
//     watcher's cart of that moment to the first node of the track, so on
//     pl_embargo a wave won while the truck carried the bomb sent the truck
//     onto the bomb's rails and left the next wave's watcher on the truck. The
//     put back now gives each watcher the cart it had at the round start
//     first.
//   - A map can also change how a watcher moves its cart, with AddOutput on
//     its keys: each finale lift of plr_matterhorn sends
//     "handle_train_movement 0" and other speeds, and only a round restart
//     reads the keys again. A cart put back so stood at its start all of the
//     next wave with the robots at it. The put back gives those keys back too,
//     also when the map blew that cart up and AOT made it again.
// Included from aot.sp, before payload_cart.inc.

// The watcher the robots play: the last one that was on.
int g_AotLiveWatcher = INVALID_ENT_REFERENCE;
// Each watcher's cart at the round start, by the watcher's entity reference.
StringMap g_AotWatcherTrains;
// How each watcher moved its cart then, by the same key: AotWatcherMove.
StringMap g_AotWatcherMoves;

enum struct AotWatcherMove
{
    // handle_train_movement: the watcher moves the cart when players push.
    int handles;
    int train;
    // The cart's startspeed, ManualAccelSpeed and ManualDecelSpeed.
    float speeds[3];
}

static const char g_AotTrainSpeeds[][] = {"m_maxSpeed", "m_flAccelSpeed", "m_flDecelSpeed"};

void ResetAotPayloadWatcher()
{
    ForgetAotLiveWatcher();
    delete g_AotWatcherTrains;
    delete g_AotWatcherMoves;
}

// At a round start and at the put back between waves: the robots take the
// watcher that is on then, not the last stage's, and no longer wait where
// they pushed last (payload_cart.inc).
void ForgetAotLiveWatcher()
{
    g_AotLiveWatcher = INVALID_ENT_REFERENCE;
    ForgetAotCartGoal();
}

// 3 for the attacking side's watcher, 2 for one of no team, 1 for the
// defenders'.
int RankAotWatcher(int watcher)
{
    int team = GetEntProp(watcher, Prop_Send, "m_iTeamNum");
    if (team == GetAotAttackSide())
    {
        return 3;
    }
    return team == view_as<int>(TFTeam_Red) || team == view_as<int>(TFTeam_Blue) ? 1 : 2;
}

// The payload watcher of the stage being played, or -1.
int FindAotPayloadWatcher()
{
    if (!IsAotCartRound())
    {
        return -1;
    }
    int live = EntRefToEntIndex(g_AotLiveWatcher);
    int best = -1;
    int bestRank;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "team_train_watcher")) != -1)
    {
        if (GetEntProp(entity, Prop_Data, "m_bDisabled") || !IsAotCartWatcher(entity))
        {
            continue;
        }
        int rank = RankAotWatcher(entity) * 2 + (entity == live ? 1 : 0);
        if (rank > bestRank)
        {
            best = entity;
            bestRank = rank;
        }
    }
    if (best == -1)
    {
        // None on: the last one stays until another comes on.
        return live;
    }
    if (best != live)
    {
        char name[64];
        char train[64];
        GetEntPropString(best, Prop_Data, "m_iName", name, sizeof(name));
        GetEntPropString(best, Prop_Data, "m_iszTrain", train, sizeof(train));
        AotTrace("aot_cart_watcher", "map=%s watcher=%s train=%s team=%d was=%d", g_AotMap, name, train, GetEntProp(best, Prop_Send, "m_iTeamNum"), live);
    }
    g_AotLiveWatcher = AotEntRef(best);
    return best;
}

// The cart BLU pushes now, or -1.
int FindAotPayloadCart()
{
    int watcher = FindAotPayloadWatcher();
    return watcher != -1 ? GetAotWatcherCart(watcher) : -1;
}

// putback_record.inc, at the round start and again just before its first
// wave: the cart each watcher follows; empty when the map has no such cart.
void RecordAotWatcherTrains()
{
    delete g_AotWatcherTrains;
    delete g_AotWatcherMoves;
    g_AotWatcherTrains = new StringMap();
    g_AotWatcherMoves = new StringMap();
    char key[16];
    char train[64];
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        IntToString(AotEntRef(watcher), key, sizeof(key));
        GetEntPropString(watcher, Prop_Data, "m_iszTrain", train, sizeof(train));
        int cart = FindAotWatcherCart(watcher);
        if (cart == -1)
        {
            train[0] = '\0';
        }
        else
        {
            AotWatcherMove move;
            ReadAotWatcherMove(watcher, cart, move);
            g_AotWatcherMoves.SetArray(key, move, sizeof(move));
        }
        g_AotWatcherTrains.SetString(key, train);
    }
}

void ReadAotWatcherMove(int watcher, int cart, AotWatcherMove move)
{
    move.handles = GetEntProp(watcher, Prop_Data, "m_bHandleTrainMovement");
    move.train = AotEntRef(cart);
    for (int index = 0; index < sizeof(g_AotTrainSpeeds); index++)
    {
        move.speeds[index] = GetEntPropFloat(cart, Prop_Data, g_AotTrainSpeeds[index]);
    }
}

// True when the map had changed how this watcher moves its cart. A cart made
// again (putback_remake.inc) is another entity with the same name, and its
// watcher is still told not to move it.
bool PutAotWatcherMoveBack(int watcher, const char[] key)
{
    AotWatcherMove want;
    AotWatcherMove now;
    if (g_AotWatcherMoves == null || !g_AotWatcherMoves.GetArray(key, want, sizeof(want)))
    {
        return false;
    }
    int cart = EntRefToEntIndex(want.train);
    if (cart == INVALID_ENT_REFERENCE)
    {
        char train[64];
        g_AotWatcherTrains.GetString(key, train, sizeof(train));
        cart = train[0] != '\0' ? FindAotEntityByName(train, AOT_CART_CLASS) : -1;
        if (cart == -1)
        {
            return false;
        }
    }
    ReadAotWatcherMove(watcher, cart, now);
    bool changed = want.handles != now.handles;
    for (int index = 0; index < sizeof(g_AotTrainSpeeds); index++)
    {
        if (want.speeds[index] != now.speeds[index])
        {
            SetEntPropFloat(cart, Prop_Data, g_AotTrainSpeeds[index], want.speeds[index]);
            changed = true;
        }
    }
    if (!changed)
    {
        return false;
    }
    if (want.handles != now.handles)
    {
        SetEntProp(watcher, Prop_Data, "m_bHandleTrainMovement", want.handles);
        // While it did not move the cart it kept its last speed, and it only
        // tells the cart a speed that is new to it.
        SetVariantInt(0);
        AcceptEntityInput(watcher, "SetNumTrainCappers");
    }
    char name[64];
    GetEntPropString(watcher, Prop_Data, "m_iName", name, sizeof(name));
    AotTrace("aot_putback_watcher_moves", "watcher=%s handles=%d was=%d speed=%.0f was=%.0f accel=%.0f was=%.0f", name, want.handles, now.handles, want.speeds[0], now.speeds[0], want.speeds[1], now.speeds[1]);
    return true;
}

// False for a watcher whose cart was not on the map at the round start: a
// leftover of the map's maker (pl_humidity_rc5 has one for a mine cart).
bool HadAotWatcherCart(int watcher)
{
    char key[16];
    char train[64];
    IntToString(AotEntRef(watcher), key, sizeof(key));
    return g_AotWatcherTrains == null || !g_AotWatcherTrains.GetString(key, train, sizeof(train)) || train[0] != '\0';
}

// putback.inc, before the carts go back: each watcher that now follows
// another cart is given its own again, and one that is on reads it at once;
// one the map had told to move its cart in another way moves it as before.
// Returns how many changed.
int PutAotWatcherTrainsBack()
{
    if (g_AotWatcherTrains == null)
    {
        return 0;
    }
    int changed;
    char key[16];
    char want[64];
    char now[64];
    char name[64];
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        IntToString(AotEntRef(watcher), key, sizeof(key));
        changed += PutAotWatcherMoveBack(watcher, key) ? 1 : 0;
        GetEntPropString(watcher, Prop_Data, "m_iszTrain", now, sizeof(now));
        if (!g_AotWatcherTrains.GetString(key, want, sizeof(want)) || want[0] == '\0' || StrEqual(want, now, false))
        {
            continue;
        }
        GetEntPropString(watcher, Prop_Data, "m_iName", name, sizeof(name));
        DispatchKeyValue(watcher, "train", want);
        if (!GetEntProp(watcher, Prop_Data, "m_bDisabled"))
        {
            AcceptEntityInput(watcher, "RoundActivate");
        }
        LogMessage("AOT: %s's watcher \"%s\" follows %s again, its cart at the round start (the map had handed it %s)", g_AotMap, name, want, now);
        AotTrace("aot_putback_watcher_train", "watcher=%s train=%s was=%s", name, want, now);
        changed++;
    }
    return changed;
}
