// Hit Enemy module

public int HitEnemy_OnMinigame() {
	AddToForward(g_justEntered, INVALID_HANDLE, HitEnemy_justEntered);
	AddToForward(g_OnEndMinigame, INVALID_HANDLE, HitEnemy_End);
	randommini = GetRandomInt(0,5);
	SetConVarInt(FindConVar("mp_friendlyfire"), 1);
	g_attack = true;
}

public int HitEnemy_End() {
	for (int i = 1; i <= MaxClients; i++) {
		SDKUnhook(i, SDKHook_OnTakeDamage, HitEnemy_OnTakeDamageClient);
	}
	g_attack = false;
	SetConVarInt(FindConVar("mp_friendlyfire"), 0);
}

public Action HitEnemy_OnTakeDamageClient(int victim, int &attacker, int &inflictor, float &damage, int &damagetype) {
	if (IsValidClient(attacker)) {
		SetStateClient(attacker, true, true);
		damage = 650.0;
	}
	return Plugin_Changed;
}


public void HitEnemy_justEntered(int client) {
	if (IsValidClient(client)) {		
		if (randommini == 0) {
			SetClientClass(client, "spy");
			RemoveClientWeapons(client);
			TF2Items_GiveWeapon(client, 161);
		}
		if (randommini == 1) {
			RemoveClientWeapons(client);
			SetClientClass(client, "demoman");
			TF2Items_GiveWeapon(client, 19);
		}
		if (randommini == 2) {
			RemoveClientWeapons(client);
			SetClientClass(client, "medic");
			TF2Items_GiveWeapon(client, 36);
		}
		if (randommini == 3) {
			RemoveClientWeapons(client);
			SetClientClass(client, "scout");
			TF2Items_GiveWeapon(client, 669);
		}
		if (randommini == 4) {
			RemoveClientWeapons(client);
			SetClientClass(client, "sniper");
			TF2Items_GiveWeapon(client, 14);
		}
		if (randommini == 5) {
			RemoveClientWeapons(client);
			SetClientClass(client, "engineer");
			TF2Items_GiveWeapon(client, 294);
		}
		SDKHook(client, SDKHook_OnTakeDamage, HitEnemy_OnTakeDamageClient);
	}
}