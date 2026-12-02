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
//     runs. Ammo boxes dropped by dead players have no such rule and need
//     nothing.
//   - Cash: RED's money. TF2 already refuses invaders (the same ValidTouch);
//     AOT refuses a BLU human's touch first as well, so no change to the Mann
//     vs. Machine flag or another plugin can ever hand RED's cash to BLU.
//     BLU humans get RED's earnings another way (blu_cash.inc).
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

// The Mann vs. Machine flag is off for a pack touch right now.
bool g_AotPackTouchMvmOff;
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
    }
}

public Action OnAotPackTouch(int pack, int other)
{
    // A pack waiting to respawn (hidden) gives nothing anyway.
    if (IsAotBluHuman(other) && IsAotMvmGame() && !g_AotPackTouchMvmOff && (GetEntProp(pack, Prop_Send, "m_fEffects") & AOT_EF_NODRAW) == 0)
    {
        g_AotPackTouchMvmOff = true;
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
    GameRules_SetProp("m_bPlayingMannVsMachine", 1);
    g_AotPackTouchMvmOff = false;
    // A pack that was taken hides until it respawns (CItem::Respawn).
    if (GetEntProp(pack, Prop_Send, "m_fEffects") & AOT_EF_NODRAW)
    {
        char classname[64];
        GetEntityClassname(pack, classname, sizeof(classname));
        AotTrace("blu_pack", "client=%d pack=%d class=%s health=%d", other, pack, classname, GetClientHealth(other));
    }
}

public Action OnAotCashTouch(int pack, int other)
{
    if (!IsAotBluHuman(other) || !IsAotMvmGame())
    {
        return Plugin_Continue;
    }
    int ref = EntIndexToEntRef(pack);
    float now = GetGameTime();
    if (g_AotRefusedCash[other] != ref && (now - g_AotRefusedCashAt[other] >= 1.0 || now < g_AotRefusedCashAt[other]))
    {
        g_AotRefusedCash[other] = ref;
        g_AotRefusedCashAt[other] = now;
        AotTrace("blu_cash_refused", "client=%d pack=%d", other, pack);
    }
    return Plugin_Handled;
}
