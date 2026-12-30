// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_PICKUPS_INCLUDED
    #endinput
#endif
#define _AOT_BLU_PICKUPS_INCLUDED

// AOT: what a BLU human picks up.
//   - Health kits and ammo packs: in Mann vs. Machine no invader may take
//     one (CTFPowerup::ValidTouch: "enemies in mann vs machine can't pick up
//     any powerups"). For the one touch of a BLU human AOT switches the game's
//     Mann vs. Machine flag off, as teams.inc does for a team change, and the
//     pack works as on any other map: it heals or refills, and comes back
//     after its own respawn delay. The flag is back on before anything else
//     runs, also when TF2 removes the pack in the touch (EndAotPackTouch).
//     Ammo boxes dropped by dead players have no such rule and need nothing.
//   - Cash: RED's money. TF2 already refuses invaders (the same ValidTouch);
//     AOT refuses a BLU human's touch first as well, so no change to the Mann
//     vs. Machine flag or another plugin can ever hand RED's cash to BLU.
//     BLU humans get RED's earnings another way (blu_cash.inc).
//     Team mode with every human on BLU is the exception: RED has only the
//     robots there (robot_team.inc), and TF2 gives no cash to a bot
//     (CCurrencyPack::MyTouch), so the cash would burn up. A BLU human's
//     touch then counts as RED's: for that one touch the human's team reads
//     RED, TF2 books the pack as collected (the mission's stats), and the
//     human's own share is taken back, as every BLU human gets it from the
//     stats (blu_cash.inc). The team must be BLU again before anything else
//     runs: TF2 sends a human it finds on a full RED to the spectators. TF2
//     removes a collected pack in the touch and then often skips the touch's
//     post hook, so the pack's removal, in the same frame, ends the touch
//     too.
//   - Ammo: BLU humans keep the robots' bottomless primary, secondary and
//     metal ammo (CTFPlayer::RemoveAmmo takes none from MvM invaders). That
//     is TF2's rule for the whole attacking team, and matching it exactly the
//     other way would need TF2's ammo use itself: it is spent in many places
//     (each weapon's shot and reload, flamethrower and minigun meters,
//     building, repairing and refilling with metal), which only a detour of
//     RemoveAmmo sees, and SourceMod ships no gamedata for that. Guessing it
//     from buttons and animations, as scripted reverse missions do, gets
//     weapons wrong and drifts from what TF2 shows. Ammo packs still refill
//     what TF2 does count (throwables, the Sandman's ball).
// Included from aot.sp.

// The Mann vs. Machine flag is off for a touch of this pack right now.
bool g_AotPackTouchMvmOff;
int g_AotPackTouchPack = INVALID_ENT_REFERENCE;
// Team mode: the BLU human whose team reads RED for a cash touch right now,
// and the money it had before the touch; 0 when none.
int g_AotCashTouchClient;
int g_AotCashTouchMoney;
int g_AotCashTouchPack = INVALID_ENT_REFERENCE;
// The cash pack each human was last refused, and when: a human standing in
// a pile of packs touches them all every frame, so a refusal is traced once
// per pack and at most once a second.
int g_AotRefusedCash[MAXPLAYERS + 1] = {INVALID_ENT_REFERENCE, ...};
float g_AotRefusedCashAt[MAXPLAYERS + 1];

void HandleAotPickupEntity(int entity, const char[] classname)
{
    if (StrContains(classname, "item_healthkit_") == 0 || StrContains(classname, "item_ammopack_") == 0)
    {
        SDKHook(entity, SDKHook_Touch, OnAotPackTouch);
        SDKHook(entity, SDKHook_TouchPost, OnAotPackTouchPost);
    }
    else if (StrContains(classname, "item_currencypack_") == 0)
    {
        SDKHook(entity, SDKHook_Touch, OnAotCashTouch);
        SDKHook(entity, SDKHook_TouchPost, OnAotCashTouchPost);
    }
}

public Action OnAotPackTouch(int pack, int other)
{
    // A pack waiting to respawn (hidden) gives nothing anyway.
    if (IsAotBluHuman(other) && IsAotMvmGame() && !g_AotPackTouchMvmOff && (GetEntProp(pack, Prop_Send, "m_fEffects") & AOT_EF_NODRAW) == 0)
    {
        g_AotPackTouchMvmOff = true;
        g_AotPackTouchPack = AotEntRef(pack);
        GameRules_SetProp("m_bPlayingMannVsMachine", 0);
    }
    return Plugin_Continue;
}

public void OnAotPackTouchPost(int pack, int other)
{
    if (!g_AotPackTouchMvmOff)
    {
        return;
    }
    EndAotPackTouch();
    // A pack that was taken hides until it respawns (CItem::Respawn).
    if (GetEntProp(pack, Prop_Send, "m_fEffects") & AOT_EF_NODRAW)
    {
        char classname[64];
        GetEntityClassname(pack, classname, sizeof(classname));
        AotTrace("blu_pack", "client=%d pack=%d class=%s health=%d", other, pack, classname, GetClientHealth(other));
    }
}

// The touch is over: Mann vs. Machine is back on. Also when the pack is
// removed and at the start of the next frame, for a touch whose post hook TF2
// skipped (a thrown or dropped kit is removed in the touch).
void EndAotPackTouch()
{
    if (g_AotPackTouchMvmOff)
    {
        ForgetAotPackTouch();
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
    }
}

// The map ends or loads: the flag is the next map's own.
void ForgetAotPackTouch()
{
    g_AotPackTouchMvmOff = false;
    g_AotPackTouchPack = INVALID_ENT_REFERENCE;
}

public Action OnAotCashTouch(int pack, int other)
{
    if (!IsAotBluHuman(other) || !IsAotMvmGame())
    {
        return Plugin_Continue;
    }
    if (IsAotTeamMode() && g_AotHumanSide == view_as<int>(TFTeam_Blue) && g_AotCashTouchClient == 0)
    {
        g_AotCashTouchClient = other;
        g_AotCashTouchMoney = GetEntProp(other, Prop_Send, "m_nCurrency");
        g_AotCashTouchPack = AotEntRef(pack);
        SetEntProp(other, Prop_Send, "m_iTeamNum", view_as<int>(TFTeam_Red));
        return Plugin_Continue;
    }
    int ref = AotEntRef(pack);
    float now = GetGameTime();
    if (g_AotRefusedCash[other] != ref && (now - g_AotRefusedCashAt[other] >= 1.0 || now < g_AotRefusedCashAt[other]))
    {
        g_AotRefusedCash[other] = ref;
        g_AotRefusedCashAt[other] = now;
        AotTrace("blu_cash_refused", "client=%d pack=%d", other, pack);
    }
    return Plugin_Handled;
}

public void OnAotCashTouchPost(int pack, int other)
{
    if (g_AotCashTouchClient == other)
    {
        EndAotCashTouch("touch");
    }
}

// The pack of an open touch is gone (OnEntityDestroyed, aot.sp).
void OnAotPackDestroyed(int entity)
{
    if (g_AotPackTouchMvmOff && EntRefToEntIndex(g_AotPackTouchPack) == entity)
    {
        EndAotPackTouch();
    }
    if (g_AotCashTouchClient != 0 && EntRefToEntIndex(g_AotCashTouchPack) == entity)
    {
        EndAotCashTouch("pack_gone");
    }
}

// The touch is over: the human's team reads BLU again, and the share TF2 gave
// it goes back, as the stats pay every BLU human. Also at the start of the
// next frame and on the play modes' tick (team_side.inc), for a touch that
// neither hook ended.
void EndAotCashTouch(const char[] by)
{
    int client = g_AotCashTouchClient;
    if (client == 0)
    {
        return;
    }
    g_AotCashTouchClient = 0;
    g_AotCashTouchPack = INVALID_ENT_REFERENCE;
    if (!IsAotClient(client) || !g_AotWantsBlu[client] || GetEntProp(client, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Red))
    {
        return;
    }
    SetEntProp(client, Prop_Send, "m_iTeamNum", view_as<int>(TFTeam_Blue));
    int gained = GetEntProp(client, Prop_Send, "m_nCurrency") - g_AotCashTouchMoney;
    if (gained > 0)
    {
        SetEntProp(client, Prop_Send, "m_nCurrency", g_AotCashTouchMoney);
        AotTrace("blu_cash_pickup", "client=%d amount=%d ended_by=%s", client, gained, by);
        SyncAotBluCash();
    }
}
